namespace {
void testAcisRootedComplexSabProjection(TestContext& t,
        bool wireProjectionMatches,
        const std::vector<DRW_AcisBodyProjection>& parsedComplexProjections,
        const std::vector<DRW_AcisBodyProjection>& complexProjections) {
    if (wireProjectionMatches) {
        const DRW_AcisBodyProjection& expected = complexProjections.front();
        const DRW_AcisBodyProjection& actual =
            parsedComplexProjections.front();
        wireProjectionMatches = actual.bodyNodeIndex == expected.bodyNodeIndex
            && actual.hasLumpChainObservation
                == expected.hasLumpChainObservation
            && actual.lumpChainNullTerminated
                == expected.lumpChainNullTerminated
            && actual.lumpChainCycleDetected
                == expected.lumpChainCycleDetected
            && actual.firstRepeatedLumpChainNodeIndex
                == expected.firstRepeatedLumpChainNodeIndex
            && actual.lumpChainUnclassifiedLinkCount
                == expected.lumpChainUnclassifiedLinkCount
            && actual.firstUnclassifiedLumpLinkSourceNodeIndex
                == expected.firstUnclassifiedLumpLinkSourceNodeIndex
            && actual.lumpNodeIndices == expected.lumpNodeIndices
            && actual.lumpNextNodeIndices == expected.lumpNextNodeIndices
            && actual.hasLumpUseIndexObservation
                == expected.hasLumpUseIndexObservation
            && actual.lumpUseIndexCoversParsedLumps
                == expected.lumpUseIndexCoversParsedLumps
            && actual.lumpUseIndexUnclassifiedLumpCount
                == expected.lumpUseIndexUnclassifiedLumpCount
            && actual.firstUnclassifiedLumpOwnerNodeIndex
                == expected.firstUnclassifiedLumpOwnerNodeIndex
            && actual.lumpChainMatchesUseIndex
                == expected.lumpChainMatchesUseIndex
            && actual.lumpUseNodeIndices == expected.lumpUseNodeIndices
            && actual.reachableNodeIndices == expected.reachableNodeIndices
            && actual.graphLinks.size() == expected.graphLinks.size()
            && actual.coedgeNextCycleCount == expected.coedgeNextCycleCount
            && actual.coedgePartnerCycleCount
                == expected.coedgePartnerCycleCount
            && actual.report.unsupportedPatternNodeCount
                == expected.report.unsupportedPatternNodeCount
            && actual.report.unsupportedWireNodeCount
                == expected.report.unsupportedWireNodeCount
            && actual.report.unsupportedSubshellNodeCount
                == expected.report.unsupportedSubshellNodeCount
            && actual.report.unsupportedPCurveNodeCount
                == expected.report.unsupportedPCurveNodeCount
            && actual.report.unsupportedCurveNodeCount
                == expected.report.unsupportedCurveNodeCount
            && actual.report.unsupportedSurfaceNodeCount
                == expected.report.unsupportedSurfaceNodeCount
            && actual.wireframe.vertices.size()
                == expected.wireframe.vertices.size()
            && actual.wireframe.lumps.size()
                == expected.wireframe.lumps.size()
            && actual.wireframe.shells.size()
                == expected.wireframe.shells.size()
            && !actual.wireframe.faces.empty()
            && !expected.wireframe.faces.empty()
            && actual.wireframe.faces.size() == expected.wireframe.faces.size()
            && actual.wireframe.faces.front().hasSense
                == expected.wireframe.faces.front().hasSense
            && actual.wireframe.faces.front().shellNodeIndex
                == expected.wireframe.faces.front().shellNodeIndex
            && actual.wireframe.faces.front().hasLoopChainObservation
                == expected.wireframe.faces.front()
                    .hasLoopChainObservation
            && actual.wireframe.faces.front().loopChainNullTerminated
                == expected.wireframe.faces.front()
                    .loopChainNullTerminated
            && actual.wireframe.faces.front().loopChainCycleDetected
                == expected.wireframe.faces.front()
                    .loopChainCycleDetected
            && actual.wireframe.faces.front()
                    .firstRepeatedLoopChainNodeIndex
                == expected.wireframe.faces.front()
                    .firstRepeatedLoopChainNodeIndex
            && actual.wireframe.faces.front()
                    .loopChainUnclassifiedNextLinkCount
                == expected.wireframe.faces.front()
                    .loopChainUnclassifiedNextLinkCount
            && actual.wireframe.faces.front()
                    .firstUnclassifiedLoopNextNodeIndex
                == expected.wireframe.faces.front()
                    .firstUnclassifiedLoopNextNodeIndex
            && actual.wireframe.faces.front().loopNextNodeIndices
                == expected.wireframe.faces.front().loopNextNodeIndices
            && actual.wireframe.faces.front().hasLoopUseIndexObservation
                == expected.wireframe.faces.front()
                    .hasLoopUseIndexObservation
            && actual.wireframe.faces.front().loopUseIndexCoversParsedLoops
                == expected.wireframe.faces.front()
                    .loopUseIndexCoversParsedLoops
            && actual.wireframe.faces.front()
                    .loopUseIndexUnclassifiedLoopCount
                == expected.wireframe.faces.front()
                    .loopUseIndexUnclassifiedLoopCount
            && actual.wireframe.faces.front()
                    .firstUnclassifiedLoopOwnerNodeIndex
                == expected.wireframe.faces.front()
                    .firstUnclassifiedLoopOwnerNodeIndex
            && actual.wireframe.faces.front().faceLoopChainMatchesUseIndex
                == expected.wireframe.faces.front()
                    .faceLoopChainMatchesUseIndex
            && actual.wireframe.faces.front().loopUseNodeIndices
                == expected.wireframe.faces.front().loopUseNodeIndices
            && actual.wireframe.faces.front().surfaceNodeIndex
                == expected.wireframe.faces.front().surfaceNodeIndex
            && actual.wireframe.faces.front().senseReversed
                == expected.wireframe.faces.front().senseReversed
            && actual.wireframe.faces.front().hasDoubleSided
                == expected.wireframe.faces.front().hasDoubleSided
            && actual.wireframe.faces.front().doubleSided
                == expected.wireframe.faces.front().doubleSided
            && actual.wireframe.faces.front().hasContainment
                == expected.wireframe.faces.front().hasContainment
            && actual.wireframe.faces.front().containmentIn
                == expected.wireframe.faces.front().containmentIn
            && actual.wireframe.faces.front().loops.size()
                == expected.wireframe.faces.front().loops.size();
        for (std::size_t index = 0;
             wireProjectionMatches
                 && index < expected.wireframe.vertices.size();
             ++index) {
            const DRW_AcisVertex& expectedVertex =
                expected.wireframe.vertices[index];
            const DRW_AcisVertex& actualVertex =
                actual.wireframe.vertices[index];
            wireProjectionMatches =
                actualVertex.nodeIndex == expectedVertex.nodeIndex
                && actualVertex.pointNodeIndex
                    == expectedVertex.pointNodeIndex
                && actualVertex.valid == expectedVertex.valid
                && (!expectedVertex.valid
                    || acisCoordNear(actualVertex.point,
                                     expectedVertex.point.x,
                                     expectedVertex.point.y,
                                     expectedVertex.point.z));
        }
        for (std::size_t index = 0;
             wireProjectionMatches && index < expected.graphLinks.size();
             ++index) {
            const DRW_AcisBodyGraphLink& expectedLink =
                expected.graphLinks[index];
            const DRW_AcisBodyGraphLink& actualLink =
                actual.graphLinks[index];
            wireProjectionMatches =
                actualLink.sourceNodeIndex == expectedLink.sourceNodeIndex
                && actualLink.pointerOrdinal == expectedLink.pointerOrdinal
                && actualLink.targetNodeIndex == expectedLink.targetNodeIndex;
        }
        wireProjectionMatches = wireProjectionMatches
            && actual.wireframe.edges.size() == expected.wireframe.edges.size();
        for (std::size_t index = 0;
             wireProjectionMatches
                 && index < expected.wireframe.edges.size();
             ++index) {
            const DRW_AcisEdge& expectedEdge =
                expected.wireframe.edges[index];
            const DRW_AcisEdge& actualEdge =
                actual.wireframe.edges[index];
            wireProjectionMatches =
                actualEdge.nodeIndex == expectedEdge.nodeIndex
                && actualEdge.curveNodeIndex == expectedEdge.curveNodeIndex
                && actualEdge.startVertexNodeIndex
                    == expectedEdge.startVertexNodeIndex
                && actualEdge.endVertexNodeIndex
                    == expectedEdge.endVertexNodeIndex
                && actualEdge.coedgeNodeIndex
                    == expectedEdge.coedgeNodeIndex
                && actualEdge.hasReciprocalCoedgeLink
                    == expectedEdge.hasReciprocalCoedgeLink
                && actualEdge.hasCoedgePartnerRingObservation
                    == expectedEdge.hasCoedgePartnerRingObservation
                && actualEdge.coedgePartnerRingClosed
                    == expectedEdge.coedgePartnerRingClosed
                && actualEdge.coedgePartnerRingNodeIndices
                    == expectedEdge.coedgePartnerRingNodeIndices
                && actualEdge.coedgePartnerRingNextNodeIndices
                    == expectedEdge.coedgePartnerRingNextNodeIndices
                && actualEdge.hasCoedgeEdgeUseIndexObservation
                    == expectedEdge.hasCoedgeEdgeUseIndexObservation
                && actualEdge.coedgeEdgeUseIndexCoversParsedCoedges
                    == expectedEdge.coedgeEdgeUseIndexCoversParsedCoedges
                && actualEdge.coedgeEdgeUseIndexUnclassifiedCoedgeCount
                    == expectedEdge
                        .coedgeEdgeUseIndexUnclassifiedCoedgeCount
                && actualEdge.firstUnclassifiedCoedgeEdgeUseNodeIndex
                    == expectedEdge
                        .firstUnclassifiedCoedgeEdgeUseNodeIndex
                && actualEdge.coedgePartnerRingMatchesEdgeUseIndex
                    == expectedEdge.coedgePartnerRingMatchesEdgeUseIndex
                && actualEdge.coedgeEdgeUseNodeIndices
                    == expectedEdge.coedgeEdgeUseNodeIndices;
        }
        for (std::size_t index = 0;
             wireProjectionMatches
                 && index < expected.wireframe.lumps.size();
             ++index) {
            const DRW_AcisLump& expectedLump =
                expected.wireframe.lumps[index];
            const DRW_AcisLump& actualLump =
                actual.wireframe.lumps[index];
            wireProjectionMatches =
                actualLump.nodeIndex == expectedLump.nodeIndex
                && actualLump.bodyNodeIndex == expectedLump.bodyNodeIndex
                && actualLump.hasShellChainObservation
                    == expectedLump.hasShellChainObservation
                && actualLump.shellChainNullTerminated
                    == expectedLump.shellChainNullTerminated
                && actualLump.shellChainCycleDetected
                    == expectedLump.shellChainCycleDetected
                && actualLump.firstRepeatedShellChainNodeIndex
                    == expectedLump.firstRepeatedShellChainNodeIndex
                && actualLump.shellChainUnclassifiedLinkCount
                    == expectedLump.shellChainUnclassifiedLinkCount
                && actualLump.firstUnclassifiedShellLinkSourceNodeIndex
                    == expectedLump.firstUnclassifiedShellLinkSourceNodeIndex
                && actualLump.shellNodeIndices
                    == expectedLump.shellNodeIndices
                && actualLump.shellNextNodeIndices
                    == expectedLump.shellNextNodeIndices
                && actualLump.hasShellUseIndexObservation
                    == expectedLump.hasShellUseIndexObservation
                && actualLump.shellUseIndexCoversParsedShells
                    == expectedLump.shellUseIndexCoversParsedShells
                && actualLump.shellUseIndexUnclassifiedShellCount
                    == expectedLump.shellUseIndexUnclassifiedShellCount
                && actualLump.firstUnclassifiedShellOwnerNodeIndex
                    == expectedLump.firstUnclassifiedShellOwnerNodeIndex
                && actualLump.shellChainMatchesUseIndex
                    == expectedLump.shellChainMatchesUseIndex
                && actualLump.shellUseNodeIndices
                    == expectedLump.shellUseNodeIndices;
        }
        for (std::size_t index = 0;
             wireProjectionMatches
                 && index < expected.wireframe.shells.size();
             ++index) {
            const DRW_AcisShell& expectedShell =
                expected.wireframe.shells[index];
            const DRW_AcisShell& actualShell =
                actual.wireframe.shells[index];
            wireProjectionMatches =
                actualShell.nodeIndex == expectedShell.nodeIndex
                && actualShell.lumpNodeIndex == expectedShell.lumpNodeIndex
                && actualShell.hasFaceChainObservation
                    == expectedShell.hasFaceChainObservation
                && actualShell.faceChainNullTerminated
                    == expectedShell.faceChainNullTerminated
                && actualShell.faceChainCycleDetected
                    == expectedShell.faceChainCycleDetected
                && actualShell.firstRepeatedFaceChainNodeIndex
                    == expectedShell.firstRepeatedFaceChainNodeIndex
                && actualShell.faceChainUnclassifiedLinkCount
                    == expectedShell.faceChainUnclassifiedLinkCount
                && actualShell.firstUnclassifiedFaceLinkSourceNodeIndex
                    == expectedShell.firstUnclassifiedFaceLinkSourceNodeIndex
                && actualShell.faceNodeIndices
                    == expectedShell.faceNodeIndices
                && actualShell.faceNextNodeIndices
                    == expectedShell.faceNextNodeIndices
                && actualShell.hasFaceUseIndexObservation
                    == expectedShell.hasFaceUseIndexObservation
                && actualShell.faceUseIndexCoversParsedFaces
                    == expectedShell.faceUseIndexCoversParsedFaces
                && actualShell.faceUseIndexUnclassifiedFaceCount
                    == expectedShell.faceUseIndexUnclassifiedFaceCount
                && actualShell.firstUnclassifiedFaceOwnerNodeIndex
                    == expectedShell.firstUnclassifiedFaceOwnerNodeIndex
                && actualShell.faceChainMatchesUseIndex
                    == expectedShell.faceChainMatchesUseIndex
                && actualShell.faceUseNodeIndices
                    == expectedShell.faceUseNodeIndices;
        }
        for (std::size_t index = 0;
             wireProjectionMatches
                 && index < expected.wireframe.faces.front().loops.size();
             ++index) {
            const DRW_AcisFaceLoop& expectedLoop =
                expected.wireframe.faces.front().loops[index];
            const DRW_AcisFaceLoop& actualLoop =
                actual.wireframe.faces.front().loops[index];
            wireProjectionMatches = actualLoop.nodeIndex == expectedLoop.nodeIndex
                && actualLoop.coedgeCount == expectedLoop.coedgeCount
                && actualLoop.coedgeNodeIndices
                    == expectedLoop.coedgeNodeIndices
                && actualLoop.coedgeNextNodeIndices
                    == expectedLoop.coedgeNextNodeIndices
                && actualLoop.coedgePreviousNodeIndices
                    == expectedLoop.coedgePreviousNodeIndices
                && actualLoop.coedgePartnerNodeIndices
                    == expectedLoop.coedgePartnerNodeIndices
                && actualLoop.hasCoedgeRingClosure
                    == expectedLoop.hasCoedgeRingClosure
                && actualLoop.coedgeRingClosed
                    == expectedLoop.coedgeRingClosed
                && actualLoop.coedgeRingOpen
                    == expectedLoop.coedgeRingOpen
                && actualLoop.coedgeLinksReciprocal
                    == expectedLoop.coedgeLinksReciprocal
                && actualLoop.coedgeEdgeNodeIndices
                    == expectedLoop.coedgeEdgeNodeIndices
                && actualLoop.coedgeEdgeStartVertexNodeIndices
                    == expectedLoop.coedgeEdgeStartVertexNodeIndices
                && actualLoop.coedgeEdgeEndVertexNodeIndices
                    == expectedLoop.coedgeEdgeEndVertexNodeIndices
                && actualLoop.coedgeOrientedStartVertexNodeIndices
                    == expectedLoop.coedgeOrientedStartVertexNodeIndices
                && actualLoop.coedgeOrientedEndVertexNodeIndices
                    == expectedLoop.coedgeOrientedEndVertexNodeIndices
                && actualLoop.coedgeLoopNodeIndices
                    == expectedLoop.coedgeLoopNodeIndices
                && actualLoop.coedgePCurveNodeIndices
                    == expectedLoop.coedgePCurveNodeIndices
                && actualLoop.coedgeSenseFlags
                    == expectedLoop.coedgeSenseFlags
                && actualLoop.hasCoedgeEndpointChainObservation
                    == expectedLoop.hasCoedgeEndpointChainObservation
                && actualLoop.coedgeEndpointChainContinuous
                    == expectedLoop.coedgeEndpointChainContinuous
                && actualLoop.coedgeEndpointDiscontinuityCount
                    == expectedLoop.coedgeEndpointDiscontinuityCount
                && actualLoop.firstCoedgeEndpointDiscontinuityNodeIndex
                    == expectedLoop.firstCoedgeEndpointDiscontinuityNodeIndex
                && actualLoop.hasCoedgeUseIndexObservation
                    == expectedLoop.hasCoedgeUseIndexObservation
                && actualLoop.coedgeUseIndexCoversParsedCoedges
                    == expectedLoop.coedgeUseIndexCoversParsedCoedges
                && actualLoop.coedgeUseIndexUnclassifiedCoedgeCount
                    == expectedLoop.coedgeUseIndexUnclassifiedCoedgeCount
                && actualLoop.firstUnclassifiedCoedgeOwnerNodeIndex
                    == expectedLoop.firstUnclassifiedCoedgeOwnerNodeIndex
                && actualLoop.coedgeChainMatchesUseIndex
                    == expectedLoop.coedgeChainMatchesUseIndex
                && actualLoop.coedgeUseNodeIndices
                    == expectedLoop.coedgeUseNodeIndices;
        }
    }
}

void testAcisRootedBodyProjectionTerminalControls(TestContext& t) {
    AcisGraphFixture emptyFixture;
    emptyFixture.addNode("body", 4u);
    DRW_AcisRootedProjectionReport emptyReport;
    std::vector<DRW_AcisBodyProjection> emptyProjections;
    t.expect(drw_extractAcisBodyWireframes(
                 drw_buildAcisModel(emptyFixture.data), emptyProjections,
                 emptyReport)
                 && emptyReport.bodyCount == 1u
                 && emptyReport.bodiesWithoutSupportedLump == 1u
                 && emptyProjections.size() == 1u
                 && emptyProjections.front().wireframe.empty(),
             "ACIS rooted projection reports an empty body root without inventing geometry");

    const std::vector<std::uint8_t> emptyBodyBytes =
        sab21800FromGraph(emptyFixture.data);
    DRW_SabData emptyBodySab;
    const bool emptyBodyParsed = !emptyBodyBytes.empty()
        && drw_parseSab(emptyBodyBytes.data(), emptyBodyBytes.size(),
                        emptyBodySab);
    const DRW_AcisModel emptyBodyModel = drw_buildAcisModel(emptyBodySab);
    std::vector<DRW_AcisBodyProjection> emptyBodyProjections;
    DRW_AcisRootedProjectionReport emptyBodyReport;
    const bool emptyBodyProjected = drw_extractAcisBodyWireframes(
        emptyBodyModel, emptyBodyProjections, emptyBodyReport);
    t.expect(emptyBodyParsed && emptyBodyProjected
                 && emptyBodySab.records.size() == 2u
                 && emptyBodyReport.bodyCount == 1u
                 && emptyBodyReport.bodiesWithoutSupportedLump == 1u
                 && emptyBodyReport.failure
                        == DRW_AcisProjectionFailure::NoFailure
                 && emptyBodyProjections.size() == 1u
                 && emptyBodyProjections.front().wireframe.empty(),
             "SAB 21800 parser-fed empty body remains a visible non-geometry root");

    AcisGraphFixture sharedFixture;
    const int firstBody = sharedFixture.addNode("body", 4u);
    const int secondBody = sharedFixture.addNode("body", 4u);
    const int sharedLump = sharedFixture.addNode("lump", 4u);
    sharedFixture.link(firstBody, 1u, sharedLump);
    sharedFixture.link(secondBody, 1u, sharedLump);
    const DRW_AcisModel sharedModel = drw_buildAcisModel(sharedFixture.data);
    DRW_AcisRootedProjectionReport sharedReport;
    std::vector<DRW_AcisBodyProjection> sharedProjections;
    t.expect(drw_extractAcisBodyWireframes(
                 sharedModel, sharedProjections,
                 sharedReport)
                 && sharedReport.bodyCount == 2u
                 && sharedReport.multiplyRootedNodeCount == 1u,
             "ACIS rooted projection reports nodes shared by multiple body roots");

    DRW_SabParseLimits sharedPointerBudget;
    std::size_t lowSharedPointerBudget = 0u;
    std::size_t highSharedPointerBudget = 1u;
    bool highSharedPointerBudgetFits = false;
    while (highSharedPointerBudget <= 4096u) {
        sharedPointerBudget.maxOutputItems = highSharedPointerBudget;
        std::vector<DRW_AcisBodyProjection> trialSharedProjections;
        DRW_AcisRootedProjectionReport trialSharedReport;
        if (drw_extractAcisBodyWireframes(
                sharedModel, trialSharedProjections, trialSharedReport,
                sharedPointerBudget)) {
            highSharedPointerBudgetFits = true;
            break;
        }
        lowSharedPointerBudget = highSharedPointerBudget;
        highSharedPointerBudget *= 2u;
    }
    while (highSharedPointerBudgetFits
           && lowSharedPointerBudget + 1u < highSharedPointerBudget) {
        const std::size_t trialBudget = lowSharedPointerBudget
            + (highSharedPointerBudget - lowSharedPointerBudget) / 2u;
        DRW_SabParseLimits trialLimits;
        trialLimits.maxOutputItems = trialBudget;
        std::vector<DRW_AcisBodyProjection> trialSharedProjections;
        DRW_AcisRootedProjectionReport trialSharedReport;
        if (drw_extractAcisBodyWireframes(
                sharedModel, trialSharedProjections, trialSharedReport,
                trialLimits))
            highSharedPointerBudget = trialBudget;
        else
            lowSharedPointerBudget = trialBudget;
    }
    sharedPointerBudget.maxOutputItems = highSharedPointerBudget;
    std::vector<DRW_AcisBodyProjection> boundedSharedProjections;
    DRW_AcisRootedProjectionReport boundedSharedReport;
    const bool boundedSharedOk = highSharedPointerBudgetFits
        && drw_extractAcisBodyWireframes(
            sharedModel, boundedSharedProjections, boundedSharedReport,
            sharedPointerBudget);
    const auto sameProjectionLinks = [](
        const DRW_AcisBodyProjection& expected,
        const DRW_AcisBodyProjection& actual) {
        if (expected.bodyNodeIndex != actual.bodyNodeIndex
            || expected.hasLumpChainObservation
                != actual.hasLumpChainObservation
            || expected.lumpChainNullTerminated
                != actual.lumpChainNullTerminated
            || expected.lumpChainCycleDetected
                != actual.lumpChainCycleDetected
            || expected.firstRepeatedLumpChainNodeIndex
                != actual.firstRepeatedLumpChainNodeIndex
            || expected.lumpChainUnclassifiedLinkCount
                != actual.lumpChainUnclassifiedLinkCount
            || expected.firstUnclassifiedLumpLinkSourceNodeIndex
                != actual.firstUnclassifiedLumpLinkSourceNodeIndex
            || expected.lumpNodeIndices != actual.lumpNodeIndices
            || expected.lumpNextNodeIndices != actual.lumpNextNodeIndices
            || expected.hasLumpUseIndexObservation
                != actual.hasLumpUseIndexObservation
            || expected.lumpUseIndexCoversParsedLumps
                != actual.lumpUseIndexCoversParsedLumps
            || expected.lumpUseIndexUnclassifiedLumpCount
                != actual.lumpUseIndexUnclassifiedLumpCount
            || expected.firstUnclassifiedLumpOwnerNodeIndex
                != actual.firstUnclassifiedLumpOwnerNodeIndex
            || expected.lumpChainMatchesUseIndex
                != actual.lumpChainMatchesUseIndex
            || expected.lumpUseNodeIndices != actual.lumpUseNodeIndices
            || expected.reachableNodeIndices != actual.reachableNodeIndices
            || expected.graphLinks.size() != actual.graphLinks.size()) {
            return false;
        }
        for (std::size_t index = 0; index < expected.graphLinks.size(); ++index) {
            const DRW_AcisBodyGraphLink& left = expected.graphLinks[index];
            const DRW_AcisBodyGraphLink& right = actual.graphLinks[index];
            if (left.sourceNodeIndex != right.sourceNodeIndex
                || left.pointerOrdinal != right.pointerOrdinal
                || left.targetNodeIndex != right.targetNodeIndex) {
                return false;
            }
        }
        return true;
    };
    t.expect(boundedSharedOk && boundedSharedReport.bodyCount == 2u
                 && boundedSharedReport.multiplyRootedNodeCount == 1u
                 && boundedSharedProjections.size() == sharedProjections.size()
                 && std::equal(sharedProjections.begin(),
                               sharedProjections.end(),
                               boundedSharedProjections.begin(),
                               sameProjectionLinks),
             "ACIS shared pointer rows fit one bounded validation-cache admission");

    AcisGraphFixture cycleFixture;
    const int cycleBody = cycleFixture.addNode("body", 4u);
    const int firstCycleLump = cycleFixture.addNode("lump", 4u);
    const int secondCycleLump = cycleFixture.addNode("lump", 4u);
    cycleFixture.link(cycleBody, 1u, firstCycleLump);
    cycleFixture.link(firstCycleLump, 1u, secondCycleLump);
    cycleFixture.link(firstCycleLump, 3u, cycleBody);
    cycleFixture.link(secondCycleLump, 1u, firstCycleLump);
    cycleFixture.link(secondCycleLump, 3u, cycleBody);
    const DRW_AcisModel cycleModel = drw_buildAcisModel(cycleFixture.data);
    std::vector<DRW_AcisBodyProjection> baselineCycleProjections;
    DRW_AcisRootedProjectionReport baselineCycleReport;
    const bool baselineCycleOk = drw_extractAcisBodyWireframes(
        cycleModel, baselineCycleProjections, baselineCycleReport);
    DRW_SabParseLimits exactCycleBudget;
    std::size_t lowCycleOutputBudget = 0u;
    std::size_t highCycleOutputBudget = 1u;
    bool highCycleOutputBudgetFits = false;
    while (highCycleOutputBudget <= 4096u) {
        exactCycleBudget.maxOutputItems = highCycleOutputBudget;
        std::vector<DRW_AcisBodyProjection> trialCycleProjections;
        DRW_AcisRootedProjectionReport trialCycleReport;
        if (drw_extractAcisBodyWireframes(
                cycleModel, trialCycleProjections, trialCycleReport,
                exactCycleBudget)) {
            highCycleOutputBudgetFits = true;
            break;
        }
        lowCycleOutputBudget = highCycleOutputBudget;
        highCycleOutputBudget *= 2u;
    }
    while (highCycleOutputBudgetFits
           && lowCycleOutputBudget + 1u < highCycleOutputBudget) {
        const std::size_t trialBudget = lowCycleOutputBudget
            + (highCycleOutputBudget - lowCycleOutputBudget) / 2u;
        DRW_SabParseLimits trialLimits;
        trialLimits.maxOutputItems = trialBudget;
        std::vector<DRW_AcisBodyProjection> trialCycleProjections;
        DRW_AcisRootedProjectionReport trialCycleReport;
        if (drw_extractAcisBodyWireframes(
                cycleModel, trialCycleProjections, trialCycleReport,
                trialLimits))
            highCycleOutputBudget = trialBudget;
        else
            lowCycleOutputBudget = trialBudget;
    }
    exactCycleBudget.maxOutputItems = highCycleOutputBudget;
    std::vector<DRW_AcisBodyProjection> boundedCycleProjections;
    DRW_AcisRootedProjectionReport boundedCycleReport;
    const bool boundedCycleOk = drw_extractAcisBodyWireframes(
        cycleModel, boundedCycleProjections, boundedCycleReport,
        exactCycleBudget);
    DRW_SabParseLimits underCycleBudget = exactCycleBudget;
    --underCycleBudget.maxOutputItems;
    std::vector<DRW_AcisBodyProjection> rejectedCycleProjections(1u);
    DRW_AcisRootedProjectionReport rejectedCycleReport;
    const bool underCycleOk = drw_extractAcisBodyWireframes(
        cycleModel, rejectedCycleProjections, rejectedCycleReport,
        underCycleBudget);
    t.expect(highCycleOutputBudgetFits
                 && baselineCycleOk && baselineCycleProjections.size() == 1u
                 && baselineCycleReport.bodyCount == 1u
                 && baselineCycleProjections.front().nextListCycleCount == 1u
                 && boundedCycleOk && boundedCycleReport.bodyCount == 1u
                 && boundedCycleProjections.size() == 1u
                 && boundedCycleProjections.front().nextListCycleCount == 1u
                 && sameProjectionLinks(baselineCycleProjections.front(),
                                        boundedCycleProjections.front()),
             "ACIS rooted cycle projection fits exact output budget without changing links");
    t.expect(!underCycleOk && rejectedCycleProjections.empty()
                 && rejectedCycleReport.failure
                        == DRW_AcisProjectionFailure::ResourceLimit,
             "ACIS rooted cycle projection refuses one item below its exact output budget");
}

void testAcisOrientationFlagsRequireExactPointerPrefix(TestContext& t) {
    const auto rejectsMisorderedFlags = [&t](bool faceFlags) {
        AcisGraphFixture fixture;
        const SyntheticAcisBody body = addSyntheticAcisBody(fixture, 5.0);
        if (faceFlags) {
            // Face sense/two-sided flags follow six pointer slots. Put them
            // before the sixth (surface) pointer to prove a later bool is
            // not borrowed across a required pointer field.
            fixture.setBooleanFieldsAfterPointerCount(
                body.face, 5u, {true, false});
        } else {
            // Coedge sense follows five pointer slots; the fifth is its edge.
            fixture.setBooleanFieldsAfterPointerCount(
                body.coedge, 4u, {true});
        }

        const std::vector<std::uint8_t> bytes =
            sab21800FromGraph(fixture.data);
        DRW_SabData parsed;
        const bool parseSucceeded = !bytes.empty()
            && drw_parseSab(bytes.data(), bytes.size(), parsed);
        if (!parseSucceeded)
            return false;

        const DRW_AcisModel model = drw_buildAcisModel(parsed);
        std::vector<DRW_AcisBodyProjection> projections;
        DRW_AcisRootedProjectionReport report;
        if (!drw_extractAcisBodyWireframes(model, projections, report)
            || projections.size() != 1u
            || projections.front().wireframe.faces.size() != 1u) {
            return false;
        }

        const DRW_AcisFace& face = projections.front().wireframe.faces.front();
        if (drw_acisProjectionCoverage(projections.front())
            != DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps) {
            return false;
        }
        if (faceFlags)
            return !face.hasSense && !face.hasDoubleSided
                && !face.hasContainment;
        return !face.loops.empty()
            && face.loops.front().coedgeSenseFlags
                == std::vector<std::int8_t>{-1}
            && face.loops.front().coedgeOrientedStartVertexNodeIndices
                == std::vector<int>{-1}
            && face.loops.front().coedgeOrientedEndVertexNodeIndices
                == std::vector<int>{-1}
            && !face.loops.front()
                    .hasCoedgeEndpointChainObservation;
    };

    t.expect(rejectsMisorderedFlags(true),
             "SAB 21800 face flags before the sixth pointer remain unknown");
    t.expect(rejectsMisorderedFlags(false),
             "SAB 21800 coedge sense before the edge pointer remains unknown");}

void testAcisRootedBodyProjectionLoopCases(TestContext& t, AcisRootedBodyProjectionContext& context) {
    std::vector<std::uint8_t>& complexSabBytes = context.complexSabBytes;
    DRW_AcisModel& loopCoedgeSourceOrderModel = context.loopCoedgeSourceOrderModel;
    DRW_AcisModel& matchingPartnerEdgeModel = context.matchingPartnerEdgeModel;
    const AcisGraphFixture& complexFixture = context.fixture;
    const SyntheticAcisBody& root = context.root;
    const int secondLoop = context.secondLoop;
    const int secondCoedge = context.secondCoedge;
    const int thirdCoedge = context.thirdCoedge;
    const int fourthCoedge = context.fourthCoedge;
    AcisGraphFixture& matchingPartnerEdgeFixture = context.matchingPartnerEdgeFixture;
complexSabBytes = sab21800FromGraph(complexFixture.data);
AcisGraphFixture continuousEndpointFixture;
const SyntheticAcisBody continuousEndpointBody =
    addSyntheticAcisBody(continuousEndpointFixture, 9.0);
continuousEndpointFixture.link(continuousEndpointBody.edge, 2u,
                               continuousEndpointBody.vertex0);
DRW_AcisModel continuousEndpointModel;
DRW_AcisRootedProjectionReport continuousEndpointReport;
std::vector<DRW_AcisBodyProjection> continuousEndpointProjections;
const bool continuousEndpointParsedAndProjected = parseAndProjectAcis21800(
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
loopCoedgeSourceOrderModel = DRW_AcisModel();
DRW_AcisRootedProjectionReport loopCoedgeSourceOrderReport;
std::vector<DRW_AcisBodyProjection> loopCoedgeSourceOrderProjections;
const bool loopCoedgeSourceOrderParsedAndProjected =
    parseAndProjectAcis21800(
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

matchingPartnerEdgeFixture = complexFixture;
matchingPartnerEdgeFixture.link(thirdCoedge, 4u, root.edge);
matchingPartnerEdgeModel = DRW_AcisModel();
DRW_AcisRootedProjectionReport matchingPartnerEdgeReport;
std::vector<DRW_AcisBodyProjection> matchingPartnerEdgeProjections;
const bool matchingPartnerEdgeParsedAndProjected = parseAndProjectAcis21800(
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
const bool cyclicFaceLoopParsedAndProjected = parseAndProjectAcis21800(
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

}

void testAcisRootedBodyProjectionBodyLumpCases(TestContext& t, const AcisRootedBodyProjectionContext& context) {
AcisGraphFixture bodyLumpChainFixture;
const SyntheticAcisBody bodyLumpRoot =
    addSyntheticAcisBody(bodyLumpChainFixture, 39.0);
const int laterBodyLump = bodyLumpChainFixture.addNode("lump", 4u);
const int laterBodyLumpShell = bodyLumpChainFixture.addNode("shell", 6u);
bodyLumpChainFixture.link(bodyLumpRoot.body, 1u, laterBodyLump);
bodyLumpChainFixture.link(laterBodyLump, 1u, bodyLumpRoot.lump);
bodyLumpChainFixture.link(laterBodyLump, 2u, laterBodyLumpShell);
bodyLumpChainFixture.link(laterBodyLump, 3u, bodyLumpRoot.body);
bodyLumpChainFixture.link(laterBodyLumpShell, 5u, laterBodyLump);
DRW_AcisModel bodyLumpChainModel;
DRW_AcisRootedProjectionReport bodyLumpChainReport;
std::vector<DRW_AcisBodyProjection> bodyLumpChainProjections;
const bool bodyLumpChainParsedAndProjected = parseAndProjectAcis21800(
    bodyLumpChainFixture, bodyLumpChainModel,
    bodyLumpChainProjections, bodyLumpChainReport);
const DRW_AcisBodyProjection* bodyLumpChain =
    bodyLumpChainProjections.size() == 1u
        ? &bodyLumpChainProjections.front() : nullptr;
t.expect(bodyLumpChainParsedAndProjected && bodyLumpChain
             && bodyLumpChain->hasLumpChainObservation
             && bodyLumpChain->lumpChainNullTerminated
             && !bodyLumpChain->lumpChainCycleDetected
             && bodyLumpChain->lumpNodeIndices
                == std::vector<int>{laterBodyLump,
                                    bodyLumpRoot.lump}
             && bodyLumpChain->lumpNextNodeIndices
                == std::vector<int>{bodyLumpRoot.lump, -1}
             && bodyLumpChain->hasLumpUseIndexObservation
             && bodyLumpChain->lumpUseIndexCoversParsedLumps
             && bodyLumpChain->lumpUseIndexUnclassifiedLumpCount == 0u
             && bodyLumpChain->firstUnclassifiedLumpOwnerNodeIndex == -1
             && bodyLumpChain->lumpUseNodeIndices
                == std::vector<int>{bodyLumpRoot.lump, laterBodyLump}
             && bodyLumpChain->lumpNodeIndices
                != bodyLumpChain->lumpUseNodeIndices
             && bodyLumpChain->lumpChainMatchesUseIndex,
         "SAB 21800 body lump chain matches source-ordered lump-owner census despite different traversal order");

AcisGraphFixture detachedBodyLumpFixture = bodyLumpChainFixture;
const int detachedBodyLump =
    detachedBodyLumpFixture.addNode("lump", 4u);
detachedBodyLumpFixture.link(detachedBodyLump, 3u, bodyLumpRoot.body);
DRW_AcisModel detachedBodyLumpModel;
DRW_AcisRootedProjectionReport detachedBodyLumpReport;
std::vector<DRW_AcisBodyProjection> detachedBodyLumpProjections;
const bool detachedBodyLumpParsedAndProjected = parseAndProjectAcis21800(
    detachedBodyLumpFixture, detachedBodyLumpModel,
    detachedBodyLumpProjections, detachedBodyLumpReport);
t.expect(detachedBodyLumpParsedAndProjected
             && detachedBodyLumpProjections.size() == 1u
             && detachedBodyLumpProjections.front()
                    .lumpUseIndexCoversParsedLumps
             && detachedBodyLumpProjections.front().lumpUseNodeIndices
                == std::vector<int>{bodyLumpRoot.lump,
                                    laterBodyLump, detachedBodyLump}
             && !detachedBodyLumpProjections.front()
                    .lumpChainMatchesUseIndex,
         "SAB 21800 detached parsed lump naming a body prevents a false body-chain census match");

AcisGraphFixture missingBodyLumpOwnerFixture = bodyLumpChainFixture;
const int missingBodyLumpOwner =
    missingBodyLumpOwnerFixture.addNode("lump", 4u);
DRW_AcisModel missingBodyLumpOwnerModel;
DRW_AcisRootedProjectionReport missingBodyLumpOwnerReport;
std::vector<DRW_AcisBodyProjection> missingBodyLumpOwnerProjections;
const bool missingBodyLumpOwnerParsedAndProjected = parseAndProjectAcis21800(
    missingBodyLumpOwnerFixture, missingBodyLumpOwnerModel,
    missingBodyLumpOwnerProjections, missingBodyLumpOwnerReport);
t.expect(missingBodyLumpOwnerParsedAndProjected
             && missingBodyLumpOwnerProjections.size() == 1u
             && !missingBodyLumpOwnerProjections.front()
                    .lumpUseIndexCoversParsedLumps
             && missingBodyLumpOwnerProjections.front()
                    .lumpUseIndexUnclassifiedLumpCount == 1u
             && missingBodyLumpOwnerProjections.front()
                    .firstUnclassifiedLumpOwnerNodeIndex
                == missingBodyLumpOwner
             && !missingBodyLumpOwnerProjections.front()
                    .lumpChainMatchesUseIndex,
         "SAB 21800 missing parsed lump owner marks body census incomplete at the exact lump");

AcisGraphFixture wrongTypeBodyLumpOwnerFixture = bodyLumpChainFixture;
const int wrongTypeBodyLumpOwner =
    wrongTypeBodyLumpOwnerFixture.addNode("lump", 4u);
wrongTypeBodyLumpOwnerFixture.link(
    wrongTypeBodyLumpOwner, 3u, bodyLumpRoot.shell);
DRW_AcisModel wrongTypeBodyLumpOwnerModel;
DRW_AcisRootedProjectionReport wrongTypeBodyLumpOwnerReport;
std::vector<DRW_AcisBodyProjection> wrongTypeBodyLumpOwnerProjections;
const bool wrongTypeBodyLumpOwnerParsedAndProjected = parseAndProjectAcis21800(
    wrongTypeBodyLumpOwnerFixture, wrongTypeBodyLumpOwnerModel,
    wrongTypeBodyLumpOwnerProjections, wrongTypeBodyLumpOwnerReport);
t.expect(wrongTypeBodyLumpOwnerParsedAndProjected
             && wrongTypeBodyLumpOwnerProjections.size() == 1u
             && !wrongTypeBodyLumpOwnerProjections.front()
                    .lumpUseIndexCoversParsedLumps
             && wrongTypeBodyLumpOwnerProjections.front()
                    .lumpUseIndexUnclassifiedLumpCount == 1u
             && wrongTypeBodyLumpOwnerProjections.front()
                    .firstUnclassifiedLumpOwnerNodeIndex
                == wrongTypeBodyLumpOwner
             && !wrongTypeBodyLumpOwnerProjections.front()
                    .lumpChainMatchesUseIndex,
         "SAB 21800 wrong-type parsed lump owner prevents a complete body census");

AcisGraphFixture cyclicBodyLumpFixture = bodyLumpChainFixture;
cyclicBodyLumpFixture.link(bodyLumpRoot.lump, 1u, laterBodyLump);
DRW_AcisModel cyclicBodyLumpModel;
DRW_AcisRootedProjectionReport cyclicBodyLumpReport;
std::vector<DRW_AcisBodyProjection> cyclicBodyLumpProjections;
const bool cyclicBodyLumpParsedAndProjected = parseAndProjectAcis21800(
    cyclicBodyLumpFixture, cyclicBodyLumpModel,
    cyclicBodyLumpProjections, cyclicBodyLumpReport);
t.expect(cyclicBodyLumpParsedAndProjected
             && cyclicBodyLumpProjections.size() == 1u
             && cyclicBodyLumpProjections.front().lumpChainCycleDetected
             && !cyclicBodyLumpProjections.front().lumpChainNullTerminated
             && cyclicBodyLumpProjections.front()
                    .firstRepeatedLumpChainNodeIndex == laterBodyLump
             && cyclicBodyLumpProjections.front().lumpNextNodeIndices
                == std::vector<int>{bodyLumpRoot.lump, laterBodyLump}
             && !cyclicBodyLumpProjections.front()
                    .lumpChainMatchesUseIndex,
         "SAB 21800 body lump cycle remains distinct from a complete null-terminated chain");

AcisGraphFixture wrongTypeBodyLumpNextFixture = bodyLumpChainFixture;
wrongTypeBodyLumpNextFixture.link(laterBodyLump, 1u,
                                  bodyLumpRoot.point0);
DRW_AcisModel wrongTypeBodyLumpNextModel;
DRW_AcisRootedProjectionReport wrongTypeBodyLumpNextReport;
std::vector<DRW_AcisBodyProjection> wrongTypeBodyLumpNextProjections;
const bool wrongTypeBodyLumpNextProjected = parseAndProjectAcis21800(
    wrongTypeBodyLumpNextFixture, wrongTypeBodyLumpNextModel,
    wrongTypeBodyLumpNextProjections, wrongTypeBodyLumpNextReport);
t.expect(!wrongTypeBodyLumpNextProjected
             && wrongTypeBodyLumpNextProjections.empty()
             && wrongTypeBodyLumpNextReport.failure
                == DRW_AcisProjectionFailure::InvalidReference
             && wrongTypeBodyLumpNextReport.failedNodeIndex == laterBodyLump
             && wrongTypeBodyLumpNextReport.failedPointerOrdinal == 1u,
         "SAB 21800 wrong-type traversed body lump-next target is refused transactionally at its exact slot");

const auto exactBodyLumpBudgetBoundary = [&](bool outputBudget) {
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
                bodyLumpChainModel, trial, trialReport, limits)) {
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
                bodyLumpChainModel, trial, trialReport, limits))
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
            bodyLumpChainModel, exact, exactReport, exactLimits);
    if (outputBudget)
        --exactLimits.maxOutputItems;
    else
        --exactLimits.maxExtractionWorkUnits;
    std::vector<DRW_AcisBodyProjection> under(1u);
    DRW_AcisRootedProjectionReport underReport;
    const bool underFits = drw_extractAcisBodyWireframes(
        bodyLumpChainModel, under, underReport, exactLimits);
    return exactFits && !underFits && under.empty()
        && underReport.failure == DRW_AcisProjectionFailure::ResourceLimit;
};
t.expect(exactBodyLumpBudgetBoundary(true),
         "SAB 21800 body lump census admits exact output budget and refuses one item under transactionally");
t.expect(exactBodyLumpBudgetBoundary(false),
         "SAB 21800 body lump census admits exact extraction-work budget and refuses one unit under transactionally");

}
}
