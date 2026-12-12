namespace {
void testAcisLumpShellChainCases(
        TestContext& t, const DRW_AcisModel& shellFaceChainModel) {
AcisGraphFixture lumpShellChainFixture;
const int earlierShellBySource =
    lumpShellChainFixture.addNode("shell", 6u);
const SyntheticAcisBody lumpShellRoot =
    addSyntheticAcisBody(lumpShellChainFixture, 47.0);
lumpShellChainFixture.link(lumpShellRoot.shell, 1u,
                           earlierShellBySource);
lumpShellChainFixture.link(earlierShellBySource, 5u,
                           lumpShellRoot.lump);
DRW_AcisModel lumpShellChainModel;
DRW_AcisRootedProjectionReport lumpShellChainReport;
std::vector<DRW_AcisBodyProjection> lumpShellChainProjections;
const bool lumpShellChainParsedAndProjected = parseAndProjectAcis21800(
    lumpShellChainFixture, lumpShellChainModel,
    lumpShellChainProjections, lumpShellChainReport);
const DRW_AcisLump* lumpShellChain = findProjectedLump(
    lumpShellChainProjections, lumpShellRoot.lump);
t.expect(lumpShellChainParsedAndProjected && lumpShellChain
             && lumpShellChain->bodyNodeIndex == lumpShellRoot.body
             && lumpShellChain->hasShellChainObservation
             && lumpShellChain->shellChainNullTerminated
             && !lumpShellChain->shellChainCycleDetected
             && lumpShellChain->shellNodeIndices
                == std::vector<int>{lumpShellRoot.shell,
                                    earlierShellBySource}
             && lumpShellChain->shellNextNodeIndices
                == std::vector<int>{earlierShellBySource, -1}
             && lumpShellChain->hasShellUseIndexObservation
             && lumpShellChain->shellUseIndexCoversParsedShells
             && lumpShellChain->shellUseIndexUnclassifiedShellCount == 0u
             && lumpShellChain->firstUnclassifiedShellOwnerNodeIndex == -1
             && lumpShellChain->shellUseNodeIndices
                == std::vector<int>{earlierShellBySource,
                                    lumpShellRoot.shell}
             && lumpShellChain->shellNodeIndices
                != lumpShellChain->shellUseNodeIndices
             && lumpShellChain->shellChainMatchesUseIndex,
         "SAB 21800 lump shell chain matches source-ordered shell-owner census despite different traversal order");

AcisGraphFixture detachedLumpShellFixture = lumpShellChainFixture;
const int detachedLumpShell =
    detachedLumpShellFixture.addNode("shell", 6u);
detachedLumpShellFixture.link(detachedLumpShell, 5u,
                              lumpShellRoot.lump);
DRW_AcisModel detachedLumpShellModel;
DRW_AcisRootedProjectionReport detachedLumpShellReport;
std::vector<DRW_AcisBodyProjection> detachedLumpShellProjections;
const bool detachedLumpShellParsedAndProjected = parseAndProjectAcis21800(
    detachedLumpShellFixture, detachedLumpShellModel,
    detachedLumpShellProjections, detachedLumpShellReport);
const DRW_AcisLump* detachedLumpShellProjection = findProjectedLump(
    detachedLumpShellProjections, lumpShellRoot.lump);
t.expect(detachedLumpShellParsedAndProjected
             && detachedLumpShellProjection
             && detachedLumpShellProjection->shellUseIndexCoversParsedShells
             && detachedLumpShellProjection->shellUseNodeIndices
                == std::vector<int>{earlierShellBySource,
                                    lumpShellRoot.shell,
                                    detachedLumpShell}
             && !detachedLumpShellProjection->shellChainMatchesUseIndex
             && drw_acisProjectionCoverage(
                    detachedLumpShellProjections.front())
                == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
         "SAB 21800 detached parsed shell naming a lump prevents a false shell-chain census match");

AcisGraphFixture missingLumpShellOwnerFixture = lumpShellChainFixture;
const int missingLumpShellOwner =
    missingLumpShellOwnerFixture.addNode("shell", 6u);
DRW_AcisModel missingLumpShellOwnerModel;
DRW_AcisRootedProjectionReport missingLumpShellOwnerReport;
std::vector<DRW_AcisBodyProjection> missingLumpShellOwnerProjections;
const bool missingLumpShellOwnerParsedAndProjected = parseAndProjectAcis21800(
    missingLumpShellOwnerFixture, missingLumpShellOwnerModel,
    missingLumpShellOwnerProjections, missingLumpShellOwnerReport);
const DRW_AcisLump* missingLumpShellOwnerProjection = findProjectedLump(
    missingLumpShellOwnerProjections, lumpShellRoot.lump);
t.expect(missingLumpShellOwnerParsedAndProjected
             && missingLumpShellOwnerProjection
             && !missingLumpShellOwnerProjection
                    ->shellUseIndexCoversParsedShells
             && missingLumpShellOwnerProjection
                    ->shellUseIndexUnclassifiedShellCount == 1u
             && missingLumpShellOwnerProjection
                    ->firstUnclassifiedShellOwnerNodeIndex
                == missingLumpShellOwner
             && !missingLumpShellOwnerProjection->shellChainMatchesUseIndex,
         "SAB 21800 missing parsed shell owner marks the lump census incomplete at the exact shell");

AcisGraphFixture wrongTypeLumpShellOwnerFixture = lumpShellChainFixture;
const int wrongTypeLumpShellOwner =
    wrongTypeLumpShellOwnerFixture.addNode("shell", 6u);
wrongTypeLumpShellOwnerFixture.link(
    wrongTypeLumpShellOwner, 5u, lumpShellRoot.body);
DRW_AcisModel wrongTypeLumpShellOwnerModel;
DRW_AcisRootedProjectionReport wrongTypeLumpShellOwnerReport;
std::vector<DRW_AcisBodyProjection> wrongTypeLumpShellOwnerProjections;
const bool wrongTypeLumpShellOwnerParsedAndProjected = parseAndProjectAcis21800(
    wrongTypeLumpShellOwnerFixture, wrongTypeLumpShellOwnerModel,
    wrongTypeLumpShellOwnerProjections, wrongTypeLumpShellOwnerReport);
const DRW_AcisLump* wrongTypeLumpShellOwnerProjection = findProjectedLump(
    wrongTypeLumpShellOwnerProjections, lumpShellRoot.lump);
t.expect(wrongTypeLumpShellOwnerParsedAndProjected
             && wrongTypeLumpShellOwnerProjection
             && !wrongTypeLumpShellOwnerProjection
                    ->shellUseIndexCoversParsedShells
             && wrongTypeLumpShellOwnerProjection
                    ->shellUseIndexUnclassifiedShellCount == 1u
             && wrongTypeLumpShellOwnerProjection
                    ->firstUnclassifiedShellOwnerNodeIndex
                == wrongTypeLumpShellOwner
             && !wrongTypeLumpShellOwnerProjection->shellChainMatchesUseIndex,
         "SAB 21800 wrong-type parsed shell owner prevents a complete lump shell census");

AcisGraphFixture cyclicLumpShellFixture = lumpShellChainFixture;
cyclicLumpShellFixture.link(earlierShellBySource, 1u,
                            lumpShellRoot.shell);
DRW_AcisModel cyclicLumpShellModel;
DRW_AcisRootedProjectionReport cyclicLumpShellReport;
std::vector<DRW_AcisBodyProjection> cyclicLumpShellProjections;
const bool cyclicLumpShellParsedAndProjected = parseAndProjectAcis21800(
    cyclicLumpShellFixture, cyclicLumpShellModel,
    cyclicLumpShellProjections, cyclicLumpShellReport);
const DRW_AcisLump* cyclicLumpShellProjection = findProjectedLump(
    cyclicLumpShellProjections, lumpShellRoot.lump);
t.expect(cyclicLumpShellParsedAndProjected && cyclicLumpShellProjection
             && cyclicLumpShellProjection->shellChainCycleDetected
             && !cyclicLumpShellProjection->shellChainNullTerminated
             && cyclicLumpShellProjection
                    ->firstRepeatedShellChainNodeIndex
                == lumpShellRoot.shell
             && cyclicLumpShellProjection->shellNextNodeIndices
                == std::vector<int>{earlierShellBySource,
                                    lumpShellRoot.shell}
             && !cyclicLumpShellProjection->shellChainMatchesUseIndex,
         "SAB 21800 lump shell cycle remains distinct from a complete null-terminated chain");

AcisGraphFixture wrongTypeLumpShellNextFixture = lumpShellChainFixture;
wrongTypeLumpShellNextFixture.link(lumpShellRoot.shell, 1u,
                                   lumpShellRoot.point0);
DRW_AcisModel wrongTypeLumpShellNextModel;
DRW_AcisRootedProjectionReport wrongTypeLumpShellNextReport;
std::vector<DRW_AcisBodyProjection> wrongTypeLumpShellNextProjections;
const bool wrongTypeLumpShellNextProjected = parseAndProjectAcis21800(
    wrongTypeLumpShellNextFixture, wrongTypeLumpShellNextModel,
    wrongTypeLumpShellNextProjections, wrongTypeLumpShellNextReport);
t.expect(!wrongTypeLumpShellNextProjected
             && wrongTypeLumpShellNextProjections.empty()
             && wrongTypeLumpShellNextReport.failure
                == DRW_AcisProjectionFailure::InvalidReference
             && wrongTypeLumpShellNextReport.failedNodeIndex
                == lumpShellRoot.shell
             && wrongTypeLumpShellNextReport.failedPointerOrdinal == 1u,
         "SAB 21800 wrong-type traversed lump shell-next target is refused transactionally at its exact slot");

const auto exactBudgetBoundary = [&](bool outputBudget) {
    std::size_t low = 0u;
    std::size_t high = 1u;
    bool highFits = false;
    while (high <= 65536u) {
        DRW_SabParseLimits limits;
        if (outputBudget)
            limits.maxOutputItems = high;
        else
            limits.maxExtractionWorkUnits = high;
        std::vector<DRW_AcisBodyProjection> trial;
        DRW_AcisRootedProjectionReport trialReport;
        if (drw_extractAcisBodyWireframes(
                lumpShellChainModel, trial, trialReport, limits)) {
            highFits = true;
            break;
        }
        low = high;
        high *= 2u;
    }
    while (highFits && low + 1u < high) {
        const std::size_t middle = low + (high - low) / 2u;
        DRW_SabParseLimits limits;
        if (outputBudget)
            limits.maxOutputItems = middle;
        else
            limits.maxExtractionWorkUnits = middle;
        std::vector<DRW_AcisBodyProjection> trial;
        DRW_AcisRootedProjectionReport trialReport;
        if (drw_extractAcisBodyWireframes(
                lumpShellChainModel, trial, trialReport, limits))
            high = middle;
        else
            low = middle;
    }
    DRW_SabParseLimits exactLimits;
    if (outputBudget)
        exactLimits.maxOutputItems = high;
    else
        exactLimits.maxExtractionWorkUnits = high;
    std::vector<DRW_AcisBodyProjection> exact;
    DRW_AcisRootedProjectionReport exactReport;
    const bool exactFits = highFits
        && drw_extractAcisBodyWireframes(
            lumpShellChainModel, exact, exactReport, exactLimits);
    if (outputBudget)
        --exactLimits.maxOutputItems;
    else
        --exactLimits.maxExtractionWorkUnits;
    std::vector<DRW_AcisBodyProjection> under(1u);
    DRW_AcisRootedProjectionReport underReport;
    const bool underFits = drw_extractAcisBodyWireframes(
        lumpShellChainModel, under, underReport, exactLimits);
    return exactFits && !underFits && under.empty()
        && underReport.failure == DRW_AcisProjectionFailure::ResourceLimit;
};
t.expect(exactBudgetBoundary(true),
         "SAB 21800 lump shell census admits exact output budget and refuses one item under transactionally");
t.expect(exactBudgetBoundary(false),
         "SAB 21800 lump shell census admits exact extraction-work budget and refuses one unit under transactionally");

DRW_AcisBrep unrootedShellFaceWireframe;
t.expect(drw_extractAcisWireframe(
             shellFaceChainModel, unrootedShellFaceWireframe)
             && unrootedShellFaceWireframe.lumps.empty()
             && unrootedShellFaceWireframe.shells.empty(),
         "generic unrooted SAB 21800 wireframe leaves rooted lump/shell census fields empty");

}

void testAcisShellFaceChainCases(
        TestContext& t, const AcisGraphFixture& shellFaceChainFixture,
        const SyntheticAcisBody& shellFaceRoot, int earlierFaceBySource,
        const DRW_AcisModel& shellFaceChainModel) {
AcisGraphFixture detachedShellFaceFixture = shellFaceChainFixture;
const int detachedShellFace =
    detachedShellFaceFixture.addNode("face", 6u);
detachedShellFaceFixture.link(
    detachedShellFace, 3u, shellFaceRoot.shell);
DRW_AcisModel detachedShellFaceModel;
DRW_AcisRootedProjectionReport detachedShellFaceReport;
std::vector<DRW_AcisBodyProjection> detachedShellFaceProjections;
const bool detachedShellFaceParsedAndProjected = parseAndProjectAcis21800(
    detachedShellFaceFixture, detachedShellFaceModel,
    detachedShellFaceProjections, detachedShellFaceReport);
const DRW_AcisShell* detachedShellFaceProjection = findProjectedShell(
    detachedShellFaceProjections, shellFaceRoot.shell);
t.expect(detachedShellFaceParsedAndProjected
             && detachedShellFaceProjection
             && detachedShellFaceProjection->faceUseIndexCoversParsedFaces
             && detachedShellFaceProjection->faceUseNodeIndices
                == std::vector<int>{earlierFaceBySource,
                                     shellFaceRoot.face,
                                     detachedShellFace}
             && !detachedShellFaceProjection->faceChainMatchesUseIndex
             && drw_acisProjectionCoverage(
                    detachedShellFaceProjections.front())
                == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
         "SAB 21800 detached parsed face naming a shell prevents a false face-chain census match");

AcisGraphFixture missingShellFaceOwnerFixture = shellFaceChainFixture;
const int missingShellFaceOwner =
    missingShellFaceOwnerFixture.addNode("face", 6u);
DRW_AcisModel missingShellFaceOwnerModel;
DRW_AcisRootedProjectionReport missingShellFaceOwnerReport;
std::vector<DRW_AcisBodyProjection> missingShellFaceOwnerProjections;
const bool missingShellFaceOwnerParsedAndProjected = parseAndProjectAcis21800(
    missingShellFaceOwnerFixture, missingShellFaceOwnerModel,
    missingShellFaceOwnerProjections, missingShellFaceOwnerReport);
const DRW_AcisShell* missingShellFaceOwnerProjection = findProjectedShell(
    missingShellFaceOwnerProjections, shellFaceRoot.shell);
t.expect(missingShellFaceOwnerParsedAndProjected
             && missingShellFaceOwnerProjection
             && !missingShellFaceOwnerProjection
                    ->faceUseIndexCoversParsedFaces
             && missingShellFaceOwnerProjection
                    ->faceUseIndexUnclassifiedFaceCount == 1u
             && missingShellFaceOwnerProjection
                    ->firstUnclassifiedFaceOwnerNodeIndex
                == missingShellFaceOwner
             && !missingShellFaceOwnerProjection
                    ->faceChainMatchesUseIndex,
         "SAB 21800 missing parsed face owner marks the shell face census incomplete at the exact face");

AcisGraphFixture wrongTypeShellFaceOwnerFixture = shellFaceChainFixture;
const int wrongTypeShellFaceOwner =
    wrongTypeShellFaceOwnerFixture.addNode("face", 6u);
wrongTypeShellFaceOwnerFixture.link(
    wrongTypeShellFaceOwner, 3u, shellFaceRoot.point0);
DRW_AcisModel wrongTypeShellFaceOwnerModel;
DRW_AcisRootedProjectionReport wrongTypeShellFaceOwnerReport;
std::vector<DRW_AcisBodyProjection> wrongTypeShellFaceOwnerProjections;
const bool wrongTypeShellFaceOwnerParsedAndProjected = parseAndProjectAcis21800(
    wrongTypeShellFaceOwnerFixture, wrongTypeShellFaceOwnerModel,
    wrongTypeShellFaceOwnerProjections, wrongTypeShellFaceOwnerReport);
const DRW_AcisShell* wrongTypeShellFaceOwnerProjection = findProjectedShell(
    wrongTypeShellFaceOwnerProjections, shellFaceRoot.shell);
t.expect(wrongTypeShellFaceOwnerParsedAndProjected
             && wrongTypeShellFaceOwnerProjection
             && !wrongTypeShellFaceOwnerProjection
                    ->faceUseIndexCoversParsedFaces
             && wrongTypeShellFaceOwnerProjection
                    ->faceUseIndexUnclassifiedFaceCount == 1u
             && wrongTypeShellFaceOwnerProjection
                    ->firstUnclassifiedFaceOwnerNodeIndex
                == wrongTypeShellFaceOwner
             && !wrongTypeShellFaceOwnerProjection
                    ->faceChainMatchesUseIndex,
         "SAB 21800 wrong-type parsed face owner prevents a complete shell face census");

AcisGraphFixture cyclicShellFaceFixture = shellFaceChainFixture;
cyclicShellFaceFixture.link(earlierFaceBySource, 1u,
                            shellFaceRoot.face);
DRW_AcisModel cyclicShellFaceModel;
DRW_AcisRootedProjectionReport cyclicShellFaceReport;
std::vector<DRW_AcisBodyProjection> cyclicShellFaceProjections;
const bool cyclicShellFaceParsedAndProjected = parseAndProjectAcis21800(
    cyclicShellFaceFixture, cyclicShellFaceModel,
    cyclicShellFaceProjections, cyclicShellFaceReport);
const DRW_AcisShell* cyclicShellFaceProjection = findProjectedShell(
    cyclicShellFaceProjections, shellFaceRoot.shell);
t.expect(cyclicShellFaceParsedAndProjected && cyclicShellFaceProjection
             && cyclicShellFaceProjection->faceChainCycleDetected
             && !cyclicShellFaceProjection->faceChainNullTerminated
             && cyclicShellFaceProjection
                    ->firstRepeatedFaceChainNodeIndex
                == shellFaceRoot.face
             && cyclicShellFaceProjection->faceNextNodeIndices
                == std::vector<int>{earlierFaceBySource,
                                     shellFaceRoot.face}
             && !cyclicShellFaceProjection->faceChainMatchesUseIndex,
         "SAB 21800 shell face cycle remains distinct from a complete null-terminated chain");

AcisGraphFixture wrongTypeShellFaceNextFixture = shellFaceChainFixture;
wrongTypeShellFaceNextFixture.link(
    shellFaceRoot.face, 1u, shellFaceRoot.point0);
DRW_AcisModel wrongTypeShellFaceNextModel;
DRW_AcisRootedProjectionReport wrongTypeShellFaceNextReport;
std::vector<DRW_AcisBodyProjection> wrongTypeShellFaceNextProjections;
const bool wrongTypeShellFaceNextProjected = parseAndProjectAcis21800(
    wrongTypeShellFaceNextFixture, wrongTypeShellFaceNextModel,
    wrongTypeShellFaceNextProjections, wrongTypeShellFaceNextReport);
t.expect(!wrongTypeShellFaceNextProjected
             && wrongTypeShellFaceNextProjections.empty()
             && wrongTypeShellFaceNextReport.failure
                    == DRW_AcisProjectionFailure::InvalidReference
             && wrongTypeShellFaceNextReport.failedNodeIndex
                == shellFaceRoot.face
             && wrongTypeShellFaceNextReport.failedPointerOrdinal == 1u,
         "SAB 21800 wrong-type traversed shell face-next target is refused transactionally at its exact slot");

DRW_SabParseLimits shellFaceBudget;
std::size_t lowShellFaceBudget = 0u;
std::size_t highShellFaceBudget = 1u;
bool highShellFaceBudgetFits = false;
while (highShellFaceBudget <= 8192u) {
    shellFaceBudget.maxOutputItems = highShellFaceBudget;
    std::vector<DRW_AcisBodyProjection> trialProjections;
    DRW_AcisRootedProjectionReport trialReport;
    if (drw_extractAcisBodyWireframes(
            shellFaceChainModel, trialProjections, trialReport,
            shellFaceBudget)) {
        highShellFaceBudgetFits = true;
        break;
    }
    lowShellFaceBudget = highShellFaceBudget;
    highShellFaceBudget *= 2u;
}
while (highShellFaceBudgetFits
       && lowShellFaceBudget + 1u < highShellFaceBudget) {
    const std::size_t trialBudget = lowShellFaceBudget
        + (highShellFaceBudget - lowShellFaceBudget) / 2u;
    DRW_SabParseLimits trialLimits;
    trialLimits.maxOutputItems = trialBudget;
    std::vector<DRW_AcisBodyProjection> trialProjections;
    DRW_AcisRootedProjectionReport trialReport;
    if (drw_extractAcisBodyWireframes(
            shellFaceChainModel, trialProjections, trialReport,
            trialLimits))
        highShellFaceBudget = trialBudget;
    else
        lowShellFaceBudget = trialBudget;
}
shellFaceBudget.maxOutputItems = highShellFaceBudget;
std::vector<DRW_AcisBodyProjection> exactShellFaceProjections;
DRW_AcisRootedProjectionReport exactShellFaceReport;
const bool exactShellFaceBudgetFits = highShellFaceBudgetFits
    && drw_extractAcisBodyWireframes(
        shellFaceChainModel, exactShellFaceProjections,
        exactShellFaceReport, shellFaceBudget);
DRW_SabParseLimits underShellFaceBudget = shellFaceBudget;
if (underShellFaceBudget.maxOutputItems > 0u)
    --underShellFaceBudget.maxOutputItems;
std::vector<DRW_AcisBodyProjection> rejectedShellFaceProjections(1u);
DRW_AcisRootedProjectionReport rejectedShellFaceReport;
const bool underShellFaceBudgetFits = underShellFaceBudget.maxOutputItems > 0u
    && drw_extractAcisBodyWireframes(
        shellFaceChainModel, rejectedShellFaceProjections,
        rejectedShellFaceReport, underShellFaceBudget);
const DRW_AcisShell* exactShellFace = findProjectedShell(
    exactShellFaceProjections, shellFaceRoot.shell);
t.expect(exactShellFaceBudgetFits && exactShellFace
             && exactShellFace->faceChainMatchesUseIndex
             && !underShellFaceBudgetFits
             && rejectedShellFaceProjections.empty()
             && rejectedShellFaceReport.failure
                == DRW_AcisProjectionFailure::ResourceLimit,
         "SAB 21800 shell face chain census admits its exact output budget and refuses one item under transactionally");

DRW_SabParseLimits shellFaceWorkLimits;
std::size_t lowShellFaceWork = 0u;
std::size_t highShellFaceWork = 1u;
bool highShellFaceWorkFits = false;
while (highShellFaceWork <= 65536u) {
    shellFaceWorkLimits.maxExtractionWorkUnits = highShellFaceWork;
    std::vector<DRW_AcisBodyProjection> trialProjections;
    DRW_AcisRootedProjectionReport trialReport;
    if (drw_extractAcisBodyWireframes(
            shellFaceChainModel, trialProjections, trialReport,
            shellFaceWorkLimits)) {
        highShellFaceWorkFits = true;
        break;
    }
    lowShellFaceWork = highShellFaceWork;
    highShellFaceWork *= 2u;
}
while (highShellFaceWorkFits
       && lowShellFaceWork + 1u < highShellFaceWork) {
    const std::size_t trialWork = lowShellFaceWork
        + (highShellFaceWork - lowShellFaceWork) / 2u;
    DRW_SabParseLimits trialLimits;
    trialLimits.maxExtractionWorkUnits = trialWork;
    std::vector<DRW_AcisBodyProjection> trialProjections;
    DRW_AcisRootedProjectionReport trialReport;
    if (drw_extractAcisBodyWireframes(
            shellFaceChainModel, trialProjections, trialReport,
            trialLimits))
        highShellFaceWork = trialWork;
    else
        lowShellFaceWork = trialWork;
}
shellFaceWorkLimits.maxExtractionWorkUnits = highShellFaceWork;
std::vector<DRW_AcisBodyProjection> exactShellFaceWorkProjections;
DRW_AcisRootedProjectionReport exactShellFaceWorkReport;
const bool exactShellFaceWorkFits = highShellFaceWorkFits
    && drw_extractAcisBodyWireframes(
        shellFaceChainModel, exactShellFaceWorkProjections,
        exactShellFaceWorkReport, shellFaceWorkLimits);
DRW_SabParseLimits underShellFaceWorkLimits = shellFaceWorkLimits;
if (underShellFaceWorkLimits.maxExtractionWorkUnits > 0u)
    --underShellFaceWorkLimits.maxExtractionWorkUnits;
std::vector<DRW_AcisBodyProjection> rejectedShellFaceWorkProjections(1u);
DRW_AcisRootedProjectionReport rejectedShellFaceWorkReport;
const bool underShellFaceWorkFits =
    underShellFaceWorkLimits.maxExtractionWorkUnits > 0u
    && drw_extractAcisBodyWireframes(
        shellFaceChainModel, rejectedShellFaceWorkProjections,
        rejectedShellFaceWorkReport, underShellFaceWorkLimits);
t.expect(exactShellFaceWorkFits
             && !underShellFaceWorkFits
             && rejectedShellFaceWorkProjections.empty()
             && rejectedShellFaceWorkReport.failure
                == DRW_AcisProjectionFailure::ResourceLimit,
         "SAB 21800 shell face census admits exact extraction work and refuses one unit under transactionally");

}

void testAcisRootedBodyProjectionShellLumpCases(TestContext& t, const AcisRootedBodyProjectionContext& context) {
    const DRW_AcisModel& loopCoedgeSourceOrderModel = context.loopCoedgeSourceOrderModel;
    const DRW_AcisModel& matchingPartnerEdgeModel = context.matchingPartnerEdgeModel;
    const SyntheticAcisBody& root = context.root;
    const int secondLoop = context.secondLoop;
    const int thirdCoedge = context.thirdCoedge;
    const int fourthCoedge = context.fourthCoedge;
    const AcisGraphFixture& matchingPartnerEdgeFixture = context.matchingPartnerEdgeFixture;
AcisGraphFixture shellFaceChainFixture;
const int earlierFaceBySource =
    shellFaceChainFixture.addNode("face", 6u);
const SyntheticAcisBody shellFaceRoot =
    addSyntheticAcisBody(shellFaceChainFixture, 41.0);
shellFaceChainFixture.link(shellFaceRoot.face, 1u, earlierFaceBySource);
shellFaceChainFixture.link(earlierFaceBySource, 3u, shellFaceRoot.shell);
DRW_AcisModel shellFaceChainModel;
DRW_AcisRootedProjectionReport shellFaceChainReport;
std::vector<DRW_AcisBodyProjection> shellFaceChainProjections;
const bool shellFaceChainParsedAndProjected = parseAndProjectAcis21800(
    shellFaceChainFixture, shellFaceChainModel,
    shellFaceChainProjections, shellFaceChainReport);
const DRW_AcisShell* shellFaceChain = findProjectedShell(
    shellFaceChainProjections, shellFaceRoot.shell);
t.expect(shellFaceChainParsedAndProjected && shellFaceChain
             && shellFaceChain->lumpNodeIndex == shellFaceRoot.lump
             && shellFaceChain->hasFaceChainObservation
             && shellFaceChain->faceChainNullTerminated
             && !shellFaceChain->faceChainCycleDetected
             && shellFaceChain->faceNodeIndices
                == std::vector<int>{shellFaceRoot.face,
                                     earlierFaceBySource}
             && shellFaceChain->faceNextNodeIndices
                == std::vector<int>{earlierFaceBySource, -1}
             && shellFaceChain->hasFaceUseIndexObservation
             && shellFaceChain->faceUseIndexCoversParsedFaces
             && shellFaceChain->faceUseIndexUnclassifiedFaceCount == 0u
             && shellFaceChain->firstUnclassifiedFaceOwnerNodeIndex == -1
             && shellFaceChain->faceUseNodeIndices
                == std::vector<int>{earlierFaceBySource,
                                     shellFaceRoot.face}
             && shellFaceChain->faceNodeIndices
                != shellFaceChain->faceUseNodeIndices
             && shellFaceChain->faceChainMatchesUseIndex,
         "SAB 21800 shell face chain exactly matches source-ordered face-owner census despite different traversal order");

testAcisLumpShellChainCases(t, shellFaceChainModel);
testAcisShellFaceChainCases(t, shellFaceChainFixture, shellFaceRoot,
                            earlierFaceBySource, shellFaceChainModel);

DRW_SabParseLimits exactFaceUseBudget;
std::size_t lowFaceUseBudget = 0u;
std::size_t highFaceUseBudget = 1u;
bool highFaceUseBudgetFits = false;
while (highFaceUseBudget <= 4096u) {
    exactFaceUseBudget.maxOutputItems = highFaceUseBudget;
    std::vector<DRW_AcisBodyProjection> trialFaceUseProjections;
    DRW_AcisRootedProjectionReport trialFaceUseReport;
    if (drw_extractAcisBodyWireframes(
            matchingPartnerEdgeModel, trialFaceUseProjections,
            trialFaceUseReport, exactFaceUseBudget)) {
        highFaceUseBudgetFits = true;
        break;
    }
    lowFaceUseBudget = highFaceUseBudget;
    highFaceUseBudget *= 2u;
}
while (highFaceUseBudgetFits
       && lowFaceUseBudget + 1u < highFaceUseBudget) {
    const std::size_t trialBudget = lowFaceUseBudget
        + (highFaceUseBudget - lowFaceUseBudget) / 2u;
    DRW_SabParseLimits trialLimits;
    trialLimits.maxOutputItems = trialBudget;
    std::vector<DRW_AcisBodyProjection> trialFaceUseProjections;
    DRW_AcisRootedProjectionReport trialFaceUseReport;
    if (drw_extractAcisBodyWireframes(
            matchingPartnerEdgeModel, trialFaceUseProjections,
            trialFaceUseReport, trialLimits))
        highFaceUseBudget = trialBudget;
    else
        lowFaceUseBudget = trialBudget;
}
exactFaceUseBudget.maxOutputItems = highFaceUseBudget;
std::vector<DRW_AcisBodyProjection> exactFaceUseProjections;
DRW_AcisRootedProjectionReport exactFaceUseReport;
const bool exactFaceUseFits = highFaceUseBudgetFits
    && drw_extractAcisBodyWireframes(
        matchingPartnerEdgeModel, exactFaceUseProjections,
        exactFaceUseReport, exactFaceUseBudget);
DRW_SabParseLimits underFaceUseBudget = exactFaceUseBudget;
if (underFaceUseBudget.maxOutputItems > 0u)
    --underFaceUseBudget.maxOutputItems;
std::vector<DRW_AcisBodyProjection> rejectedFaceUseProjections(1u);
DRW_AcisRootedProjectionReport rejectedFaceUseReport;
const bool underFaceUseFits = underFaceUseBudget.maxOutputItems > 0u
    && drw_extractAcisBodyWireframes(
        matchingPartnerEdgeModel, rejectedFaceUseProjections,
        rejectedFaceUseReport, underFaceUseBudget);
const DRW_AcisFace* exactFaceUseProjection = findProjectedFace(
    exactFaceUseProjections, root.face);
t.expect(exactFaceUseFits && exactFaceUseProjection
             && exactFaceUseProjection->faceLoopChainMatchesUseIndex
             && exactFaceUseProjection->loopUseNodeIndices
                == std::vector<int>{root.loop, secondLoop},
         "SAB 21800 face-loop use census fits its measured exact output budget");
t.expect(!underFaceUseFits && rejectedFaceUseProjections.empty()
             && rejectedFaceUseReport.failure
                    == DRW_AcisProjectionFailure::ResourceLimit,
         "SAB 21800 face-loop use census refuses one item below its exact output budget transactionally");

const auto minimumLoopCoedgeBudget = [&loopCoedgeSourceOrderModel](
    bool outputBudget) {
    std::size_t low = 0u;
    std::size_t high = 1u;
    bool highFits = false;
    while (high <= 65536u) {
        DRW_SabParseLimits limits;
        if (outputBudget)
            limits.maxOutputItems = high;
        else
            limits.maxExtractionWorkUnits = high;
        std::vector<DRW_AcisBodyProjection> trialProjections;
        DRW_AcisRootedProjectionReport trialReport;
        if (drw_extractAcisBodyWireframes(
                loopCoedgeSourceOrderModel, trialProjections,
                trialReport, limits)) {
            highFits = true;
            break;
        }
        low = high;
        high *= 2u;
    }
    if (!highFits)
        return std::size_t{0u};
    while (low + 1u < high) {
        const std::size_t trialBudget =
            low + (high - low) / 2u;
        DRW_SabParseLimits limits;
        if (outputBudget)
            limits.maxOutputItems = trialBudget;
        else
            limits.maxExtractionWorkUnits = trialBudget;
        std::vector<DRW_AcisBodyProjection> trialProjections;
        DRW_AcisRootedProjectionReport trialReport;
        if (drw_extractAcisBodyWireframes(
                loopCoedgeSourceOrderModel, trialProjections,
                trialReport, limits))
            high = trialBudget;
        else
            low = trialBudget;
    }
    return high;
};
const std::size_t exactLoopCoedgeOutputBudget =
    minimumLoopCoedgeBudget(true);
DRW_SabParseLimits exactLoopCoedgeOutputLimits;
exactLoopCoedgeOutputLimits.maxOutputItems =
    exactLoopCoedgeOutputBudget;
std::vector<DRW_AcisBodyProjection> exactLoopCoedgeOutputProjections;
DRW_AcisRootedProjectionReport exactLoopCoedgeOutputReport;
const bool exactLoopCoedgeOutputFits = exactLoopCoedgeOutputBudget > 0u
    && drw_extractAcisBodyWireframes(
        loopCoedgeSourceOrderModel, exactLoopCoedgeOutputProjections,
        exactLoopCoedgeOutputReport, exactLoopCoedgeOutputLimits);
DRW_SabParseLimits underLoopCoedgeOutputLimits =
    exactLoopCoedgeOutputLimits;
if (underLoopCoedgeOutputLimits.maxOutputItems > 0u)
    --underLoopCoedgeOutputLimits.maxOutputItems;
std::vector<DRW_AcisBodyProjection> rejectedLoopCoedgeOutputProjections(1u);
DRW_AcisRootedProjectionReport rejectedLoopCoedgeOutputReport;
const bool underLoopCoedgeOutputFits =
    underLoopCoedgeOutputLimits.maxOutputItems > 0u
    && drw_extractAcisBodyWireframes(
        loopCoedgeSourceOrderModel, rejectedLoopCoedgeOutputProjections,
        rejectedLoopCoedgeOutputReport, underLoopCoedgeOutputLimits);
t.expect(exactLoopCoedgeOutputFits
             && !underLoopCoedgeOutputFits
             && rejectedLoopCoedgeOutputProjections.empty()
             && rejectedLoopCoedgeOutputReport.failure
                == DRW_AcisProjectionFailure::ResourceLimit,
         "SAB 21800 loop coedge census admits its exact output budget and refuses one item under transactionally");

const std::size_t exactLoopCoedgeWorkBudget =
    minimumLoopCoedgeBudget(false);
DRW_SabParseLimits exactLoopCoedgeWorkLimits;
exactLoopCoedgeWorkLimits.maxExtractionWorkUnits =
    exactLoopCoedgeWorkBudget;
std::vector<DRW_AcisBodyProjection> exactLoopCoedgeWorkProjections;
DRW_AcisRootedProjectionReport exactLoopCoedgeWorkReport;
const bool exactLoopCoedgeWorkFits = exactLoopCoedgeWorkBudget > 0u
    && drw_extractAcisBodyWireframes(
        loopCoedgeSourceOrderModel, exactLoopCoedgeWorkProjections,
        exactLoopCoedgeWorkReport, exactLoopCoedgeWorkLimits);
DRW_SabParseLimits underLoopCoedgeWorkLimits = exactLoopCoedgeWorkLimits;
if (underLoopCoedgeWorkLimits.maxExtractionWorkUnits > 0u)
    --underLoopCoedgeWorkLimits.maxExtractionWorkUnits;
std::vector<DRW_AcisBodyProjection> rejectedLoopCoedgeWorkProjections(1u);
DRW_AcisRootedProjectionReport rejectedLoopCoedgeWorkReport;
const bool underLoopCoedgeWorkFits =
    underLoopCoedgeWorkLimits.maxExtractionWorkUnits > 0u
    && drw_extractAcisBodyWireframes(
        loopCoedgeSourceOrderModel, rejectedLoopCoedgeWorkProjections,
        rejectedLoopCoedgeWorkReport, underLoopCoedgeWorkLimits);
t.expect(exactLoopCoedgeWorkFits && !underLoopCoedgeWorkFits
             && rejectedLoopCoedgeWorkProjections.empty()
             && rejectedLoopCoedgeWorkReport.failure
                == DRW_AcisProjectionFailure::ResourceLimit,
         "SAB 21800 loop coedge census admits exact extraction work and refuses one unit under transactionally");

AcisGraphFixture detachedLoopCoedgeUseFixture =
    matchingPartnerEdgeFixture;
const int detachedLoopCoedgeUse =
    detachedLoopCoedgeUseFixture.addNode("coedge", 7u);
detachedLoopCoedgeUseFixture.link(detachedLoopCoedgeUse, 4u, root.edge);
detachedLoopCoedgeUseFixture.link(detachedLoopCoedgeUse, 5u, root.loop);
DRW_AcisModel detachedLoopCoedgeUseModel;
DRW_AcisRootedProjectionReport detachedLoopCoedgeUseReport;
std::vector<DRW_AcisBodyProjection> detachedLoopCoedgeUseProjections;
const bool detachedLoopCoedgeUseParsedAndProjected =
    parseAndProjectAcis21800(
        detachedLoopCoedgeUseFixture, detachedLoopCoedgeUseModel,
        detachedLoopCoedgeUseProjections,
        detachedLoopCoedgeUseReport);
const DRW_AcisFaceLoop* detachedLoopCoedgeUseProjection =
    findProjectedLoop(detachedLoopCoedgeUseProjections, root.loop);
t.expect(detachedLoopCoedgeUseParsedAndProjected
             && detachedLoopCoedgeUseProjection
             && detachedLoopCoedgeUseProjection
                    ->coedgeUseIndexCoversParsedCoedges
             && detachedLoopCoedgeUseProjection
                    ->coedgeUseIndexUnclassifiedCoedgeCount == 0u
             && detachedLoopCoedgeUseProjection->coedgeUseNodeIndices
                == std::vector<int>{root.coedge, thirdCoedge, fourthCoedge,
                                    detachedLoopCoedgeUse}
             && !detachedLoopCoedgeUseProjection
                    ->coedgeChainMatchesUseIndex
             && drw_acisProjectionCoverage(
                    detachedLoopCoedgeUseProjections.front())
                == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
         "SAB 21800 parser-fed loop coedge census exposes a detached coedge that names a loop but is absent from its next-chain");

const auto checkUnclassifiedLoopCoedgeOwner =
    [&](AcisGraphFixture fixture, int coedgeNodeIndex,
        const char* description) {
        DRW_AcisModel model;
        DRW_AcisRootedProjectionReport report;
        std::vector<DRW_AcisBodyProjection> projections;
        const bool parsedAndProjected = parseAndProjectAcis21800(
            fixture, model, projections, report);
        const DRW_AcisFaceLoop* loop =
            findProjectedLoop(projections, root.loop);
        t.expect(parsedAndProjected && loop
                     && !loop->coedgeUseIndexCoversParsedCoedges
                     && loop->coedgeUseIndexUnclassifiedCoedgeCount == 1u
                     && loop->firstUnclassifiedCoedgeOwnerNodeIndex
                        == coedgeNodeIndex
                     && !loop->coedgeChainMatchesUseIndex
                     && drw_acisProjectionCoverage(projections.front())
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
                 description);
    };

AcisGraphFixture missingLoopOwnerFixture = matchingPartnerEdgeFixture;
const int missingLoopOwnerCoedge =
    missingLoopOwnerFixture.addNode("coedge", 5u);
missingLoopOwnerFixture.link(missingLoopOwnerCoedge, 4u, root.edge);
checkUnclassifiedLoopCoedgeOwner(
    missingLoopOwnerFixture, missingLoopOwnerCoedge,
    "SAB 21800 parser-fed missing ordinal-5 coedge owner prevents a complete loop coedge census");

AcisGraphFixture nullLoopOwnerFixture = matchingPartnerEdgeFixture;
const int nullLoopOwnerCoedge = nullLoopOwnerFixture.addNode("coedge", 6u);
nullLoopOwnerFixture.link(nullLoopOwnerCoedge, 4u, root.edge);
checkUnclassifiedLoopCoedgeOwner(
    nullLoopOwnerFixture, nullLoopOwnerCoedge,
    "SAB 21800 parser-fed null ordinal-5 coedge owner prevents a complete loop coedge census");

AcisGraphFixture wrongTypeLoopOwnerFixture = matchingPartnerEdgeFixture;
const int wrongTypeLoopOwnerCoedge =
    wrongTypeLoopOwnerFixture.addNode("coedge", 6u);
wrongTypeLoopOwnerFixture.link(wrongTypeLoopOwnerCoedge, 4u, root.edge);
wrongTypeLoopOwnerFixture.link(wrongTypeLoopOwnerCoedge, 5u, root.point0);
checkUnclassifiedLoopCoedgeOwner(
    wrongTypeLoopOwnerFixture, wrongTypeLoopOwnerCoedge,
    "SAB 21800 parser-fed wrong-type ordinal-5 coedge owner prevents a complete loop coedge census");

AcisGraphFixture detachedFaceLoopFixture = matchingPartnerEdgeFixture;
const int detachedFaceLoop =
    detachedFaceLoopFixture.addNode("loop", 4u);
detachedFaceLoopFixture.link(detachedFaceLoop, 3u, root.face);
DRW_AcisModel detachedFaceLoopModel;
DRW_AcisRootedProjectionReport detachedFaceLoopReport;
std::vector<DRW_AcisBodyProjection> detachedFaceLoopProjections;
const bool detachedFaceLoopParsedAndProjected = parseAndProjectAcis21800(
    detachedFaceLoopFixture, detachedFaceLoopModel,
    detachedFaceLoopProjections, detachedFaceLoopReport);
const DRW_AcisFace* detachedFaceLoopProjection = findProjectedFace(
    detachedFaceLoopProjections, root.face);
t.expect(detachedFaceLoopParsedAndProjected
             && detachedFaceLoopProjection
             && detachedFaceLoopProjection->loopUseIndexCoversParsedLoops
             && detachedFaceLoopProjection->loopUseNodeIndices
                == std::vector<int>{root.loop, secondLoop,
                                    detachedFaceLoop}
             && !detachedFaceLoopProjection
                    ->faceLoopChainMatchesUseIndex
             && detachedFaceLoopProjection->loops.size() == 2u
             && drw_acisProjectionCoverage(
                    detachedFaceLoopProjections.front())
                == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
         "SAB 21800 parser-fed face loop census exposes a detached loop that names the face but is absent from its next-chain");

AcisGraphFixture missingFaceLoopOwnerFixture =
    matchingPartnerEdgeFixture;
const int missingFaceLoopOwner =
    missingFaceLoopOwnerFixture.addNode("loop", 3u);
DRW_AcisModel missingFaceLoopOwnerModel;
DRW_AcisRootedProjectionReport missingFaceLoopOwnerReport;
std::vector<DRW_AcisBodyProjection> missingFaceLoopOwnerProjections;
const bool missingFaceLoopOwnerParsedAndProjected = parseAndProjectAcis21800(
    missingFaceLoopOwnerFixture, missingFaceLoopOwnerModel,
    missingFaceLoopOwnerProjections, missingFaceLoopOwnerReport);
const DRW_AcisFace* missingFaceLoopOwnerProjection = findProjectedFace(
    missingFaceLoopOwnerProjections, root.face);
t.expect(missingFaceLoopOwnerParsedAndProjected
             && missingFaceLoopOwnerProjection
             && missingFaceLoopOwnerProjection
                    ->loopUseIndexUnclassifiedLoopCount == 1u
             && !missingFaceLoopOwnerProjection
                    ->loopUseIndexCoversParsedLoops
             && missingFaceLoopOwnerProjection
                    ->firstUnclassifiedLoopOwnerNodeIndex
                == missingFaceLoopOwner
             && !missingFaceLoopOwnerProjection
                    ->faceLoopChainMatchesUseIndex
             && drw_acisProjectionCoverage(
                    missingFaceLoopOwnerProjections.front())
                == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
         "SAB 21800 parser-fed missing ordinal-3 loop owner prevents a complete face loop census");

AcisGraphFixture wrongTypeFaceLoopOwnerFixture =
    matchingPartnerEdgeFixture;
const int wrongTypeFaceLoopOwner =
    wrongTypeFaceLoopOwnerFixture.addNode("loop", 4u);
wrongTypeFaceLoopOwnerFixture.link(wrongTypeFaceLoopOwner, 3u,
                                   root.point0);
DRW_AcisModel wrongTypeFaceLoopOwnerModel;
DRW_AcisRootedProjectionReport wrongTypeFaceLoopOwnerReport;
std::vector<DRW_AcisBodyProjection> wrongTypeFaceLoopOwnerProjections;
const bool wrongTypeFaceLoopOwnerParsedAndProjected =
    parseAndProjectAcis21800(
        wrongTypeFaceLoopOwnerFixture, wrongTypeFaceLoopOwnerModel,
        wrongTypeFaceLoopOwnerProjections,
        wrongTypeFaceLoopOwnerReport);
const DRW_AcisFace* wrongTypeFaceLoopOwnerProjection =
    findProjectedFace(wrongTypeFaceLoopOwnerProjections, root.face);
t.expect(wrongTypeFaceLoopOwnerParsedAndProjected
             && wrongTypeFaceLoopOwnerProjection
             && wrongTypeFaceLoopOwnerProjection
                    ->loopUseIndexUnclassifiedLoopCount == 1u
             && !wrongTypeFaceLoopOwnerProjection
                    ->loopUseIndexCoversParsedLoops
             && wrongTypeFaceLoopOwnerProjection
                    ->firstUnclassifiedLoopOwnerNodeIndex
                == wrongTypeFaceLoopOwner
             && !wrongTypeFaceLoopOwnerProjection
                    ->faceLoopChainMatchesUseIndex
             && drw_acisProjectionCoverage(
                    wrongTypeFaceLoopOwnerProjections.front())
                == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
         "SAB 21800 parser-fed wrong-type ordinal-3 loop owner prevents a complete face loop census");

}

void testAcisEdgeUseIndexCases(
        TestContext& t, const AcisRootedBodyProjectionContext& context) {
    const AcisGraphFixture& complexFixture = context.fixture;
    const SyntheticAcisBody& root = context.root;
    const int secondCoedge = context.secondCoedge;
    const int thirdCoedge = context.thirdCoedge;
    const int fourthCoedge = context.fourthCoedge;
    const AcisGraphFixture& matchingPartnerEdgeFixture = context.matchingPartnerEdgeFixture;
AcisGraphFixture missingStartVertexFixture = complexFixture;
missingStartVertexFixture.link(root.edge, 1u, -1);
DRW_AcisModel missingStartVertexModel;
DRW_AcisRootedProjectionReport missingStartVertexReport;
std::vector<DRW_AcisBodyProjection> missingStartVertexProjections;
const bool missingStartVertexParsedAndProjected = parseAndProjectAcis21800(
    missingStartVertexFixture, missingStartVertexModel,
    missingStartVertexProjections, missingStartVertexReport);
const DRW_AcisEdge* missingStartVertexEdge = findProjectedEdge(
    missingStartVertexProjections, root.edge);
t.expect(missingStartVertexParsedAndProjected && missingStartVertexEdge
             && missingStartVertexEdge->startVertexNodeIndex == -1
             && missingStartVertexEdge->endVertexNodeIndex
                == root.vertex1
             && !missingStartVertexEdge->hasStart
             && missingStartVertexEdge->hasEnd
             && acisCoordNear(missingStartVertexEdge->end, 7.0, 5.0, 6.0)
             && drw_acisProjectionCoverage(
                    missingStartVertexProjections.front())
                == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
         "parser-fed null edge ordinal-1 preserves the ordinal-2 endpoint without shifting it to the start");

AcisGraphFixture missingEndVertexFixture = complexFixture;
missingEndVertexFixture.link(root.edge, 2u, -1);
DRW_AcisModel missingEndVertexModel;
DRW_AcisRootedProjectionReport missingEndVertexReport;
std::vector<DRW_AcisBodyProjection> missingEndVertexProjections;
const bool missingEndVertexParsedAndProjected = parseAndProjectAcis21800(
    missingEndVertexFixture, missingEndVertexModel,
    missingEndVertexProjections, missingEndVertexReport);
const DRW_AcisEdge* missingEndVertexEdge = findProjectedEdge(
    missingEndVertexProjections, root.edge);
const bool missingEndVertexPreserved =
    missingEndVertexParsedAndProjected && missingEndVertexEdge
    && missingEndVertexEdge->startVertexNodeIndex == root.vertex0
    && missingEndVertexEdge->endVertexNodeIndex == -1
    && missingEndVertexEdge->hasStart
    && !missingEndVertexEdge->hasEnd
    && acisCoordNear(missingEndVertexEdge->start, 3.0, 2.0, 3.0)
    && !missingEndVertexProjections.empty()
    && !missingEndVertexProjections.front().wireframe.faces.empty()
    && !missingEndVertexProjections.front().wireframe.faces.front()
            .loops.empty()
    && missingEndVertexProjections.front().wireframe.faces.front()
            .loops.front().coedgeOrientedStartVertexNodeIndices
        == std::vector<int>{root.vertex0}
    && missingEndVertexProjections.front().wireframe.faces.front()
            .loops.front().coedgeOrientedEndVertexNodeIndices
        == std::vector<int>{-1}
    && !missingEndVertexProjections.front().wireframe.faces.front()
            .loops.front().hasCoedgeEndpointChainObservation
    && drw_acisProjectionCoverage(missingEndVertexProjections.front())
        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps;
if (!missingEndVertexPreserved) {
    std::cerr << "missing end vertex detail: parsed/projected="
              << missingEndVertexParsedAndProjected
              << " edge=" << (missingEndVertexEdge != nullptr);
    if (missingEndVertexEdge != nullptr) {
        std::cerr << " startNode="
                  << missingEndVertexEdge->startVertexNodeIndex
                  << " expectedStart=" << root.vertex0
                  << " endNode="
                  << missingEndVertexEdge->endVertexNodeIndex
                  << " hasStart=" << missingEndVertexEdge->hasStart
                  << " hasEnd=" << missingEndVertexEdge->hasEnd
                  << " start=" << missingEndVertexEdge->start.x << ','
                  << missingEndVertexEdge->start.y << ','
                  << missingEndVertexEdge->start.z;
    }
    if (!missingEndVertexProjections.empty())
        std::cerr << " coverage=" << static_cast<int>(
            drw_acisProjectionCoverage(
                missingEndVertexProjections.front()));
    std::cerr << '\n';
}
t.expect(missingEndVertexPreserved,
         "parser-fed null edge ordinal-2 preserves the ordinal-1 endpoint and marks only the end unresolved");

AcisGraphFixture missingOrdinalFourFixture = matchingPartnerEdgeFixture;
const int missingOrdinalFourCoedge =
    missingOrdinalFourFixture.addNode("coedge", 4u);
DRW_AcisModel missingOrdinalFourModel;
DRW_AcisRootedProjectionReport missingOrdinalFourReport;
std::vector<DRW_AcisBodyProjection> missingOrdinalFourProjections;
const bool missingOrdinalFourParsedAndProjected = parseAndProjectAcis21800(
    missingOrdinalFourFixture, missingOrdinalFourModel,
    missingOrdinalFourProjections, missingOrdinalFourReport);
const DRW_AcisEdge* missingOrdinalFourEdge = findProjectedEdge(
    missingOrdinalFourProjections, root.edge);
t.expect(missingOrdinalFourParsedAndProjected
             && missingOrdinalFourEdge
             && missingOrdinalFourEdge->coedgeEdgeUseNodeIndices
                == std::vector<int>{root.coedge, secondCoedge,
                                    thirdCoedge, fourthCoedge}
             && !missingOrdinalFourEdge
                    ->coedgeEdgeUseIndexCoversParsedCoedges
             && missingOrdinalFourEdge
                    ->coedgeEdgeUseIndexUnclassifiedCoedgeCount == 1u
             && missingOrdinalFourEdge
                    ->firstUnclassifiedCoedgeEdgeUseNodeIndex
                == missingOrdinalFourCoedge
             && !missingOrdinalFourEdge
                    ->coedgePartnerRingMatchesEdgeUseIndex
             && drw_acisProjectionCoverage(
                    missingOrdinalFourProjections.front())
                == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
         "SAB 21800 parser-fed missing ordinal-4 coedge target prevents a complete edge-use census");

AcisGraphFixture wrongTypeOrdinalFourFixture = matchingPartnerEdgeFixture;
const int wrongTypeOrdinalFourCoedge =
    wrongTypeOrdinalFourFixture.addNode("coedge", 5u);
wrongTypeOrdinalFourFixture.link(wrongTypeOrdinalFourCoedge, 4u,
                                 root.vertex0);
DRW_AcisModel wrongTypeOrdinalFourModel;
DRW_AcisRootedProjectionReport wrongTypeOrdinalFourReport;
std::vector<DRW_AcisBodyProjection> wrongTypeOrdinalFourProjections;
const bool wrongTypeOrdinalFourParsedAndProjected = parseAndProjectAcis21800(
    wrongTypeOrdinalFourFixture, wrongTypeOrdinalFourModel,
    wrongTypeOrdinalFourProjections, wrongTypeOrdinalFourReport);
const DRW_AcisEdge* wrongTypeOrdinalFourEdge = findProjectedEdge(
    wrongTypeOrdinalFourProjections, root.edge);
t.expect(wrongTypeOrdinalFourParsedAndProjected
             && wrongTypeOrdinalFourEdge
             && wrongTypeOrdinalFourEdge->coedgeEdgeUseNodeIndices
                == std::vector<int>{root.coedge, secondCoedge,
                                    thirdCoedge, fourthCoedge}
             && !wrongTypeOrdinalFourEdge
                    ->coedgeEdgeUseIndexCoversParsedCoedges
             && wrongTypeOrdinalFourEdge
                    ->coedgeEdgeUseIndexUnclassifiedCoedgeCount == 1u
             && wrongTypeOrdinalFourEdge
                    ->firstUnclassifiedCoedgeEdgeUseNodeIndex
                == wrongTypeOrdinalFourCoedge
             && !wrongTypeOrdinalFourEdge
                    ->coedgePartnerRingMatchesEdgeUseIndex
             && drw_acisProjectionCoverage(
                    wrongTypeOrdinalFourProjections.front())
                == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
         "SAB 21800 parser-fed wrong-type ordinal-4 target prevents a complete edge-use census");

AcisGraphFixture detachedEdgeUseFixture = matchingPartnerEdgeFixture;
const int detachedEdgeUseCoedge =
    detachedEdgeUseFixture.addNode("coedge", 7u);
detachedEdgeUseFixture.link(detachedEdgeUseCoedge, 4u, root.edge);
DRW_AcisModel detachedEdgeUseModel;
DRW_AcisRootedProjectionReport detachedEdgeUseReport;
std::vector<DRW_AcisBodyProjection> detachedEdgeUseProjections;
const bool detachedEdgeUseParsedAndProjected = parseAndProjectAcis21800(
    detachedEdgeUseFixture, detachedEdgeUseModel,
    detachedEdgeUseProjections, detachedEdgeUseReport);
const DRW_AcisEdge* detachedEdgeUse = findProjectedEdge(
    detachedEdgeUseProjections, root.edge);
t.expect(detachedEdgeUseParsedAndProjected && detachedEdgeUse
             && detachedEdgeUse->coedgePartnerRingClosed
             && detachedEdgeUse->coedgeEdgeUseIndexCoversParsedCoedges
             && !detachedEdgeUse->coedgePartnerRingMatchesEdgeUseIndex
             && detachedEdgeUse->coedgeEdgeUseNodeIndices
                == std::vector<int>{root.coedge, secondCoedge,
                                    thirdCoedge, fourthCoedge,
                                    detachedEdgeUseCoedge}
             && drw_acisProjectionCoverage(
                    detachedEdgeUseProjections.front())
                == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
         "SAB 21800 parser-fed edge-use indexing exposes a detached coedge omitted from the partner ring");

AcisGraphFixture missingEdgeCoedgeBacklink = complexFixture;
missingEdgeCoedgeBacklink.link(root.coedge, 4u, -1);
const std::vector<std::uint8_t> missingEdgeCoedgeBacklinkBytes =
    sab21800FromGraph(missingEdgeCoedgeBacklink.data);
DRW_SabData missingEdgeCoedgeBacklinkSab;
const bool missingEdgeCoedgeBacklinkParsed =
    !missingEdgeCoedgeBacklinkBytes.empty()
    && drw_parseSab(missingEdgeCoedgeBacklinkBytes.data(),
                    missingEdgeCoedgeBacklinkBytes.size(),
                    missingEdgeCoedgeBacklinkSab);
const DRW_AcisModel missingEdgeCoedgeBacklinkModel =
    drw_buildAcisModel(missingEdgeCoedgeBacklinkSab);
std::vector<DRW_AcisBodyProjection> missingEdgeCoedgeBacklinkProjections;
DRW_AcisRootedProjectionReport missingEdgeCoedgeBacklinkReport;
const bool missingEdgeCoedgeBacklinkProjected =
    drw_extractAcisBodyWireframes(
        missingEdgeCoedgeBacklinkModel,
        missingEdgeCoedgeBacklinkProjections,
        missingEdgeCoedgeBacklinkReport);
bool missingEdgeCoedgeBacklinkObserved = false;
if (missingEdgeCoedgeBacklinkProjections.size() == 1u) {
    const DRW_AcisBrep& wireframe =
        missingEdgeCoedgeBacklinkProjections.front().wireframe;
    const auto found = std::find_if(
        wireframe.edges.begin(), wireframe.edges.end(),
        [root](const DRW_AcisEdge& edge) {
            return edge.nodeIndex == root.edge;
        });
    missingEdgeCoedgeBacklinkObserved =
        found != wireframe.edges.end()
        && found->coedgeNodeIndex == root.coedge
        && !found->hasReciprocalCoedgeLink
        && drw_acisProjectionCoverage(
               missingEdgeCoedgeBacklinkProjections.front())
            == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps;
}
t.expect(missingEdgeCoedgeBacklinkParsed
             && missingEdgeCoedgeBacklinkProjected
             && missingEdgeCoedgeBacklinkObserved,
         "SAB 21800 parser-fed missing coedge back-link remains a known projection gap");
}

void testAcisMissingFaceAndEndpointCases(
        TestContext& t, const AcisRootedBodyProjectionContext& context) {
    const AcisGraphFixture& complexFixture = context.fixture;
    const SyntheticAcisBody& root = context.root;
AcisGraphFixture missingFaceShellFixture = complexFixture;
missingFaceShellFixture.link(root.face, 3u, -1);
const std::vector<std::uint8_t> missingFaceShellBytes =
    sab21800FromGraph(missingFaceShellFixture.data);
DRW_SabData missingFaceShellSab;
DRW_AcisModel missingFaceShellModel;
DRW_SabParseOutcome missingFaceShellBuildOutcome;
DRW_AcisRootedProjectionReport missingFaceShellReport;
std::vector<DRW_AcisBodyProjection> missingFaceShellProjections;
const bool missingFaceShellParsed = !missingFaceShellBytes.empty()
    && drw_parseSab(missingFaceShellBytes.data(),
                    missingFaceShellBytes.size(), missingFaceShellSab)
    && drw_buildAcisModelWithLimits(
        missingFaceShellSab, missingFaceShellModel,
        missingFaceShellBuildOutcome, DRW_SabParseLimits());
const bool missingFaceShellProjected = missingFaceShellParsed
    && drw_extractAcisBodyWireframes(
        missingFaceShellModel, missingFaceShellProjections,
        missingFaceShellReport);
const bool missingFaceShellObserved = missingFaceShellProjected
    && missingFaceShellProjections.size() == 1u
    && missingFaceShellProjections.front().wireframe.faces.size() == 1u
    && missingFaceShellProjections.front().wireframe.faces.front()
            .shellNodeIndex == -1
    && drw_acisProjectionCoverage(missingFaceShellProjections.front())
        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps;
t.expect(missingFaceShellObserved,
         "ACIS parser-fed rooted projection retains a missing face-shell association as a known gap");
AcisGraphFixture missingFaceSurfaceFixture = complexFixture;
missingFaceSurfaceFixture.link(root.face, 5u, -1);
const std::vector<std::uint8_t> missingFaceSurfaceBytes =
    sab21800FromGraph(missingFaceSurfaceFixture.data);
DRW_SabData missingFaceSurfaceSab;
DRW_AcisModel missingFaceSurfaceModel;
DRW_SabParseOutcome missingFaceSurfaceBuildOutcome;
DRW_AcisRootedProjectionReport missingFaceSurfaceReport;
std::vector<DRW_AcisBodyProjection> missingFaceSurfaceProjections;
const bool missingFaceSurfaceParsed = !missingFaceSurfaceBytes.empty()
    && drw_parseSab(missingFaceSurfaceBytes.data(),
                    missingFaceSurfaceBytes.size(), missingFaceSurfaceSab)
    && drw_buildAcisModelWithLimits(
        missingFaceSurfaceSab, missingFaceSurfaceModel,
        missingFaceSurfaceBuildOutcome, DRW_SabParseLimits());
const bool missingFaceSurfaceProjected = missingFaceSurfaceParsed
    && drw_extractAcisBodyWireframes(
        missingFaceSurfaceModel, missingFaceSurfaceProjections,
        missingFaceSurfaceReport);
const bool missingFaceSurfaceObserved = missingFaceSurfaceProjected
    && missingFaceSurfaceProjections.size() == 1u
    && missingFaceSurfaceProjections.front().wireframe.faces.size() == 1u
    && missingFaceSurfaceProjections.front().wireframe.faces.front()
            .surfaceNodeIndex == -1
    && drw_acisProjectionCoverage(missingFaceSurfaceProjections.front())
        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps;
t.expect(missingFaceSurfaceObserved,
         "ACIS parser-fed rooted projection preserves a missing exact face-surface slot as a known gap");
AcisGraphFixture missingEdgeEndpointFixture = complexFixture;
missingEdgeEndpointFixture.link(root.edge, 1u, -1);
const std::vector<std::uint8_t> missingEdgeEndpointBytes =
    sab21800FromGraph(missingEdgeEndpointFixture.data);
DRW_SabData missingEdgeEndpointSab;
DRW_AcisModel missingEdgeEndpointModel;
DRW_SabParseOutcome missingEdgeEndpointBuildOutcome;
DRW_AcisRootedProjectionReport missingEdgeEndpointReport;
std::vector<DRW_AcisBodyProjection> missingEdgeEndpointProjections;
const bool missingEdgeEndpointParsed = !missingEdgeEndpointBytes.empty()
    && drw_parseSab(missingEdgeEndpointBytes.data(),
                    missingEdgeEndpointBytes.size(),
                    missingEdgeEndpointSab)
    && drw_buildAcisModelWithLimits(
        missingEdgeEndpointSab, missingEdgeEndpointModel,
        missingEdgeEndpointBuildOutcome, DRW_SabParseLimits());
const bool missingEdgeEndpointProjected = missingEdgeEndpointParsed
    && drw_extractAcisBodyWireframes(
        missingEdgeEndpointModel, missingEdgeEndpointProjections,
        missingEdgeEndpointReport);
const bool missingEdgeEndpointObserved = missingEdgeEndpointProjected
    && missingEdgeEndpointProjections.size() == 1u
    && missingEdgeEndpointProjections.front().wireframe.faces.size() == 1u
    && missingEdgeEndpointProjections.front().wireframe.faces.front()
            .loops.size() == 2u
    && missingEdgeEndpointProjections.front().wireframe.faces.front()
            .loops[1u].coedgeEdgeStartVertexNodeIndices
        == std::vector<int>{-1, root.vertex0, -1}
    && missingEdgeEndpointProjections.front().wireframe.faces.front()
            .loops[1u].coedgeEdgeEndVertexNodeIndices
        == std::vector<int>{root.vertex1, root.vertex1, root.vertex1}
    && missingEdgeEndpointProjections.front().wireframe.faces.front()
            .loops[1u].coedgeOrientedStartVertexNodeIndices
        == std::vector<int>{root.vertex1, root.vertex1, -1}
    && missingEdgeEndpointProjections.front().wireframe.faces.front()
            .loops[1u].coedgeOrientedEndVertexNodeIndices
        == std::vector<int>{-1, root.vertex0, root.vertex1}
    && !missingEdgeEndpointProjections.front().wireframe.faces.front()
            .loops[1u].hasCoedgeEndpointChainObservation
    && drw_acisProjectionCoverage(
           missingEdgeEndpointProjections.front())
        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps;
t.expect(missingEdgeEndpointObserved,
         "ACIS parser-fed face-loop projection preserves an unresolved edge endpoint as a known gap");
}

void testAcisRootedBodyProjectionCoedgeCases(TestContext& t, const AcisRootedBodyProjectionContext& context) {
    const AcisGraphFixture& complexFixture = context.fixture;
    const SyntheticAcisBody& root = context.root;
    const int secondCoedge = context.secondCoedge;
    const int thirdCoedge = context.thirdCoedge;
    const int fourthCoedge = context.fourthCoedge;
    const int secondEdge = context.secondEdge;
testAcisEdgeUseIndexCases(t, context);
testAcisMissingFaceAndEndpointCases(t, context);
AcisGraphFixture missingCoedgePreviousFixture = complexFixture;
missingCoedgePreviousFixture.link(root.coedge, 2u, -1);
const std::vector<std::uint8_t> missingCoedgePreviousBytes =
    sab21800FromGraph(missingCoedgePreviousFixture.data);
DRW_SabData missingCoedgePreviousSab;
DRW_AcisModel missingCoedgePreviousModel;
DRW_SabParseOutcome missingCoedgePreviousBuildOutcome;
DRW_AcisRootedProjectionReport missingCoedgePreviousReport;
std::vector<DRW_AcisBodyProjection> missingCoedgePreviousProjections;
const bool missingCoedgePreviousParsed =
    !missingCoedgePreviousBytes.empty()
    && drw_parseSab(missingCoedgePreviousBytes.data(),
                    missingCoedgePreviousBytes.size(),
                    missingCoedgePreviousSab)
    && drw_buildAcisModelWithLimits(
        missingCoedgePreviousSab, missingCoedgePreviousModel,
        missingCoedgePreviousBuildOutcome, DRW_SabParseLimits());
const bool missingCoedgePreviousProjected = missingCoedgePreviousParsed
    && drw_extractAcisBodyWireframes(
        missingCoedgePreviousModel, missingCoedgePreviousProjections,
        missingCoedgePreviousReport);
const bool missingCoedgePreviousObserved = missingCoedgePreviousProjected
    && missingCoedgePreviousProjections.size() == 1u
    && missingCoedgePreviousProjections.front().wireframe.faces.size() == 1u
    && missingCoedgePreviousProjections.front().wireframe.faces.front()
            .loops[1u].coedgePreviousNodeIndices
        == std::vector<int>{-1, root.coedge, thirdCoedge}
    && drw_acisProjectionCoverage(
           missingCoedgePreviousProjections.front())
        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps;
t.expect(missingCoedgePreviousObserved,
         "ACIS parser-fed projection preserves a null previous-link slot as an aligned known gap");

AcisGraphFixture missingCoedgePartnerFixture = complexFixture;
missingCoedgePartnerFixture.link(thirdCoedge, 3u, -1);
const std::vector<std::uint8_t> missingCoedgePartnerBytes =
    sab21800FromGraph(missingCoedgePartnerFixture.data);
DRW_SabData missingCoedgePartnerSab;
DRW_AcisModel missingCoedgePartnerModel;
DRW_SabParseOutcome missingCoedgePartnerBuildOutcome;
DRW_AcisRootedProjectionReport missingCoedgePartnerReport;
std::vector<DRW_AcisBodyProjection> missingCoedgePartnerProjections;
const bool missingCoedgePartnerParsed =
    !missingCoedgePartnerBytes.empty()
    && drw_parseSab(missingCoedgePartnerBytes.data(),
                    missingCoedgePartnerBytes.size(),
                    missingCoedgePartnerSab)
    && drw_buildAcisModelWithLimits(
        missingCoedgePartnerSab, missingCoedgePartnerModel,
        missingCoedgePartnerBuildOutcome, DRW_SabParseLimits());
const bool missingCoedgePartnerProjected = missingCoedgePartnerParsed
    && drw_extractAcisBodyWireframes(
        missingCoedgePartnerModel, missingCoedgePartnerProjections,
        missingCoedgePartnerReport);
const bool missingCoedgePartnerObserved = missingCoedgePartnerProjected
    && missingCoedgePartnerProjections.size() == 1u
    && missingCoedgePartnerProjections.front().wireframe.faces.size() == 1u
    && missingCoedgePartnerProjections.front().wireframe.faces.front()
            .loops[1u].coedgePartnerNodeIndices
        == std::vector<int>{secondCoedge, -1, root.coedge}
    && !missingCoedgePartnerProjections.front().wireframe.edges.empty()
    && missingCoedgePartnerProjections.front().wireframe.edges.front()
            .coedgePartnerRingNodeIndices
        == std::vector<int>{root.coedge, secondCoedge, thirdCoedge}
    && missingCoedgePartnerProjections.front().wireframe.edges.front()
            .coedgePartnerRingNextNodeIndices
        == std::vector<int>{secondCoedge, thirdCoedge, -1}
    && !missingCoedgePartnerProjections.front().wireframe.edges.front()
            .coedgePartnerRingClosed
    && drw_acisProjectionCoverage(
           missingCoedgePartnerProjections.front())
        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps;
t.expect(missingCoedgePartnerObserved,
         "ACIS parser-fed projection preserves the exact open partner walk as a known gap");

AcisGraphFixture partnerCycleEntersOtherCoedgeFixture = complexFixture;
partnerCycleEntersOtherCoedgeFixture.link(secondCoedge, 3u, root.coedge);
const std::vector<std::uint8_t> partnerCycleEntersOtherCoedgeBytes =
    sab21800FromGraph(partnerCycleEntersOtherCoedgeFixture.data);
DRW_SabData partnerCycleEntersOtherCoedgeSab;
DRW_AcisModel partnerCycleEntersOtherCoedgeModel;
DRW_SabParseOutcome partnerCycleEntersOtherCoedgeBuildOutcome;
DRW_AcisRootedProjectionReport partnerCycleEntersOtherCoedgeReport;
std::vector<DRW_AcisBodyProjection>
    partnerCycleEntersOtherCoedgeProjections;
const bool partnerCycleEntersOtherCoedgeProjected =
    !partnerCycleEntersOtherCoedgeBytes.empty()
    && drw_parseSab(partnerCycleEntersOtherCoedgeBytes.data(),
                    partnerCycleEntersOtherCoedgeBytes.size(),
                    partnerCycleEntersOtherCoedgeSab)
    && drw_buildAcisModelWithLimits(
        partnerCycleEntersOtherCoedgeSab,
        partnerCycleEntersOtherCoedgeModel,
        partnerCycleEntersOtherCoedgeBuildOutcome,
        DRW_SabParseLimits())
    && drw_extractAcisBodyWireframes(
        partnerCycleEntersOtherCoedgeModel,
        partnerCycleEntersOtherCoedgeProjections,
        partnerCycleEntersOtherCoedgeReport);
const DRW_AcisEdge* partnerCycleRootEdge = nullptr;
const DRW_AcisEdge* partnerCycleSecondEdge = nullptr;
if (partnerCycleEntersOtherCoedgeProjected
    && partnerCycleEntersOtherCoedgeProjections.size() == 1u) {
    const auto& edges = partnerCycleEntersOtherCoedgeProjections.front()
                            .wireframe.edges;
    const auto findEdge = [&edges](int nodeIndex) {
        return std::find_if(
            edges.begin(), edges.end(), [nodeIndex](const DRW_AcisEdge& edge) {
                return edge.nodeIndex == nodeIndex;
            });
    };
    const auto rootFound = findEdge(root.edge);
    const auto secondFound = findEdge(secondEdge);
    if (rootFound != edges.end())
        partnerCycleRootEdge = &*rootFound;
    if (secondFound != edges.end())
        partnerCycleSecondEdge = &*secondFound;
}
t.expect(partnerCycleEntersOtherCoedgeProjected
             && partnerCycleRootEdge
             && partnerCycleRootEdge->coedgePartnerRingClosed
             && partnerCycleRootEdge->coedgePartnerRingNodeIndices
                == std::vector<int>{root.coedge, secondCoedge}
             && partnerCycleRootEdge->coedgePartnerRingNextNodeIndices
                == std::vector<int>{secondCoedge, root.coedge}
             && partnerCycleSecondEdge
             && !partnerCycleSecondEdge->coedgePartnerRingClosed
             && partnerCycleSecondEdge->coedgePartnerRingNodeIndices
                == std::vector<int>{thirdCoedge, fourthCoedge, root.coedge,
                                    secondCoedge}
             && partnerCycleSecondEdge->coedgePartnerRingNextNodeIndices
                == std::vector<int>{fourthCoedge, root.coedge,
                                    secondCoedge, root.coedge}
             && drw_acisProjectionCoverage(
                    partnerCycleEntersOtherCoedgeProjections.front())
                == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
         "ACIS parser-fed partner walk distinguishes a cycle returning to its own root from one entering another coedge");

AcisGraphFixture wrongTypeCoedgePartnerFixture = complexFixture;
wrongTypeCoedgePartnerFixture.link(thirdCoedge, 3u, root.edge);
const std::vector<std::uint8_t> wrongTypeCoedgePartnerBytes =
    sab21800FromGraph(wrongTypeCoedgePartnerFixture.data);
DRW_SabData wrongTypeCoedgePartnerSab;
DRW_AcisModel wrongTypeCoedgePartnerModel;
DRW_SabParseOutcome wrongTypeCoedgePartnerBuildOutcome;
DRW_AcisRootedProjectionReport wrongTypeCoedgePartnerReport;
std::vector<DRW_AcisBodyProjection> wrongTypeCoedgePartnerProjections;
const bool wrongTypeCoedgePartnerParsed =
    !wrongTypeCoedgePartnerBytes.empty()
    && drw_parseSab(wrongTypeCoedgePartnerBytes.data(),
                    wrongTypeCoedgePartnerBytes.size(),
                    wrongTypeCoedgePartnerSab)
    && drw_buildAcisModelWithLimits(
        wrongTypeCoedgePartnerSab, wrongTypeCoedgePartnerModel,
        wrongTypeCoedgePartnerBuildOutcome, DRW_SabParseLimits());
const bool wrongTypeCoedgePartnerProjected = wrongTypeCoedgePartnerParsed
    && drw_extractAcisBodyWireframes(
        wrongTypeCoedgePartnerModel, wrongTypeCoedgePartnerProjections,
        wrongTypeCoedgePartnerReport);
t.expect(wrongTypeCoedgePartnerParsed,
         "ACIS wrong-type partner SAB parses and builds a graph");
t.expect(!wrongTypeCoedgePartnerProjected
             && wrongTypeCoedgePartnerProjections.empty()
             && wrongTypeCoedgePartnerReport.failure
                    == DRW_AcisProjectionFailure::InvalidReference
             && wrongTypeCoedgePartnerReport.failedNodeIndex == thirdCoedge
             && wrongTypeCoedgePartnerReport.failedPointerOrdinal == 3u,
         "ACIS rooted projection refuses a wrong-type partner reference transactionally at its exact pointer slot");

AcisGraphFixture interruptedCoedgeRingFixture = complexFixture;
interruptedCoedgeRingFixture.link(root.coedge, 1u, -1);
const std::vector<std::uint8_t> interruptedCoedgeRingBytes =
    sab21800FromGraph(interruptedCoedgeRingFixture.data);
DRW_SabData interruptedCoedgeRingSab;
DRW_AcisModel interruptedCoedgeRingModel;
DRW_SabParseOutcome interruptedCoedgeRingBuildOutcome;
DRW_AcisRootedProjectionReport interruptedCoedgeRingReport;
std::vector<DRW_AcisBodyProjection> interruptedCoedgeRingProjections;
const bool interruptedCoedgeRingSabParsed =
    !interruptedCoedgeRingBytes.empty()
    && drw_parseSab(interruptedCoedgeRingBytes.data(),
                    interruptedCoedgeRingBytes.size(),
                    interruptedCoedgeRingSab);
t.expect(interruptedCoedgeRingSabParsed,
         "ACIS incomplete coedge ring generated SAB parses");
const bool interruptedCoedgeRingModelBuilt = interruptedCoedgeRingSabParsed
    && drw_buildAcisModelWithLimits(
        interruptedCoedgeRingSab, interruptedCoedgeRingModel,
        interruptedCoedgeRingBuildOutcome, DRW_SabParseLimits());
t.expect(interruptedCoedgeRingModelBuilt
             && static_cast<std::size_t>(root.coedge)
                    < interruptedCoedgeRingModel.nodes.size()
             && interruptedCoedgeRingModel.nodes[
                    static_cast<std::size_t>(root.coedge)].refs.size() > 3u
             && interruptedCoedgeRingModel.nodes[
                    static_cast<std::size_t>(root.coedge)].refs[1] == -1,
         "ACIS incomplete coedge ring preserves a null exact next pointer through model building");
const bool interruptedCoedgeRingProjected = interruptedCoedgeRingModelBuilt
    && drw_extractAcisBodyWireframes(
        interruptedCoedgeRingModel, interruptedCoedgeRingProjections,
        interruptedCoedgeRingReport);
t.expect(interruptedCoedgeRingProjected,
         "ACIS incomplete coedge ring remains a reportable rooted projection");
const DRW_AcisFaceLoop* interruptedCoedgeRingLoop = nullptr;
if (interruptedCoedgeRingProjected
    && interruptedCoedgeRingProjections.size() == 1u
    && !interruptedCoedgeRingProjections.front().wireframe.faces.empty()
    && interruptedCoedgeRingProjections.front().wireframe.faces.front()
            .loops.size() > 1u) {
    interruptedCoedgeRingLoop =
        &interruptedCoedgeRingProjections.front().wireframe.faces.front()
             .loops[1u];
}
const bool interruptedCoedgeRingObserved =
    interruptedCoedgeRingLoop
    && interruptedCoedgeRingLoop->coedgeNodeIndices
        == std::vector<int>{root.coedge}
    && interruptedCoedgeRingLoop->coedgeNextNodeIndices
        == std::vector<int>{-1}
    && interruptedCoedgeRingLoop->hasCoedgeRingClosure
    && !interruptedCoedgeRingLoop->coedgeRingClosed
    && !interruptedCoedgeRingLoop->coedgeLinksReciprocal
    && drw_acisProjectionCoverage(
           interruptedCoedgeRingProjections.front())
        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps;
t.expect(interruptedCoedgeRingObserved,
         "ACIS 21800 loop traversal does not borrow previous/partner links when next is null");

AcisGraphFixture openCoedgeChainFixture = complexFixture;
openCoedgeChainFixture.link(root.coedge, 2u, -1);
openCoedgeChainFixture.link(fourthCoedge, 1u, -1);
const std::vector<std::uint8_t> openCoedgeChainBytes =
    sab21800FromGraph(openCoedgeChainFixture.data);
DRW_SabData openCoedgeChainSab;
DRW_AcisModel openCoedgeChainModel;
DRW_SabParseOutcome openCoedgeChainBuildOutcome;
DRW_AcisRootedProjectionReport openCoedgeChainReport;
std::vector<DRW_AcisBodyProjection> openCoedgeChainProjections;
const bool openCoedgeChainProjected = !openCoedgeChainBytes.empty()
    && drw_parseSab(openCoedgeChainBytes.data(),
                    openCoedgeChainBytes.size(), openCoedgeChainSab)
    && drw_buildAcisModelWithLimits(
        openCoedgeChainSab, openCoedgeChainModel,
        openCoedgeChainBuildOutcome, DRW_SabParseLimits())
    && drw_extractAcisBodyWireframes(
        openCoedgeChainModel, openCoedgeChainProjections,
        openCoedgeChainReport);
const DRW_AcisFaceLoop* openCoedgeLoop = nullptr;
if (openCoedgeChainProjected
    && openCoedgeChainProjections.size() == 1u
    && !openCoedgeChainProjections.front().wireframe.faces.empty()) {
    const auto& loops =
        openCoedgeChainProjections.front().wireframe.faces.front().loops;
    const auto found = std::find_if(
        loops.begin(), loops.end(), [root](const DRW_AcisFaceLoop& loop) {
            return loop.nodeIndex == root.loop;
        });
    if (found != loops.end())
        openCoedgeLoop = &*found;
}
t.expect(openCoedgeLoop
             && openCoedgeLoop->coedgeNodeIndices
                == std::vector<int>{root.coedge, thirdCoedge, fourthCoedge}
             && openCoedgeLoop->coedgeNextNodeIndices
                == std::vector<int>{thirdCoedge, fourthCoedge, -1}
             && openCoedgeLoop->coedgePreviousNodeIndices
                == std::vector<int>{-1, root.coedge, thirdCoedge}
             && openCoedgeLoop->hasCoedgeRingClosure
             && !openCoedgeLoop->coedgeRingClosed
             && openCoedgeLoop->coedgeRingOpen
             && openCoedgeLoop->coedgeLinksReciprocal,
         "ACIS 21800 parser-fed loop distinguishes a reciprocal open chain from an incomplete ring");

AcisGraphFixture closedNonReciprocalFixture = complexFixture;
closedNonReciprocalFixture.link(thirdCoedge, 2u, thirdCoedge);
const std::vector<std::uint8_t> closedNonReciprocalBytes =
    sab21800FromGraph(closedNonReciprocalFixture.data);
DRW_SabData closedNonReciprocalSab;
DRW_AcisModel closedNonReciprocalModel;
DRW_SabParseOutcome closedNonReciprocalBuildOutcome;
DRW_AcisRootedProjectionReport closedNonReciprocalReport;
std::vector<DRW_AcisBodyProjection> closedNonReciprocalProjections;
const bool closedNonReciprocalProjected = !closedNonReciprocalBytes.empty()
    && drw_parseSab(closedNonReciprocalBytes.data(),
                    closedNonReciprocalBytes.size(),
                    closedNonReciprocalSab)
    && drw_buildAcisModelWithLimits(
        closedNonReciprocalSab, closedNonReciprocalModel,
        closedNonReciprocalBuildOutcome, DRW_SabParseLimits())
    && drw_extractAcisBodyWireframes(
        closedNonReciprocalModel, closedNonReciprocalProjections,
        closedNonReciprocalReport);
const DRW_AcisFaceLoop* closedNonReciprocalLoop = nullptr;
if (closedNonReciprocalProjected
    && closedNonReciprocalProjections.size() == 1u
    && !closedNonReciprocalProjections.front().wireframe.faces.empty()) {
    const auto& loops = closedNonReciprocalProjections.front()
                            .wireframe.faces.front().loops;
    const auto found = std::find_if(
        loops.begin(), loops.end(), [root](const DRW_AcisFaceLoop& loop) {
            return loop.nodeIndex == root.loop;
        });
    if (found != loops.end())
        closedNonReciprocalLoop = &*found;
}
t.expect(closedNonReciprocalLoop
             && closedNonReciprocalLoop->coedgeRingClosed
             && !closedNonReciprocalLoop->coedgeLinksReciprocal
             && drw_acisProjectionCoverage(
                    closedNonReciprocalProjections.front())
                == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
         "SAB 21800 parser-fed closed ring with a mismatched previous link remains a known gap");
}

void testAcisRootedBodyProjectionSabParseCases(TestContext& t, AcisRootedBodyProjectionContext& context,
    const DRW_AcisRootedProjectionReport& complexReport,
    const std::vector<DRW_AcisBodyProjection>& complexProjections) {
    std::vector<std::uint8_t>& complexSabBytes = context.complexSabBytes;
    DRW_AcisModel& parsedComplexModel = context.parsedComplexModel;
    bool& parsedComplexProjected = context.parsedComplexProjected;
    const AcisGraphFixture& complexFixture = context.fixture;
    const int secondEdge = context.secondEdge;
    const int unsupportedCurve = context.unsupportedCurve;
DRW_SabData parsedComplexSab;
const bool complexSabParsed = !complexSabBytes.empty()
    && drw_parseSab(complexSabBytes.data(), complexSabBytes.size(),
                    parsedComplexSab);
DRW_SabData countedComplexSab;
DRW_SabParseOutcome complexParseBaseline;
const bool complexParseBaselineValid = !complexSabBytes.empty()
    && drw_parseSabWithOutcome(
        complexSabBytes.data(), complexSabBytes.size(),
        countedComplexSab, complexParseBaseline)
    && complexParseBaseline.complete;
DRW_SabParseLimits exactComplexParseLimits;
exactComplexParseLimits.maxInputBytes = complexSabBytes.size();
exactComplexParseLimits.maxRecords =
    complexParseBaseline.recordsProcessed;
exactComplexParseLimits.maxTags = complexParseBaseline.tagsProcessed;
exactComplexParseLimits.maxCumulativeStringBytes =
    complexParseBaseline.stringBytesAccounted;
exactComplexParseLimits.maxTokenCapacityItems =
    complexParseBaseline.tokenCapacityItemsAccounted;
exactComplexParseLimits.maxTypePartCapacityItems =
    complexParseBaseline.typePartCapacityPeakItems;
DRW_SabData exactComplexParseSab;
DRW_SabParseOutcome exactComplexParseOutcome;
const bool exactComplexParseValid = complexParseBaselineValid
    && drw_parseSabWithLimits(
        complexSabBytes.data(), complexSabBytes.size(),
        exactComplexParseSab, exactComplexParseOutcome,
        exactComplexParseLimits);
t.expect(complexParseBaselineValid && exactComplexParseValid
             && exactComplexParseOutcome.complete
             && exactComplexParseOutcome.recordsProcessed
                    == exactComplexParseLimits.maxRecords
             && exactComplexParseOutcome.tagsProcessed
                    == exactComplexParseLimits.maxTags
             && exactComplexParseOutcome.stringBytesAccounted
                    == exactComplexParseLimits.maxCumulativeStringBytes
             && exactComplexParseOutcome.tokenCapacityItemsAccounted
                    == exactComplexParseLimits.maxTokenCapacityItems
             && exactComplexParseOutcome.typePartCapacityPeakItems
                    == exactComplexParseLimits.maxTypePartCapacityItems,
         "generated complex SAB graph parses at exact input and resource budgets");

DRW_SabParseLimits oneUnderComplexTagLimit = exactComplexParseLimits;
oneUnderComplexTagLimit.maxTags =
    complexParseBaseline.tagsProcessed > 0u
        ? complexParseBaseline.tagsProcessed - 1u : 0u;
DRW_SabData rejectedComplexParseSab;
rejectedComplexParseSab.header.signature = "STALE";
rejectedComplexParseSab.records.push_back(acisRecord("stale", {}));
DRW_SabParseOutcome oneUnderComplexTagOutcome;
const bool oneUnderComplexTagAccepted = drw_parseSabWithLimits(
    complexSabBytes.data(), complexSabBytes.size(),
    rejectedComplexParseSab, oneUnderComplexTagOutcome,
    oneUnderComplexTagLimit);
t.expect(complexParseBaselineValid && !oneUnderComplexTagAccepted
             && rejectedComplexParseSab.records.empty()
             && rejectedComplexParseSab.header.signature.empty()
             && oneUnderComplexTagOutcome.resourceLimitExceeded
             && oneUnderComplexTagOutcome.tagsProcessed
                    == oneUnderComplexTagLimit.maxTags,
         "generated complex SAB graph clears output one tag below its exact parser budget");

parsedComplexModel = drw_buildAcisModel(parsedComplexSab);
std::vector<DRW_AcisBodyProjection> parsedComplexProjections;
DRW_AcisRootedProjectionReport parsedComplexReport;
parsedComplexProjected = drw_extractAcisBodyWireframes(
    parsedComplexModel, parsedComplexProjections, parsedComplexReport);
bool sharedHeadersMatch = complexSabParsed
    && parsedComplexSab.records.size()
        == complexFixture.data.records.size() + 1u;
for (std::size_t index = 0;
     sharedHeadersMatch && index < complexFixture.data.records.size();
     ++index) {
    const DRW_SabRecord& record = parsedComplexSab.records[index];
    sharedHeadersMatch = record.tokens.size() >= 3u
        && record.tokens[0].tag == DRW_SabTag::EntityType
        && record.tokens[0].sval == record.type
        && record.tokens[1].tag == DRW_SabTag::Pointer
        && record.tokens[1].ival == -1
        && record.tokens[2].tag == DRW_SabTag::Int
        && record.tokens[2].ival == static_cast<long long>(index + 1u);
}
const DRW_AcisModel expectedComplexModel =
    drw_buildAcisModel(complexFixture.data);
bool semanticReferenceRowsMatch = parsedComplexModel.nodes.size()
        == expectedComplexModel.nodes.size() + 1u
    && parsedComplexModel.nodes.back().type == "End-of-ASM-data";
for (std::size_t index = 0;
     semanticReferenceRowsMatch && index < expectedComplexModel.nodes.size();
     ++index) {
    const bool rowMatches =
        parsedComplexModel.nodes[index].record.type
            == expectedComplexModel.nodes[index].record.type
        && parsedComplexModel.nodes[index].refs
            == expectedComplexModel.nodes[index].refs;
    semanticReferenceRowsMatch = rowMatches;
    if (!rowMatches) {
        t.expect(false,
                 "generated complex SAB reference row matches source node "
                     + std::to_string(index));
    }
}
bool wireProjectionMatches = complexProjections.size() == 1u
    && parsedComplexProjections.size() == 1u
    && parsedComplexReport.bodyCount == complexReport.bodyCount
    && parsedComplexReport.verticesOutsideBodyRoots
        == complexReport.verticesOutsideBodyRoots
    && parsedComplexReport.edgesOutsideBodyRoots
        == complexReport.edgesOutsideBodyRoots
    && parsedComplexReport.facesOutsideBodyRoots
        == complexReport.facesOutsideBodyRoots;
testAcisRootedComplexSabProjection(t, wireProjectionMatches, parsedComplexProjections, complexProjections);
t.expect(complexSabParsed,
         "generated complex SAB graph parses as a complete 21800 stream");
t.expect(sharedHeadersMatch,
         "generated complex SAB graph preserves each shared record header");
t.expect(parsedComplexModel.nodes.size()
                == complexFixture.data.records.size() + 1u
             && semanticReferenceRowsMatch,
         "generated complex SAB graph preserves semantic pointer rows and its explicit terminal node");
t.expect(parsedComplexProjected
             && parsedComplexReport.bodyCount == complexReport.bodyCount
             && parsedComplexProjections.size() == complexProjections.size(),
         "parsed complex SAB graph reaches the same body projection outcome");
const DRW_AcisEdge* parsedUnsupportedCurveEdge = findProjectedEdge(
    parsedComplexProjections, secondEdge);
t.expect(parsedComplexProjected && parsedUnsupportedCurveEdge
             && parsedUnsupportedCurveEdge->curveNodeIndex
                == unsupportedCurve
             && !parsedUnsupportedCurveEdge->hasCurve,
         "parser-fed SAB 21800 retains the exact source identity of an unsupported edge curve without claiming curve support");
t.expect(wireProjectionMatches,
         "SAB 21800 parser preserves multi-lump, ordered-loop, cyclic, and unsupported rooted graph structure");
std::size_t unsupportedCurveOutgoingLinkCount = 0u;
bool unsupportedCurveNullSlotRetained = false;
if (parsedComplexProjections.size() == 1u) {
    for (const DRW_AcisBodyGraphLink& link :
         parsedComplexProjections.front().graphLinks) {
        if (link.sourceNodeIndex != unsupportedCurve)
            continue;
        ++unsupportedCurveOutgoingLinkCount;
        unsupportedCurveNullSlotRetained =
            unsupportedCurveNullSlotRetained
            || (link.pointerOrdinal == 0u
                && link.targetNodeIndex == -1);
    }
}
t.expect(parsedComplexProjected
             && unsupportedCurveOutgoingLinkCount == 1u
             && unsupportedCurveNullSlotRetained,
         "SAB 21800 parser-fed unsupported parabola curve retains its outgoing null pointer row");

}

void testAcisRootedBodyProjectionUnsupportedCurveCases(TestContext& t, AcisRootedBodyProjectionContext& context) {
    AcisGraphFixture& orderedUnsupportedCurveFixture = context.orderedUnsupportedCurveFixture;
    int& orderedUnsupportedCurve = context.orderedUnsupportedCurve;
    DRW_AcisModel& orderedUnsupportedCurveModel = context.orderedUnsupportedCurveModel;
    AcisGraphFixture& sharedUnsupportedAcrossBodiesFixture = context.sharedUnsupportedAcrossBodiesFixture;
    int& sharedUnsupportedCurve = context.sharedUnsupportedCurve;
    DRW_AcisModel& sharedUnsupportedAcrossBodiesModel = context.sharedUnsupportedAcrossBodiesModel;
    const AcisGraphFixture& complexFixture = context.fixture;
    const int unsupportedCurve = context.unsupportedCurve;
orderedUnsupportedCurveFixture = AcisGraphFixture();
const SyntheticAcisBody orderedUnsupportedCurveBody =
    addSyntheticAcisBody(orderedUnsupportedCurveFixture, 23.0);
const int rawOnlyPoint = orderedUnsupportedCurveFixture.addNode(
    "point", 1u, {acisLocation(91.0, 92.0, 93.0)});
orderedUnsupportedCurve =
    orderedUnsupportedCurveFixture.addNode("parabola-curve", 3u);
orderedUnsupportedCurveFixture.link(
    orderedUnsupportedCurveBody.edge, 4u, orderedUnsupportedCurve);
orderedUnsupportedCurveFixture.link(
    orderedUnsupportedCurve, 1u, rawOnlyPoint);
orderedUnsupportedCurveFixture.link(
    orderedUnsupportedCurve, 2u, rawOnlyPoint);
const std::vector<std::uint8_t> orderedUnsupportedCurveBytes =
    sab21800FromGraph(orderedUnsupportedCurveFixture.data);
DRW_SabData parsedOrderedUnsupportedCurve;
const bool orderedUnsupportedCurveParsed =
    !orderedUnsupportedCurveBytes.empty()
    && drw_parseSab(orderedUnsupportedCurveBytes.data(),
                    orderedUnsupportedCurveBytes.size(),
                    parsedOrderedUnsupportedCurve);
orderedUnsupportedCurveModel =
    drw_buildAcisModel(parsedOrderedUnsupportedCurve);
std::vector<DRW_AcisBodyProjection> orderedUnsupportedCurveProjections;
DRW_AcisRootedProjectionReport orderedUnsupportedCurveReport;
const bool orderedUnsupportedCurveProjected =
    drw_extractAcisBodyWireframes(
        orderedUnsupportedCurveModel,
        orderedUnsupportedCurveProjections,
        orderedUnsupportedCurveReport);
std::vector<DRW_AcisBodyGraphLink> orderedUnsupportedCurveLinks;
bool rawOnlyPointWasNotTraversed = false;
if (orderedUnsupportedCurveProjections.size() == 1u) {
    const DRW_AcisBodyProjection& projection =
        orderedUnsupportedCurveProjections.front();
    for (const DRW_AcisBodyGraphLink& link : projection.graphLinks) {
        if (link.sourceNodeIndex == orderedUnsupportedCurve)
            orderedUnsupportedCurveLinks.push_back(link);
    }
    rawOnlyPointWasNotTraversed = std::find(
        projection.reachableNodeIndices.begin(),
        projection.reachableNodeIndices.end(), rawOnlyPoint)
        == projection.reachableNodeIndices.end();
}
const bool orderedUnsupportedCurveRowsMatch =
    orderedUnsupportedCurveLinks.size() == 3u
    && orderedUnsupportedCurveLinks[0].pointerOrdinal == 0u
    && orderedUnsupportedCurveLinks[0].targetNodeIndex == -1
    && orderedUnsupportedCurveLinks[1].pointerOrdinal == 1u
    && orderedUnsupportedCurveLinks[1].targetNodeIndex == rawOnlyPoint
    && orderedUnsupportedCurveLinks[2].pointerOrdinal == 2u
    && orderedUnsupportedCurveLinks[2].targetNodeIndex == rawOnlyPoint;
t.expect(orderedUnsupportedCurveParsed
             && orderedUnsupportedCurveProjected
             && orderedUnsupportedCurveReport.bodyCount == 1u
             && orderedUnsupportedCurveProjections.size() == 1u
             && orderedUnsupportedCurveProjections.front()
                    .report.unsupportedCurveNodeCount == 1u
             && orderedUnsupportedCurveRowsMatch
             && rawOnlyPointWasNotTraversed,
         "SAB 21800 parser-fed unsupported curve preserves mixed null/reference slots in ordinal order without traversing raw-only targets");

AcisGraphFixture invalidUnsupportedCurveFixture = complexFixture;
invalidUnsupportedCurveFixture.link(
    unsupportedCurve, 0u, std::numeric_limits<int>::max());
const std::vector<std::uint8_t> invalidUnsupportedCurveBytes =
    sab21800FromGraph(invalidUnsupportedCurveFixture.data);
DRW_SabData parsedInvalidUnsupportedCurve;
const bool invalidUnsupportedCurveParsed =
    !invalidUnsupportedCurveBytes.empty()
    && drw_parseSab(invalidUnsupportedCurveBytes.data(),
                    invalidUnsupportedCurveBytes.size(),
                    parsedInvalidUnsupportedCurve);
const DRW_AcisModel invalidUnsupportedCurveModel =
    drw_buildAcisModel(parsedInvalidUnsupportedCurve);
std::vector<DRW_AcisBodyProjection>
    invalidUnsupportedCurveProjections(1u);
DRW_AcisRootedProjectionReport invalidUnsupportedCurveReport;
const bool invalidUnsupportedCurveProjected =
    drw_extractAcisBodyWireframes(
        invalidUnsupportedCurveModel,
        invalidUnsupportedCurveProjections,
        invalidUnsupportedCurveReport);
t.expect(invalidUnsupportedCurveParsed
             && !invalidUnsupportedCurveProjected
             && invalidUnsupportedCurveProjections.empty()
             && invalidUnsupportedCurveReport.failure
                    == DRW_AcisProjectionFailure::InvalidReference
             && invalidUnsupportedCurveReport.failedNodeIndex
                    == unsupportedCurve
             && invalidUnsupportedCurveReport.failedPointerOrdinal == 0u,
         "SAB 21800 parser-fed unsupported curve rejects an out-of-range raw outgoing pointer transactionally");

sharedUnsupportedAcrossBodiesFixture = AcisGraphFixture();
const SyntheticAcisBody firstUnsupportedBody =
    addSyntheticAcisBody(sharedUnsupportedAcrossBodiesFixture, 13.0);
const SyntheticAcisBody secondUnsupportedBody =
    addSyntheticAcisBody(sharedUnsupportedAcrossBodiesFixture, 113.0);
sharedUnsupportedCurve =
    sharedUnsupportedAcrossBodiesFixture.addNode("parabola-curve", 1u);
sharedUnsupportedAcrossBodiesFixture.link(
    firstUnsupportedBody.edge, 4u, sharedUnsupportedCurve);
sharedUnsupportedAcrossBodiesFixture.link(
    secondUnsupportedBody.edge, 4u, sharedUnsupportedCurve);
const std::vector<std::uint8_t> sharedUnsupportedAcrossBodiesBytes =
    sab21800FromGraph(sharedUnsupportedAcrossBodiesFixture.data);
DRW_SabData parsedSharedUnsupportedAcrossBodies;
const bool sharedUnsupportedAcrossBodiesParsed =
    !sharedUnsupportedAcrossBodiesBytes.empty()
    && drw_parseSab(sharedUnsupportedAcrossBodiesBytes.data(),
                    sharedUnsupportedAcrossBodiesBytes.size(),
                    parsedSharedUnsupportedAcrossBodies);
sharedUnsupportedAcrossBodiesModel =
    drw_buildAcisModel(parsedSharedUnsupportedAcrossBodies);
std::vector<DRW_AcisBodyProjection>
    sharedUnsupportedAcrossBodiesProjections;
DRW_AcisRootedProjectionReport sharedUnsupportedAcrossBodiesReport;
const bool sharedUnsupportedAcrossBodiesProjected =
    drw_extractAcisBodyWireframes(
        sharedUnsupportedAcrossBodiesModel,
        sharedUnsupportedAcrossBodiesProjections,
        sharedUnsupportedAcrossBodiesReport);
bool sharedUnsupportedRowsAreBodyLocal =
    sharedUnsupportedAcrossBodiesProjections.size() == 2u;
const std::array<int, 2> expectedUnsupportedBodyRoots = {{
    firstUnsupportedBody.body, secondUnsupportedBody.body
}};
for (std::size_t bodyOrdinal = 0;
     sharedUnsupportedRowsAreBodyLocal
         && bodyOrdinal < expectedUnsupportedBodyRoots.size();
     ++bodyOrdinal) {
    const DRW_AcisBodyProjection& projection =
        sharedUnsupportedAcrossBodiesProjections[bodyOrdinal];
    std::size_t outgoingRows = 0u;
    bool nullPointerRetained = false;
    for (const DRW_AcisBodyGraphLink& link : projection.graphLinks) {
        if (link.sourceNodeIndex != sharedUnsupportedCurve)
            continue;
        ++outgoingRows;
        nullPointerRetained = link.pointerOrdinal == 0u
            && link.targetNodeIndex == -1;
    }
    const bool curveIsReachable = std::find(
        projection.reachableNodeIndices.begin(),
        projection.reachableNodeIndices.end(), sharedUnsupportedCurve)
        != projection.reachableNodeIndices.end();
    sharedUnsupportedRowsAreBodyLocal =
        projection.bodyNodeIndex == expectedUnsupportedBodyRoots[bodyOrdinal]
        && projection.report.unsupportedCurveNodeCount == 1u
        && curveIsReachable && outgoingRows == 1u
        && nullPointerRetained;
}
t.expect(sharedUnsupportedAcrossBodiesParsed
             && sharedUnsupportedAcrossBodiesProjected
             && sharedUnsupportedAcrossBodiesReport.bodyCount == 2u
             && sharedUnsupportedAcrossBodiesReport.failure
                    == DRW_AcisProjectionFailure::NoFailure
             && sharedUnsupportedRowsAreBodyLocal,
         "SAB 21800 shared unsupported curve retains its raw pointer row once in each rooted body projection");

AcisGraphFixture invalidSecondRootUnsupportedCurveFixture;
const SyntheticAcisBody validFirstRoot =
    addSyntheticAcisBody(invalidSecondRootUnsupportedCurveFixture, 17.0);
const SyntheticAcisBody invalidSecondRoot =
    addSyntheticAcisBody(invalidSecondRootUnsupportedCurveFixture, 117.0);
const int invalidSecondRootCurve =
    invalidSecondRootUnsupportedCurveFixture.addNode(
        "parabola-curve", 1u);
invalidSecondRootUnsupportedCurveFixture.link(
    invalidSecondRoot.edge, 4u, invalidSecondRootCurve);
invalidSecondRootUnsupportedCurveFixture.link(
    invalidSecondRootCurve, 0u, std::numeric_limits<int>::max());
const std::vector<std::uint8_t> invalidSecondRootBytes =
    sab21800FromGraph(invalidSecondRootUnsupportedCurveFixture.data);
DRW_SabData parsedInvalidSecondRoot;
const bool invalidSecondRootParsed = !invalidSecondRootBytes.empty()
    && drw_parseSab(invalidSecondRootBytes.data(),
                    invalidSecondRootBytes.size(), parsedInvalidSecondRoot);
const DRW_AcisModel invalidSecondRootModel =
    drw_buildAcisModel(parsedInvalidSecondRoot);
std::vector<DRW_AcisBodyProjection> invalidSecondRootProjections(1u);
DRW_AcisRootedProjectionReport invalidSecondRootReport;
const bool invalidSecondRootProjected = drw_extractAcisBodyWireframes(
    invalidSecondRootModel, invalidSecondRootProjections,
    invalidSecondRootReport);
t.expect(validFirstRoot.body != invalidSecondRoot.body
             && invalidSecondRootParsed
             && !invalidSecondRootProjected
             && invalidSecondRootProjections.empty()
             && invalidSecondRootReport.failure
                    == DRW_AcisProjectionFailure::InvalidReference
             && invalidSecondRootReport.failedNodeIndex
                    == invalidSecondRootCurve
             && invalidSecondRootReport.failedPointerOrdinal == 0u,
         "SAB 21800 invalid unsupported row in a later body clears earlier rooted projections transactionally");

}
}
