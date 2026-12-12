namespace {
void testAcisRootedProjectionCoverageFlags(
        TestContext& t, const AcisRootedBodyProjectionBaseState& base,
        const AcisRootedProjectionCoverageState& state) {
    const SyntheticAcisBody& first = base.first;
    const DRW_AcisBodyProjection& firstProjection = base.projections.front();
    const bool sourceLinkProjectionReady = state.projectionReady;
    const DRW_AcisBodyProjection& noProjection = state.noProjection;
    const DRW_AcisBodyProjection& gapFreeSubset = state.gapFreeSubset;
    DRW_AcisBodyProjection reorderedGraphLinkGroups = gapFreeSubset;
    std::stable_sort(
        reorderedGraphLinkGroups.graphLinks.begin(),
        reorderedGraphLinkGroups.graphLinks.end(),
        [](const DRW_AcisBodyGraphLink& lhs,
           const DRW_AcisBodyGraphLink& rhs) {
            return lhs.sourceNodeIndex > rhs.sourceNodeIndex;
        });
    t.expect(sourceLinkProjectionReady
                 && drw_acisProjectionCoverage(reorderedGraphLinkGroups)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetNoKnownGaps,
             "ACIS coverage joins retained pointer rows by identity independent of source-group order");
    const std::array<std::size_t DRW_AcisProjectionReport::*, 11>
        knownGapCounters {{
            &DRW_AcisProjectionReport::unsupportedPatternNodeCount,
            &DRW_AcisProjectionReport::unsupportedWireNodeCount,
            &DRW_AcisProjectionReport::unsupportedSubshellNodeCount,
            &DRW_AcisProjectionReport::unsupportedPCurveNodeCount,
            &DRW_AcisProjectionReport::unsupportedCurveNodeCount,
            &DRW_AcisProjectionReport::unsupportedSurfaceNodeCount,
            &DRW_AcisProjectionReport::verticesWithoutResolvedPoint,
            &DRW_AcisProjectionReport::edgesWithoutResolvedEndpointPair,
            &DRW_AcisProjectionReport::edgesWithoutCurveFlag,
            &DRW_AcisProjectionReport::facesWithoutSurfaceFlag,
            &DRW_AcisProjectionReport::facesWithoutLoop
        }};
    bool everyKnownGapDetected = true;
    for (std::size_t DRW_AcisProjectionReport::*counter : knownGapCounters) {
        DRW_AcisBodyProjection candidate = gapFreeSubset;
        candidate.report.*counter = 1u;
        everyKnownGapDetected = everyKnownGapDetected
            && drw_acisProjectionCoverage(candidate)
                == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps;
    }
    t.expect(drw_acisProjectionCoverage(noProjection)
                     == DRW_AcisProjectionCoverage::NotProjected
                 && drw_acisProjectionCoverage(firstProjection)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(gapFreeSubset)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetNoKnownGaps
                 && everyKnownGapDetected
                 && gapFreeSubset.report.bodyTransformPresent
                 && !gapFreeSubset.report.bodyTransformsApplied
                 && !gapFreeSubset.report.sourceUnitScaleApplied
                 && !gapFreeSubset.report.brepValidityChecked,
             "ACIS coverage classifies only known projection gaps, not transform, unit, or B-rep validity");
    DRW_AcisBodyProjection missingBodyIdentity = gapFreeSubset;
    missingBodyIdentity.bodyNodeIndex = -1;
    DRW_AcisBodyProjection missingReachableBody = gapFreeSubset;
    for (int& nodeIndex : missingReachableBody.reachableNodeIndices) {
        if (nodeIndex == missingReachableBody.bodyNodeIndex)
            nodeIndex = -1;
    }
    DRW_AcisBodyProjection staleModelNodeCount = gapFreeSubset;
    ++staleModelNodeCount.report.modelNodeCount;
    const std::array<std::size_t DRW_AcisProjectionReport::*, 3>
        projectedGeometryCounts {{
            &DRW_AcisProjectionReport::vertexCount,
            &DRW_AcisProjectionReport::edgeCount,
            &DRW_AcisProjectionReport::faceCount
        }};
    bool everyGeometryCountMismatchDetected = true;
    for (std::size_t DRW_AcisProjectionReport::*count : projectedGeometryCounts) {
        DRW_AcisBodyProjection candidate = gapFreeSubset;
        ++(candidate.report.*count);
        everyGeometryCountMismatchDetected =
            everyGeometryCountMismatchDetected
            && drw_acisProjectionCoverage(candidate)
                == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps;
    }
    DRW_AcisBodyProjection duplicateLumpRow = gapFreeSubset;
    if (!duplicateLumpRow.wireframe.lumps.empty())
        duplicateLumpRow.wireframe.lumps.push_back(
            duplicateLumpRow.wireframe.lumps.front());
    DRW_AcisBodyProjection duplicateShellRow = gapFreeSubset;
    if (!duplicateShellRow.wireframe.shells.empty())
        duplicateShellRow.wireframe.shells.push_back(
            duplicateShellRow.wireframe.shells.front());
    DRW_AcisBodyProjection duplicateFaceRow = gapFreeSubset;
    if (!duplicateFaceRow.wireframe.faces.empty()) {
        duplicateFaceRow.wireframe.faces.push_back(
            duplicateFaceRow.wireframe.faces.front());
        ++duplicateFaceRow.report.faceCount;
    }
    const bool hasRootedParentRows =
        !gapFreeSubset.wireframe.lumps.empty()
        && !gapFreeSubset.wireframe.shells.empty()
        && !gapFreeSubset.wireframe.faces.empty();
    DRW_AcisBodyProjection mismatchedLumpBody = gapFreeSubset;
    DRW_AcisBodyProjection mismatchedShellLump = gapFreeSubset;
    DRW_AcisBodyProjection mismatchedFaceShell = gapFreeSubset;
    if (hasRootedParentRows) {
        mismatchedLumpBody.wireframe.lumps.front().bodyNodeIndex =
            std::numeric_limits<int>::max();
        mismatchedShellLump.wireframe.shells.front().lumpNodeIndex =
            std::numeric_limits<int>::max();
        mismatchedFaceShell.wireframe.faces.front().shellNodeIndex =
            std::numeric_limits<int>::max();
    }
    const bool hasRootedGeometryRows =
        !gapFreeSubset.wireframe.vertices.empty()
        && !gapFreeSubset.wireframe.edges.empty()
        && !gapFreeSubset.wireframe.faces.empty()
        && !gapFreeSubset.wireframe.faces.front().loops.empty();
    bool hasTypedGraphLinkRows = false;
    bool everyTypedGraphLinkMutationDetected = true;
    if (hasRootedGeometryRows
        && !gapFreeSubset.lumpNodeIndices.empty()
        && !gapFreeSubset.wireframe.lumps.empty()
        && !gapFreeSubset.wireframe.shells.empty()
        && gapFreeSubset.bodyTransformNodeIndex >= 0
        && !gapFreeSubset.wireframe.faces.front().loops.front()
                .coedgeNodeIndices.empty()) {
        const DRW_AcisFace& face = gapFreeSubset.wireframe.faces.front();
        const DRW_AcisFaceLoop& loop = face.loops.front();
        const DRW_AcisLump& lump = gapFreeSubset.wireframe.lumps.front();
        const DRW_AcisShell& shell = gapFreeSubset.wireframe.shells.front();
        const int bodyNodeIndex = gapFreeSubset.bodyNodeIndex;
        const int coedgeNodeIndex = loop.coedgeNodeIndices.front();
        const std::array<int, 21> linkSources {{
            bodyNodeIndex, bodyNodeIndex,
            lump.nodeIndex, lump.nodeIndex, lump.nodeIndex,
            shell.nodeIndex, shell.nodeIndex, shell.nodeIndex,
            face.nodeIndex, face.nodeIndex, face.nodeIndex, face.nodeIndex,
            loop.nodeIndex, loop.nodeIndex, loop.nodeIndex,
            coedgeNodeIndex, coedgeNodeIndex, coedgeNodeIndex,
            coedgeNodeIndex, coedgeNodeIndex, coedgeNodeIndex
        }};
        const std::array<std::size_t, 21> linkOrdinals {{
            1u, 3u,
            1u, 2u, 3u,
            1u, 3u, 5u,
            1u, 2u, 3u, 5u,
            1u, 2u, 3u,
            1u, 2u, 3u, 4u, 5u, 6u
        }};
        hasTypedGraphLinkRows = true;
        for (std::size_t index = 0u; index < linkSources.size(); ++index) {
            DRW_AcisBodyProjection candidate = gapFreeSubset;
            const bool changed = setProjectionGraphLinkTarget(
                candidate, linkSources[index], linkOrdinals[index],
                std::numeric_limits<int>::max());
            hasTypedGraphLinkRows = hasTypedGraphLinkRows && changed;
            everyTypedGraphLinkMutationDetected =
                everyTypedGraphLinkMutationDetected && changed
                && drw_acisProjectionCoverage(candidate)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps;
        }
    } else {
        everyTypedGraphLinkMutationDetected = false;
    }
    DRW_AcisBodyProjection mismatchedVertexEdgeIncidence = gapFreeSubset;
    bool vertexEdgeIncidenceControlDetected = false;
    if (gapFreeSubset.wireframe.vertices.size() >= 2u
        && !gapFreeSubset.wireframe.edges.empty()
        && !gapFreeSubset.reachableNodeIndices.empty()) {
        const int vertex0 =
            gapFreeSubset.wireframe.vertices[0].nodeIndex;
        const int vertex1 =
            gapFreeSubset.wireframe.vertices[1].nodeIndex;
        const int edgeSource =
            gapFreeSubset.wireframe.edges.front().nodeIndex;
        const int maximumReachable = *std::max_element(
            gapFreeSubset.reachableNodeIndices.begin(),
            gapFreeSubset.reachableNodeIndices.end());
        if (maximumReachable < std::numeric_limits<int>::max()) {
            const int detachedEdgeSource = maximumReachable + 1;
            std::vector<DRW_AcisBodyGraphLink> detachedEdgeLinks;
            for (const DRW_AcisBodyGraphLink& link :
                     mismatchedVertexEdgeIncidence.graphLinks) {
                if (link.sourceNodeIndex != edgeSource)
                    continue;
                DRW_AcisBodyGraphLink detachedLink = link;
                detachedLink.sourceNodeIndex = detachedEdgeSource;
                if (detachedLink.pointerOrdinal == 1u
                    || detachedLink.pointerOrdinal == 2u)
                    detachedLink.targetNodeIndex = vertex1;
                detachedEdgeLinks.push_back(detachedLink);
            }
            if (detachedEdgeLinks.size() == 5u) {
                mismatchedVertexEdgeIncidence.graphLinks.insert(
                    mismatchedVertexEdgeIncidence.graphLinks.end(),
                    detachedEdgeLinks.begin(), detachedEdgeLinks.end());
                mismatchedVertexEdgeIncidence.reachableNodeIndices.push_back(
                    detachedEdgeSource);
                mismatchedVertexEdgeIncidence.report.modelNodeCount =
                    mismatchedVertexEdgeIncidence.reachableNodeIndices.size();
                const bool detachedRowIsOtherwiseCoherent =
                    drw_acisProjectionCoverage(mismatchedVertexEdgeIncidence)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetNoKnownGaps;
                const bool redirectedVertex = setProjectionGraphLinkTarget(
                    mismatchedVertexEdgeIncidence, vertex0, 1u,
                    detachedEdgeSource);
                vertexEdgeIncidenceControlDetected =
                    detachedRowIsOtherwiseCoherent && redirectedVertex
                    && drw_acisProjectionCoverage(
                           mismatchedVertexEdgeIncidence)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps;
            }
        }
    }
    t.expect(vertexEdgeIncidenceControlDetected,
             "ACIS coverage rejects a vertex-to-edge link that is not incident to that vertex");
    DRW_AcisBodyProjection missingVertexSource = gapFreeSubset;
    DRW_AcisBodyProjection mismatchedVertexPoint = gapFreeSubset;
    DRW_AcisBodyProjection missingEdgeSource = gapFreeSubset;
    DRW_AcisBodyProjection mismatchedEdgeEndpoint = gapFreeSubset;
    DRW_AcisBodyProjection mismatchedEdgeCoedge = gapFreeSubset;
    DRW_AcisBodyProjection mismatchedEdgeCurve = gapFreeSubset;
    DRW_AcisBodyProjection mismatchedEdgeLinkOrdinal = gapFreeSubset;
    DRW_AcisBodyProjection mismatchedEdgeLinkTarget = gapFreeSubset;
    DRW_AcisBodyProjection negativeGraphLinkSource = gapFreeSubset;
    DRW_AcisBodyProjection malformedNonGeometryLinkOrdinal = gapFreeSubset;
    DRW_AcisBodyProjection duplicateGraphLinkSourceGroup = gapFreeSubset;
    DRW_AcisBodyProjection unreachableVertexSource = gapFreeSubset;
    DRW_AcisBodyProjection duplicateReachableNode = gapFreeSubset;
    DRW_AcisBodyProjection malformedNegativeGraphLinkTarget = gapFreeSubset;
    DRW_AcisBodyProjection missingFaceSource = gapFreeSubset;
    DRW_AcisBodyProjection mismatchedFaceLoop = gapFreeSubset;
    DRW_AcisBodyProjection mismatchedFaceSurface = gapFreeSubset;
    if (hasRootedGeometryRows) {
        missingVertexSource.wireframe.vertices.front().nodeIndex =
            std::numeric_limits<int>::max();
        mismatchedVertexPoint.wireframe.vertices.front().pointNodeIndex =
            std::numeric_limits<int>::max();
        missingEdgeSource.wireframe.edges.front().nodeIndex =
            std::numeric_limits<int>::max();
        mismatchedEdgeEndpoint.wireframe.edges.front().endVertexNodeIndex =
            std::numeric_limits<int>::max();
        mismatchedEdgeCoedge.wireframe.edges.front().coedgeNodeIndex =
            std::numeric_limits<int>::max();
        mismatchedEdgeCurve.wireframe.edges.front().curveNodeIndex =
            std::numeric_limits<int>::max();
        const int vertexSourceNode =
            unreachableVertexSource.wireframe.vertices.front().nodeIndex;
        const auto reachableVertex = std::find(
            unreachableVertexSource.reachableNodeIndices.begin(),
            unreachableVertexSource.reachableNodeIndices.end(),
            vertexSourceNode);
        if (reachableVertex != unreachableVertexSource.reachableNodeIndices.end()) {
            unreachableVertexSource.reachableNodeIndices.erase(reachableVertex);
            unreachableVertexSource.report.modelNodeCount =
                unreachableVertexSource.reachableNodeIndices.size();
        }
        duplicateReachableNode.reachableNodeIndices.push_back(
            duplicateReachableNode.bodyNodeIndex);
        duplicateReachableNode.report.modelNodeCount =
            duplicateReachableNode.reachableNodeIndices.size();
        for (DRW_AcisBodyGraphLink& link :
                 mismatchedEdgeLinkOrdinal.graphLinks) {
            if (link.sourceNodeIndex
                    == mismatchedEdgeLinkOrdinal.wireframe.edges.front().nodeIndex
                && link.pointerOrdinal == 2u) {
                link.pointerOrdinal = 1u;
                break;
            }
        }
        for (DRW_AcisBodyGraphLink& link :
                 mismatchedEdgeLinkTarget.graphLinks) {
            if (link.sourceNodeIndex
                    == mismatchedEdgeLinkTarget.wireframe.edges.front().nodeIndex
                && link.pointerOrdinal == 4u) {
                link.targetNodeIndex = std::numeric_limits<int>::max();
                break;
            }
        }
        if (!negativeGraphLinkSource.graphLinks.empty()) {
            negativeGraphLinkSource.graphLinks.front().sourceNodeIndex = -1;
            malformedNonGeometryLinkOrdinal.graphLinks.front()
                .pointerOrdinal = 1u;
            malformedNegativeGraphLinkTarget.graphLinks.front()
                .targetNodeIndex = -2;
            std::size_t firstGroupCount = 1u;
            while (firstGroupCount
                       < duplicateGraphLinkSourceGroup.graphLinks.size()
                   && duplicateGraphLinkSourceGroup
                              .graphLinks[firstGroupCount].sourceNodeIndex
                       == duplicateGraphLinkSourceGroup
                              .graphLinks.front().sourceNodeIndex) {
                ++firstGroupCount;
            }
            for (std::size_t index = 0u; index < firstGroupCount; ++index) {
                duplicateGraphLinkSourceGroup.graphLinks.push_back(
                    duplicateGraphLinkSourceGroup.graphLinks[index]);
            }
        }
        missingFaceSource.wireframe.faces.front().nodeIndex =
            std::numeric_limits<int>::max();
        mismatchedFaceLoop.wireframe.faces.front().loops.front().nodeIndex =
            std::numeric_limits<int>::max();
        mismatchedFaceSurface.wireframe.faces.front().surfaceNodeIndex =
            std::numeric_limits<int>::max();
    }
    t.expect(drw_acisProjectionCoverage(missingBodyIdentity)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(missingReachableBody)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(staleModelNodeCount)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && everyGeometryCountMismatchDetected
                 && drw_acisProjectionCoverage(duplicateLumpRow)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(duplicateShellRow)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(duplicateFaceRow)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && hasRootedParentRows
                 && drw_acisProjectionCoverage(mismatchedLumpBody)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(mismatchedShellLump)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(mismatchedFaceShell)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
             "ACIS coverage rejects stale counts, hierarchy row counts, and mismatched retained parent identities");
    t.expect(hasRootedGeometryRows
                 && drw_acisProjectionCoverage(missingVertexSource)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(mismatchedVertexPoint)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(missingEdgeSource)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(mismatchedEdgeEndpoint)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(mismatchedEdgeCoedge)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(mismatchedEdgeCurve)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(mismatchedEdgeLinkOrdinal)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(mismatchedEdgeLinkTarget)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(negativeGraphLinkSource)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(
                        malformedNonGeometryLinkOrdinal)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(
                        duplicateGraphLinkSourceGroup)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(unreachableVertexSource)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(duplicateReachableNode)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(
                        malformedNegativeGraphLinkTarget)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(missingFaceSource)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(mismatchedFaceLoop)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && drw_acisProjectionCoverage(mismatchedFaceSurface)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && hasTypedGraphLinkRows
                 && everyTypedGraphLinkMutationDetected,
             "ACIS coverage reconciles body, hierarchy, geometry, loop, and coedge identities against graph-link rows");
}

void verifyAcisAnalyticCoverageAndLinks(
        TestContext& t, const SyntheticAcisBody& first,
        const DRW_AcisBodyProjection& firstProjection,
        const DRW_AcisBodyProjection& gapFreeSubset) {
    DRW_AcisBodyProjection missingEdgeStartObservation = gapFreeSubset;
    if (!missingEdgeStartObservation.wireframe.edges.empty())
        missingEdgeStartObservation.wireframe.edges.front().hasStart = false;
    DRW_AcisBodyProjection missingEdgeEndObservation = gapFreeSubset;
    if (!missingEdgeEndObservation.wireframe.edges.empty())
        missingEdgeEndObservation.wireframe.edges.front().hasEnd = false;
    DRW_AcisBodyProjection missingEdgeCurveObservation = gapFreeSubset;
    if (!missingEdgeCurveObservation.wireframe.edges.empty())
        missingEdgeCurveObservation.wireframe.edges.front().hasCurve = false;
    DRW_AcisBodyProjection missingFaceSurfaceObservation = gapFreeSubset;
    if (!missingFaceSurfaceObservation.wireframe.faces.empty())
        missingFaceSurfaceObservation.wireframe.faces.front().hasSurface = false;
    DRW_AcisBodyProjection missingFaceLoopObservation = gapFreeSubset;
    if (!missingFaceLoopObservation.wireframe.faces.empty()) {
        DRW_AcisFace& face = missingFaceLoopObservation.wireframe.faces.front();
        face.loops.clear();
        face.loopNextNodeIndices.clear();
    }
    t.expect(!missingEdgeStartObservation.wireframe.edges.empty()
                 && drw_acisProjectionCoverage(missingEdgeStartObservation)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && !missingEdgeEndObservation.wireframe.edges.empty()
                 && drw_acisProjectionCoverage(missingEdgeEndObservation)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && !missingEdgeCurveObservation.wireframe.edges.empty()
                 && drw_acisProjectionCoverage(missingEdgeCurveObservation)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && !missingFaceSurfaceObservation.wireframe.faces.empty()
                 && drw_acisProjectionCoverage(missingFaceSurfaceObservation)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && !missingFaceLoopObservation.wireframe.faces.empty()
                 && drw_acisProjectionCoverage(missingFaceLoopObservation)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
             "ACIS rooted coverage detects missing geometry observations even when counters are zero");
    const auto ellipseCoverageFor = [&gapFreeSubset](
        const DRW_Coord& normal, const DRW_Coord& majorAxis,
        double ratio) {
        DRW_AcisBodyProjection candidate = gapFreeSubset;
        if (candidate.wireframe.edges.empty())
            return DRW_AcisProjectionCoverage::NotProjected;
        DRW_AcisEdge& edge = candidate.wireframe.edges.front();
        edge.hasCurve = true;
        edge.curveType = DRW_AcisCurve::Ellipse;
        edge.p1 = normal;
        edge.p2 = majorAxis;
        edge.ratio = ratio;
        return drw_acisProjectionCoverage(candidate);
    };
    t.expect(ellipseCoverageFor(DRW_Coord(0.0, 0.0, 1.0),
                                DRW_Coord(1.0, 0.0, 0.0), 0.5)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetNoKnownGaps
                 && ellipseCoverageFor(DRW_Coord(0.0, 0.0, 0.0),
                                       DRW_Coord(1.0, 0.0, 0.0), 0.5)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && ellipseCoverageFor(DRW_Coord(0.0, 0.0, 1.0),
                                       DRW_Coord(0.0, 0.0, 0.0), 0.5)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && ellipseCoverageFor(DRW_Coord(0.0, 0.0, 1.0),
                                       DRW_Coord(1.0, 0.0, 0.0), 0.0)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && ellipseCoverageFor(DRW_Coord(0.0, 0.0, 1.0),
                                       DRW_Coord(1.0, 0.0, 0.0), -0.5)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && ellipseCoverageFor(DRW_Coord(0.0, 0.0, 1.0),
                                       DRW_Coord(1.0, 0.0, 0.0),
                                       std::numeric_limits<double>::quiet_NaN())
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && ellipseCoverageFor(DRW_Coord(0.0, 0.0, 1.0),
                                       DRW_Coord(1.0, 0.0, 0.0),
                                       std::numeric_limits<double>::infinity())
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
             "ACIS rooted coverage requires a nondegenerate ellipse frame and a finite positive ratio without assuming its direction");
    const auto planeCoverageFor = [&gapFreeSubset](
        const DRW_Coord& normal) {
        DRW_AcisBodyProjection candidate = gapFreeSubset;
        if (candidate.wireframe.faces.empty())
            return DRW_AcisProjectionCoverage::NotProjected;
        DRW_AcisFace& face = candidate.wireframe.faces.front();
        face.hasSurface = true;
        face.surfaceType = DRW_AcisSurface::Plane;
        face.p1 = normal;
        return drw_acisProjectionCoverage(candidate);
    };
    t.expect(planeCoverageFor(DRW_Coord(0.0, 0.0, 2.0))
                     == DRW_AcisProjectionCoverage::ProjectedSubsetNoKnownGaps
                 && planeCoverageFor(DRW_Coord(0.0, 0.0, 0.0))
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && planeCoverageFor(DRW_Coord(
                        0.0, std::numeric_limits<double>::infinity(), 1.0))
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
             "ACIS rooted coverage requires a finite nonzero plane normal without requiring unit length");
    const auto sphereCoverageFor = [&gapFreeSubset](double radius) {
        DRW_AcisBodyProjection candidate = gapFreeSubset;
        if (candidate.wireframe.faces.empty())
            return DRW_AcisProjectionCoverage::NotProjected;
        DRW_AcisFace& face = candidate.wireframe.faces.front();
        face.hasSurface = true;
        face.surfaceType = DRW_AcisSurface::Sphere;
        face.majorRadius = radius;
        return drw_acisProjectionCoverage(candidate);
    };
    t.expect(sphereCoverageFor(-7.5)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetNoKnownGaps
                 && sphereCoverageFor(0.0)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && sphereCoverageFor(
                        std::numeric_limits<double>::infinity())
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
             "ACIS rooted coverage requires a finite nonzero signed sphere radius");
    const auto coneCoverageFor = [&gapFreeSubset](
        const DRW_Coord& axis, const DRW_Coord& majorAxis,
        double ratio, double sineAngle, double cosineAngle) {
        DRW_AcisBodyProjection candidate = gapFreeSubset;
        if (candidate.wireframe.faces.empty())
            return DRW_AcisProjectionCoverage::NotProjected;
        DRW_AcisFace& face = candidate.wireframe.faces.front();
        face.hasSurface = true;
        face.surfaceType = DRW_AcisSurface::Cone;
        face.p0 = DRW_Coord(1.0, 2.0, 3.0);
        face.p1 = axis;
        face.p2 = majorAxis;
        face.ratio = ratio;
        face.sineAngle = sineAngle;
        face.cosineAngle = cosineAngle;
        return drw_acisProjectionCoverage(candidate);
    };
    t.expect(coneCoverageFor(DRW_Coord(0.0, 0.0, 1.0),
                             DRW_Coord(2.0, 0.0, 0.0), 0.5, 0.6, 0.8)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetNoKnownGaps
                 && coneCoverageFor(DRW_Coord(0.0, 0.0, 0.0),
                                    DRW_Coord(2.0, 0.0, 0.0),
                                    0.5, 0.6, 0.8)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && coneCoverageFor(DRW_Coord(0.0, 0.0, 1.0),
                                    DRW_Coord(0.0, 0.0, 0.0),
                                    0.5, 0.6, 0.8)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && coneCoverageFor(DRW_Coord(0.0, 0.0, 1.0),
                                    DRW_Coord(2.0, 0.0, 0.0),
                                    0.0, 0.6, 0.8)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && coneCoverageFor(DRW_Coord(0.0, 0.0, 1.0),
                                    DRW_Coord(2.0, 0.0, 0.0),
                                    0.5, 0.0, 0.0)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && coneCoverageFor(DRW_Coord(0.0, 0.0, 1.0),
                                    DRW_Coord(2.0, 0.0, 0.0),
                                    0.5, 0.6,
                                    std::numeric_limits<double>::infinity())
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
             "ACIS rooted coverage requires finite nondegenerate cone fields");
    const auto torusCoverageFor = [&gapFreeSubset](
        const DRW_Coord& axis, double majorRadius, double minorRadius) {
        DRW_AcisBodyProjection candidate = gapFreeSubset;
        if (candidate.wireframe.faces.empty())
            return DRW_AcisProjectionCoverage::NotProjected;
        DRW_AcisFace& face = candidate.wireframe.faces.front();
        face.hasSurface = true;
        face.surfaceType = DRW_AcisSurface::Torus;
        face.p0 = DRW_Coord(1.0, 2.0, 3.0);
        face.p1 = axis;
        face.majorRadius = majorRadius;
        face.minorRadius = minorRadius;
        return drw_acisProjectionCoverage(candidate);
    };
    t.expect(torusCoverageFor(DRW_Coord(0.0, 0.0, 2.0), 12.0, 2.5)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetNoKnownGaps
                 && torusCoverageFor(DRW_Coord(0.0, 0.0, 0.0),
                                     12.0, 2.5)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && torusCoverageFor(DRW_Coord(0.0, 0.0, 2.0),
                                     0.0, 2.5)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && torusCoverageFor(DRW_Coord(0.0, 0.0, 2.0),
                                     12.0, -2.5)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && torusCoverageFor(DRW_Coord(0.0, 0.0, 2.0),
                                     12.0,
                                     std::numeric_limits<double>::quiet_NaN())
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
             "ACIS rooted coverage requires a finite nondegenerate torus axis and radii");
    DRW_AcisBodyProjection nonFiniteVertex = gapFreeSubset;
    const bool hasCoverageVertex = !nonFiniteVertex.wireframe.vertices.empty();
    if (hasCoverageVertex) {
        nonFiniteVertex.wireframe.vertices.front().valid = true;
        nonFiniteVertex.wireframe.vertices.front().point.x =
            std::numeric_limits<double>::quiet_NaN();
    }
    t.expect(hasCoverageVertex
                 && drw_acisProjectionCoverage(nonFiniteVertex)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
             "ACIS rooted coverage refuses a valid-marked vertex with a non-finite point");
    DRW_AcisBodyProjection nonFiniteEdgeEndpoint = gapFreeSubset;
    const bool hasCoverageEdge = !nonFiniteEdgeEndpoint.wireframe.edges.empty();
    if (hasCoverageEdge) {
        DRW_AcisEdge& edge = nonFiniteEdgeEndpoint.wireframe.edges.front();
        edge.hasStart = true;
        edge.start.y = std::numeric_limits<double>::infinity();
    }
    DRW_AcisBodyProjection nonFiniteStraightOrigin = gapFreeSubset;
    if (!nonFiniteStraightOrigin.wireframe.edges.empty()) {
        DRW_AcisEdge& edge = nonFiniteStraightOrigin.wireframe.edges.front();
        edge.hasCurve = true;
        edge.curveType = DRW_AcisCurve::Straight;
        edge.p0.x = std::numeric_limits<double>::quiet_NaN();
        edge.p1 = DRW_Coord(1.0, 0.0, 0.0);
    }
    DRW_AcisBodyProjection nonFiniteEllipseCenter = gapFreeSubset;
    if (!nonFiniteEllipseCenter.wireframe.edges.empty()) {
        DRW_AcisEdge& edge = nonFiniteEllipseCenter.wireframe.edges.front();
        edge.hasCurve = true;
        edge.curveType = DRW_AcisCurve::Ellipse;
        edge.p0.z = std::numeric_limits<double>::infinity();
        edge.p1 = DRW_Coord(0.0, 0.0, 1.0);
        edge.p2 = DRW_Coord(1.0, 0.0, 0.0);
        edge.ratio = 0.5;
    }
    DRW_AcisBodyProjection emptyIntcurveData = gapFreeSubset;
    if (!emptyIntcurveData.wireframe.edges.empty()) {
        DRW_AcisEdge& edge = emptyIntcurveData.wireframe.edges.front();
        edge.hasCurve = true;
        edge.curveType = DRW_AcisCurve::Intcurve;
        edge.controlPoints.clear();
    }
    DRW_AcisBodyProjection nonFinitePlaneOrigin = gapFreeSubset;
    if (!nonFinitePlaneOrigin.wireframe.faces.empty()) {
        DRW_AcisFace& face = nonFinitePlaneOrigin.wireframe.faces.front();
        face.hasSurface = true;
        face.surfaceType = DRW_AcisSurface::Plane;
        face.p0.x = std::numeric_limits<double>::quiet_NaN();
        face.p1 = DRW_Coord(0.0, 0.0, 1.0);
    }
    DRW_AcisBodyProjection nonFiniteSphereCenter = gapFreeSubset;
    if (!nonFiniteSphereCenter.wireframe.faces.empty()) {
        DRW_AcisFace& face = nonFiniteSphereCenter.wireframe.faces.front();
        face.hasSurface = true;
        face.surfaceType = DRW_AcisSurface::Sphere;
        face.p0.y = std::numeric_limits<double>::infinity();
        face.majorRadius = 2.0;
    }
    t.expect(hasCoverageEdge
                 && drw_acisProjectionCoverage(nonFiniteEdgeEndpoint)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && !nonFiniteStraightOrigin.wireframe.edges.empty()
                 && drw_acisProjectionCoverage(nonFiniteStraightOrigin)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && !nonFiniteEllipseCenter.wireframe.edges.empty()
                 && drw_acisProjectionCoverage(nonFiniteEllipseCenter)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && !emptyIntcurveData.wireframe.edges.empty()
                 && drw_acisProjectionCoverage(emptyIntcurveData)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && !nonFinitePlaneOrigin.wireframe.faces.empty()
                 && drw_acisProjectionCoverage(nonFinitePlaneOrigin)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                 && !nonFiniteSphereCenter.wireframe.faces.empty()
                 && drw_acisProjectionCoverage(nonFiniteSphereCenter)
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
             "ACIS rooted coverage classifies non-finite endpoint and analytic geometry fields");
    std::size_t bodyPointerLinks = 0;
    bool retainedNullPointer = false;
    bool retainedLumpPointer = false;
    bool retainedTransformPointer = false;
    for (const DRW_AcisBodyGraphLink& link : firstProjection.graphLinks) {
        if (link.sourceNodeIndex != first.body)
            continue;
        ++bodyPointerLinks;
        if (link.pointerOrdinal == 0u && link.targetNodeIndex == -1)
            retainedNullPointer = true;
        if (link.pointerOrdinal == 1u && link.targetNodeIndex == first.lump)
            retainedLumpPointer = true;
        if (link.pointerOrdinal == 3u
            && link.targetNodeIndex == first.transform)
            retainedTransformPointer = true;
    }
    t.expect(bodyPointerLinks == 4u && retainedNullPointer
                 && retainedLumpPointer && retainedTransformPointer,
             "ACIS rooted graph links preserve pointer ordinals and null slots");
}

template <typename Next>
void withAcisCoedgeCoverageControls(const SyntheticAcisBody& first,
        const DRW_AcisBodyProjection& gapFreeSubset, const Next& next) {
    DRW_AcisBodyProjection missingShellFaceRows = gapFreeSubset;
    missingShellFaceRows.wireframe.shells.clear();
    DRW_AcisBodyProjection missingFaceSense = gapFreeSubset;
    if (!missingFaceSense.wireframe.faces.empty())
        missingFaceSense.wireframe.faces.front().hasSense = false;
    DRW_AcisBodyProjection missingCoedgeSense = gapFreeSubset;
    if (!missingCoedgeSense.wireframe.faces.empty()
        && !missingCoedgeSense.wireframe.faces.front().loops.empty()
        && !missingCoedgeSense.wireframe.faces.front().loops.front()
                .coedgeSenseFlags.empty())
        missingCoedgeSense.wireframe.faces.front().loops.front()
            .coedgeSenseFlags.front() = -1;
    DRW_AcisBodyProjection inconsistentCoedgeOrientedEndpoint =
        gapFreeSubset;
    if (!inconsistentCoedgeOrientedEndpoint.wireframe.faces.empty()
        && !inconsistentCoedgeOrientedEndpoint.wireframe.faces.front()
                .loops.empty()
        && !inconsistentCoedgeOrientedEndpoint.wireframe.faces.front()
                .loops.front().coedgeOrientedStartVertexNodeIndices.empty()) {
        inconsistentCoedgeOrientedEndpoint.wireframe.faces.front()
            .loops.front().coedgeOrientedStartVertexNodeIndices.front() += 1;
    }
    DRW_AcisBodyProjection inconsistentCoedgeEndpointChainObservation =
        gapFreeSubset;
    if (!inconsistentCoedgeEndpointChainObservation.wireframe.faces.empty()
        && !inconsistentCoedgeEndpointChainObservation.wireframe.faces.front()
                .loops.empty()) {
        ++inconsistentCoedgeEndpointChainObservation.wireframe.faces.front()
              .loops.front().coedgeEndpointDiscontinuityCount;
    }
    DRW_AcisBodyProjection disconnectedCoedgeEndpointChain = gapFreeSubset;
    if (!disconnectedCoedgeEndpointChain.wireframe.faces.empty()
        && !disconnectedCoedgeEndpointChain.wireframe.faces.front()
                .loops.empty()
        && !disconnectedCoedgeEndpointChain.wireframe.edges.empty()) {
        DRW_AcisFaceLoop& loop = disconnectedCoedgeEndpointChain.wireframe
                                     .faces.front().loops.front();
        loop.coedgeEdgeEndVertexNodeIndices.front() = first.vertex1;
        loop.coedgeOrientedEndVertexNodeIndices.front() = first.vertex1;
        loop.coedgeEndpointChainContinuous = false;
        loop.coedgeEndpointDiscontinuityCount = 1u;
        loop.firstCoedgeEndpointDiscontinuityNodeIndex =
            loop.coedgeNodeIndices.front();
        disconnectedCoedgeEndpointChain.wireframe.edges.front()
            .endVertexNodeIndex = first.vertex1;
    }
    next(missingShellFaceRows, missingFaceSense, missingCoedgeSense,
         inconsistentCoedgeOrientedEndpoint, inconsistentCoedgeEndpointChainObservation,
         disconnectedCoedgeEndpointChain);
}

void testAcisRootedProjectionGraphLinks(
        TestContext& t, const AcisRootedBodyProjectionBaseState& base,
        const AcisRootedProjectionCoverageState& state) {
    const SyntheticAcisBody& first = base.first;
    const DRW_AcisBodyProjection& firstProjection = base.projections.front();
    const bool sourceLinkProjectionReady = state.projectionReady;
    const DRW_AcisBodyProjection& noProjection = state.noProjection;
    const DRW_AcisBodyProjection& gapFreeSubset = state.gapFreeSubset;
    withAcisCoedgeCoverageControls(first, gapFreeSubset, [&](
            const auto& missingShellFaceRows, const auto& missingFaceSense,
            const auto& missingCoedgeSense, const auto& inconsistentCoedgeOrientedEndpoint,
            const auto& inconsistentCoedgeEndpointChainObservation,
            const auto& disconnectedCoedgeEndpointChain) {
        DRW_AcisBodyProjection misalignedCoedgeNext = gapFreeSubset;
        if (!misalignedCoedgeNext.wireframe.faces.empty()
            && !misalignedCoedgeNext.wireframe.faces.front().loops.empty()) {
            auto& next = misalignedCoedgeNext.wireframe.faces.front()
                             .loops.front().coedgeNextNodeIndices;
            if (!next.empty())
                next.pop_back();
        }
        DRW_AcisBodyProjection misalignedCoedgePrevious = gapFreeSubset;
        if (!misalignedCoedgePrevious.wireframe.faces.empty()
            && !misalignedCoedgePrevious.wireframe.faces.front().loops.empty()) {
            auto& previous = misalignedCoedgePrevious.wireframe.faces.front()
                                 .loops.front().coedgePreviousNodeIndices;
            if (!previous.empty())
                previous.pop_back();
        }
        DRW_AcisBodyProjection misalignedCoedgePartner = gapFreeSubset;
        if (!misalignedCoedgePartner.wireframe.faces.empty()
            && !misalignedCoedgePartner.wireframe.faces.front().loops.empty()) {
            auto& partner = misalignedCoedgePartner.wireframe.faces.front()
                                .loops.front().coedgePartnerNodeIndices;
            if (!partner.empty())
                partner.pop_back();
        }
        DRW_AcisBodyProjection unclosedEdgePartnerRing = gapFreeSubset;
        if (!unclosedEdgePartnerRing.wireframe.edges.empty())
            unclosedEdgePartnerRing.wireframe.edges.front()
                .coedgePartnerRingClosed = false;
        DRW_AcisBodyProjection misalignedEdgePartnerRing = gapFreeSubset;
        if (!misalignedEdgePartnerRing.wireframe.edges.empty()) {
            auto& targets = misalignedEdgePartnerRing.wireframe.edges.front()
                                .coedgePartnerRingNextNodeIndices;
            if (!targets.empty())
                targets.pop_back();
        }
        DRW_AcisBodyProjection inconsistentEdgePartnerRing = gapFreeSubset;
        if (!inconsistentEdgePartnerRing.wireframe.edges.empty()) {
            auto& targets = inconsistentEdgePartnerRing.wireframe.edges.front()
                                .coedgePartnerRingNextNodeIndices;
            if (!targets.empty())
                targets.back() = -1;
        }
        DRW_AcisBodyProjection missingEdgeUseIndex = gapFreeSubset;
        if (!missingEdgeUseIndex.wireframe.edges.empty())
            missingEdgeUseIndex.wireframe.edges.front()
                .coedgeEdgeUseNodeIndices.clear();
        DRW_AcisBodyProjection falseEdgeUseIndexClaim = gapFreeSubset;
        if (!falseEdgeUseIndexClaim.wireframe.edges.empty()) {
            DRW_AcisEdge& edge = falseEdgeUseIndexClaim.wireframe.edges.front();
            if (!edge.coedgeEdgeUseNodeIndices.empty())
                edge.coedgeEdgeUseNodeIndices.front() += 100;
        }
        DRW_AcisBodyProjection edgeUseIndexWithoutObservation = gapFreeSubset;
        if (!edgeUseIndexWithoutObservation.wireframe.edges.empty())
            edgeUseIndexWithoutObservation.wireframe.edges.front()
                .hasCoedgeEdgeUseIndexObservation = false;
        DRW_AcisBodyProjection incompleteFaceLoopIndex = gapFreeSubset;
        if (!incompleteFaceLoopIndex.wireframe.faces.empty()) {
            DRW_AcisFace& face = incompleteFaceLoopIndex.wireframe.faces.front();
            face.loopUseIndexCoversParsedLoops = false;
            face.loopUseIndexUnclassifiedLoopCount = 1u;
            face.firstUnclassifiedLoopOwnerNodeIndex = 123;
        }
        DRW_AcisBodyProjection falseFaceLoopIndexClaim = gapFreeSubset;
        if (!falseFaceLoopIndexClaim.wireframe.faces.empty()) {
            DRW_AcisFace& face = falseFaceLoopIndexClaim.wireframe.faces.front();
            if (!face.loopUseNodeIndices.empty())
                face.loopUseNodeIndices.front() += 100;
        }
        DRW_AcisBodyProjection faceLoopIndexWithoutObservation = gapFreeSubset;
        if (!faceLoopIndexWithoutObservation.wireframe.faces.empty())
            faceLoopIndexWithoutObservation.wireframe.faces.front()
                .hasLoopUseIndexObservation = false;
        DRW_AcisBodyProjection unterminatedFaceLoopChain = gapFreeSubset;
        if (!unterminatedFaceLoopChain.wireframe.faces.empty())
            unterminatedFaceLoopChain.wireframe.faces.front()
                .loopChainNullTerminated = false;
        DRW_AcisBodyProjection cyclicFaceLoopChain = gapFreeSubset;
        if (!cyclicFaceLoopChain.wireframe.faces.empty()) {
            DRW_AcisFace& face = cyclicFaceLoopChain.wireframe.faces.front();
            face.loopChainNullTerminated = false;
            face.loopChainCycleDetected = true;
            face.firstRepeatedLoopChainNodeIndex = face.loops.front().nodeIndex;
            if (!face.loopNextNodeIndices.empty())
                face.loopNextNodeIndices.back() = face.loops.front().nodeIndex;
        }
        DRW_AcisBodyProjection falseFaceLoopNextTarget = gapFreeSubset;
        if (!falseFaceLoopNextTarget.wireframe.faces.empty()) {
            DRW_AcisFace& face = falseFaceLoopNextTarget.wireframe.faces.front();
            if (!face.loopNextNodeIndices.empty())
                face.loopNextNodeIndices.front() = 123;
        }
        DRW_AcisBodyProjection faceLoopChainWithoutObservation = gapFreeSubset;
        if (!faceLoopChainWithoutObservation.wireframe.faces.empty())
            faceLoopChainWithoutObservation.wireframe.faces.front()
                .hasLoopChainObservation = false;
        DRW_AcisBodyProjection incompleteShellFaceUseIndex = gapFreeSubset;
        if (!incompleteShellFaceUseIndex.wireframe.shells.empty()) {
            DRW_AcisShell& shell =
                incompleteShellFaceUseIndex.wireframe.shells.front();
            shell.faceUseIndexCoversParsedFaces = false;
            shell.faceUseIndexUnclassifiedFaceCount = 1u;
            shell.firstUnclassifiedFaceOwnerNodeIndex = 123;
            shell.faceChainMatchesUseIndex = false;
        }
        DRW_AcisBodyProjection falseShellFaceUseIndex = gapFreeSubset;
        if (!falseShellFaceUseIndex.wireframe.shells.empty()) {
            DRW_AcisShell& shell = falseShellFaceUseIndex.wireframe.shells.front();
            if (!shell.faceUseNodeIndices.empty())
                shell.faceUseNodeIndices.front() += 100;
        }
        DRW_AcisBodyProjection shellFaceChainWithoutObservation = gapFreeSubset;
        if (!shellFaceChainWithoutObservation.wireframe.shells.empty())
            shellFaceChainWithoutObservation.wireframe.shells.front()
                .hasFaceChainObservation = false;
        DRW_AcisBodyProjection misalignedShellFaceNext = gapFreeSubset;
        if (!misalignedShellFaceNext.wireframe.shells.empty()) {
            auto& next = misalignedShellFaceNext.wireframe.shells.front()
                             .faceNextNodeIndices;
            if (!next.empty())
                next.pop_back();
        }
        DRW_AcisBodyProjection incompleteLumpShellUseIndex = gapFreeSubset;
        if (!incompleteLumpShellUseIndex.wireframe.lumps.empty()) {
            DRW_AcisLump& lump =
                incompleteLumpShellUseIndex.wireframe.lumps.front();
            lump.shellUseIndexCoversParsedShells = false;
            lump.shellUseIndexUnclassifiedShellCount = 1u;
            lump.firstUnclassifiedShellOwnerNodeIndex = 123;
            lump.shellChainMatchesUseIndex = false;
        }
        DRW_AcisBodyProjection falseLumpShellUseIndex = gapFreeSubset;
        if (!falseLumpShellUseIndex.wireframe.lumps.empty()) {
            DRW_AcisLump& lump = falseLumpShellUseIndex.wireframe.lumps.front();
            if (!lump.shellUseNodeIndices.empty())
                lump.shellUseNodeIndices.front() += 100;
        }
        DRW_AcisBodyProjection lumpShellChainWithoutObservation = gapFreeSubset;
        if (!lumpShellChainWithoutObservation.wireframe.lumps.empty())
            lumpShellChainWithoutObservation.wireframe.lumps.front()
                .hasShellChainObservation = false;
        DRW_AcisBodyProjection misalignedLumpShellNext = gapFreeSubset;
        if (!misalignedLumpShellNext.wireframe.lumps.empty()) {
            auto& next = misalignedLumpShellNext.wireframe.lumps.front()
                             .shellNextNodeIndices;
            if (!next.empty())
                next.pop_back();
        }
        DRW_AcisBodyProjection missingBodyLumpRows = gapFreeSubset;
        missingBodyLumpRows.hasLumpChainObservation = false;
        DRW_AcisBodyProjection incompleteBodyLumpUseIndex = gapFreeSubset;
        incompleteBodyLumpUseIndex.lumpUseIndexCoversParsedLumps = false;
        incompleteBodyLumpUseIndex.lumpUseIndexUnclassifiedLumpCount = 1u;
        incompleteBodyLumpUseIndex.firstUnclassifiedLumpOwnerNodeIndex = 123;
        incompleteBodyLumpUseIndex.lumpChainMatchesUseIndex = false;
        DRW_AcisBodyProjection falseBodyLumpUseIndex = gapFreeSubset;
        if (!falseBodyLumpUseIndex.lumpUseNodeIndices.empty())
            falseBodyLumpUseIndex.lumpUseNodeIndices.front() += 100;
        DRW_AcisBodyProjection misalignedBodyLumpNext = gapFreeSubset;
        if (!misalignedBodyLumpNext.lumpNextNodeIndices.empty())
            misalignedBodyLumpNext.lumpNextNodeIndices.pop_back();
        DRW_AcisBodyProjection incompleteEdgeUseIndex = gapFreeSubset;
        if (!incompleteEdgeUseIndex.wireframe.edges.empty()) {
            DRW_AcisEdge& edge = incompleteEdgeUseIndex.wireframe.edges.front();
            edge.coedgeEdgeUseIndexCoversParsedCoedges = false;
            edge.coedgeEdgeUseIndexUnclassifiedCoedgeCount = 1u;
            edge.firstUnclassifiedCoedgeEdgeUseNodeIndex = 123;
        }
        DRW_AcisBodyProjection inconsistentEdgeUseIndexCompleteness = gapFreeSubset;
        if (!inconsistentEdgeUseIndexCompleteness.wireframe.edges.empty()) {
            DRW_AcisEdge& edge =
                inconsistentEdgeUseIndexCompleteness.wireframe.edges.front();
            edge.coedgeEdgeUseIndexCoversParsedCoedges = true;
            edge.coedgeEdgeUseIndexUnclassifiedCoedgeCount = 1u;
            edge.firstUnclassifiedCoedgeEdgeUseNodeIndex = 123;
        }
        DRW_AcisBodyProjection incompleteLoopCoedgeUseIndex = gapFreeSubset;
        if (!incompleteLoopCoedgeUseIndex.wireframe.faces.empty()
            && !incompleteLoopCoedgeUseIndex.wireframe.faces.front().loops.empty()) {
            DRW_AcisFaceLoop& loop =
                incompleteLoopCoedgeUseIndex.wireframe.faces.front().loops.front();
            loop.coedgeUseIndexCoversParsedCoedges = false;
            loop.coedgeUseIndexUnclassifiedCoedgeCount = 1u;
            loop.firstUnclassifiedCoedgeOwnerNodeIndex = 123;
            loop.coedgeChainMatchesUseIndex = false;
        }
        DRW_AcisBodyProjection missingVertexPointIdentity = gapFreeSubset;
        if (!missingVertexPointIdentity.wireframe.vertices.empty())
            missingVertexPointIdentity.wireframe.vertices.front().pointNodeIndex = -1;
        DRW_AcisBodyProjection missingCurveNodeIdentity = gapFreeSubset;
        if (!missingCurveNodeIdentity.wireframe.edges.empty())
            missingCurveNodeIdentity.wireframe.edges.front().curveNodeIndex = -1;
        DRW_AcisBodyProjection missingEdgeStartVertexIdentity = gapFreeSubset;
        if (!missingEdgeStartVertexIdentity.wireframe.edges.empty())
            missingEdgeStartVertexIdentity.wireframe.edges.front()
                .startVertexNodeIndex = -1;
        DRW_AcisBodyProjection missingEdgeEndVertexIdentity = gapFreeSubset;
        if (!missingEdgeEndVertexIdentity.wireframe.edges.empty())
            missingEdgeEndVertexIdentity.wireframe.edges.front()
                .endVertexNodeIndex = -1;
        DRW_AcisBodyProjection falseLoopCoedgeUseIndex = gapFreeSubset;
        if (!falseLoopCoedgeUseIndex.wireframe.faces.empty()
            && !falseLoopCoedgeUseIndex.wireframe.faces.front().loops.empty()) {
            DRW_AcisFaceLoop& loop =
                falseLoopCoedgeUseIndex.wireframe.faces.front().loops.front();
            if (!loop.coedgeUseNodeIndices.empty())
                loop.coedgeUseNodeIndices.front() += 100;
        }
        DRW_AcisBodyProjection misalignedLoopCoedgeUseIndex = gapFreeSubset;
        if (!misalignedLoopCoedgeUseIndex.wireframe.faces.empty()
            && !misalignedLoopCoedgeUseIndex
                    .wireframe.faces.front().loops.empty()) {
            auto& uses = misalignedLoopCoedgeUseIndex.wireframe.faces.front()
                             .loops.front().coedgeUseNodeIndices;
            if (!uses.empty())
                uses.pop_back();
        }
        DRW_AcisBodyProjection loopCoedgeUseIndexWithoutObservation =
            gapFreeSubset;
        if (!loopCoedgeUseIndexWithoutObservation.wireframe.faces.empty()
            && !loopCoedgeUseIndexWithoutObservation
                    .wireframe.faces.front().loops.empty())
            loopCoedgeUseIndexWithoutObservation.wireframe.faces.front()
                .loops.front().hasCoedgeUseIndexObservation = false;
        DRW_AcisBodyProjection observedOpenLoopSubset = gapFreeSubset;
        if (!observedOpenLoopSubset.wireframe.faces.empty()
            && !observedOpenLoopSubset.wireframe.faces.front().loops.empty()) {
            DRW_AcisFaceLoop& loop =
                observedOpenLoopSubset.wireframe.faces.front().loops.front();
            loop.coedgeRingClosed = false;
            loop.coedgeRingOpen = true;
            if (!loop.coedgeNextNodeIndices.empty())
                loop.coedgeNextNodeIndices.back() = -1;
            if (!loop.coedgePreviousNodeIndices.empty())
                loop.coedgePreviousNodeIndices.front() = -1;
            if (!loop.coedgeNodeIndices.empty()) {
                setProjectionGraphLinkTarget(
                    observedOpenLoopSubset, loop.coedgeNodeIndices.back(), 1u, -1);
                setProjectionGraphLinkTarget(
                    observedOpenLoopSubset, loop.coedgeNodeIndices.front(), 2u, -1);
            }
        }
        DRW_AcisBodyProjection inconsistentOpenLoopSubset = gapFreeSubset;
        if (!inconsistentOpenLoopSubset.wireframe.faces.empty()
            && !inconsistentOpenLoopSubset.wireframe.faces.front().loops.empty()) {
            DRW_AcisFaceLoop& loop =
                inconsistentOpenLoopSubset.wireframe.faces.front().loops.front();
            loop.coedgeRingClosed = false;
            loop.coedgeRingOpen = true;
        }
        DRW_AcisBodyProjection missingContainment = gapFreeSubset;
        if (!missingContainment.wireframe.faces.empty()) {
            DRW_AcisFace& face = missingContainment.wireframe.faces.front();
            face.doubleSided = true;
            face.hasContainment = false;
        }
        DRW_AcisBodyProjection zeroDirectionStraightCurve = gapFreeSubset;
        bool zeroDirectionStraightCurveFound = false;
        for (DRW_AcisEdge& edge : zeroDirectionStraightCurve.wireframe.edges) {
            if (edge.nodeIndex >= 0) {
                edge.hasCurve = true;
                edge.curveType = DRW_AcisCurve::Straight;
                edge.p1 = DRW_Coord(0.0, 0.0, 0.0);
                zeroDirectionStraightCurveFound = true;
                break;
            }
        }
        t.expect(drw_acisProjectionCoverage(missingFaceSense)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(missingVertexPointIdentity)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(missingCurveNodeIdentity)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(
                            missingEdgeStartVertexIdentity)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(
                            missingEdgeEndVertexIdentity)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(missingCoedgeSense)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(
                            inconsistentCoedgeOrientedEndpoint)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(
                            inconsistentCoedgeEndpointChainObservation)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(
                            disconnectedCoedgeEndpointChain)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(misalignedCoedgeNext)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(misalignedCoedgePrevious)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(misalignedCoedgePartner)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(unclosedEdgePartnerRing)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(misalignedEdgePartnerRing)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(inconsistentEdgePartnerRing)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(missingEdgeUseIndex)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(falseEdgeUseIndexClaim)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(
                            edgeUseIndexWithoutObservation)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(incompleteEdgeUseIndex)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(
                            inconsistentEdgeUseIndexCompleteness)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(
                            incompleteLoopCoedgeUseIndex)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(falseLoopCoedgeUseIndex)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(
                            misalignedLoopCoedgeUseIndex)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(
                            loopCoedgeUseIndexWithoutObservation)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(incompleteFaceLoopIndex)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(falseFaceLoopIndexClaim)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(
                            faceLoopIndexWithoutObservation)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(unterminatedFaceLoopChain)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(cyclicFaceLoopChain)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(falseFaceLoopNextTarget)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(
                            faceLoopChainWithoutObservation)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(incompleteShellFaceUseIndex)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(falseShellFaceUseIndex)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(
                            shellFaceChainWithoutObservation)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(missingShellFaceRows)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(misalignedShellFaceNext)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(
                            incompleteLumpShellUseIndex)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(falseLumpShellUseIndex)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(
                            lumpShellChainWithoutObservation)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(misalignedLumpShellNext)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(missingBodyLumpRows)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(incompleteBodyLumpUseIndex)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(falseBodyLumpUseIndex)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(misalignedBodyLumpNext)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(observedOpenLoopSubset)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetNoKnownGaps
                     && drw_acisProjectionCoverage(inconsistentOpenLoopSubset)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps
                     && drw_acisProjectionCoverage(missingContainment)
                         == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
                 "ACIS coverage marks missing face/coedge orientation, misaligned incidence rows, and conditional containment as gaps");
        t.expect(zeroDirectionStraightCurveFound
                     && drw_acisProjectionCoverage(zeroDirectionStraightCurve)
                        == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
                 "ACIS rooted coverage classifies a degenerate straight-curve direction as a known gap");
        verifyAcisAnalyticCoverageAndLinks(t, first, firstProjection, gapFreeSubset);
    });
}

void testAcisRootedBodyProjectionTransforms(
        TestContext& t, const AcisRootedBodyProjectionBaseState& base) {
    const SyntheticAcisBody& first = base.first;
    const DRW_AcisModel& model = base.model;
    const auto& expectedTransformComponents = base.expectedTransformComponents;
    DRW_AcisModel noTransform = model;
    setModelPointer(noTransform, first.body, 3u, -1);
    std::vector<DRW_AcisBodyProjection> noTransformProjection;
    DRW_AcisRootedProjectionReport noTransformReport;
    t.expect(drw_extractAcisBodyWireframes(
                 noTransform, noTransformProjection, noTransformReport)
                 && noTransformProjection.size() == 2u
                 && noTransformProjection.front().transform.state
                        == DRW_AcisTransformState::Absent
                 && !noTransformProjection.front().transform.pointerResolved
                 && noTransformProjection.front().transform.rawTokens.empty()
                 && !noTransformProjection.front().report.bodyTransformPresent,
             "ACIS rooted projection distinguishes absent transform from resolved transform tokens");

    DRW_AcisModel transformWithoutLiteral = model;
    std::vector<DRW_SabToken>& transformTokens =
        transformWithoutLiteral.nodes[
            static_cast<std::size_t>(first.transform)].record.tokens;
    transformTokens.erase(
        std::remove_if(transformTokens.begin(), transformTokens.end(),
                       [](const DRW_SabToken& token) {
                           return token.tag == DRW_SabTag::LiteralStr;
                       }),
        transformTokens.end());
    std::vector<DRW_AcisBodyProjection> rawOnlyTransformProjection;
    DRW_AcisRootedProjectionReport rawOnlyTransformReport;
    t.expect(drw_extractAcisBodyWireframes(
                 transformWithoutLiteral, rawOnlyTransformProjection,
                 rawOnlyTransformReport)
                 && rawOnlyTransformProjection.size() == 2u
                 && rawOnlyTransformProjection.front().transform.state
                        == DRW_AcisTransformState::UnsupportedVariant
                 && !rawOnlyTransformProjection.front()
                        .transform.rawLiteralPresent
                 && !rawOnlyTransformProjection.front()
                        .transform.candidateComponentsPresent
                 && rawOnlyTransformProjection.front()
                        .transform.rawTokens.size() == 3u,
             "ACIS rooted projection preserves bounded non-literal transform tokens as unsupported");

    DRW_AcisModel emptyTransform = model;
    emptyTransform.nodes[static_cast<std::size_t>(first.transform)]
        .record.tokens.clear();
    std::vector<DRW_AcisBodyProjection> emptyTransformProjection;
    DRW_AcisRootedProjectionReport emptyTransformReport;
    t.expect(drw_extractAcisBodyWireframes(
                 emptyTransform, emptyTransformProjection,
                 emptyTransformReport)
                 && emptyTransformProjection.size() == 2u
                 && emptyTransformProjection.front().transform.state
                        == DRW_AcisTransformState::Invalid
                 && emptyTransformProjection.front()
                        .transform.rawTokens.empty(),
             "ACIS rooted projection distinguishes an empty transform record from a bounded alternate grammar");

    const auto rejectsTransformLiteral = [&t, &model, &first](
        const std::string& literal, const std::string& label) {
        DRW_AcisModel invalidTransform = model;
        bool replaced = false;
        for (DRW_SabToken& token : invalidTransform.nodes[
                 static_cast<std::size_t>(first.transform)].record.tokens) {
            if (token.tag == DRW_SabTag::LiteralStr) {
                token.sval = literal;
                replaced = true;
                break;
            }
        }
        std::vector<DRW_AcisBodyProjection> invalidProjection;
        DRW_AcisRootedProjectionReport invalidReport;
        const bool extracted = drw_extractAcisBodyWireframes(
            invalidTransform, invalidProjection, invalidReport);
        t.expect(replaced && extracted && invalidProjection.size() == 2u
                     && invalidProjection.front().transform.state
                            == DRW_AcisTransformState::Invalid
                     && invalidProjection.front().transform.rawLiteralPresent
                     && invalidProjection.front().transform.rawLiteral == literal
                     && !invalidProjection.front().transform
                            .candidateComponentsPresent
                     && !invalidProjection.front().report.bodyTransformsApplied,
                 label);
    };
    rejectsTransformLiteral(
        "11 22 33",
        "ACIS transform parser rejects truncated candidate but preserves it");
    const std::string thirteenValueTransform =
        "1 2 3 4 5 6 7 8 9 10 11 12 13";
    DRW_AcisModel alternateLiteralTransform = model;
    bool replacedAlternateLiteral = false;
    for (DRW_SabToken& token : alternateLiteralTransform.nodes[
             static_cast<std::size_t>(first.transform)].record.tokens) {
        if (token.tag == DRW_SabTag::LiteralStr) {
            token.sval = thirteenValueTransform;
            replacedAlternateLiteral = true;
            break;
        }
    }
    std::vector<DRW_AcisBodyProjection> alternateLiteralProjection;
    DRW_AcisRootedProjectionReport alternateLiteralReport;
    t.expect(replacedAlternateLiteral && drw_extractAcisBodyWireframes(
                 alternateLiteralTransform, alternateLiteralProjection,
                 alternateLiteralReport)
                 && alternateLiteralProjection.size() == 2u
                 && alternateLiteralProjection.front().transform.state
                        == DRW_AcisTransformState::UnsupportedVariant
                 && alternateLiteralProjection.front().transform.rawLiteral
                        == thirteenValueTransform
                 && !alternateLiteralProjection.front().transform
                        .candidateComponentsPresent
                 && alternateLiteralProjection.front().transform.rawTokens.size()
                        == 5u,
             "ACIS transform parser preserves a bounded thirteen-value profile without treating it as malformed or applying it");
    rejectsTransformLiteral("1 2 3 4 5 6 7 8 9 10 11 inf",
                            "ACIS transform parser rejects non-finite candidate values");
    rejectsTransformLiteral("1 2 3 4 5 6 7 8 9 10 x 12",
                            "ACIS transform parser rejects malformed candidate values");
    rejectsTransformLiteral("1 2 3 4 5 6 7 8 9 10 11 12 13 14",
                            "ACIS transform parser rejects values beyond the characterized alternate profile");

    DRW_AcisModel tripletTransform = model;
    std::vector<DRW_SabToken>& tripletTokens = tripletTransform.nodes[
        static_cast<std::size_t>(first.transform)].record.tokens;
    tripletTokens = {acisLocation(1.0, 0.0, 0.0),
                     acisLocation(0.0, 1.0, 0.0),
                     acisLocation(0.0, 0.0, 1.0),
                     acisLocation(11.0, 12.0, 13.0), acisDouble(0.5),
                     acisLiteral("rotation-hint")};
    std::vector<DRW_AcisBodyProjection> tripletProjection;
    DRW_AcisRootedProjectionReport tripletReport;
    t.expect(drw_extractAcisBodyWireframes(
                 tripletTransform, tripletProjection, tripletReport)
                 && tripletProjection.size() == 2u
                 && tripletProjection.front().transform.state
                        == DRW_AcisTransformState::UnsupportedVariant
                 && tripletProjection.front().transform.rawLiteralPresent
                 && tripletProjection.front().transform.rawLiteral
                        == "rotation-hint"
                 && tripletProjection.front().transform.rawLiteralTokenIndex
                        == 5u
                 && tripletProjection.front().transform.rawTokens.size() == 6u
                 && tripletProjection.front().transform.rawTokens[0].tag
                        == DRW_SabTag::LocationVec
                 && acisCoordNear(
                        tripletProjection.front().transform.rawTokens[3].vec,
                        11.0, 12.0, 13.0)
                 && tripletProjection.front().transform.rawTokens[4].tag
                        == DRW_SabTag::Double
                 && std::fabs(
                        tripletProjection.front().transform.rawTokens[4].dval
                        - 0.5) < 1e-9
                 && tripletProjection.front().transform.rawTokens[5].sval
                        == "rotation-hint"
                 && !tripletProjection.front().transform
                        .candidateComponentsPresent
                 && !tripletProjection.front().report.bodyTransformsApplied,
             "ACIS rooted projection preserves triplet-plus-scalar transform tokens as an unapplied alternate grammar");

    DRW_AcisModel unresolvedTransform = model;
    unresolvedTransform.nodes[static_cast<std::size_t>(first.body)]
        .refs[3] = -1;
    std::vector<DRW_AcisBodyProjection> unresolvedTransformProjection;
    DRW_AcisRootedProjectionReport unresolvedTransformReport;
    t.expect(!drw_extractAcisBodyWireframes(
                 unresolvedTransform, unresolvedTransformProjection,
                 unresolvedTransformReport)
                 && unresolvedTransformProjection.empty()
                 && unresolvedTransformReport.failure
                        == DRW_AcisProjectionFailure::InvalidReference
                 && unresolvedTransformReport.failedNodeIndex == first.body
                 && unresolvedTransformReport.failedPointerOrdinal == 3u,
             "ACIS rooted projection rejects an unresolved transform pointer");

    DRW_AcisModel wrongTypeTransform = model;
    setModelPointer(wrongTypeTransform, first.body, 3u, first.point0);
    std::vector<DRW_AcisBodyProjection> wrongTypeTransformProjection;
    DRW_AcisRootedProjectionReport wrongTypeTransformReport;
    t.expect(!drw_extractAcisBodyWireframes(
                 wrongTypeTransform, wrongTypeTransformProjection,
                 wrongTypeTransformReport)
                 && wrongTypeTransformProjection.empty()
                 && wrongTypeTransformReport.failure
                        == DRW_AcisProjectionFailure::InvalidReference
                 && wrongTypeTransformReport.failedNodeIndex == first.body
                 && wrongTypeTransformReport.failedPointerOrdinal == 3u,
             "ACIS rooted projection rejects a wrong-type transform pointer");

    DRW_AcisModel whitespaceTransform = model;
    const std::string whitespaceLiteral =
        "11 22 33 44 55 66 77 88 99 111 122 133 \t\n";
    bool replacedTransformLiteral = false;
    for (DRW_SabToken& token : whitespaceTransform.nodes[
             static_cast<std::size_t>(first.transform)].record.tokens) {
        if (token.tag == DRW_SabTag::LiteralStr) {
            token.sval = whitespaceLiteral;
            replacedTransformLiteral = true;
            break;
        }
    }
    std::vector<DRW_AcisBodyProjection> whitespaceProjection;
    DRW_AcisRootedProjectionReport whitespaceReport;
    const bool whitespaceExtracted = drw_extractAcisBodyWireframes(
        whitespaceTransform, whitespaceProjection, whitespaceReport);
    t.expect(replacedTransformLiteral && whitespaceExtracted
                 && whitespaceProjection.size() == 2u
                 && whitespaceProjection.front().transform.state
                        == DRW_AcisTransformState::ParsedUnapplied
                 && whitespaceProjection.front().transform.rawLiteral
                        == whitespaceLiteral
                 && whitespaceProjection.front().transform
                        .candidateComponentsPresent
                 && whitespaceProjection.front().transform.candidateComponents
                        == expectedTransformComponents
                 && !whitespaceProjection.front().report.bodyTransformsApplied,
             "ACIS transform parser accepts exact finite tuple with trailing whitespace without applying it");

    DRW_AcisModel oversizedTransform = model;
    const std::string oversizedLiteral = "0123456789abcdefg";
    bool replacedOversizedLiteral = false;
    for (DRW_SabToken& token : oversizedTransform.nodes[
             static_cast<std::size_t>(first.transform)].record.tokens) {
        if (token.tag == DRW_SabTag::LiteralStr) {
            token.sval = oversizedLiteral;
            replacedOversizedLiteral = true;
            break;
        }
    }
    DRW_SabParseLimits transformStringLimit;
    transformStringLimit.maxStringBytes = oversizedLiteral.size() - 1u;
    std::vector<DRW_AcisBodyProjection> oversizedTransformProjection(1u);
    DRW_AcisRootedProjectionReport oversizedTransformReport;
    oversizedTransformReport.bodyCount = 999u;
    const bool oversizedTransformExtracted = drw_extractAcisBodyWireframes(
        oversizedTransform, oversizedTransformProjection,
        oversizedTransformReport, transformStringLimit);
    t.expect(replacedOversizedLiteral && !oversizedTransformExtracted
                 && oversizedTransformProjection.empty()
                 && oversizedTransformReport.failure
                        == DRW_AcisProjectionFailure::ResourceLimit,
             "ACIS rooted projection rejects and clears an over-limit transform token string");

    DRW_SabParseLimits transformCumulativeStringLimit;
    transformCumulativeStringLimit.maxStringBytes = oversizedLiteral.size();
    transformCumulativeStringLimit.maxCumulativeStringBytes =
        oversizedLiteral.size();
    std::vector<DRW_AcisBodyProjection> cumulativeStringProjection(1u);
    DRW_AcisRootedProjectionReport cumulativeStringReport;
    const bool cumulativeStringExtracted = drw_extractAcisBodyWireframes(
        oversizedTransform, cumulativeStringProjection,
        cumulativeStringReport, transformCumulativeStringLimit);
    t.expect(!cumulativeStringExtracted
                 && cumulativeStringProjection.empty()
                 && cumulativeStringReport.failure
                        == DRW_AcisProjectionFailure::ResourceLimit,
             "ACIS rooted projection charges duplicated transform literal copies to the cumulative string budget");

}

void testAcisRootedComplexProjectionGraph(TestContext& t,
        const std::vector<DRW_AcisBodyProjection>& complexProjections,
        const SyntheticAcisBody& root, int secondLump, int secondShell,
        int thirdShell, int secondLoop, int secondCoedge, int thirdCoedge,
        int fourthCoedge, int secondEdge, int pcurve, int unsupportedCurve,
        int unsupportedSurface) {
    if (complexProjections.size() == 1u) {
        const DRW_AcisBodyProjection& projected = complexProjections.front();
        t.expect(projected.wireframe.vertices.size() == 2u
                     && projected.wireframe.vertices[0].nodeIndex
                        == root.vertex0
                     && projected.wireframe.vertices[0].pointNodeIndex
                        == root.point0
                     && projected.wireframe.vertices[0].valid
                     && projected.wireframe.vertices[1].nodeIndex
                        == root.vertex1
                     && projected.wireframe.vertices[1].pointNodeIndex
                        == root.point1
                     && projected.wireframe.vertices[1].valid,
                 "ACIS rooted vertices retain their exact ordinal-2 point-record identities");
        const auto includes = [&projected](int index) {
            return std::find(projected.reachableNodeIndices.begin(),
                             projected.reachableNodeIndices.end(), index)
                != projected.reachableNodeIndices.end();
        };
        t.expect(includes(secondLump) && includes(secondShell)
                     && includes(thirdShell) && includes(secondLoop)
                     && projected.wireframe.faces.size() == 1u
                     && projected.wireframe.faces.front().loops.size() == 2u
                     && projected.wireframe.faces.front().loops[0].nodeIndex
                            == secondLoop
                     && projected.wireframe.faces.front().loops[1].nodeIndex
                            == root.loop
                     && projected.wireframe.faces.front().loops[0].coedgeCount
                            == 1
                     && projected.wireframe.faces.front().loops[1].coedgeCount
                            == 3,
                 "ACIS rooted projection preserves multi-lump/shell and unsorted face-loop/coedge order");
        t.expect(projected.wireframe.faces.front().loops[0]
                         .coedgeNodeIndices == std::vector<int>{secondCoedge}
                     && projected.wireframe.faces.front().loops[1]
                         .coedgeNodeIndices
                            == std::vector<int>{root.coedge, thirdCoedge,
                                                fourthCoedge},
                 "ACIS face loops retain exact coedge identities in next-link order");
        t.expect(projected.wireframe.faces.front().loops[0]
                         .coedgeNextNodeIndices == std::vector<int>{secondCoedge}
                     && projected.wireframe.faces.front().loops[1]
                         .coedgeNextNodeIndices
                            == std::vector<int>{thirdCoedge, fourthCoedge,
                                                root.coedge},
                 "ACIS face loops retain exact next-link targets in coedge order");
        t.expect(projected.wireframe.faces.front()
                         .hasLoopChainObservation
                     && projected.wireframe.faces.front()
                            .loopChainNullTerminated
                     && !projected.wireframe.faces.front()
                            .loopChainCycleDetected
                     && projected.wireframe.faces.front()
                            .loopNextNodeIndices
                        == std::vector<int>{root.loop, -1},
                 "ACIS face projection retains exact next-loop targets and null termination");
        t.expect(projected.wireframe.faces.front().loops[0]
                         .coedgePreviousNodeIndices
                         == std::vector<int>{secondCoedge}
                     && projected.wireframe.faces.front().loops[1]
                         .coedgePreviousNodeIndices
                            == std::vector<int>{fourthCoedge, root.coedge,
                                                thirdCoedge}
                     && projected.wireframe.faces.front().loops[0]
                         .coedgePartnerNodeIndices
                         == std::vector<int>{thirdCoedge}
                     && projected.wireframe.faces.front().loops[1]
                         .coedgePartnerNodeIndices
                            == std::vector<int>{secondCoedge, fourthCoedge,
                                                root.coedge},
                 "ACIS face loops retain exact previous and partner pointer targets in coedge order");
        t.expect(projected.wireframe.faces.front().loops[0]
                         .hasCoedgeRingClosure
                     && projected.wireframe.faces.front().loops[0]
                         .coedgeRingClosed
                     && projected.wireframe.faces.front().loops[0]
                         .coedgeLinksReciprocal
                     && projected.wireframe.faces.front().loops[1]
                         .hasCoedgeRingClosure
                     && projected.wireframe.faces.front().loops[1]
                         .coedgeRingClosed
                     && projected.wireframe.faces.front().loops[1]
                         .coedgeLinksReciprocal,
                 "ACIS 21800 face-loop projection confirms closed rings have reciprocal next/previous links");
        t.expect(projected.wireframe.faces.front().loops[0]
                         .coedgeEdgeNodeIndices == std::vector<int>{root.edge}
                     && projected.wireframe.faces.front().loops[1]
                         .coedgeEdgeNodeIndices
                            == std::vector<int>{root.edge, secondEdge,
                                                root.edge},
                 "ACIS face-loop coedges retain exact edge-node incidence");
        const auto edgeCoedgeTarget = [&projected](int edgeIndex) {
            const auto found = std::find_if(
                projected.wireframe.edges.begin(),
                projected.wireframe.edges.end(),
                [edgeIndex](const DRW_AcisEdge& edge) {
                    return edge.nodeIndex == edgeIndex;
                });
            return found == projected.wireframe.edges.end()
                ? -1 : found->coedgeNodeIndex;
        };
        const auto edgeCoedgeReciprocal = [&projected](int edgeIndex) {
            const auto found = std::find_if(
                projected.wireframe.edges.begin(),
                projected.wireframe.edges.end(),
                [edgeIndex](const DRW_AcisEdge& edge) {
                    return edge.nodeIndex == edgeIndex;
                });
            return found != projected.wireframe.edges.end()
                && found->hasReciprocalCoedgeLink;
        };
        const auto edgeByIndex = [&projected](int edgeIndex)
            -> const DRW_AcisEdge* {
            const auto found = std::find_if(
                projected.wireframe.edges.begin(),
                projected.wireframe.edges.end(),
                [edgeIndex](const DRW_AcisEdge& edge) {
                    return edge.nodeIndex == edgeIndex;
                });
            return found == projected.wireframe.edges.end()
                ? nullptr : &*found;
        };
        t.expect(edgeCoedgeTarget(root.edge) == root.coedge
                     && edgeCoedgeTarget(secondEdge) == thirdCoedge
                     && edgeCoedgeReciprocal(root.edge)
                     && edgeCoedgeReciprocal(secondEdge),
                 "ACIS rooted edges retain ordinal-3 targets with reciprocal coedge edge links");
        const DRW_AcisEdge* rootEdge = edgeByIndex(root.edge);
        const DRW_AcisEdge* secondRootEdge = edgeByIndex(secondEdge);
        t.expect(rootEdge && rootEdge->hasCoedgePartnerRingObservation
                     && rootEdge->coedgePartnerRingClosed
                     && rootEdge->coedgePartnerRingNodeIndices
                        == std::vector<int>{root.coedge, secondCoedge,
                                            thirdCoedge, fourthCoedge}
                     && rootEdge->coedgePartnerRingNextNodeIndices
                        == std::vector<int>{secondCoedge, thirdCoedge,
                                            fourthCoedge, root.coedge}
                     && rootEdge->hasCoedgeEdgeUseIndexObservation
                     && !rootEdge->coedgePartnerRingMatchesEdgeUseIndex
                     && rootEdge->coedgeEdgeUseNodeIndices
                        == std::vector<int>{root.coedge, secondCoedge,
                                            fourthCoedge}
                     && secondRootEdge
                     && secondRootEdge->coedgePartnerRingClosed
                     && secondRootEdge->coedgePartnerRingNodeIndices
                        == std::vector<int>{thirdCoedge, fourthCoedge,
                                            root.coedge, secondCoedge}
                     && secondRootEdge->coedgePartnerRingNextNodeIndices
                        == std::vector<int>{fourthCoedge, root.coedge,
                                            secondCoedge, thirdCoedge}
                     && !secondRootEdge->coedgePartnerRingMatchesEdgeUseIndex
                     && secondRootEdge->coedgeEdgeUseNodeIndices
                        == std::vector<int>{thirdCoedge},
                 "ACIS edges retain partner cycles and classify disagreement with exact edge-use back references");
        t.expect(rootEdge
                     && rootEdge->startVertexNodeIndex == root.vertex0
                     && rootEdge->endVertexNodeIndex == root.vertex1
                     && secondRootEdge
                     && secondRootEdge->startVertexNodeIndex == root.vertex0
                     && secondRootEdge->endVertexNodeIndex == root.vertex1,
                 "ACIS rooted edges retain exact ordinal-1/2 endpoint vertex identities");
        t.expect(rootEdge && rootEdge->curveNodeIndex == -1
                     && secondRootEdge
                     && secondRootEdge->curveNodeIndex == unsupportedCurve,
                 "ACIS rooted edges retain the exact ordinal-4 curve identity, including unsupported curves and null slots");
        t.expect(projected.wireframe.faces.front().loops[0]
                         .coedgeEdgeStartVertexNodeIndices
                        == std::vector<int>{root.vertex0}
                     && projected.wireframe.faces.front().loops[0]
                         .coedgeEdgeEndVertexNodeIndices
                        == std::vector<int>{root.vertex1}
                     && projected.wireframe.faces.front().loops[1]
                         .coedgeEdgeStartVertexNodeIndices
                        == std::vector<int>{root.vertex0, root.vertex0,
                                            root.vertex0}
                     && projected.wireframe.faces.front().loops[1]
                         .coedgeEdgeEndVertexNodeIndices
                        == std::vector<int>{root.vertex1, root.vertex1,
                                            root.vertex1},
                 "ACIS face-loop coedges retain edge endpoint identities in raw edge order");
        t.expect(projected.wireframe.faces.front().loops[0]
                         .coedgeOrientedStartVertexNodeIndices
                        == std::vector<int>{root.vertex0}
                     && projected.wireframe.faces.front().loops[0]
                         .coedgeOrientedEndVertexNodeIndices
                        == std::vector<int>{root.vertex1}
                     && projected.wireframe.faces.front().loops[1]
                         .coedgeOrientedStartVertexNodeIndices
                        == std::vector<int>{root.vertex1, root.vertex1,
                                            root.vertex0}
                     && projected.wireframe.faces.front().loops[1]
                         .coedgeOrientedEndVertexNodeIndices
                        == std::vector<int>{root.vertex0, root.vertex0,
                                            root.vertex1},
                 "ACIS face-loop coedge sense derives traversal endpoint identities without changing raw edge order");
        t.expect(projected.wireframe.faces.front().loops[0]
                         .coedgeLoopNodeIndices == std::vector<int>{secondLoop}
                     && projected.wireframe.faces.front().loops[1]
                         .coedgeLoopNodeIndices
                            == std::vector<int>{root.loop, root.loop, root.loop},
                 "ACIS face-loop coedges retain exact owning-loop links");
        t.expect(projected.wireframe.faces.front().loops[0]
                         .hasCoedgeUseIndexObservation
                     && projected.wireframe.faces.front().loops[0]
                         .coedgeUseIndexCoversParsedCoedges
                     && projected.wireframe.faces.front().loops[0]
                         .coedgeChainMatchesUseIndex
                     && projected.wireframe.faces.front().loops[0]
                         .coedgeUseNodeIndices
                            == std::vector<int>{secondCoedge}
                     && projected.wireframe.faces.front().loops[1]
                         .coedgeUseIndexCoversParsedCoedges
                     && projected.wireframe.faces.front().loops[1]
                         .coedgeChainMatchesUseIndex
                     && projected.wireframe.faces.front().loops[1]
                         .coedgeUseNodeIndices
                            == std::vector<int>{root.coedge, thirdCoedge,
                                                fourthCoedge},
                 "ACIS face loops compare their coedge chains with the source-ordered owner census");
        t.expect(projected.wireframe.faces.front().loops[0]
                         .coedgePCurveNodeIndices == std::vector<int>{pcurve}
                     && projected.wireframe.faces.front().loops[1]
                         .coedgePCurveNodeIndices
                            == std::vector<int>{-1, -1, -1},
                 "ACIS face-loop coedges retain exact optional pcurve links");
        const DRW_AcisFace& projectedFace =
            projected.wireframe.faces.front();
        t.expect(projectedFace.shellNodeIndex == root.shell,
                 "ACIS 21800 face projection retains exact parent-shell identity");
        t.expect(projectedFace.surfaceNodeIndex == unsupportedSurface,
                 "ACIS 21800 face projection retains exact source-surface identity");
        t.expect(projectedFace.hasSense && projectedFace.senseReversed
                     && projectedFace.hasDoubleSided
                     && projectedFace.doubleSided
                     && projectedFace.hasContainment
                     && !projectedFace.containmentIn,
                 "ACIS 21800 projection retains face sense and containment flags");
        DRW_Coord orientedFaceNormal(7.0, 8.0, 9.0);
        const bool reversedFaceNormalOk = drw_orientAcisFaceNormal(
            projectedFace, DRW_Coord(0.0, 0.0, 8.0), orientedFaceNormal);
        DRW_AcisFace forwardSenseFace = projectedFace;
        forwardSenseFace.senseReversed = false;
        DRW_Coord forwardFaceNormal(7.0, 8.0, 9.0);
        const bool forwardFaceNormalOk = drw_orientAcisFaceNormal(
            forwardSenseFace, DRW_Coord(3.0, 4.0, 0.0), forwardFaceNormal);
        DRW_Coord scaledFaceNormal(7.0, 8.0, 9.0);
        const bool scaledFaceNormalOk = drw_orientAcisFaceNormal(
            forwardSenseFace,
            DRW_Coord(std::numeric_limits<double>::max(),
                      std::numeric_limits<double>::max(),
                      std::numeric_limits<double>::max()),
            scaledFaceNormal);
        DRW_Coord tinyFaceNormal(7.0, 8.0, 9.0);
        const bool tinyFaceNormalOk = drw_orientAcisFaceNormal(
            forwardSenseFace,
            DRW_Coord(0.0, std::numeric_limits<double>::denorm_min(), 0.0),
            tinyFaceNormal);
        DRW_Coord unchangedFaceNormal(7.0, 8.0, 9.0);
        DRW_AcisFace unknownFaceSense = forwardSenseFace;
        unknownFaceSense.hasSense = false;
        t.expect(reversedFaceNormalOk && orientedFaceNormal.x == 0.0
                     && orientedFaceNormal.y == 0.0
                     && orientedFaceNormal.z == -1.0
                     && forwardFaceNormalOk
                     && std::fabs(forwardFaceNormal.x - 0.6) < 1e-15
                     && std::fabs(forwardFaceNormal.y - 0.8) < 1e-15
                     && forwardFaceNormal.z == 0.0
                     && scaledFaceNormalOk
                     && std::fabs(scaledFaceNormal.x
                                  - 1.0 / std::sqrt(3.0)) < 1e-15
                     && std::fabs(scaledFaceNormal.y
                                  - 1.0 / std::sqrt(3.0)) < 1e-15
                     && std::fabs(scaledFaceNormal.z
                                  - 1.0 / std::sqrt(3.0)) < 1e-15
                     && tinyFaceNormalOk && tinyFaceNormal.x == 0.0
                     && tinyFaceNormal.y == 1.0 && tinyFaceNormal.z == 0.0,
                 "ACIS face sense orients caller-provided normals with scale-safe unit normalization");
        t.expect(!drw_orientAcisFaceNormal(
                         unknownFaceSense, DRW_Coord(0.0, 0.0, 1.0),
                         unchangedFaceNormal)
                     && !drw_orientAcisFaceNormal(
                         forwardSenseFace, DRW_Coord(0.0, 0.0, 0.0),
                         unchangedFaceNormal)
                     && !drw_orientAcisFaceNormal(
                         forwardSenseFace,
                         DRW_Coord(std::numeric_limits<double>::quiet_NaN(),
                                   0.0, 1.0),
                         unchangedFaceNormal)
                     && unchangedFaceNormal.x == 7.0
                     && unchangedFaceNormal.y == 8.0
                     && unchangedFaceNormal.z == 9.0,
                 "ACIS face-normal orientation rejects unknown, zero, or non-finite input atomically");
        t.expect(projectedFace.loops[0].coedgeSenseFlags
                     == std::vector<std::int8_t>{0},
                 "ACIS 21800 projection retains first-loop coedge sense");
        t.expect(projectedFace.loops[1].coedgeSenseFlags
                     == std::vector<std::int8_t>{1, 1, 0},
                 "ACIS 21800 projection retains multi-coedge loop sense order");
        t.expect(projectedFace.loops[0]
                         .hasCoedgeEndpointChainObservation
                     && !projectedFace.loops[0]
                            .coedgeEndpointChainContinuous
                     && projectedFace.loops[0]
                            .coedgeEndpointDiscontinuityCount == 1u
                     && projectedFace.loops[0]
                            .firstCoedgeEndpointDiscontinuityNodeIndex
                        == secondCoedge
                     && projectedFace.loops[1]
                            .hasCoedgeEndpointChainObservation
                     && !projectedFace.loops[1]
                            .coedgeEndpointChainContinuous
                     && projectedFace.loops[1]
                            .coedgeEndpointDiscontinuityCount == 1u
                     && projectedFace.loops[1]
                            .firstCoedgeEndpointDiscontinuityNodeIndex
                        == root.coedge,
                 "ACIS face-loop projection reports exact oriented endpoint discontinuities");
        t.expect(projected.coedgeNextCycleCount == 2u
                     && projected.coedgePartnerCycleCount == 1u,
                 "ACIS rooted projection reports cyclic next and non-manifold partner rings");
        t.expect(projected.report.unsupportedPatternNodeCount == 1u
                     && projected.report.unsupportedWireNodeCount == 1u
                     && projected.report.unsupportedSubshellNodeCount == 1u
                     && projected.report.unsupportedPCurveNodeCount == 1u
                     && projected.report.unsupportedCurveNodeCount == 1u
                     && projected.report.unsupportedSurfaceNodeCount == 1u,
                 "ACIS rooted projection counts unsupported branches by family");
        t.expect(drw_acisProjectionCoverage(projected)
                     == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
                 "ACIS coverage reports a structurally projected body with unsupported branches as partial");
        const auto parentEdgeMismatch = std::find_if(
            projected.wireframe.edges.begin(), projected.wireframe.edges.end(),
            [secondEdge](const DRW_AcisEdge& edge) {
                return edge.nodeIndex == secondEdge;
            });
        t.expect(parentEdgeMismatch != projected.wireframe.edges.end()
                     && parentEdgeMismatch->hasStart
                     && acisCoordNear(parentEdgeMismatch->start, 3.0, 2.0, 3.0)
                     && !projected.report.brepValidityChecked,
                 "ACIS rooted projection accepts endpoint vertex parented to another edge without claiming validity");
        t.expect(projected.report.facesWithoutSurfaceFlag == 1u,
                 "ACIS rooted projection marks unsupported surface parameters unresolved");
    }
}
}
