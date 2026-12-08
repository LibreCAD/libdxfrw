namespace {
void testAcisRootedBodyProjectionTransformCases(TestContext& t, const AcisRootedBodyProjectionContext& context) {
    const AcisGraphFixture& complexFixture = context.fixture;
    const SyntheticAcisBody& root = context.root;
AcisGraphFixture overlongTransformFixture = complexFixture;
std::string overlongTransformLiteral;
for (std::size_t index = 0u; index < 14u; ++index) {
    if (index != 0u)
        overlongTransformLiteral += ' ';
    overlongTransformLiteral += std::to_string(index + 1u);
}
bool overlongTransformLiteralChanged = false;
for (DRW_SabToken& token : overlongTransformFixture.data.records[
         static_cast<std::size_t>(root.transform)].tokens) {
    if (token.tag == DRW_SabTag::LiteralStr) {
        token.sval = overlongTransformLiteral;
        overlongTransformLiteralChanged = true;
        break;
    }
}
const std::vector<std::uint8_t> overlongTransformBytes =
    sab21800FromGraph(overlongTransformFixture.data);
DRW_SabData overlongTransformSab;
const bool overlongTransformParsed = overlongTransformLiteralChanged
    && !overlongTransformBytes.empty()
    && drw_parseSab(overlongTransformBytes.data(),
                    overlongTransformBytes.size(), overlongTransformSab);
const DRW_AcisModel overlongTransformModel =
    drw_buildAcisModel(overlongTransformSab);
std::vector<DRW_AcisBodyProjection> overlongTransformProjections;
DRW_AcisRootedProjectionReport overlongTransformReport;
const bool overlongTransformProjected = drw_extractAcisBodyWireframes(
    overlongTransformModel, overlongTransformProjections,
    overlongTransformReport);
t.expect(overlongTransformParsed && overlongTransformProjected
             && overlongTransformProjections.size() == 1u
             && overlongTransformReport.failure
                    == DRW_AcisProjectionFailure::NoFailure
             && overlongTransformProjections.front().transform.state
                    == DRW_AcisTransformState::Invalid
             && overlongTransformProjections.front().transform
                    .rawLiteralPresent
             && overlongTransformProjections.front().transform.rawLiteral
                    == overlongTransformLiteral
             && overlongTransformProjections.front().transform
                    .rawLiteralTokenIndex == 3u
             && !overlongTransformProjections.front().transform
                    .candidateComponentsPresent
             && !overlongTransformProjections.front().report
                    .bodyTransformsApplied,
         "SAB 21800 parser-fed 14-value transform candidate remains raw and invalid");

AcisGraphFixture vectorTransformFixture = complexFixture;
vectorTransformFixture.data.records[
    static_cast<std::size_t>(root.transform)].tokens = {
        acisEntityType("transform"),
        acisLocation(1.0, 0.0, 0.0),
        acisLocation(0.0, 1.0, 0.0),
        acisLocation(0.0, 0.0, 1.0),
        acisLocation(11.0, 12.0, 13.0),
        acisDouble(0.5), acisLiteral("rotation-hint")};
const std::vector<std::uint8_t> vectorTransformBytes =
    sab21800FromGraph(vectorTransformFixture.data);
DRW_SabData vectorTransformSab;
const bool vectorTransformParsed = !vectorTransformBytes.empty()
    && drw_parseSab(vectorTransformBytes.data(),
                    vectorTransformBytes.size(), vectorTransformSab);
const DRW_AcisModel vectorTransformModel =
    drw_buildAcisModel(vectorTransformSab);
std::vector<DRW_AcisBodyProjection> vectorTransformProjections;
DRW_AcisRootedProjectionReport vectorTransformReport;
const bool vectorTransformProjected = drw_extractAcisBodyWireframes(
    vectorTransformModel, vectorTransformProjections,
    vectorTransformReport);
const DRW_AcisTransformObservation* parsedVectorTransform =
    vectorTransformProjections.size() == 1u
        ? &vectorTransformProjections.front().transform : nullptr;
t.expect(vectorTransformParsed,
         "SAB 21800 parser accepts generated vector transform grammar");
t.expect(vectorTransformProjected && parsedVectorTransform != nullptr
             && vectorTransformReport.failure
                    == DRW_AcisProjectionFailure::NoFailure
             && !vectorTransformProjections.front()
                    .report.bodyTransformsApplied,
         "SAB 21800 vector transform remains an unapplied structural projection");
t.expect(parsedVectorTransform != nullptr
             && parsedVectorTransform->state
                    == DRW_AcisTransformState::UnsupportedVariant
             && parsedVectorTransform->rawLiteralPresent
             && parsedVectorTransform->rawLiteral == "rotation-hint"
             && parsedVectorTransform->rawLiteralTokenIndex == 8u
             && !parsedVectorTransform->candidateComponentsPresent,
         "SAB 21800 vector transform classifies the raw hint as unsupported without a numeric candidate");
t.expect(parsedVectorTransform != nullptr
             && parsedVectorTransform->rawTokens.size() == 9u
             && parsedVectorTransform->rawTokens[0].tag
                    == DRW_SabTag::EntityType
             && parsedVectorTransform->rawTokens[1].tag
                    == DRW_SabTag::Pointer
             && parsedVectorTransform->rawTokens[2].tag == DRW_SabTag::Int
             && parsedVectorTransform->rawTokens[3].tag
                    == DRW_SabTag::LocationVec
             && parsedVectorTransform->rawTokens[4].tag
                    == DRW_SabTag::LocationVec
             && parsedVectorTransform->rawTokens[5].tag
                    == DRW_SabTag::LocationVec
             && parsedVectorTransform->rawTokens[6].tag
                    == DRW_SabTag::LocationVec
             && parsedVectorTransform->rawTokens[7].tag
                    == DRW_SabTag::Double
             && parsedVectorTransform->rawTokens[8].tag
                    == DRW_SabTag::LiteralStr
             && acisCoordNear(parsedVectorTransform->rawTokens[6].vec,
                              11.0, 12.0, 13.0)
             && std::fabs(parsedVectorTransform->rawTokens[7].dval - 0.5)
                    < 1e-9,
         "SAB 21800 vector transform preserves common header and semantic token order");

AcisGraphFixture nonFiniteVectorTransformFixture = vectorTransformFixture;
std::vector<DRW_SabToken>& nonFiniteVectorTransformTokens =
    nonFiniteVectorTransformFixture.data.records[
        static_cast<std::size_t>(root.transform)].tokens;
nonFiniteVectorTransformTokens[1].vec.x =
    std::numeric_limits<double>::quiet_NaN();
nonFiniteVectorTransformTokens[5].dval =
    std::numeric_limits<double>::infinity();
const std::vector<std::uint8_t> nonFiniteVectorTransformBytes =
    sab21800FromGraph(nonFiniteVectorTransformFixture.data);
DRW_SabData nonFiniteVectorTransformSab;
const bool nonFiniteVectorTransformParsed =
    !nonFiniteVectorTransformBytes.empty()
    && drw_parseSab(nonFiniteVectorTransformBytes.data(),
                    nonFiniteVectorTransformBytes.size(),
                    nonFiniteVectorTransformSab);
const DRW_AcisModel nonFiniteVectorTransformModel =
    drw_buildAcisModel(nonFiniteVectorTransformSab);
std::vector<DRW_AcisBodyProjection> nonFiniteVectorTransformProjections;
DRW_AcisRootedProjectionReport nonFiniteVectorTransformReport;
const bool nonFiniteVectorTransformProjected = drw_extractAcisBodyWireframes(
    nonFiniteVectorTransformModel,
    nonFiniteVectorTransformProjections,
    nonFiniteVectorTransformReport);
const DRW_AcisTransformObservation* parsedNonFiniteVectorTransform =
    nonFiniteVectorTransformProjections.size() == 1u
        ? &nonFiniteVectorTransformProjections.front().transform : nullptr;
t.expect(nonFiniteVectorTransformParsed
             && nonFiniteVectorTransformProjected
             && parsedNonFiniteVectorTransform != nullptr
             && nonFiniteVectorTransformReport.failure
                    == DRW_AcisProjectionFailure::NoFailure
             && parsedNonFiniteVectorTransform->state
                    == DRW_AcisTransformState::UnsupportedVariant
             && parsedNonFiniteVectorTransform->rawTokens.size() == 9u
             && parsedNonFiniteVectorTransform->rawLiteralPresent
             && parsedNonFiniteVectorTransform->rawLiteral
                    == "rotation-hint"
             && std::isnan(parsedNonFiniteVectorTransform
                               ->rawTokens[3].vec.x)
             && std::isinf(parsedNonFiniteVectorTransform
                               ->rawTokens[7].dval)
             && !parsedNonFiniteVectorTransform
                    ->candidateComponentsPresent
             && !nonFiniteVectorTransformProjections.front()
                    .report.bodyTransformsApplied,
         "SAB 21800 parser-fed non-finite vector-transform tokens remain raw and unapplied as an unsupported grammar");

}

void testAcisRootedBodyProjectionOwnerAndReferenceCases(TestContext& t, const AcisRootedBodyProjectionContext& context) {
    const AcisGraphFixture& complexFixture = context.fixture;
    const SyntheticAcisBody& root = context.root;
    const int secondLump = context.secondLump;
    const int secondShell = context.secondShell;
    const int secondLoop = context.secondLoop;
    const int secondEdge = context.secondEdge;
    const int outsideFace = context.outsideFace;
AcisGraphFixture wrongOwnerBase = complexFixture;
const int wrongOwnerBody = wrongOwnerBase.addNode("body", 4u);
struct WireOwnerMismatchCase {
    int sourceNode;
    std::size_t pointerOrdinal;
    int wrongOwner;
    const char* label;
};
const std::array<WireOwnerMismatchCase, 6> ownerMismatchCases {{
    {root.lump, 3u, wrongOwnerBody,
     "lump.body"},
    {root.shell, 5u, secondLump,
     "shell.lump"},
    {root.face, 3u, secondShell,
     "face.shell"},
    {root.loop, 3u, outsideFace,
     "loop.face"},
    {root.coedge, 5u, secondLoop,
     "coedge.loop"},
    {root.coedge, 4u, secondEdge,
     "edge.coedge reciprocity"}
}};
for (const WireOwnerMismatchCase& mismatch : ownerMismatchCases) {
    AcisGraphFixture wrongOwnerFixture = wrongOwnerBase;
    wrongOwnerFixture.link(mismatch.sourceNode, mismatch.pointerOrdinal,
                           mismatch.wrongOwner);
    const std::vector<std::uint8_t> wrongOwnerSabBytes =
        sab21800FromGraph(wrongOwnerFixture.data);
    DRW_SabData wrongOwnerSab;
    const bool wrongOwnerSabParsed = !wrongOwnerSabBytes.empty()
        && drw_parseSab(wrongOwnerSabBytes.data(),
                        wrongOwnerSabBytes.size(), wrongOwnerSab);
    const DRW_AcisModel wrongOwnerModel =
        drw_buildAcisModel(wrongOwnerSab);
    std::vector<DRW_AcisBodyProjection> wrongOwnerProjections(1u);
    DRW_AcisRootedProjectionReport wrongOwnerReport;
    const bool wrongOwnerProjected = drw_extractAcisBodyWireframes(
        wrongOwnerModel, wrongOwnerProjections, wrongOwnerReport);
    t.expect(wrongOwnerSabParsed && !wrongOwnerProjected
                 && wrongOwnerProjections.empty()
                 && wrongOwnerReport.failure
                        == DRW_AcisProjectionFailure::OwnerMismatch
                 && wrongOwnerReport.failedNodeIndex == mismatch.sourceNode
                 && wrongOwnerReport.failedPointerOrdinal
                        == mismatch.pointerOrdinal,
             std::string("SAB 21800 parser-fed ") + mismatch.label
                 + " owner mismatch refuses transactionally with exact diagnostics");
}

AcisGraphFixture invalidReferenceBase = complexFixture;
const int beyondWireTable = static_cast<int>(
    invalidReferenceBase.data.records.size() + 100u);
struct WireInvalidReferenceCase {
    int sourceNode;
    std::size_t pointerOrdinal;
    int targetNode;
    const char* label;
};
const std::array<WireInvalidReferenceCase, 37> invalidReferenceCases {{
    {root.body, 0u, root.point0, "body-pattern"},
    {root.body, 1u, root.point0, "body-lump"},
    {root.body, 2u, root.point0, "body-wire"},
    {root.body, 3u, root.point0, "body-transform"},
    {root.lump, 0u, root.point0, "lump-pattern"},
    {root.lump, 1u, root.point0, "lump-next"},
    {root.lump, 2u, root.point0, "lump-shell"},
    {root.shell, 0u, root.point0, "shell-pattern"},
    {root.shell, 1u, root.point0, "shell-next"},
    {root.shell, 2u, root.point0, "shell-subshell"},
    {root.shell, 3u, root.point0, "shell-face"},
    {root.shell, 4u, root.point0, "shell-wire"},
    {root.face, 0u, root.point0, "face-pattern"},
    {root.face, 1u, root.point0, "face-next"},
    {root.face, 2u, root.point0, "face-loop"},
    {root.face, 4u, root.point0, "face-subshell"},
    {root.face, 5u, root.point0, "face-surface"},
    {root.loop, 0u, root.point0, "loop-pattern"},
    {root.loop, 1u, root.point0, "loop-next"},
    {root.loop, 2u, root.point0, "loop-coedge"},
    {root.coedge, 0u, root.point0, "coedge-pattern"},
    {root.coedge, 1u, root.point0, "coedge-next"},
    {root.coedge, 2u, root.point0, "coedge-previous"},
    {root.coedge, 3u, root.point0, "coedge-partner"},
    {root.coedge, 4u, root.point0, "coedge-edge"},
    {root.coedge, 6u, root.point0, "coedge-pcurve"},
    {root.edge, 0u, root.point0, "edge-pattern"},
    {root.edge, 1u, root.point0, "edge-start-vertex"},
    {root.edge, 2u, root.point0, "edge-end-vertex"},
    {root.edge, 3u, root.point0, "edge-owner-coedge"},
    {root.edge, 4u, root.point0, "edge-curve"},
    {root.vertex0, 0u, root.point0, "vertex-pattern"},
    {root.vertex0, 1u, root.point0, "vertex-edge"},
    {root.vertex0, 2u, root.edge, "vertex-point"},
    {root.point0, 0u, root.edge, "point-pattern"},
    {root.body, 3u, beyondWireTable, "out-of-table"},
    {root.body, 3u, -2, "invalid-negative"}
}};
for (const WireInvalidReferenceCase& invalidReference :
     invalidReferenceCases) {
    AcisGraphFixture invalidReferenceFixture = invalidReferenceBase;
    invalidReferenceFixture.link(invalidReference.sourceNode,
                                 invalidReference.pointerOrdinal,
                                 invalidReference.targetNode);
    const std::vector<std::uint8_t> invalidReferenceSabBytes =
        sab21800FromGraph(invalidReferenceFixture.data);
    DRW_SabData invalidReferenceSab;
    const bool invalidReferenceSabParsed =
        !invalidReferenceSabBytes.empty()
        && drw_parseSab(invalidReferenceSabBytes.data(),
                        invalidReferenceSabBytes.size(),
                        invalidReferenceSab);
    const DRW_AcisModel invalidReferenceModel =
        drw_buildAcisModel(invalidReferenceSab);
    std::vector<DRW_AcisBodyProjection> invalidReferenceProjections(1u);
    DRW_AcisRootedProjectionReport invalidReferenceReport;
    const bool invalidReferenceProjected = drw_extractAcisBodyWireframes(
        invalidReferenceModel, invalidReferenceProjections,
        invalidReferenceReport);
    t.expect(invalidReferenceSabParsed && !invalidReferenceProjected
                 && invalidReferenceProjections.empty()
                 && invalidReferenceReport.failure
                        == DRW_AcisProjectionFailure::InvalidReference
                 && invalidReferenceReport.failedNodeIndex
                        == invalidReference.sourceNode
                 && invalidReferenceReport.failedPointerOrdinal
                        == invalidReference.pointerOrdinal,
             std::string("SAB 21800 parser-fed ")
                 + invalidReference.label
                 + " reference refuses transactionally with exact diagnostics");
}

for (const std::uint32_t unsupportedVersion : {
         20800u, 22300u, 23200u}) {
    std::vector<std::uint8_t> unsupportedVersionBytes =
        rootedVertexBodySab();
    for (std::size_t byteIndex = 0; byteIndex < 4u; ++byteIndex) {
        unsupportedVersionBytes[15u + byteIndex] =
            static_cast<std::uint8_t>(
                unsupportedVersion >> (byteIndex * 8u));
    }
    DRW_SabData unsupportedVersionSab;
    const bool unsupportedVersionParsed = drw_parseSab(
        unsupportedVersionBytes.data(), unsupportedVersionBytes.size(),
        unsupportedVersionSab);
    const DRW_AcisModel unsupportedVersionModel =
        drw_buildAcisModel(unsupportedVersionSab);
    std::vector<DRW_AcisBodyProjection> unsupportedVersionProjections(1u);
    DRW_AcisRootedProjectionReport unsupportedVersionReport;
    const bool unsupportedVersionProjected = drw_extractAcisBodyWireframes(
        unsupportedVersionModel, unsupportedVersionProjections,
        unsupportedVersionReport);
    t.expect(unsupportedVersionParsed && !unsupportedVersionProjected
                 && unsupportedVersionProjections.empty()
                 && unsupportedVersionReport.failure
                        == DRW_AcisProjectionFailure::UnsupportedProfile,
             "SAB rooted projection refuses an unreviewed wire save version "
                 + std::to_string(unsupportedVersion));
}

}

void testAcisRootedBodyProjection(TestContext& t) {
    AcisRootedBodyProjectionBaseState base =
        makeAcisRootedBodyProjectionBase();
    if (!testAcisRootedBodyProjectionBase(t, base))
        return;
    const AcisRootedProjectionCoverageState coverageState =
        makeAcisRootedProjectionCoverageState(t);
    testAcisRootedProjectionCoverageFlags(t, base, coverageState);
    testAcisRootedProjectionGraphLinks(t, base, coverageState);
    testAcisRootedBodyProjectionTransforms(t, base);

    AcisGraphFixture complexFixture;
    const SyntheticAcisBody root = addSyntheticAcisBody(complexFixture, 3.0);
    const int secondLump = complexFixture.addNode("lump", 4u);
    const int secondShell = complexFixture.addNode("shell", 6u);
    const int thirdShell = complexFixture.addNode("shell", 6u);
    const int secondLoop = complexFixture.addNode("loop", 4u);
    const int secondCoedge = complexFixture.addNode("coedge", 7u);
    const int thirdCoedge = complexFixture.addNode("coedge", 7u);
    const int fourthCoedge = complexFixture.addNode("coedge", 7u);
    const int secondEdge = complexFixture.addNode("edge", 5u);
    const int pattern = complexFixture.addNode("pattern", 0u);
    const int wire = complexFixture.addNode("wire", 0u);
    const int subshell = complexFixture.addNode("subshell", 0u);
    const int pcurve = complexFixture.addNode("pcurve", 0u);
    const int unsupportedCurve = complexFixture.addNode("parabola-curve", 1u);
    const int unsupportedSurface = complexFixture.addNode("spline-surface", 1u);
    complexFixture.addNode("vertex", 3u);
    complexFixture.addNode("edge", 5u);
    const int outsideFace = complexFixture.addNode("face", 6u);

    complexFixture.link(root.body, 0u, pattern);
    complexFixture.link(root.body, 2u, wire);
    complexFixture.link(root.lump, 1u, secondLump);
    complexFixture.link(secondLump, 2u, thirdShell);
    complexFixture.link(secondLump, 3u, root.body);
    complexFixture.link(root.shell, 1u, secondShell);
    complexFixture.link(root.shell, 2u, subshell);
    complexFixture.link(root.shell, 4u, wire);
    complexFixture.link(secondShell, 5u, root.lump);
    complexFixture.link(thirdShell, 5u, secondLump);
    complexFixture.link(root.face, 4u, subshell);
    complexFixture.link(root.face, 5u, unsupportedSurface);
    // The face's first loop points to a higher-indexed node; its next-loop
    // link then reaches the lower-indexed base loop. Projection must preserve
    // graph order, not sort loops by SAB record index.
    complexFixture.link(root.face, 2u, secondLoop);
    complexFixture.link(secondLoop, 1u, root.loop);
    complexFixture.link(secondLoop, 2u, secondCoedge);
    complexFixture.link(secondLoop, 3u, root.face);

    complexFixture.link(root.coedge, 1u, thirdCoedge);
    complexFixture.link(root.coedge, 2u, fourthCoedge);
    complexFixture.link(root.coedge, 3u, secondCoedge);
    complexFixture.link(secondCoedge, 1u, secondCoedge);
    complexFixture.link(secondCoedge, 2u, secondCoedge);
    complexFixture.link(secondCoedge, 3u, thirdCoedge);
    complexFixture.link(secondCoedge, 4u, root.edge);
    complexFixture.link(secondCoedge, 5u, secondLoop);
    complexFixture.link(secondCoedge, 6u, pcurve);
    complexFixture.link(thirdCoedge, 1u, fourthCoedge);
    complexFixture.link(thirdCoedge, 2u, root.coedge);
    complexFixture.link(thirdCoedge, 3u, fourthCoedge);
    complexFixture.link(thirdCoedge, 4u, secondEdge);
    complexFixture.link(thirdCoedge, 5u, root.loop);
    complexFixture.link(fourthCoedge, 1u, root.coedge);
    complexFixture.link(fourthCoedge, 2u, thirdCoedge);
    complexFixture.link(fourthCoedge, 3u, root.coedge);
    complexFixture.link(fourthCoedge, 4u, root.edge);
    complexFixture.link(fourthCoedge, 5u, root.loop);
    complexFixture.link(secondEdge, 1u, root.vertex0);
    complexFixture.link(secondEdge, 2u, root.vertex1);
    complexFixture.link(secondEdge, 3u, thirdCoedge);
    complexFixture.link(secondEdge, 4u, unsupportedCurve);
    complexFixture.setBooleanFieldsAfterPointerCount(
        root.face, 6u, {true, true, false});
    complexFixture.setBooleanFieldsAfterPointerCount(
        root.coedge, 5u, {true});
    complexFixture.setBooleanFieldsAfterPointerCount(
        secondCoedge, 5u, {false});
    complexFixture.setBooleanFieldsAfterPointerCount(
        thirdCoedge, 5u, {true});
    complexFixture.setBooleanFieldsAfterPointerCount(
        fourthCoedge, 5u, {false});

    DRW_AcisRootedProjectionReport complexReport;
    std::vector<DRW_AcisBodyProjection> complexProjections;
    const bool complexSucceeded = drw_extractAcisBodyWireframes(
        drw_buildAcisModel(complexFixture.data), complexProjections,
        complexReport);
    t.expect(complexSucceeded && complexReport.bodyCount == 1u
                 && complexProjections.size() == 1u
                 && complexReport.verticesOutsideBodyRoots == 1u
                 && complexReport.edgesOutsideBodyRoots == 1u
                 && complexReport.facesOutsideBodyRoots == 1u,
             "ACIS rooted projection traverses multiple lumps, shells, and loops");
    testAcisRootedComplexProjectionGraph(t, complexProjections, root, secondLump, secondShell, thirdShell, secondLoop, secondCoedge, thirdCoedge, fourthCoedge, secondEdge, pcurve, unsupportedCurve, unsupportedSurface);
    AcisRootedBodyProjectionContext complexContext{
        complexFixture, root, secondLump, secondShell, thirdShell, secondLoop,
        secondCoedge, thirdCoedge, fourthCoedge, secondEdge, pattern, wire,
        subshell, pcurve, unsupportedCurve, unsupportedSurface, outsideFace,
        AcisGraphFixture()};
    testAcisRootedBodyProjectionLoopCases(t, complexContext);

    const std::vector<std::uint8_t> complexSabBytes =
        sab21800FromGraph(complexFixture.data);
    const auto parseAndProject21800 = [](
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
    };
    AcisGraphFixture continuousEndpointFixture;
    const SyntheticAcisBody continuousEndpointBody =
        addSyntheticAcisBody(continuousEndpointFixture, 9.0);
    continuousEndpointFixture.link(continuousEndpointBody.edge, 2u,
                                   continuousEndpointBody.vertex0);
    DRW_AcisModel continuousEndpointModel;
    DRW_AcisRootedProjectionReport continuousEndpointReport;
    std::vector<DRW_AcisBodyProjection> continuousEndpointProjections;
    const bool continuousEndpointParsedAndProjected = parseAndProject21800(
        continuousEndpointFixture, continuousEndpointModel,
        continuousEndpointProjections, continuousEndpointReport);
    const DRW_AcisFaceLoop* continuousEndpointLoop = nullptr;
    if (continuousEndpointProjections.size() == 1u
        && !continuousEndpointProjections.front().wireframe.faces.empty()
        && !continuousEndpointProjections.front().wireframe.faces.front()
                .loops.empty()) {
        continuousEndpointLoop =
            &continuousEndpointProjections.front().wireframe.faces.front()
                 .loops.front();
    }
    t.expect(continuousEndpointParsedAndProjected
                 && continuousEndpointLoop
                 && continuousEndpointLoop
                        ->hasCoedgeEndpointChainObservation
                 && continuousEndpointLoop->coedgeEndpointChainContinuous
                 && continuousEndpointLoop
                        ->coedgeEndpointDiscontinuityCount == 0u
                 && continuousEndpointLoop
                        ->firstCoedgeEndpointDiscontinuityNodeIndex == -1,
             "SAB 21800 rooted endpoint-chain observation recognizes a connected closed coedge cycle");
    const auto parse21500CoedgeControl = [](
        bool wrongNextTarget, DRW_AcisBrep& output,
        bool firstCoedgeReversed = false,
        bool secondCoedgeReversed = false) {
        const std::vector<std::uint8_t> bytes =
            twoCoedgeClosedSab21500(
                wrongNextTarget, firstCoedgeReversed,
                secondCoedgeReversed);
        DRW_SabData sab;
        DRW_AcisModel model;
        if (bytes.empty() || !drw_parseSab(bytes.data(), bytes.size(), sab)
            || sab.header.version != 21500) {
            return false;
        }
        model = drw_buildAcisModel(sab);
        return drw_extractAcisWireframe(model, output);
    };
    DRW_AcisBrep acis21500ClosedLoop;
    const bool acis21500ClosedLoopParsed =
        parse21500CoedgeControl(false, acis21500ClosedLoop);
    const DRW_AcisFace* acis21500Face =
        acis21500ClosedLoop.faces.empty()
            ? nullptr : &acis21500ClosedLoop.faces.front();
    const DRW_AcisFaceLoop* acis21500Loop =
        !acis21500Face || acis21500Face->loops.empty()
            ? nullptr : &acis21500Face->loops.front();
    t.expect(acis21500ClosedLoopParsed && acis21500Face && acis21500Loop
                 && acis21500Face->hasLoopChainObservation
                 && acis21500Face->loopChainNullTerminated
                 && acis21500Face->hasLoopUseIndexObservation
                 && acis21500Face->loopUseIndexCoversParsedLoops
                 && acis21500Face->faceLoopChainMatchesUseIndex
                 && acis21500Loop->hasCoedgeRingClosure
                 && acis21500Loop->coedgeRingClosed
                 && acis21500Loop->coedgeLinksReciprocal
                 && acis21500Loop->hasCoedgeEndpointChainObservation
                 && acis21500Loop->coedgeEndpointChainContinuous
                 && acis21500Loop->hasCoedgeUseIndexObservation
                 && acis21500Loop->coedgeUseIndexCoversParsedCoedges
                 && acis21500Loop->coedgeChainMatchesUseIndex,
             "ACIS 21500 source-profile control closes loop, coedge, edge, and endpoint identities");
    DRW_AcisBrep acis21500ReversedCoedges;
    const bool acis21500ReversedCoedgesParsed =
        parse21500CoedgeControl(
            false, acis21500ReversedCoedges, true, true);
    const DRW_AcisFaceLoop* acis21500ReversedLoop =
        acis21500ReversedCoedges.faces.empty()
            || acis21500ReversedCoedges.faces.front().loops.empty()
            ? nullptr
            : &acis21500ReversedCoedges.faces.front().loops.front();
    t.expect(acis21500ReversedCoedgesParsed && acis21500ReversedLoop
                 && acis21500ReversedLoop->coedgeSenseFlags
                        == std::vector<std::int8_t>{1, 1}
                 && acis21500ReversedLoop->coedgeEndpointChainContinuous
                 && acis21500ReversedLoop
                        ->coedgeOrientedStartVertexNodeIndices
                        == std::vector<int>{7, 6}
                 && acis21500ReversedLoop
                        ->coedgeOrientedEndVertexNodeIndices
                        == std::vector<int>{6, 7},
             "ACIS 21500 true coedge booleans reverse both traversal endpoint pairs");
    DRW_AcisBrep acis21500MixedCoedges;
    const bool acis21500MixedCoedgesParsed =
        parse21500CoedgeControl(false, acis21500MixedCoedges, false, true);
    const DRW_AcisFaceLoop* acis21500MixedLoop =
        acis21500MixedCoedges.faces.empty()
            || acis21500MixedCoedges.faces.front().loops.empty()
            ? nullptr : &acis21500MixedCoedges.faces.front().loops.front();
    const std::vector<std::uint8_t> acis21500MixedBytes =
        twoCoedgeClosedSab21500(false, false, true);
    std::vector<std::uint8_t> acis21500MixedSat;
    const bool acis21500MixedSatConverted =
        drw_convertSabToSatV1(
            acis21500MixedBytes.data(), acis21500MixedBytes.size(),
            DRW::AC1024, acis21500MixedSat);
    std::istringstream acis21500MixedSatStream(std::string(
        acis21500MixedSat.begin(), acis21500MixedSat.end()));
    std::string acis21500SatLine;
    std::size_t acis21500ForwardCoedgeWords = 0u;
    std::size_t acis21500ReversedCoedgeWords = 0u;
    while (std::getline(acis21500MixedSatStream, acis21500SatLine)) {
        if (acis21500SatLine.compare(0u, 7u, "coedge ") != 0)
            continue;
        if (acis21500SatLine.find(" F ") != std::string::npos)
            ++acis21500ForwardCoedgeWords;
        if (acis21500SatLine.find(" I ") != std::string::npos)
            ++acis21500ReversedCoedgeWords;
    }
    t.expect(acis21500MixedCoedgesParsed && acis21500MixedLoop
                 && acis21500MixedLoop->coedgeSenseFlags
                        == std::vector<std::int8_t>{0, 1}
                 && acis21500MixedLoop->coedgeEndpointChainContinuous
                 && acis21500MixedLoop
                        ->coedgeOrientedStartVertexNodeIndices
                        == std::vector<int>{6, 7}
                 && acis21500MixedLoop
                        ->coedgeOrientedEndVertexNodeIndices
                        == std::vector<int>{7, 6}
                 && acis21500MixedSatConverted
                 && acis21500ForwardCoedgeWords == 1u
                 && acis21500ReversedCoedgeWords == 1u,
             "ACIS 21500 mixed coedge senses preserve forward/reversed endpoints and F/I SAT words");
    DRW_AcisBrep acis21500BrokenLoop;
    const bool acis21500BrokenLoopParsed =
        parse21500CoedgeControl(true, acis21500BrokenLoop);
    t.expect(acis21500BrokenLoopParsed
                 && !acis21500BrokenLoop.faces.empty()
                 && !acis21500BrokenLoop.faces.front().loops.empty()
                 && acis21500BrokenLoop.faces.front().loops.front()
                        .hasCoedgeRingClosure
                 && !acis21500BrokenLoop.faces.front().loops.front()
                        .coedgeRingClosed
                 && !acis21500BrokenLoop.faces.front().loops.front()
                        .coedgeLinksReciprocal
                 && !acis21500BrokenLoop.faces.front().loops.front()
                        .coedgeEndpointChainContinuous,
             "ACIS 21500 profile refuses closure when the exact next-coedge role targets a non-coedge");
    const auto findProjectedEdge = [](
        const std::vector<DRW_AcisBodyProjection>& projections,
        int edgeIndex) -> const DRW_AcisEdge* {
        if (projections.size() != 1u)
            return nullptr;
        const auto& edges = projections.front().wireframe.edges;
        const auto found = std::find_if(
            edges.begin(), edges.end(), [edgeIndex](const DRW_AcisEdge& edge) {
                return edge.nodeIndex == edgeIndex;
            });
        return found == edges.end() ? nullptr : &*found;
    };
    const auto findProjectedFace = [](
        const std::vector<DRW_AcisBodyProjection>& projections,
        int faceIndex) -> const DRW_AcisFace* {
        if (projections.size() != 1u)
            return nullptr;
        const auto& faces = projections.front().wireframe.faces;
        const auto found = std::find_if(
            faces.begin(), faces.end(), [faceIndex](const DRW_AcisFace& face) {
                return face.nodeIndex == faceIndex;
            });
        return found == faces.end() ? nullptr : &*found;
    };
    const auto findProjectedLoop = [](
        const std::vector<DRW_AcisBodyProjection>& projections,
        int loopIndex) -> const DRW_AcisFaceLoop* {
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
    };
    const auto findProjectedShell = [](
        const std::vector<DRW_AcisBodyProjection>& projections,
        int shellIndex) -> const DRW_AcisShell* {
        if (projections.size() != 1u)
            return nullptr;
        const auto& shells = projections.front().wireframe.shells;
        const auto found = std::find_if(
            shells.begin(), shells.end(), [shellIndex](const DRW_AcisShell& shell) {
                return shell.nodeIndex == shellIndex;
            });
        return found == shells.end() ? nullptr : &*found;
    };
    const auto findProjectedLump = [](
        const std::vector<DRW_AcisBodyProjection>& projections,
        int lumpIndex) -> const DRW_AcisLump* {
        if (projections.size() != 1u)
            return nullptr;
        const auto& lumps = projections.front().wireframe.lumps;
        const auto found = std::find_if(
            lumps.begin(), lumps.end(), [lumpIndex](const DRW_AcisLump& lump) {
                return lump.nodeIndex == lumpIndex;
            });
        return found == lumps.end() ? nullptr : &*found;
    };
    AcisGraphFixture loopCoedgeSourceOrderFixture;
    const int earlierLoopCoedge =
        loopCoedgeSourceOrderFixture.addNode("coedge", 7u);
    const SyntheticAcisBody loopCoedgeOrderRoot =
        addSyntheticAcisBody(loopCoedgeSourceOrderFixture, 29.0);
    loopCoedgeSourceOrderFixture.link(
        loopCoedgeOrderRoot.coedge, 1u, earlierLoopCoedge);
    loopCoedgeSourceOrderFixture.link(
        loopCoedgeOrderRoot.coedge, 2u, earlierLoopCoedge);
    loopCoedgeSourceOrderFixture.link(
        loopCoedgeOrderRoot.coedge, 3u, earlierLoopCoedge);
    loopCoedgeSourceOrderFixture.link(
        loopCoedgeOrderRoot.coedge, 4u, loopCoedgeOrderRoot.edge);
    loopCoedgeSourceOrderFixture.link(
        loopCoedgeOrderRoot.coedge, 5u, loopCoedgeOrderRoot.loop);
    loopCoedgeSourceOrderFixture.link(earlierLoopCoedge, 1u,
                                      loopCoedgeOrderRoot.coedge);
    loopCoedgeSourceOrderFixture.link(earlierLoopCoedge, 2u,
                                      loopCoedgeOrderRoot.coedge);
    loopCoedgeSourceOrderFixture.link(earlierLoopCoedge, 3u,
                                      loopCoedgeOrderRoot.coedge);
    loopCoedgeSourceOrderFixture.link(earlierLoopCoedge, 4u,
                                      loopCoedgeOrderRoot.edge);
    loopCoedgeSourceOrderFixture.link(earlierLoopCoedge, 5u,
                                      loopCoedgeOrderRoot.loop);
    loopCoedgeSourceOrderFixture.setBooleanFieldsAfterPointerCount(
        earlierLoopCoedge, 5u, {false});
    DRW_AcisModel loopCoedgeSourceOrderModel;
    DRW_AcisRootedProjectionReport loopCoedgeSourceOrderReport;
    std::vector<DRW_AcisBodyProjection> loopCoedgeSourceOrderProjections;
    const bool loopCoedgeSourceOrderParsedAndProjected =
        parseAndProject21800(
            loopCoedgeSourceOrderFixture, loopCoedgeSourceOrderModel,
            loopCoedgeSourceOrderProjections, loopCoedgeSourceOrderReport);
    const DRW_AcisFace* loopCoedgeSourceOrderFace = findProjectedFace(
        loopCoedgeSourceOrderProjections, loopCoedgeOrderRoot.face);
    const DRW_AcisFaceLoop* loopCoedgeSourceOrderProjection =
        loopCoedgeSourceOrderFace
        && !loopCoedgeSourceOrderFace->loops.empty()
        ? &loopCoedgeSourceOrderFace->loops.front() : nullptr;
    t.expect(loopCoedgeSourceOrderParsedAndProjected
                 && loopCoedgeSourceOrderProjection
                 && loopCoedgeSourceOrderProjection
                        ->hasCoedgeUseIndexObservation
                 && loopCoedgeSourceOrderProjection
                        ->coedgeUseIndexCoversParsedCoedges
                 && loopCoedgeSourceOrderProjection
                        ->coedgeUseIndexUnclassifiedCoedgeCount == 0u
                 && loopCoedgeSourceOrderProjection
                        ->firstUnclassifiedCoedgeOwnerNodeIndex == -1
                 && loopCoedgeSourceOrderProjection->coedgeRingClosed
                 && loopCoedgeSourceOrderProjection->coedgeLinksReciprocal
                 && loopCoedgeSourceOrderProjection->coedgeNodeIndices
                    == std::vector<int>{loopCoedgeOrderRoot.coedge,
                                        earlierLoopCoedge}
                 && loopCoedgeSourceOrderProjection->coedgeUseNodeIndices
                    == std::vector<int>{earlierLoopCoedge,
                                        loopCoedgeOrderRoot.coedge}
                 && loopCoedgeSourceOrderProjection
                        ->coedgeChainMatchesUseIndex,
             "SAB 21800 loop coedge census matches identities when source and next-link order differ");

    AcisGraphFixture matchingPartnerEdgeFixture = complexFixture;
    matchingPartnerEdgeFixture.link(thirdCoedge, 4u, root.edge);
    DRW_AcisModel matchingPartnerEdgeModel;
    DRW_AcisRootedProjectionReport matchingPartnerEdgeReport;
    std::vector<DRW_AcisBodyProjection> matchingPartnerEdgeProjections;
    const bool matchingPartnerEdgeParsedAndProjected = parseAndProject21800(
        matchingPartnerEdgeFixture, matchingPartnerEdgeModel,
        matchingPartnerEdgeProjections, matchingPartnerEdgeReport);
    const DRW_AcisEdge* matchingPartnerEdge = findProjectedEdge(
        matchingPartnerEdgeProjections, root.edge);
    const DRW_AcisFace* matchingFaceLoopIndex = findProjectedFace(
        matchingPartnerEdgeProjections, root.face);
    t.expect(matchingPartnerEdgeParsedAndProjected
                 && matchingPartnerEdge
                 && matchingPartnerEdge->hasCoedgeEdgeUseIndexObservation
                 && matchingPartnerEdge->coedgeEdgeUseIndexCoversParsedCoedges
                 && matchingPartnerEdge
                        ->coedgeEdgeUseIndexUnclassifiedCoedgeCount == 0u
                 && matchingPartnerEdge
                        ->firstUnclassifiedCoedgeEdgeUseNodeIndex == -1
                 && matchingPartnerEdge->coedgePartnerRingClosed
                 && matchingPartnerEdge->coedgePartnerRingMatchesEdgeUseIndex
                 && matchingPartnerEdge->coedgePartnerRingNodeIndices
                    == std::vector<int>{root.coedge, secondCoedge,
                                        thirdCoedge, fourthCoedge}
                 && matchingPartnerEdge->coedgeEdgeUseNodeIndices
                    == std::vector<int>{root.coedge, secondCoedge,
                                        thirdCoedge, fourthCoedge}
                 && matchingFaceLoopIndex
                 && matchingFaceLoopIndex->hasLoopUseIndexObservation
                 && matchingFaceLoopIndex->loopUseIndexCoversParsedLoops
                 && matchingFaceLoopIndex
                        ->loopUseIndexUnclassifiedLoopCount == 0u
                 && matchingFaceLoopIndex
                        ->firstUnclassifiedLoopOwnerNodeIndex == -1
                 && matchingFaceLoopIndex->faceLoopChainMatchesUseIndex
                 && matchingFaceLoopIndex->loopUseNodeIndices
                    == std::vector<int>{root.loop, secondLoop}
                 && matchingFaceLoopIndex->hasLoopChainObservation
                 && matchingFaceLoopIndex->loopChainNullTerminated
                 && !matchingFaceLoopIndex->loopChainCycleDetected
                 && matchingFaceLoopIndex
                        ->loopChainUnclassifiedNextLinkCount == 0u
                 && matchingFaceLoopIndex
                        ->firstUnclassifiedLoopNextNodeIndex == -1
                 && matchingFaceLoopIndex
                        ->firstRepeatedLoopChainNodeIndex == -1
                 && matchingFaceLoopIndex->loopNextNodeIndices
                    == std::vector<int>{root.loop, -1}
                 && matchingFaceLoopIndex->loops.size() == 2u
                 && matchingFaceLoopIndex->loops[0].nodeIndex == secondLoop
                 && matchingFaceLoopIndex->loops[1].nodeIndex == root.loop,
             "SAB 21800 parser-fed partner ring matches the complete explicit edge-use index");

    AcisGraphFixture cyclicFaceLoopFixture = matchingPartnerEdgeFixture;
    cyclicFaceLoopFixture.link(root.loop, 1u, secondLoop);
    DRW_AcisModel cyclicFaceLoopModel;
    DRW_AcisRootedProjectionReport cyclicFaceLoopReport;
    std::vector<DRW_AcisBodyProjection> cyclicFaceLoopProjections;
    const bool cyclicFaceLoopParsedAndProjected = parseAndProject21800(
        cyclicFaceLoopFixture, cyclicFaceLoopModel,
        cyclicFaceLoopProjections, cyclicFaceLoopReport);
    const DRW_AcisFace* cyclicFaceLoopProjection = findProjectedFace(
        cyclicFaceLoopProjections, root.face);
    t.expect(cyclicFaceLoopParsedAndProjected
                 && cyclicFaceLoopProjection
                 && cyclicFaceLoopProjection->loopUseIndexCoversParsedLoops
                 && cyclicFaceLoopProjection->loopChainCycleDetected
                 && !cyclicFaceLoopProjection->loopChainNullTerminated
                 && cyclicFaceLoopProjection
                        ->firstRepeatedLoopChainNodeIndex == secondLoop
                 && cyclicFaceLoopProjection->loopNextNodeIndices
                    == std::vector<int>{root.loop, secondLoop}
                 && !cyclicFaceLoopProjection
                        ->faceLoopChainMatchesUseIndex
                 && drw_acisProjectionCoverage(
                        cyclicFaceLoopProjections.front())
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
             "SAB 21800 parser-fed face-loop cycle cannot masquerade as a complete null-terminated chain");

    AcisGraphFixture wrongTypeFaceLoopNextFixture =
        matchingPartnerEdgeFixture;
    wrongTypeFaceLoopNextFixture.link(root.loop, 1u, root.point0);
    const std::vector<std::uint8_t> wrongTypeFaceLoopNextBytes =
        sab21800FromGraph(wrongTypeFaceLoopNextFixture.data);
    DRW_SabData wrongTypeFaceLoopNextSab;
    DRW_AcisModel wrongTypeFaceLoopNextModel;
    DRW_SabParseOutcome wrongTypeFaceLoopNextBuildOutcome;
    DRW_AcisRootedProjectionReport wrongTypeFaceLoopNextReport;
    std::vector<DRW_AcisBodyProjection> wrongTypeFaceLoopNextProjections;
    const bool wrongTypeFaceLoopNextParsed =
        !wrongTypeFaceLoopNextBytes.empty()
        && drw_parseSab(wrongTypeFaceLoopNextBytes.data(),
                        wrongTypeFaceLoopNextBytes.size(),
                        wrongTypeFaceLoopNextSab)
        && drw_buildAcisModelWithLimits(
            wrongTypeFaceLoopNextSab, wrongTypeFaceLoopNextModel,
            wrongTypeFaceLoopNextBuildOutcome, DRW_SabParseLimits());
    const bool wrongTypeFaceLoopNextProjected = wrongTypeFaceLoopNextParsed
        && drw_extractAcisBodyWireframes(
            wrongTypeFaceLoopNextModel, wrongTypeFaceLoopNextProjections,
            wrongTypeFaceLoopNextReport);
    t.expect(wrongTypeFaceLoopNextParsed,
             "SAB 21800 parser-fed wrong-type loop-next stream builds a model");
    t.expect(!wrongTypeFaceLoopNextProjected
                 && wrongTypeFaceLoopNextProjections.empty()
                 && wrongTypeFaceLoopNextReport.failure
                        == DRW_AcisProjectionFailure::InvalidReference
                 && wrongTypeFaceLoopNextReport.failedNodeIndex == root.loop
                 && wrongTypeFaceLoopNextReport.failedPointerOrdinal == 1u,
             "SAB 21800 wrong-type loop-next target is refused transactionally at its exact pointer slot");

    const std::vector<std::uint8_t> missingFaceLoopNextBytes =
        sab21800FromGraph(matchingPartnerEdgeFixture.data);
    DRW_SabData missingFaceLoopNextData;
    DRW_SabParseOutcome missingFaceLoopNextParseOutcome;
    DRW_AcisModel missingFaceLoopNextModel;
    DRW_SabParseOutcome missingFaceLoopNextBuildOutcome;
    bool missingFaceLoopNextParsed =
        !missingFaceLoopNextBytes.empty()
        && drw_parseSab(missingFaceLoopNextBytes.data(),
                        missingFaceLoopNextBytes.size(),
                        missingFaceLoopNextData)
        && drw_buildAcisModelWithLimits(
            missingFaceLoopNextData, missingFaceLoopNextModel,
            missingFaceLoopNextBuildOutcome, DRW_SabParseLimits());
    if (missingFaceLoopNextParsed
        && static_cast<std::size_t>(root.loop)
            < missingFaceLoopNextModel.nodes.size()) {
        missingFaceLoopNextModel.nodes[
            static_cast<std::size_t>(root.loop)].refs.resize(1u);
    } else {
        missingFaceLoopNextParsed = false;
    }
    DRW_AcisRootedProjectionReport missingFaceLoopNextReport;
    std::vector<DRW_AcisBodyProjection> missingFaceLoopNextProjections;
    const bool missingFaceLoopNextProjected = missingFaceLoopNextParsed
        && drw_extractAcisBodyWireframes(
            missingFaceLoopNextModel, missingFaceLoopNextProjections,
            missingFaceLoopNextReport);
    t.expect(!missingFaceLoopNextProjected
                 && missingFaceLoopNextProjections.empty()
                 && missingFaceLoopNextReport.failure
                        == DRW_AcisProjectionFailure::InvalidReference
                 && missingFaceLoopNextReport.failedNodeIndex == root.loop
                 && missingFaceLoopNextReport.failedPointerOrdinal == 1u,
             "SAB 21800 truncated resolved loop pointer row is refused at its exact missing slot");

    testAcisRootedBodyProjectionBodyLumpCases(t, complexContext);
    testAcisRootedBodyProjectionShellLumpCases(t, complexContext);
    testAcisRootedBodyProjectionCoedgeCases(t, complexContext);
    testAcisRootedBodyProjectionSabParseCases(t, complexContext, complexReport, complexProjections);
    testAcisRootedBodyProjectionUnsupportedCurveCases(t, complexContext);
    testAcisRootedBodyProjectionSurfaceAndCurveCases(t, complexContext);
    testAcisRootedBodyProjectionUnsupportedSurfaceBudgetCases(t, complexContext);
    testAcisRootedBodyProjectionWireSafetyCases(t, complexContext);
    testAcisRootedBodyProjectionTransformCases(t, complexContext);
    testAcisRootedBodyProjectionOwnerAndReferenceCases(t, complexContext);
    testAcisRootedBodyProjectionTerminalControls(t);

}

void testAcisRootedBodyProjectionFailures(TestContext& t) {
    AcisGraphFixture fixture;
    const SyntheticAcisBody first = addSyntheticAcisBody(fixture, 0.0);
    const SyntheticAcisBody second = addSyntheticAcisBody(fixture, 10.0);
    const DRW_AcisModel baseline = drw_buildAcisModel(fixture.data);

    const auto rejects = [&t](const DRW_AcisModel& model,
                              DRW_AcisProjectionFailure failure,
                              int failedNode, std::size_t failedOrdinal,
                              const std::string& label) {
        std::vector<DRW_AcisBodyProjection> projections(1u);
        DRW_AcisRootedProjectionReport report;
        report.bodyCount = 999u;
        const bool extracted = drw_extractAcisBodyWireframes(
            model, projections, report);
        t.expect(!extracted && projections.empty()
                     && report.failure == failure
                     && report.failedNodeIndex == failedNode
                     && report.failedPointerOrdinal == failedOrdinal,
                 label);
    };

    DRW_AcisModel wrongType = baseline;
    setModelPointer(wrongType, first.body, 2u, first.point0);
    rejects(wrongType, DRW_AcisProjectionFailure::InvalidReference,
            first.body, 2u,
            "ACIS rooted projection reports and clears wrong-type pointers");

    DRW_AcisModel invalidResolvedReference = baseline;
    invalidResolvedReference.nodes[static_cast<std::size_t>(first.body)]
        .refs[1] = -1;
    rejects(invalidResolvedReference,
            DRW_AcisProjectionFailure::InvalidReference, first.body, 1u,
            "ACIS rooted projection reports raw/reference disagreement");

    AcisGraphFixture oversizedPointerFixture = fixture;
    oversizedPointerFixture.data.records[
        static_cast<std::size_t>(first.body)].tokens[1].ival =
        std::numeric_limits<long long>::max();
    const DRW_AcisModel oversizedPointerModel =
        drw_buildAcisModel(oversizedPointerFixture.data);
    t.expect(oversizedPointerModel.nodes.size() == baseline.nodes.size()
                 && oversizedPointerModel.nodes[
                        static_cast<std::size_t>(first.body)].refs[0] == -1,
             "ACIS model builder range-checks oversized raw pointers before narrowing");
    rejects(oversizedPointerModel,
            DRW_AcisProjectionFailure::InvalidReference, first.body, 0u,
            "ACIS rooted projection rejects oversized raw pointer transactionally with its exact ordinal");

    AcisGraphFixture underflowPointerFixture = fixture;
    underflowPointerFixture.data.records[
        static_cast<std::size_t>(first.body)].tokens[1].ival =
        std::numeric_limits<long long>::min();
    const DRW_AcisModel underflowPointerModel =
        drw_buildAcisModel(underflowPointerFixture.data);
    t.expect(underflowPointerModel.nodes.size() == baseline.nodes.size()
                 && underflowPointerModel.nodes[
                        static_cast<std::size_t>(first.body)].refs[0] == -1,
             "ACIS model builder preserves an unresolved slot for the minimum signed raw pointer");
    rejects(underflowPointerModel,
            DRW_AcisProjectionFailure::InvalidReference, first.body, 0u,
            "ACIS rooted projection rejects the minimum signed raw pointer transactionally with its exact ordinal");

    DRW_AcisModel ownerMismatch = baseline;
    setModelPointer(ownerMismatch, first.lump, 3u, second.body);
    rejects(ownerMismatch, DRW_AcisProjectionFailure::OwnerMismatch,
            first.lump, 3u,
            "ACIS rooted projection rejects and identifies wrong body ownership");

    DRW_AcisModel shellOwnerMismatch = baseline;
    setModelPointer(shellOwnerMismatch, first.shell, 5u, second.lump);
    rejects(shellOwnerMismatch, DRW_AcisProjectionFailure::OwnerMismatch,
            first.shell, 5u,
            "ACIS rooted projection rejects and identifies wrong shell ownership");

    DRW_AcisModel faceOwnerMismatch = baseline;
    setModelPointer(faceOwnerMismatch, first.face, 3u, second.shell);
    rejects(faceOwnerMismatch, DRW_AcisProjectionFailure::OwnerMismatch,
            first.face, 3u,
            "ACIS rooted projection rejects and identifies wrong face ownership");

    DRW_AcisModel loopOwnerMismatch = baseline;
    setModelPointer(loopOwnerMismatch, first.loop, 3u, second.face);
    rejects(loopOwnerMismatch, DRW_AcisProjectionFailure::OwnerMismatch,
            first.loop, 3u,
            "ACIS rooted projection rejects and identifies wrong loop ownership");

    DRW_AcisModel coedgeOwnerMismatch = baseline;
    setModelPointer(coedgeOwnerMismatch, first.coedge, 5u, second.loop);
    rejects(coedgeOwnerMismatch, DRW_AcisProjectionFailure::OwnerMismatch,
            first.coedge, 5u,
            "ACIS rooted projection rejects and identifies wrong coedge ownership");

    DRW_AcisModel vertexPointTargetMismatch = baseline;
    setModelPointer(vertexPointTargetMismatch, first.vertex0, 2u,
                    first.vertex1);
    rejects(vertexPointTargetMismatch,
            DRW_AcisProjectionFailure::InvalidReference, first.vertex0, 2u,
            "ACIS rooted projection rejects and identifies a wrong-type exact vertex point target");

    DRW_AcisModel edgeCurveTargetMismatch = baseline;
    setModelPointer(edgeCurveTargetMismatch, first.edge, 4u, first.point0);
    rejects(edgeCurveTargetMismatch,
            DRW_AcisProjectionFailure::InvalidReference, first.edge, 4u,
            "ACIS rooted projection rejects and identifies a wrong-type exact edge curve target");

    for (int version : {20800, 22300}) {
        DRW_AcisModel unsupported = baseline;
        unsupported.header.version = version;
        rejects(unsupported, DRW_AcisProjectionFailure::UnsupportedProfile,
                -1, std::numeric_limits<std::size_t>::max(),
                "ACIS rooted projection refuses an unreviewed save version");
    }

    DRW_AcisModel unsupportedSignature = baseline;
    unsupportedSignature.header.signature = "ASM BinaryFile4";
    rejects(unsupportedSignature,
            DRW_AcisProjectionFailure::UnsupportedProfile, -1,
            std::numeric_limits<std::size_t>::max(),
            "ACIS rooted projection refuses an unreviewed signature");

    std::vector<DRW_AcisBodyProjection> limitedProjections(1u);
    DRW_AcisRootedProjectionReport limitedReport;
    DRW_SabParseLimits limits;
    limits.maxExtractionWorkUnits = 0u;
    t.expect(!drw_extractAcisBodyWireframes(
                  baseline, limitedProjections, limitedReport, limits)
                 && limitedProjections.empty()
                 && limitedReport.failure
                        == DRW_AcisProjectionFailure::ResourceLimit,
             "ACIS rooted projection reports resource-limit refusal and clears output");

    std::vector<DRW_AcisBodyProjection> noOutputBudgetProjections(1u);
    DRW_AcisRootedProjectionReport noOutputBudgetReport;
    DRW_SabParseLimits noOutputBudget;
    noOutputBudget.maxOutputItems = 0u;
    t.expect(!drw_extractAcisBodyWireframes(
                  baseline, noOutputBudgetProjections, noOutputBudgetReport,
                  noOutputBudget)
                 && noOutputBudgetProjections.empty()
                 && noOutputBudgetReport.failure
                        == DRW_AcisProjectionFailure::ResourceLimit,
             "ACIS rooted projection refuses temporary graph admission at zero output budget");

    std::vector<DRW_AcisBodyProjection> partialOutputBudgetProjections(1u);
    DRW_AcisRootedProjectionReport partialOutputBudgetReport;
    DRW_SabParseLimits partialOutputBudget;
    partialOutputBudget.maxOutputItems = 4u;
    t.expect(!drw_extractAcisBodyWireframes(
                  baseline, partialOutputBudgetProjections,
                  partialOutputBudgetReport, partialOutputBudget)
                 && partialOutputBudgetProjections.empty()
                 && partialOutputBudgetReport.failure
                        == DRW_AcisProjectionFailure::ResourceLimit,
             "ACIS rooted projection clears caller output when a nonzero output budget is exhausted");

    std::vector<DRW_AcisBodyProjection> tokenLimitedProjections(1u);
    DRW_AcisRootedProjectionReport tokenLimitedReport;
    DRW_SabParseLimits tokenLimits;
    tokenLimits.maxTokenCapacityItems = 4u;
    t.expect(!drw_extractAcisBodyWireframes(
                  baseline, tokenLimitedProjections, tokenLimitedReport,
                  tokenLimits)
                 && tokenLimitedProjections.empty()
                 && tokenLimitedReport.failure
                        == DRW_AcisProjectionFailure::ResourceLimit,
             "ACIS rooted projection applies token-capacity limits to transform snapshots");
}

void testModelerLazyDecode(TestContext& t) {
    const std::vector<std::uint8_t> bytes = vertexSab();
    DRW_ModelerGeometry modeler(DRW::E3DSOLID);
    modeler.m_rawBytes = bytes;
    const bool modelerDecoded = modeler.decodeWireframe();
    t.expect(modelerDecoded
                 && modeler.m_wireframeDecoded
                 && modeler.m_wireframe.vertices.size() == 1
                 && modeler.m_wireframe.vertices.front().valid
                 && acisCoordNear(modeler.m_wireframe.vertices.front().point,
                                  1, 2, 3),
             "modeler lazy decode resolves a local SAB vertex");
    const DRW_AcisBrep first = modeler.m_wireframe;
    t.expect(modeler.decodeWireframe()
                 && modeler.m_wireframe.vertices.size() == first.vertices.size()
                 && acisCoordNear(modeler.m_wireframe.vertices.front().point,
                                  1, 2, 3),
             "modeler lazy decode is idempotent");

    DRW_ModelerGeometry extracted(DRW::E3DSOLID);
    extracted.m_objectSize = 16;
    extracted.m_bodyBitSize = 8;
    extracted.m_rawBytes = {'D', 'W', 'G', ' ', 'f', 'r', 'a', 'm', 'e'};
    extracted.m_dwgAcisPayload = bytes;
    t.expect(extracted.decodeWireframe()
                 && extracted.m_wireframe.vertices.size() == 1
                 && acisCoordNear(extracted.m_wireframe.vertices.front().point,
                                  1, 2, 3),
             "modeler lazy decode prefers the separately extracted DWG SAB carrier");

    DRW_ModelerGeometry frameOnly(DRW::E3DSOLID);
    frameOnly.m_objectSize = 16;
    frameOnly.m_bodyBitSize = 8;
    frameOnly.m_rawBytes = bytes;
    t.expect(!frameOnly.decodeWireframe() && frameOnly.m_wireframe.empty(),
             "modeler lazy decode never mistakes a DWG frame for ACIS bytes");

    DRW_ModelerGeometry garbage(DRW::E3DSOLID);
    garbage.m_rawBytes = {'n', 'o', 't', ' ', 'S', 'A', 'B'};
    t.expect(!garbage.decodeWireframe() && garbage.m_wireframeDecoded
                 && garbage.m_wireframe.empty(),
             "modeler non-SAB payload fails closed with empty output");
    std::vector<std::uint8_t> truncated = bytes;
    truncated.resize(truncated.size() - 3);
    DRW_ModelerGeometry malformed(DRW::E3DSOLID);
    malformed.m_rawBytes = std::move(truncated);
    t.expect(!malformed.decodeWireframe() && malformed.m_wireframe.empty(),
             "modeler truncated SAB payload clears output");
}

void testDataStorageBounds(TestContext& t) {
    const DRW_DataStorageSection empty =
        DRW_parseDataStorage(nullptr, 0, DRW::AC1027);
    t.expect(empty.parseFailed && empty.sectionByteLength == 0
                 && empty.hasStructuralDiagnostics() && !empty.replayAllowed
                 && !empty.diagnostics.empty(),
             "DataStorage rejects null/empty sections fail-closed");

    std::vector<std::uint8_t> header(DRW_DataStorageConst::HEADER_SIZE, 0);
    const DRW_DataStorageSection malformed =
        DRW_parseDataStorage(header, DRW::AC1027);
    t.expect(malformed.sectionByteLength == header.size()
                 && malformed.hasStructuralDiagnostics()
                 && !malformed.replayAllowed
                 && !malformed.diagnostics.empty(),
             "DataStorage rejects invalid segment-index geometry");

    constexpr std::size_t sectionSize = 448u;
    constexpr std::size_t segmentIndexOffset = 64u;
    constexpr std::size_t schemaIndexOffset = 192u;
    constexpr std::size_t schemaDataOffset = 320u;
    constexpr std::size_t schemaPayloadOffset = schemaDataOffset + 48u;
    std::vector<std::uint8_t> raw(sectionSize, 0u);
    const auto putU16 = [&raw](std::size_t offset, std::uint16_t value) {
        raw[offset] = static_cast<std::uint8_t>(value & 0xffu);
        raw[offset + 1u] = static_cast<std::uint8_t>(value >> 8);
    };
    const auto putU32 = [&raw](std::size_t offset, std::uint32_t value) {
        for (unsigned byte = 0; byte < 4u; ++byte)
            raw[offset + byte] = static_cast<std::uint8_t>(value >> (byte * 8u));
    };
    const auto putU64 = [&raw](std::size_t offset, std::uint64_t value) {
        for (unsigned byte = 0; byte < 8u; ++byte)
            raw[offset + byte] = static_cast<std::uint8_t>(value >> (byte * 8u));
    };
    const auto putName = [&raw](std::size_t offset, const char* name) {
        std::size_t index = 0;
        while (name[index] != '\0') {
            raw[offset + index] = static_cast<std::uint8_t>(name[index]);
            ++index;
        }
        raw[offset + index] = 0u;
    };
    const auto putSegment = [&raw, &putU16, &putU32](
        std::size_t offset, const char* name, std::uint32_t index,
        std::uint32_t systemDataAlignmentOffset) {
        putU16(offset, DRW_DataStorageConst::SEGMENT_SIGNATURE);
        for (std::size_t byte = 0; byte < 6u; ++byte)
            raw[offset + 2u + byte] = static_cast<std::uint8_t>(name[byte]);
        putU32(offset + 8u, index);
        putU32(offset + 16u, 128u);
        putU32(offset + 24u, 1u);
        putU32(offset + 32u, systemDataAlignmentOffset);
    };

    // Three locally-authored segments: segment index, schema index, and
    // schema data. The two AcDbDs::ID values differ byte-for-byte; a second
    // property immediately follows to expose a cursor-alignment regression.
    putU32(0u, 1u);
    putU32(4u, DRW_DataStorageConst::HEADER_SIZE);
    putU32(12u, 1u);
    putU32(24u, static_cast<std::uint32_t>(segmentIndexOffset));
    putU32(32u, 3u);
    putU32(36u, 1u);
    putU32(40u, 0xffffffffu);
    putU32(44u, 0xffffffffu);
    putU32(48u, 0xffffffffu);
    putU32(52u, static_cast<std::uint32_t>(sectionSize));
    putSegment(segmentIndexOffset, "segidx", 0u, 0u);
    putSegment(schemaIndexOffset, "schidx", 1u, 0u);
    putSegment(schemaDataOffset, "schdat", 2u, 7u);
    const std::array<std::pair<std::uint64_t, std::uint32_t>, 3> segments{{
        {segmentIndexOffset, 128u},
        {schemaIndexOffset, 128u},
        {schemaDataOffset, 128u}}};
    for (std::size_t index = 0; index < segments.size(); ++index) {
        const std::size_t entry = segmentIndexOffset + 48u + index * 12u;
        putU64(entry, segments[index].first);
        putU32(entry + 8u, segments[index].second);
    }
    // ODA §24.2.2.5: an empty first (unknown-property) table, then one
    // schema entry in the second table.
    putU32(schemaIndexOffset + 48u, 0u);
    putU32(schemaIndexOffset + 52u, 0u);
    putU64(schemaIndexOffset + 56u, 0x00000000000af10cull);
    putU32(schemaIndexOffset + 64u, 1u);
    putU32(schemaIndexOffset + 68u, 0u);
    putU32(schemaIndexOffset + 72u, 2u);
    putU32(schemaIndexOffset + 76u, 0u);
    putU32(schemaIndexOffset + 80u, 0u);

    putU16(schemaPayloadOffset, 0u); // no schema indexes
    putU16(schemaPayloadOffset + 2u, 2u); // two schema properties
    const auto putProperty = [&putU32, &putU16, &putU64](
        std::size_t offset, std::uint32_t nameIndex,
        std::uint64_t first, std::uint64_t second) {
        putU32(offset, 0u); // property flags
        putU32(offset + 4u, nameIndex);
        putU32(offset + 8u, 10u); // 8-byte scalar
        putU16(offset + 12u, 2u);
        putU64(offset + 14u, first);
        putU64(offset + 22u, second);
    };
    putProperty(schemaPayloadOffset + 4u, 0u,
                0x0102030405060708ull, 0x1112131415161718ull);
    putProperty(schemaPayloadOffset + 34u, 1u,
                0x2122232425262728ull, 0x3132333435363738ull);
    const std::size_t namesOffset = schemaDataOffset + 7u * 16u;
    putU32(namesOffset, 2u);
    putName(namesOffset + 4u, "ID");
    putName(namesOffset + 7u, "Tail");

    const DRW_DataStorageSection parsed =
        DRW_parseDataStorage(raw, DRW::AC1027);
    const std::vector<std::uint8_t> firstValue{
        0x08u, 0x07u, 0x06u, 0x05u, 0x04u, 0x03u, 0x02u, 0x01u};
    const std::vector<std::uint8_t> secondValue{
        0x18u, 0x17u, 0x16u, 0x15u, 0x14u, 0x13u, 0x12u, 0x11u};
    t.expect(!parsed.parseFailed && parsed.structurallyValid
                 && parsed.schemaCount == 1u && parsed.schemas.size() == 1u
                 && parsed.schemas.front().properties.size() == 2u
                 && parsed.schemas.front().properties[0].name == "ID"
                 && parsed.schemas.front().properties[0].valueCount == 2u
                 && parsed.schemas.front().properties[0].values
                     == std::vector<std::vector<std::uint8_t>>{
                            firstValue, secondValue}
                 && parsed.schemas.front().properties[1].name == "Tail"
                 && parsed.schemas.front().properties[1].values.size() == 2u
                 && parsed.schemas.front().properties[1].values[0]
                     == std::vector<std::uint8_t>{0x28u, 0x27u, 0x26u, 0x25u,
                                                  0x24u, 0x23u, 0x22u, 0x21u},
             "DataStorage raw schema preserves distinct values and following property");

    std::vector<std::uint8_t> overrun = raw;
    overrun[schemaPayloadOffset + 16u] = 3u;
    overrun[schemaPayloadOffset + 17u] = 0u;
    // Bound schema data at segment offset + 80, so the third value extends
    // beyond the schema payload rather than consuming segment padding.
    overrun[schemaDataOffset + 32u] = 5u;
    overrun[schemaDataOffset + 33u] = 0u;
    overrun[schemaDataOffset + 34u] = 0u;
    overrun[schemaDataOffset + 35u] = 0u;
    const DRW_DataStorageSection rejected =
        DRW_parseDataStorage(overrun, DRW::AC1027);
    const bool reportsValueOverrun = std::any_of(
        rejected.diagnostics.cbegin(), rejected.diagnostics.cend(),
        [](const DRW_DataStorageDiagnostic& diagnostic) {
            return diagnostic.code == "datastorage-schema-property-values-truncated";
        });
    t.expect(!rejected.structurallyValid && rejected.schemas.empty()
                 && reportsValueOverrun,
             "DataStorage over-count is bounded by the schema segment end");
}

struct BlobFixture {
        std::vector<std::uint8_t> bytes;
        std::size_t pageZeroHeaderOffset = 0;
        std::size_t pageOneHeaderOffset = 0;
        std::size_t descriptorOffset = 0;
        std::size_t pageZeroSegmentSizeOffset = 0;
        std::size_t dataRegionOffset = 0;
        std::size_t suffixRecordHeaderOffset = 0;
        std::uint32_t pageSegmentSize = 0;
};

struct BlobPageTestState {
    BlobFixture fixture;
    std::vector<std::uint8_t> payload;
    std::vector<std::uint8_t> sentinel;
    std::string acisMarker;
    std::string payloadMarker;
    std::size_t firstPageSize = 0;
    std::uint64_t recordOffset = 0;
    DRW_DataStorageSection parsed;
};

BlobFixture makeDataStorageBlobFixture(const BlobPageTestState& state) {
    constexpr std::size_t segmentIndexOffset = 64u;
    constexpr std::size_t dataIndexOffset = 256u;
    constexpr std::size_t dataOffset = 384u;
    const std::size_t firstPageSize = state.firstPageSize;
    const std::vector<std::uint8_t>& payload = state.payload;
    const std::vector<std::uint8_t>& sentinel = state.sentinel;
    const std::string payloadMarker = "ACIS BinaryFile\n";

BlobFixture fixture;
const std::size_t pageSegmentSize =
    DRW_DataStorageConst::SEGMENT_HEADER_SIZE
    + DRW_DataStorageConst::DATA_BLOB_PAGE_HEADER_SIZE
    + firstPageSize;
const std::size_t pageOneSegmentOffset = dataOffset + 192u;
const std::size_t pageZeroSegmentOffset =
    pageOneSegmentOffset + pageSegmentSize;
fixture.pageZeroSegmentSizeOffset =
    segmentIndexOffset + DRW_DataStorageConst::SEGMENT_HEADER_SIZE
    + 4u * DRW_DataStorageConst::SEGMENT_INDEX_ENTRY_SIZE + 8u;
fixture.pageSegmentSize = static_cast<std::uint32_t>(pageSegmentSize);
const std::size_t sectionSize =
    pageZeroSegmentOffset + pageSegmentSize;
fixture.bytes.assign(sectionSize, 0u);
const auto putU16 = [&fixture](std::size_t offset,
                               std::uint16_t value) {
    fixture.bytes[offset] = static_cast<std::uint8_t>(value & 0xffu);
    fixture.bytes[offset + 1u] = static_cast<std::uint8_t>(value >> 8);
};
const auto putU32 = [&fixture](std::size_t offset,
                               std::uint32_t value) {
    for (unsigned byte = 0; byte < 4u; ++byte)
        fixture.bytes[offset + byte] =
            static_cast<std::uint8_t>(value >> (byte * 8u));
};
const auto putU64 = [&putU32](std::size_t offset,
                              std::uint64_t value) {
    putU32(offset, static_cast<std::uint32_t>(value));
    putU32(offset + 4u, static_cast<std::uint32_t>(value >> 32));
};
const auto putSegment = [&fixture, &putU16, &putU32](
    std::size_t offset, const char* name, std::uint32_t index,
    std::uint32_t size, std::uint32_t objectDataAlignmentOffset) {
    putU16(offset, DRW_DataStorageConst::SEGMENT_SIGNATURE);
    for (std::size_t byte = 0; byte < 6u; ++byte)
        fixture.bytes[offset + 2u + byte] =
            static_cast<std::uint8_t>(name[byte]);
    putU32(offset + 8u, index);
    putU32(offset + 16u, size);
    putU32(offset + 24u, 1u);
    putU32(offset + 36u, objectDataAlignmentOffset);
};

putU32(4u, DRW_DataStorageConst::HEADER_SIZE);
putU32(12u, 1u);
putU32(20u, 1u);
putU32(24u, static_cast<std::uint32_t>(segmentIndexOffset));
putU32(32u, 5u);
putU32(36u, 0xffffffffu); // no schema-index segment
putU32(40u, 1u); // data-index segment
putU32(44u, 0xffffffffu); // no search segment
putU32(48u, 0xffffffffu); // no previous-save segment
putU32(52u, static_cast<std::uint32_t>(sectionSize));

const std::array<std::pair<std::size_t, std::uint32_t>, 5> segments{{
    {segmentIndexOffset, 192u},
    {dataIndexOffset, 128u},
    {dataOffset, 192u},
    {pageOneSegmentOffset,
     static_cast<std::uint32_t>(pageSegmentSize)},
    {pageZeroSegmentOffset,
     static_cast<std::uint32_t>(pageSegmentSize)}}};
const std::array<const char*, 5> names{{
    "segidx", "datidx", "_data_", "blob01", "blob01"}};
for (std::size_t index = 0; index < segments.size(); ++index) {
    putSegment(segments[index].first, names[index],
               static_cast<std::uint32_t>(index),
               segments[index].second, index == 2u ? 6u : 0u);
    const std::size_t entry = segmentIndexOffset + 48u + index * 12u;
    putU64(entry, segments[index].first);
    putU32(entry + 8u, segments[index].second);
}

// Two data records share the _data_ segment. The second ordinary
// record is a suffix sentinel after the blob descriptor.
putU32(dataIndexOffset + 48u, 2u);
putU32(dataIndexOffset + 56u, 2u);
putU32(dataIndexOffset + 60u, 0u);
putU32(dataIndexOffset + 64u, 7u);
putU32(dataIndexOffset + 68u, 2u);
putU32(dataIndexOffset + 72u, 20u);
putU32(dataIndexOffset + 76u, 7u);

const std::size_t firstRecordHeader = dataOffset + 48u;
putU32(firstRecordHeader, DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE);
putU64(firstRecordHeader + 8u, 0xa17u);
putU32(firstRecordHeader + 16u, 0u);
putU32(firstRecordHeader + 20u,
       DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE);
putU64(firstRecordHeader + 28u, 0xa18u);
putU32(firstRecordHeader + 36u, 52u);

const std::size_t afterHeaders = dataOffset + 48u + 40u;
const std::size_t dataRegionOffset = (afterHeaders + 15u) & ~15u;
fixture.dataRegionOffset = dataRegionOffset;
putU32(dataRegionOffset,
       DRW_DataStorageConst::DATA_BLOB_REFERENCE_MARKER);
fixture.descriptorOffset = dataRegionOffset + 4u;
putU64(fixture.descriptorOffset, payload.size());
putU32(fixture.descriptorOffset + 8u, 2u);
putU32(fixture.descriptorOffset + 12u,
       DRW_DataStorageConst::DATA_BLOB_REFERENCE_FIXED_SIZE
           + 2u * DRW_DataStorageConst::DATA_BLOB_PAGE_ENTRY_SIZE);
putU32(fixture.descriptorOffset + 16u,
       static_cast<std::uint32_t>(firstPageSize));
putU32(fixture.descriptorOffset + 20u,
       static_cast<std::uint32_t>(payload.size() - firstPageSize));
putU32(fixture.descriptorOffset + 24u, 0x12345678u);
putU32(fixture.descriptorOffset + 28u, 0x87654321u);
// Logical order is page 0 then page 1, but physical segments are
// intentionally reversed to prove the reader follows references.
putU32(fixture.descriptorOffset + 32u, 4u);
putU32(fixture.descriptorOffset + 36u,
       static_cast<std::uint32_t>(firstPageSize));
putU32(fixture.descriptorOffset + 40u, 3u);
putU32(fixture.descriptorOffset + 44u,
       static_cast<std::uint32_t>(payload.size() - firstPageSize));

const auto putBlobPage = [&](std::size_t segmentOffset,
                             std::uint32_t pageIndex,
                             std::size_t sourceOffset,
                             std::size_t byteLength) {
    const std::size_t pageHeader = segmentOffset + 48u;
    putU64(pageHeader, payload.size());
    putU64(pageHeader + 8u, sourceOffset);
    putU32(pageHeader + 16u, pageIndex);
    putU32(pageHeader + 20u, 2u);
    putU64(pageHeader + 24u, byteLength);
    std::copy(payload.begin() + static_cast<std::ptrdiff_t>(sourceOffset),
              payload.begin() + static_cast<std::ptrdiff_t>(sourceOffset
                                                            + byteLength),
              fixture.bytes.begin()
                  + static_cast<std::ptrdiff_t>(pageHeader + 32u));
};
putBlobPage(pageOneSegmentOffset, 1u, firstPageSize,
            payload.size() - firstPageSize);
putBlobPage(pageZeroSegmentOffset, 0u, 0u, firstPageSize);
fixture.pageZeroHeaderOffset = pageZeroSegmentOffset + 48u;
fixture.pageOneHeaderOffset = pageOneSegmentOffset + 48u;

const std::size_t suffixRecordOffset = dataRegionOffset + 52u;
fixture.suffixRecordHeaderOffset =
    firstRecordHeader + DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE;
putU32(suffixRecordOffset,
       static_cast<std::uint32_t>(sentinel.size()));
std::copy(sentinel.begin(), sentinel.end(),
          fixture.bytes.begin()
              + static_cast<std::ptrdiff_t>(suffixRecordOffset + 4u));
return fixture;

}

BlobPageTestState makeBlobPageTestState() {
    BlobPageTestState state;
    state.firstPageSize = DRW_DataStorageConst::DATA_BLOB_PAGE_MAX_SIZE;
    state.payload.resize(state.firstPageSize * 2u);
    for (std::size_t byte = 0; byte < state.payload.size(); ++byte)
        state.payload[byte] = static_cast<std::uint8_t>(byte % 251u + 1u);
    state.acisMarker = "ACIS BinaryFile";
    state.payloadMarker = "ACIS BinaryFile\n";
    std::copy(state.payloadMarker.begin(), state.payloadMarker.end(), state.payload.begin());
    const std::string sentinelText = "SENTINEL_AFTER_BLOB";
    state.sentinel.assign(sentinelText.begin(), sentinelText.end());
    state.fixture = makeDataStorageBlobFixture(state);
    return state;
}

bool testDataStorageBlobPageCapture(TestContext& t, BlobPageTestState& state) {
    const BlobFixture& fixture = state.fixture;
    const std::vector<std::uint8_t>& payload = state.payload;
    const std::vector<std::uint8_t>& sentinel = state.sentinel;
    const std::string& acisMarker = state.acisMarker;
    const std::size_t firstPageSize = state.firstPageSize;


state.parsed = DRW_parseDataStorage(fixture.bytes, DRW::AC1027);
const DRW_DataStorageSection& parsed = state.parsed;
const DRW_DataStorageSection metadataOnly =
    DRW_parseDataStorage(fixture.bytes, DRW::AC1027, false);
const DRW_DataStorageRecord* metadataOnlyBlob =
    metadataOnly.findRecordByHandle(0xa17u);
const DRW_DataStorageRecord* metadataOnlySuffix =
    metadataOnly.findRecordByHandle(0xa18u);
t.expect(metadataOnly.structurallyValid && metadataOnly.replayAllowed
             && !metadataOnly.payloadsRetained
             && metadataOnly.records.size() == 2u
             && metadataOnlyBlob != nullptr
             && metadataOnlyBlob->isBlobReference
             && !metadataOnlyBlob->blobPayloadRetained
             && metadataOnlyBlob->payload.empty()
             && metadataOnlyBlob->blobPages.size() == 2u
             && metadataOnlySuffix != nullptr
             && metadataOnlySuffix->payload.empty(),
         "DataStorage metadata-only parse validates writer section without copying payloads");
std::vector<std::uint8_t> captureReaderBacking{0u};
dwgRW captureOwner(nullptr);
DataStorageLinkTestReader captureReader(
    std::unique_ptr<dwgBuffer>(new dwgBuffer(
        captureReaderBacking.data(), captureReaderBacking.size())),
    &captureOwner);
captureReader.setFormatVersion(DRW::AC1027);
captureReader.setPrototypeSectionData(fixture.bytes);
const bool capturedSection = captureReader.captureRawDwgDataSections();
t.expect(capturedSection
             && captureReader.m_rawDwgSections.size() == 1u
             && captureReader.m_rawDwgSections.front().m_name
                    == "AcDb:AcDsPrototype_1b"
             && captureReader.m_rawDwgSections.front().m_data
                    == fixture.bytes
             && captureReader.m_dataStorageSections.size() == 1u
             && captureReader.m_dataStorageSections.front().records.size()
                    == 2u
             && captureReader.m_dataStorageSections.front()
                    .findRecordByHandle(0xa17u) != nullptr
             && captureReader.m_dataStorageSections.front()
                    .findRecordByHandle(0xa17u)->payload == payload,
         "DWG reader capture publishes exact raw and typed DataStorage sections");
if (!capturedSection)
    return false;

captureReader.setPrototypeSectionData({0u});
const bool rejectedMalformedReplacement =
    !captureReader.captureRawDwgDataSections();
t.expect(rejectedMalformedReplacement
             && captureReader.m_rawDwgSections.size() == 1u
             && captureReader.m_rawDwgSections.front().m_data
                    == fixture.bytes
             && captureReader.m_dataStorageSections.size() == 1u
             && captureReader.m_dataStorageSections.front().records.size()
                    == 2u
             && captureReader.m_dataStorageSections.front()
                    .findRecordByHandle(0xa17u) != nullptr
             && captureReader.m_dataStorageSections.front()
                    .findRecordByHandle(0xa17u)->payload == payload,
         "malformed DataStorage capture cannot replace published raw or typed section");

const DRW_DataStorageRecord* record = parsed.findRecordByHandle(0xa17u);
state.recordOffset = record ? record->recordOffset : 0u;
const DRW_DataStorageRecord* suffix = parsed.findRecordByHandle(0xa18u);
t.expect(!parsed.parseFailed && parsed.structurallyValid
             && parsed.replayAllowed && parsed.records.size() == 2u
             && record != nullptr && record->isBlobReference
             && record->blobPayloadRetained && record->blobPageCount == 2u
             && record->blobTotalByteLength == payload.size()
             && record->blobPageByteSize == firstPageSize
             && record->blobLastPageByteSize
                    == payload.size() - firstPageSize
             && record->blobPages.size() == 2u
             && record->blobPages[0].segmentIndex == 4u
             && record->blobPages[0].byteLength == firstPageSize
             && record->blobPages[1].segmentIndex == 3u
             && record->blobPages[1].byteLength
                    == payload.size() - firstPageSize
             && record->payload == payload
             && record->hasPayloadMarker
             && record->payloadMarkerOffset == 0u
             && record->payloadMarkerLength == 15u
             && record->handleKey == "A17"
             && suffix != nullptr && !suffix->isBlobReference
             && suffix->payload == sentinel,
         "DataStorage assembles reversed physical blob pages and preserves following record");

    return true;
}

void testDataStorageBlobPageSingleControls(TestContext& t, const BlobPageTestState& state) {
    const BlobFixture& fixture = state.fixture;
    const std::vector<std::uint8_t>& payload = state.payload;
    const std::vector<std::uint8_t>& sentinel = state.sentinel;
    const std::string& acisMarker = state.acisMarker;
    const std::size_t firstPageSize = state.firstPageSize;
const auto storeFixtureU32 = [](std::vector<std::uint8_t>& bytes,
                                std::size_t offset,
                                std::uint32_t value) {
    for (unsigned byte = 0; byte < 4u; ++byte)
        bytes[offset + byte] =
            static_cast<std::uint8_t>(value >> (byte * 8u));
};
const auto storeFixtureU64 = [&storeFixtureU32](
    std::vector<std::uint8_t>& bytes, std::size_t offset,
    std::uint64_t value) {
    storeFixtureU32(bytes, offset, static_cast<std::uint32_t>(value));
    storeFixtureU32(bytes, offset + 4u,
                    static_cast<std::uint32_t>(value >> 32u));
};
const auto checkSingleBlobPage = [&](std::size_t byteLength,
                                     const std::string& label) {
    BlobFixture singlePage = fixture;
    const std::vector<std::uint8_t> expectedPayload(
        payload.begin(),
        payload.begin() + static_cast<std::ptrdiff_t>(byteLength));
    const std::uint32_t pageLength =
        static_cast<std::uint32_t>(byteLength);
    storeFixtureU64(singlePage.bytes, singlePage.descriptorOffset,
                    byteLength);
    storeFixtureU32(singlePage.bytes,
                    singlePage.descriptorOffset + 8u, 1u);
    storeFixtureU32(singlePage.bytes,
                    singlePage.descriptorOffset + 12u,
                    DRW_DataStorageConst::DATA_BLOB_REFERENCE_FIXED_SIZE
                        + DRW_DataStorageConst::DATA_BLOB_PAGE_ENTRY_SIZE);
    storeFixtureU32(singlePage.bytes,
                    singlePage.descriptorOffset + 16u, pageLength);
    storeFixtureU32(singlePage.bytes,
                    singlePage.descriptorOffset + 20u, pageLength);
    storeFixtureU32(singlePage.bytes,
                    singlePage.descriptorOffset + 32u, 4u);
    storeFixtureU32(singlePage.bytes,
                    singlePage.descriptorOffset + 36u, pageLength);

    storeFixtureU64(singlePage.bytes, singlePage.pageZeroHeaderOffset,
                    byteLength);
    storeFixtureU64(singlePage.bytes,
                    singlePage.pageZeroHeaderOffset + 8u, 0u);
    storeFixtureU32(singlePage.bytes,
                    singlePage.pageZeroHeaderOffset + 16u, 0u);
    storeFixtureU32(singlePage.bytes,
                    singlePage.pageZeroHeaderOffset + 20u, 1u);
    storeFixtureU64(singlePage.bytes,
                    singlePage.pageZeroHeaderOffset + 24u, byteLength);
    const std::size_t pageDataOffset = singlePage.pageZeroHeaderOffset
        + DRW_DataStorageConst::DATA_BLOB_PAGE_HEADER_SIZE;
    std::copy(expectedPayload.begin(), expectedPayload.end(),
              singlePage.bytes.begin()
                  + static_cast<std::ptrdiff_t>(pageDataOffset));
    const std::size_t pageSegmentStart =
        singlePage.pageZeroHeaderOffset
        - DRW_DataStorageConst::SEGMENT_HEADER_SIZE;
    const std::size_t pageSegmentEnd =
        pageSegmentStart + singlePage.pageSegmentSize;
    std::fill(singlePage.bytes.begin()
                  + static_cast<std::ptrdiff_t>(pageDataOffset + byteLength),
              singlePage.bytes.begin()
                  + static_cast<std::ptrdiff_t>(pageSegmentEnd),
              0x70u);

    const DRW_DataStorageSection singlePageParsed =
        DRW_parseDataStorage(singlePage.bytes, DRW::AC1027);
    const DRW_DataStorageRecord* singlePageRecord =
        singlePageParsed.findRecordByHandle(0xa17u);
    const DRW_DataStorageRecord* singlePageSuffix =
        singlePageParsed.findRecordByHandle(0xa18u);
    t.expect(!singlePageParsed.parseFailed
                 && singlePageParsed.structurallyValid
                 && singlePageParsed.replayAllowed
                 && singlePageRecord != nullptr
                 && singlePageRecord->isBlobReference
                 && singlePageRecord->blobPageCount == 1u
                 && singlePageRecord->blobTotalByteLength == byteLength
                 && singlePageRecord->blobPageByteSize == byteLength
                 && singlePageRecord->blobLastPageByteSize == byteLength
                 && singlePageRecord->blobPages.size() == 1u
                 && singlePageRecord->blobPages[0].segmentIndex == 4u
                 && singlePageRecord->blobPages[0].byteLength == byteLength
                 && singlePageRecord->blobPayloadRetained
                 && singlePageRecord->payload == expectedPayload
                 && singlePageSuffix != nullptr
                 && singlePageSuffix->payload == sentinel,
             label);
};
checkSingleBlobPage(
    DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE + 1u,
    "DataStorage assembles the minimum over-limit one-page blob and preserves the suffix record");
checkSingleBlobPage(
    firstPageSize,
    "DataStorage accepts a one-page blob at the exact Blob01 page-size limit");

BlobFixture capPlusOne = fixture;
const std::uint64_t capPlusOneLength = firstPageSize + 1u;
storeFixtureU64(capPlusOne.bytes, capPlusOne.descriptorOffset,
                capPlusOneLength);
storeFixtureU32(capPlusOne.bytes,
                capPlusOne.descriptorOffset + 8u, 2u);
storeFixtureU32(capPlusOne.bytes,
                capPlusOne.descriptorOffset + 12u,
                DRW_DataStorageConst::DATA_BLOB_REFERENCE_FIXED_SIZE
                    + 2u * DRW_DataStorageConst::DATA_BLOB_PAGE_ENTRY_SIZE);
storeFixtureU32(capPlusOne.bytes,
                capPlusOne.descriptorOffset + 16u,
                static_cast<std::uint32_t>(firstPageSize));
storeFixtureU32(capPlusOne.bytes,
                capPlusOne.descriptorOffset + 20u, 1u);
storeFixtureU32(capPlusOne.bytes,
                capPlusOne.descriptorOffset + 32u, 4u);
storeFixtureU32(capPlusOne.bytes,
                capPlusOne.descriptorOffset + 36u,
                static_cast<std::uint32_t>(firstPageSize));
storeFixtureU32(capPlusOne.bytes,
                capPlusOne.descriptorOffset + 40u, 3u);
storeFixtureU32(capPlusOne.bytes,
                capPlusOne.descriptorOffset + 44u, 1u);
storeFixtureU64(capPlusOne.bytes, capPlusOne.pageZeroHeaderOffset,
                capPlusOneLength);
storeFixtureU32(capPlusOne.bytes,
                capPlusOne.pageZeroHeaderOffset + 20u, 2u);
storeFixtureU64(capPlusOne.bytes,
                capPlusOne.pageOneHeaderOffset, capPlusOneLength);
storeFixtureU64(capPlusOne.bytes,
                capPlusOne.pageOneHeaderOffset + 8u, firstPageSize);
storeFixtureU32(capPlusOne.bytes,
                capPlusOne.pageOneHeaderOffset + 16u, 1u);
storeFixtureU32(capPlusOne.bytes,
                capPlusOne.pageOneHeaderOffset + 20u, 2u);
storeFixtureU64(capPlusOne.bytes,
                capPlusOne.pageOneHeaderOffset + 24u, 1u);
const std::size_t pageOneDataOffset = capPlusOne.pageOneHeaderOffset
    + DRW_DataStorageConst::DATA_BLOB_PAGE_HEADER_SIZE;
std::fill(capPlusOne.bytes.begin()
              + static_cast<std::ptrdiff_t>(pageOneDataOffset + 1u),
          capPlusOne.bytes.begin()
              + static_cast<std::ptrdiff_t>(
                  capPlusOne.pageOneHeaderOffset
                  - DRW_DataStorageConst::SEGMENT_HEADER_SIZE
                  + capPlusOne.pageSegmentSize),
          0x70u);
const std::vector<std::uint8_t> capPlusOnePayload(
    payload.begin(),
    payload.begin() + static_cast<std::ptrdiff_t>(capPlusOneLength));
const DRW_DataStorageSection capPlusOneParsed =
    DRW_parseDataStorage(capPlusOne.bytes, DRW::AC1027);
const DRW_DataStorageRecord* capPlusOneRecord =
    capPlusOneParsed.findRecordByHandle(0xa17u);
const DRW_DataStorageRecord* capPlusOneSuffix =
    capPlusOneParsed.findRecordByHandle(0xa18u);
t.expect(!capPlusOneParsed.parseFailed
             && capPlusOneParsed.structurallyValid
             && capPlusOneParsed.replayAllowed
             && capPlusOneRecord != nullptr
             && capPlusOneRecord->blobPageCount == 2u
             && capPlusOneRecord->blobTotalByteLength == capPlusOneLength
             && capPlusOneRecord->blobPageByteSize == firstPageSize
             && capPlusOneRecord->blobLastPageByteSize == 1u
             && capPlusOneRecord->blobPages.size() == 2u
             && capPlusOneRecord->blobPages[0].segmentIndex == 4u
             && capPlusOneRecord->blobPages[0].byteLength == firstPageSize
             && capPlusOneRecord->blobPages[1].segmentIndex == 3u
             && capPlusOneRecord->blobPages[1].byteLength == 1u
             && capPlusOneRecord->payload == capPlusOnePayload
             && capPlusOneSuffix != nullptr
             && capPlusOneSuffix->payload == sentinel,
         "DataStorage splits cap-plus-one bytes into a full page and one-byte suffix page");

const auto replaceBlobPayload = [firstPageSize](
    BlobFixture& target, const std::vector<std::uint8_t>& replacement) {
    if (replacement.size() != firstPageSize * 2u)
        return false;
    const std::size_t pageDataOffset =
        DRW_DataStorageConst::DATA_BLOB_PAGE_HEADER_SIZE;
    std::copy(replacement.begin(),
              replacement.begin() + static_cast<std::ptrdiff_t>(firstPageSize),
              target.bytes.begin() + static_cast<std::ptrdiff_t>(
                                         target.pageZeroHeaderOffset
                                         + pageDataOffset));
    std::copy(replacement.begin() + static_cast<std::ptrdiff_t>(firstPageSize),
              replacement.end(),
              target.bytes.begin() + static_cast<std::ptrdiff_t>(
                                         target.pageOneHeaderOffset
                                         + pageDataOffset));
    return true;
};

std::vector<std::uint8_t> endMarkerPayload(payload.size(), 'x');
std::copy(acisMarker.begin(), acisMarker.end(),
          endMarkerPayload.end()
              - static_cast<std::ptrdiff_t>(acisMarker.size()));
BlobFixture endMarkerFixture = fixture;
const bool endMarkerPayloadInstalled =
    replaceBlobPayload(endMarkerFixture, endMarkerPayload);
const DRW_DataStorageSection endMarkerParsed =
    DRW_parseDataStorage(endMarkerFixture.bytes, DRW::AC1027);
const DRW_DataStorageRecord* endMarkerRecord =
    endMarkerParsed.findRecordByHandle(0xa17u);
const DRW_DataStorageRecord* endMarkerSuffix =
    endMarkerParsed.findRecordByHandle(0xa18u);
t.expect(endMarkerPayloadInstalled && !endMarkerParsed.parseFailed
             && endMarkerRecord != nullptr
             && endMarkerRecord->payload == endMarkerPayload
             && endMarkerRecord->hasPayloadMarker
             && endMarkerRecord->payloadMarkerOffset
                    == endMarkerPayload.size() - acisMarker.size()
             && endMarkerRecord->payloadMarkerLength
                    == acisMarker.size()
             && endMarkerSuffix != nullptr
             && endMarkerSuffix->payload == sentinel,
         "DataStorage recognizes a complete ACIS marker at the final valid payload offset");

std::vector<std::uint8_t> partialTailPayload(payload.size(), 'x');
std::copy(acisMarker.begin(), acisMarker.end() - 1,
          partialTailPayload.end()
              - static_cast<std::ptrdiff_t>(acisMarker.size() - 1u));
BlobFixture partialTailFixture = fixture;
const bool partialTailPayloadInstalled =
    replaceBlobPayload(partialTailFixture, partialTailPayload);
const DRW_DataStorageSection partialTailParsed =
    DRW_parseDataStorage(partialTailFixture.bytes, DRW::AC1027);
const DRW_DataStorageRecord* partialTailRecord =
    partialTailParsed.findRecordByHandle(0xa17u);
const DRW_DataStorageRecord* partialTailSuffix =
    partialTailParsed.findRecordByHandle(0xa18u);
t.expect(partialTailPayloadInstalled && !partialTailParsed.parseFailed
             && partialTailRecord != nullptr
             && partialTailRecord->payload == partialTailPayload
             && !partialTailRecord->hasPayloadMarker
             && partialTailSuffix != nullptr
             && partialTailSuffix->payload == sentinel,
         "DataStorage rejects a partial ACIS marker at payload end and preserves the suffix record");


}
}
