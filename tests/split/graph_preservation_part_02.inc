namespace {
void testAcisRootedTorusSurfaceProfiles(TestContext& t, const AcisGraphFixture& complexFixture, int unsupportedSurface) {
    AcisGraphFixture torusSurfaceFixture = complexFixture;
    DRW_SabRecord& torusSurfaceRecord =
        torusSurfaceFixture.data.records[
            static_cast<std::size_t>(unsupportedSurface)];
    torusSurfaceRecord.type = "torus-surface";
    torusSurfaceRecord.tokens = acisRecord(
        "torus-surface",
        {acisPointer(-1), acisLocation(2.0, 3.0, 4.0),
         acisDirection(0.0, 0.0, 1.0), acisDouble(12.0),
         acisDouble(2.5), acisDirection(1.0, 0.0, 0.0)}).tokens;
    const std::vector<std::uint8_t> torusSurfaceBytes =
        sab21800FromGraph(torusSurfaceFixture.data);
    DRW_SabData parsedTorusSurface;
    const bool torusSurfaceParsed = !torusSurfaceBytes.empty()
        && drw_parseSab(torusSurfaceBytes.data(), torusSurfaceBytes.size(),
                        parsedTorusSurface);
    const DRW_AcisModel torusSurfaceModel =
        drw_buildAcisModel(parsedTorusSurface);
    std::vector<DRW_AcisBodyProjection> torusSurfaceProjections;
    DRW_AcisRootedProjectionReport torusSurfaceReport;
    const bool torusSurfaceProjected = drw_extractAcisBodyWireframes(
        torusSurfaceModel, torusSurfaceProjections, torusSurfaceReport);
    const DRW_AcisFace* projectedTorusFace = nullptr;
    if (torusSurfaceProjections.size() == 1u
        && !torusSurfaceProjections.front().wireframe.faces.empty())
        projectedTorusFace =
            &torusSurfaceProjections.front().wireframe.faces.front();
    t.expect(torusSurfaceParsed && torusSurfaceProjected
                 && torusSurfaceReport.failure
                        == DRW_AcisProjectionFailure::NoFailure
                 && projectedTorusFace
                 && projectedTorusFace->surfaceType
                        == DRW_AcisSurface::Torus
                 && projectedTorusFace->hasSurface
                 && acisCoordNear(projectedTorusFace->p0, 2.0, 3.0, 4.0)
                 && acisCoordNear(projectedTorusFace->p1, 0.0, 0.0, 1.0)
                 && acisCoordNear(projectedTorusFace->p2, 1.0, 0.0, 0.0)
                 && projectedTorusFace->hasUDir
                 && projectedTorusFace->majorRadius == 12.0
                 && projectedTorusFace->minorRadius == 2.5,
             "SAB 21800 torus surface consumes center, axis, radii, and U direction in schema order");
    if (projectedTorusFace) {
        DRW_Coord evaluatedTorusPoint(91.0, 92.0, 93.0);
        const bool torusOuterParameterPoint =
            drw_evaluateAcisTorusSurface(
                *projectedTorusFace, 0.0, 0.0, 1e-14,
                evaluatedTorusPoint)
            && acisCoordNear(evaluatedTorusPoint, 16.5, 3.0, 4.0);
        const bool torusQuarterParameterPoint =
            drw_evaluateAcisTorusSurface(
                *projectedTorusFace, 1.57079632679489661923,
                1.57079632679489661923, 1e-14,
                evaluatedTorusPoint)
            && std::fabs(evaluatedTorusPoint.x - 2.0) < 1e-12
            && std::fabs(evaluatedTorusPoint.y - 15.0) < 1e-12
            && std::fabs(evaluatedTorusPoint.z - 6.5) < 1e-12;
        DRW_AcisFace obliqueTorus = *projectedTorusFace;
        obliqueTorus.p1 = DRW_Coord(0.0, 3.0, 4.0);
        obliqueTorus.p2 = DRW_Coord(5.0, 0.0, 0.0);
        const double obliqueU = 0.7;
        const double obliqueV = -0.4;
        DRW_Coord obliqueTorusPoint;
        const bool obliqueTorusEvaluated = drw_evaluateAcisTorusSurface(
            obliqueTorus, obliqueU, obliqueV, 1e-14,
            obliqueTorusPoint);
        const double obliqueRadial = 12.0
            + 2.5 * std::cos(obliqueV);
        const DRW_Coord obliqueTorusExpected(
            2.0 + obliqueRadial * std::cos(obliqueU),
            3.0 + obliqueRadial * std::sin(obliqueU) * 0.8
                + 2.5 * std::sin(obliqueV) * 0.6,
            4.0 - obliqueRadial * std::sin(obliqueU) * 0.6
                + 2.5 * std::sin(obliqueV) * 0.8);
        const bool obliqueTorusExpectation = obliqueTorusEvaluated
            && std::hypot(
                   std::hypot(obliqueTorusPoint.x
                                  - obliqueTorusExpected.x,
                              obliqueTorusPoint.y
                                  - obliqueTorusExpected.y),
                   obliqueTorusPoint.z - obliqueTorusExpected.z) < 1e-11;
        DRW_Coord reversedTorusFaceNormal(91.0, 92.0, 93.0);
        const bool reversedTorusFaceNormalOk =
            drw_evaluateAcisTorusFaceNormal(
                *projectedTorusFace, 0.0, 0.0, 1e-14,
                reversedTorusFaceNormal)
            && projectedTorusFace->hasSense
            && projectedTorusFace->senseReversed
            && reversedTorusFaceNormal.x == -1.0
            && reversedTorusFaceNormal.y == 0.0
            && reversedTorusFaceNormal.z == 0.0;
        DRW_AcisFace forwardTorusFace = *projectedTorusFace;
        forwardTorusFace.senseReversed = false;
        DRW_Coord forwardTorusFaceNormal(91.0, 92.0, 93.0);
        const bool forwardTorusFaceNormalOk =
            drw_evaluateAcisTorusFaceNormal(
                forwardTorusFace, 0.0, 0.0, 1e-14,
                forwardTorusFaceNormal)
            && forwardTorusFaceNormal.x == 1.0
            && forwardTorusFaceNormal.y == 0.0
            && forwardTorusFaceNormal.z == 0.0;
        DRW_Coord obliqueTorusFaceNormal(91.0, 92.0, 93.0);
        const double obliqueCosineV = std::cos(obliqueV);
        const double obliqueSineV = std::sin(obliqueV);
        const double obliqueCosineU = std::cos(obliqueU);
        const double obliqueSineU = std::sin(obliqueU);
        const bool obliqueTorusFaceNormalOk =
            drw_evaluateAcisTorusFaceNormal(
                obliqueTorus, obliqueU, obliqueV, 1e-14,
                obliqueTorusFaceNormal)
            && std::fabs(obliqueTorusFaceNormal.x
                         + obliqueCosineV * obliqueCosineU) < 1e-14
            && std::fabs(obliqueTorusFaceNormal.y
                         + obliqueCosineV * obliqueSineU * 0.8
                         + obliqueSineV * 0.6) < 1e-14
            && std::fabs(obliqueTorusFaceNormal.z
                         - obliqueCosineV * obliqueSineU * 0.6
                         + obliqueSineV * 0.8) < 1e-14;
        const double torusPi = std::acos(-1.0);
        DRW_AcisFace hornPinchNormalFace = *projectedTorusFace;
        hornPinchNormalFace.majorRadius = 2.5;
        hornPinchNormalFace.minorRadius = 2.5;
        DRW_AcisFace spindleNormalFace = *projectedTorusFace;
        spindleNormalFace.majorRadius = 2.0;
        spindleNormalFace.minorRadius = 2.5;
        DRW_Coord spindleTorusFaceNormal(91.0, 92.0, 93.0);
        const bool spindleTorusFaceNormalOk =
            drw_evaluateAcisTorusFaceNormal(
                spindleNormalFace, 0.0, torusPi, 1e-14,
                spindleTorusFaceNormal)
            && std::fabs(spindleTorusFaceNormal.x + 1.0) < 1e-14
            && std::fabs(spindleTorusFaceNormal.y) < 1e-14
            && std::fabs(spindleTorusFaceNormal.z) < 1e-14;
        DRW_Coord unchangedTorusFaceNormal(91.0, 92.0, 93.0);
        DRW_AcisFace unknownTorusSense = forwardTorusFace;
        unknownTorusSense.hasSense = false;
        const bool torusNormalRefusals =
            !drw_evaluateAcisTorusFaceNormal(
                hornPinchNormalFace, 0.0, torusPi, 1e-14,
                unchangedTorusFaceNormal)
            && !drw_evaluateAcisTorusFaceNormal(
                unknownTorusSense, 0.0, 0.0, 1e-14,
                unchangedTorusFaceNormal)
            && !drw_evaluateAcisTorusFaceNormal(
                *projectedTorusFace, 0.0, 0.0, -1.0,
                unchangedTorusFaceNormal)
            && unchangedTorusFaceNormal.x == 91.0
            && unchangedTorusFaceNormal.y == 92.0
            && unchangedTorusFaceNormal.z == 93.0;
        const auto matchesTorusFiniteDifference = [](
            const DRW_AcisFace& face, double u, double v,
            bool senseReversed) {
            const double step = 1e-5;
            DRW_AcisFace orientedFace = face;
            orientedFace.senseReversed = senseReversed;
            DRW_Coord uPlus;
            DRW_Coord uMinus;
            DRW_Coord vPlus;
            DRW_Coord vMinus;
            DRW_Coord analyticNormal;
            if (!drw_evaluateAcisTorusSurface(
                    orientedFace, u + step, v, 1e-14, uPlus)
                || !drw_evaluateAcisTorusSurface(
                    orientedFace, u - step, v, 1e-14, uMinus)
                || !drw_evaluateAcisTorusSurface(
                    orientedFace, u, v + step, 1e-14, vPlus)
                || !drw_evaluateAcisTorusSurface(
                    orientedFace, u, v - step, 1e-14, vMinus)
                || !drw_evaluateAcisTorusFaceNormal(
                    orientedFace, u, v, 1e-14, analyticNormal))
                return false;
            const DRW_Coord tangentU(
                (uPlus.x - uMinus.x) / (2.0 * step),
                (uPlus.y - uMinus.y) / (2.0 * step),
                (uPlus.z - uMinus.z) / (2.0 * step));
            const DRW_Coord tangentV(
                (vPlus.x - vMinus.x) / (2.0 * step),
                (vPlus.y - vMinus.y) / (2.0 * step),
                (vPlus.z - vMinus.z) / (2.0 * step));
            const DRW_Coord cross(
                tangentU.y * tangentV.z - tangentU.z * tangentV.y,
                tangentU.z * tangentV.x - tangentU.x * tangentV.z,
                tangentU.x * tangentV.y - tangentU.y * tangentV.x);
            const double crossLength = std::hypot(
                std::hypot(cross.x, cross.y), cross.z);
            if (!std::isfinite(crossLength) || crossLength == 0.0)
                return false;
            const double direction = senseReversed ? -1.0 : 1.0;
            return std::fabs(analyticNormal.x
                             - direction * cross.x / crossLength) < 2e-9
                && std::fabs(analyticNormal.y
                             - direction * cross.y / crossLength) < 2e-9
                && std::fabs(analyticNormal.z
                             - direction * cross.z / crossLength) < 2e-9;
        };
        const bool torusNormalFiniteDifference =
            matchesTorusFiniteDifference(obliqueTorus, 0.7, -0.4, false)
            && matchesTorusFiniteDifference(obliqueTorus, 2.3, 1.1, true)
            && matchesTorusFiniteDifference(spindleNormalFace, 0.4, 3.0,
                                            false)
            && matchesTorusFiniteDifference(spindleNormalFace, 2.2, 4.0,
                                            true);
        DRW_AcisFace cancellationTorus = *projectedTorusFace;
        const double maxTorusEvaluation =
            std::numeric_limits<double>::max();
        const double torusCancellationParameter =
            1.57079632679489661923;
        const double torusCancellationCosine =
            std::cos(torusCancellationParameter);
        cancellationTorus.p0 = DRW_Coord(1.25, 0.0, 0.0);
        cancellationTorus.p1 = DRW_Coord(0.0, 0.0, 1.0);
        cancellationTorus.p2 = DRW_Coord(
            1.0, torusCancellationCosine, 0.0);
        cancellationTorus.majorRadius = maxTorusEvaluation / 8.0;
        cancellationTorus.minorRadius = maxTorusEvaluation / 8.0;
        DRW_Coord cancellationTorusPoint;
        const bool torusFrameCancellation = drw_evaluateAcisTorusSurface(
            cancellationTorus, torusCancellationParameter, 0.0, 0.0,
            cancellationTorusPoint)
            && cancellationTorusPoint.x == 1.25
            && std::isfinite(cancellationTorusPoint.y)
            && cancellationTorusPoint.z == 0.0;
        DRW_AcisFace missingTorusU = *projectedTorusFace;
        missingTorusU.hasUDir = false;
        DRW_AcisFace nonorthogonalTorusU = *projectedTorusFace;
        nonorthogonalTorusU.p2 = DRW_Coord(0.0, 0.0, 1.0);
        DRW_AcisFace overflowingTorus = *projectedTorusFace;
        overflowingTorus.p0 = DRW_Coord(
            std::numeric_limits<double>::max(), 0.0, 0.0);
        overflowingTorus.majorRadius =
            std::numeric_limits<double>::max();
        overflowingTorus.minorRadius =
            std::numeric_limits<double>::max();
        const bool invalidTorusEvaluationRefused =
            !drw_evaluateAcisTorusSurface(
                missingTorusU, 0.2, 0.4, 1e-14,
                evaluatedTorusPoint)
            && acisCoordNear(evaluatedTorusPoint, 2.0, 15.0, 6.5)
            && !drw_evaluateAcisTorusSurface(
                nonorthogonalTorusU, 0.2, 0.4, 1e-14,
                evaluatedTorusPoint)
            && acisCoordNear(evaluatedTorusPoint, 2.0, 15.0, 6.5)
            && !drw_evaluateAcisTorusSurface(
                *projectedTorusFace,
                std::numeric_limits<double>::infinity(), 0.0, 1e-14,
                evaluatedTorusPoint)
            && acisCoordNear(evaluatedTorusPoint, 2.0, 15.0, 6.5)
            && !drw_evaluateAcisTorusSurface(
                overflowingTorus, 0.0, 0.0, 1e-14,
                evaluatedTorusPoint)
            && acisCoordNear(evaluatedTorusPoint, 2.0, 15.0, 6.5);
        t.expect(torusOuterParameterPoint && torusQuarterParameterPoint,
                 "parser-fed torus evaluation covers outer and quarter-turn points");
        t.expect(obliqueTorusExpectation,
                 "torus evaluation normalizes an oblique non-unit frame");
        t.expect(torusFrameCancellation,
                 "torus evaluator preserves small center through symmetric large tangent cancellation");
        t.expect(invalidTorusEvaluationRefused,
                 "torus evaluation refuses absent, malformed, non-finite, and overflowing inputs atomically");
        t.expect(reversedTorusFaceNormalOk && forwardTorusFaceNormalOk,
                 "parser-fed torus face normal applies decoded forward and reversed sense");
        t.expect(obliqueTorusFaceNormalOk,
                 "torus face normal follows the differential in an oblique non-unit frame");
        t.expect(spindleTorusFaceNormalOk,
                 "spindle torus face normal preserves orientation across the inner nappe");
        t.expect(torusNormalRefusals,
                 "torus face normal refuses a singular pinch and invalid sense or tolerance atomically");
        t.expect(torusNormalFiniteDifference,
                 "torus face normal matches generated finite differences on ring and spindle nappes");

        double torusSignedDistance = 81.0;
        const bool parserFedOuterBoundary =
            drw_pointWithinToleranceOfAcisTorusSurface(
                *projectedTorusFace, DRW_Coord(16.5, 3.0, 4.0), 0.0,
                torusSignedDistance)
            && torusSignedDistance == 0.0;
        const bool parserFedTubeCenter =
            drw_pointWithinToleranceOfAcisTorusSurface(
                *projectedTorusFace, DRW_Coord(14.0, 3.0, 4.0), 2.5,
                torusSignedDistance)
            && torusSignedDistance == -2.5;
        const bool parserFedOuterToleranceBoundary =
            drw_pointWithinToleranceOfAcisTorusSurface(
                *projectedTorusFace, DRW_Coord(17.0, 3.0, 4.0), 0.5,
                torusSignedDistance)
            && torusSignedDistance == 0.5;
        double unchangedTorusDistance = 82.0;
        const bool justOutsideTorusTolerance =
            !drw_pointWithinToleranceOfAcisTorusSurface(
                *projectedTorusFace, DRW_Coord(17.0, 3.0, 4.0),
                std::nextafter(0.5, 0.0), unchangedTorusDistance)
            && unchangedTorusDistance == 82.0;

        DRW_AcisFace nonUnitTorusAxis = *projectedTorusFace;
        nonUnitTorusAxis.p1 = DRW_Coord(0.0, 0.0, 3.0);
        const bool nonUnitTorusAxisDistance =
            drw_pointWithinToleranceOfAcisTorusSurface(
                nonUnitTorusAxis, DRW_Coord(17.0, 3.0, 4.0), 0.5,
                torusSignedDistance)
            && torusSignedDistance == 0.5;
        const bool torusHoleDistance =
            drw_pointWithinToleranceOfAcisTorusSurface(
                *projectedTorusFace, DRW_Coord(2.0, 3.0, 4.0), 9.5,
                torusSignedDistance)
            && torusSignedDistance == 9.5;

        DRW_AcisFace hornTorus = *projectedTorusFace;
        hornTorus.majorRadius = hornTorus.minorRadius;
        DRW_AcisFace spindleTorus = *projectedTorusFace;
        spindleTorus.majorRadius = 2.0;
        const auto refusesTorusAtomically = [](
            const DRW_AcisFace& face, const DRW_Coord& point,
            double tolerance) {
            double output = 82.0;
            return !drw_pointWithinToleranceOfAcisTorusSurface(
                       face, point, tolerance, output)
                && output == 82.0;
        };
        DRW_AcisFace wrongTorusType = *projectedTorusFace;
        wrongTorusType.surfaceType = DRW_AcisSurface::Sphere;
        DRW_AcisFace missingTorusSurface = *projectedTorusFace;
        missingTorusSurface.hasSurface = false;
        DRW_AcisFace zeroTorusAxis = *projectedTorusFace;
        zeroTorusAxis.p1 = DRW_Coord(0.0, 0.0, 0.0);
        DRW_AcisFace nonFiniteTorusAxis = *projectedTorusFace;
        nonFiniteTorusAxis.p1 = DRW_Coord(
            0.0, std::numeric_limits<double>::quiet_NaN(), 1.0);
        DRW_AcisFace nonFiniteTorusRadius = *projectedTorusFace;
        nonFiniteTorusRadius.majorRadius =
            std::numeric_limits<double>::infinity();
        const bool invalidTorusRefusals =
            refusesTorusAtomically(
                hornTorus, DRW_Coord(16.5, 3.0, 4.0), 0.0)
            && refusesTorusAtomically(
                spindleTorus, DRW_Coord(16.5, 3.0, 4.0), 0.0)
            && refusesTorusAtomically(
                wrongTorusType, DRW_Coord(16.5, 3.0, 4.0), 0.0)
            && refusesTorusAtomically(
                missingTorusSurface, DRW_Coord(16.5, 3.0, 4.0), 0.0)
            && refusesTorusAtomically(
                zeroTorusAxis, DRW_Coord(16.5, 3.0, 4.0), 0.0)
            && refusesTorusAtomically(
                nonFiniteTorusAxis, DRW_Coord(16.5, 3.0, 4.0), 0.0)
            && refusesTorusAtomically(
                nonFiniteTorusRadius, DRW_Coord(16.5, 3.0, 4.0), 0.0)
            && refusesTorusAtomically(
                *projectedTorusFace,
                DRW_Coord(std::numeric_limits<double>::infinity(), 3.0, 4.0),
                1.0)
            && refusesTorusAtomically(
                *projectedTorusFace, DRW_Coord(17.0, 3.0, 4.0), -1.0)
            && refusesTorusAtomically(
                *projectedTorusFace, DRW_Coord(17.0, 3.0, 4.0),
                std::numeric_limits<double>::quiet_NaN())
            && refusesTorusAtomically(
                *projectedTorusFace, DRW_Coord(17.0, 3.0, 4.0),
                std::numeric_limits<double>::infinity());

        const double maxTorusCoordinate =
            std::numeric_limits<double>::max();
        DRW_AcisFace scaledOverflowTorus = *projectedTorusFace;
        scaledOverflowTorus.p0 =
            DRW_Coord(-0.75 * maxTorusCoordinate, 0.0, 0.0);
        scaledOverflowTorus.majorRadius = 0.5 * maxTorusCoordinate;
        scaledOverflowTorus.minorRadius = 0.25 * maxTorusCoordinate;
        const bool overflowDifferenceDistance =
            drw_pointWithinToleranceOfAcisTorusSurface(
                scaledOverflowTorus,
                DRW_Coord(maxTorusCoordinate, 0.0, 0.0),
                maxTorusCoordinate, torusSignedDistance)
            && std::fabs(torusSignedDistance / maxTorusCoordinate - 1.0)
                < 1e-15;

        t.expect(parserFedOuterBoundary && parserFedTubeCenter
                     && parserFedOuterToleranceBoundary
                     && nonUnitTorusAxisDistance && torusHoleDistance,
                 "parser-fed ring-torus distance covers its locus, tube interior, hole, and normalized axis");
        t.expect(justOutsideTorusTolerance && invalidTorusRefusals,
                 "torus distance rejects just-outside and unsupported inputs atomically");
        t.expect(overflowDifferenceDistance,
                 "torus distance retains a representable result when point-center subtraction overflows");

        DRW_Coord torusProjectedPoint(91.0, 92.0, 93.0);
        const bool parserFedOuterProjection =
            drw_projectPointToAcisTorusSurface(
                *projectedTorusFace, DRW_Coord(18.0, 3.0, 4.0),
                torusProjectedPoint)
            && acisCoordNear(torusProjectedPoint, 16.5, 3.0, 4.0);
        const bool parserFedInnerProjection =
            drw_projectPointToAcisTorusSurface(
                *projectedTorusFace, DRW_Coord(10.0, 3.0, 4.0),
                torusProjectedPoint)
            && acisCoordNear(torusProjectedPoint, 11.5, 3.0, 4.0);
        DRW_AcisFace nonUnitProjectionAxis = *projectedTorusFace;
        nonUnitProjectionAxis.p1 = DRW_Coord(0.0, 0.0, 3.0);
        const double inverseRootTwo = 1.0 / std::sqrt(2.0);
        const bool obliqueProjection =
            drw_projectPointToAcisTorusSurface(
                nonUnitProjectionAxis, DRW_Coord(17.0, 3.0, 7.0),
                torusProjectedPoint)
            && std::fabs(torusProjectedPoint.x
                         - (2.0 + 12.0 + 2.5 * inverseRootTwo)) < 1e-12
            && torusProjectedPoint.y == 3.0
            && std::fabs(torusProjectedPoint.z
                         - (4.0 + 2.5 * inverseRootTwo)) < 1e-12;

        DRW_Coord unchangedTorusProjection(7.0, 8.0, 9.0);
        DRW_AcisFace zeroMajorRadiusTorus = *projectedTorusFace;
        zeroMajorRadiusTorus.majorRadius = 0.0;
        DRW_AcisFace negativeMinorRadiusTorus = *projectedTorusFace;
        negativeMinorRadiusTorus.minorRadius = -2.5;
        DRW_AcisFace zeroTorusProjectionAxis = *projectedTorusFace;
        zeroTorusProjectionAxis.p1 = DRW_Coord(0.0, 0.0, 0.0);
        DRW_AcisFace nonFiniteTorusProjectionRadius = *projectedTorusFace;
        nonFiniteTorusProjectionRadius.minorRadius =
            std::numeric_limits<double>::infinity();
        const bool ambiguousTorusRefusals =
            !drw_projectPointToAcisTorusSurface(
                *projectedTorusFace, DRW_Coord(14.0, 3.0, 4.0),
                unchangedTorusProjection)
            && acisCoordNear(unchangedTorusProjection, 7.0, 8.0, 9.0)
            && !drw_projectPointToAcisTorusSurface(
                *projectedTorusFace, DRW_Coord(2.0, 3.0, 10.0),
                unchangedTorusProjection)
            && acisCoordNear(unchangedTorusProjection, 7.0, 8.0, 9.0)
            && !drw_projectPointToAcisTorusSurface(
                *projectedTorusFace,
                DRW_Coord(std::numeric_limits<double>::infinity(), 3.0, 4.0),
                unchangedTorusProjection)
            && acisCoordNear(unchangedTorusProjection, 7.0, 8.0, 9.0)
            && !drw_projectPointToAcisTorusSurface(
                zeroMajorRadiusTorus, DRW_Coord(18.0, 3.0, 4.0),
                unchangedTorusProjection)
            && acisCoordNear(unchangedTorusProjection, 7.0, 8.0, 9.0)
            && !drw_projectPointToAcisTorusSurface(
                negativeMinorRadiusTorus, DRW_Coord(18.0, 3.0, 4.0),
                unchangedTorusProjection)
            && acisCoordNear(unchangedTorusProjection, 7.0, 8.0, 9.0)
            && !drw_projectPointToAcisTorusSurface(
                zeroTorusProjectionAxis, DRW_Coord(18.0, 3.0, 4.0),
                unchangedTorusProjection)
            && acisCoordNear(unchangedTorusProjection, 7.0, 8.0, 9.0)
            && !drw_projectPointToAcisTorusSurface(
                nonFiniteTorusProjectionRadius, DRW_Coord(18.0, 3.0, 4.0),
                unchangedTorusProjection)
            && acisCoordNear(unchangedTorusProjection, 7.0, 8.0, 9.0)
            && !drw_projectPointToAcisTorusSurface(
                nonFiniteTorusAxis, DRW_Coord(18.0, 3.0, 4.0),
                unchangedTorusProjection)
            && acisCoordNear(unchangedTorusProjection, 7.0, 8.0, 9.0)
            && !drw_projectPointToAcisTorusSurface(
                wrongTorusType, DRW_Coord(18.0, 3.0, 4.0),
                unchangedTorusProjection)
            && acisCoordNear(unchangedTorusProjection, 7.0, 8.0, 9.0)
            && !drw_projectPointToAcisTorusSurface(
                missingTorusSurface, DRW_Coord(18.0, 3.0, 4.0),
                unchangedTorusProjection)
            && acisCoordNear(unchangedTorusProjection, 7.0, 8.0, 9.0);
        const bool hornAxisProjection =
            drw_projectPointToAcisTorusSurface(
                hornTorus, DRW_Coord(2.0, 3.0, 4.0),
                torusProjectedPoint)
            && acisCoordNear(torusProjectedPoint, 2.0, 3.0, 4.0);
        const bool spindleOuterProjection =
            drw_projectPointToAcisTorusSurface(
                spindleTorus, DRW_Coord(7.0, 3.0, 4.0),
                torusProjectedPoint)
            && acisCoordNear(torusProjectedPoint, 6.5, 3.0, 4.0);
        const bool spindleNegativeRadialProjection =
            drw_projectPointToAcisTorusSurface(
                spindleTorus, DRW_Coord(2.5, 3.0, 4.0),
                torusProjectedPoint)
            && acisCoordNear(torusProjectedPoint, 1.5, 3.0, 4.0);
        const bool spindleAxisAmbiguity =
            !drw_projectPointToAcisTorusSurface(
                spindleTorus, DRW_Coord(2.0, 3.0, 4.0),
                unchangedTorusProjection)
            && acisCoordNear(unchangedTorusProjection, 7.0, 8.0, 9.0);
        const bool overflowingDifferenceProjection =
            drw_projectPointToAcisTorusSurface(
                scaledOverflowTorus,
                DRW_Coord(maxTorusCoordinate, 0.0, 0.0),
                torusProjectedPoint)
            && acisCoordNear(torusProjectedPoint, 0.0, 0.0, 0.0);

        t.expect(parserFedOuterProjection && parserFedInnerProjection
                     && obliqueProjection,
                 "parser-fed torus projection covers outer, inner, and oblique points on the analytic locus");
        t.expect(ambiguousTorusRefusals,
                 "torus projection refuses non-unique axis/major-circle and invalid-input cases atomically");
        t.expect(hornAxisProjection,
                 "horn-torus pinch at the axis projects to its unique point");
        t.expect(spindleOuterProjection,
                 "spindle-torus outer point projects to the torus locus");
        t.expect(spindleNegativeRadialProjection,
                 "spindle-torus projection reverses the radial direction when the closest cross-section radius is negative");
        t.expect(spindleAxisAmbiguity,
                 "spindle-torus axis ambiguity refuses without changing output");
        t.expect(overflowingDifferenceProjection,
                 "torus projection retains a representable point when point-center subtraction overflows");
    }

}

void testAcisRootedCylinderSurfaceProfiles(TestContext& t, const AcisGraphFixture& complexFixture, int unsupportedSurface) {
    AcisGraphFixture cylinderSurfaceFixture = complexFixture;
    DRW_SabRecord& cylinderSurfaceRecord =
        cylinderSurfaceFixture.data.records[
            static_cast<std::size_t>(unsupportedSurface)];
    cylinderSurfaceRecord.type = "cone-surface";
    cylinderSurfaceRecord.tokens = acisRecord(
        "cone-surface",
        {acisPointer(-1), acisLocation(2.0, 3.0, 4.0),
         acisDirection(0.0, 0.0, 2.0), acisDirection(0.0, 4.0, 0.0),
         acisDouble(1.0), acisDouble(0.0), acisDouble(1.0)}).tokens;
    const std::vector<std::uint8_t> cylinderSurfaceBytes =
        sab21800FromGraph(cylinderSurfaceFixture.data);
    DRW_SabData parsedCylinderSurface;
    const bool cylinderSurfaceParsed = !cylinderSurfaceBytes.empty()
        && drw_parseSab(cylinderSurfaceBytes.data(),
                        cylinderSurfaceBytes.size(), parsedCylinderSurface);
    std::vector<DRW_AcisBodyProjection> cylinderSurfaceProjections;
    DRW_AcisRootedProjectionReport cylinderSurfaceReport;
    const bool cylinderSurfaceProjected = drw_extractAcisBodyWireframes(
        drw_buildAcisModel(parsedCylinderSurface),
        cylinderSurfaceProjections, cylinderSurfaceReport);
    const DRW_AcisFace* projectedCylinderFace = nullptr;
    if (cylinderSurfaceProjections.size() == 1u
        && !cylinderSurfaceProjections.front().wireframe.faces.empty())
        projectedCylinderFace =
            &cylinderSurfaceProjections.front().wireframe.faces.front();
    t.expect(cylinderSurfaceParsed && cylinderSurfaceProjected
                 && cylinderSurfaceReport.failure
                        == DRW_AcisProjectionFailure::NoFailure
                 && projectedCylinderFace
                 && projectedCylinderFace->surfaceType
                        == DRW_AcisSurface::Cone
                 && projectedCylinderFace->hasSurface
                 && acisCoordNear(projectedCylinderFace->p0, 2.0, 3.0, 4.0)
                 && acisCoordNear(projectedCylinderFace->p1, 0.0, 0.0, 2.0)
                 && acisCoordNear(projectedCylinderFace->p2, 0.0, 4.0, 0.0)
                 && projectedCylinderFace->ratio == 1.0
                 && projectedCylinderFace->sineAngle == 0.0
                 && projectedCylinderFace->cosineAngle == 1.0,
             "SAB 21800 canonical cone-surface cylinder profile is retained for bounded projection");
    if (projectedCylinderFace) {
        DRW_Coord cylinderProjection(91.0, 92.0, 93.0);
        const bool parserFedRadialProjection =
            drw_projectPointToAcisCylinderSurface(
                *projectedCylinderFace, DRW_Coord(10.0, 3.0, 9.0),
                cylinderProjection)
            && acisCoordNear(cylinderProjection, 6.0, 3.0, 9.0);
        double cylinderSignedDistance = 81.0;
        const bool cylinderSurfaceDistance =
            drw_pointWithinToleranceOfAcisCylinderSurface(
                *projectedCylinderFace, DRW_Coord(6.0, 3.0, 9.0), 0.0,
                cylinderSignedDistance)
            && cylinderSignedDistance == 0.0;
        const bool cylinderOutsideBoundary =
            drw_pointWithinToleranceOfAcisCylinderSurface(
                *projectedCylinderFace, DRW_Coord(8.0, 3.0, 9.0), 2.0,
                cylinderSignedDistance)
            && cylinderSignedDistance == 2.0;
        const bool cylinderInsideBoundary =
            drw_pointWithinToleranceOfAcisCylinderSurface(
                *projectedCylinderFace, DRW_Coord(4.0, 3.0, 9.0), 2.0,
                cylinderSignedDistance)
            && cylinderSignedDistance == -2.0;
        double unchangedCylinderDistance = 82.0;
        const bool cylinderJustOutsideTolerance =
            !drw_pointWithinToleranceOfAcisCylinderSurface(
                *projectedCylinderFace, DRW_Coord(8.0, 3.0, 9.0),
                std::nextafter(2.0, 0.0), unchangedCylinderDistance)
            && unchangedCylinderDistance == 82.0;
        const bool cylinderAxisSignedDistance =
            drw_pointWithinToleranceOfAcisCylinderSurface(
                *projectedCylinderFace, DRW_Coord(2.0, 3.0, 10.0), 4.0,
                cylinderSignedDistance)
            && cylinderSignedDistance == -4.0;
        DRW_AcisFace forwardCylinderFace = *projectedCylinderFace;
        forwardCylinderFace.hasSense = true;
        forwardCylinderFace.senseReversed = false;
        DRW_Coord forwardCylinderNormal(91.0, 92.0, 93.0);
        const bool forwardCylinderNormalOk =
            drw_evaluateAcisCylinderFaceNormal(
                forwardCylinderFace, DRW_Coord(6.0, 3.0, 9.0), 0.0,
                forwardCylinderNormal)
            && forwardCylinderNormal.x == 1.0
            && forwardCylinderNormal.y == 0.0
            && forwardCylinderNormal.z == 0.0;
        DRW_AcisFace reversedCylinderFace = forwardCylinderFace;
        reversedCylinderFace.senseReversed = true;
        DRW_Coord reversedCylinderNormal(91.0, 92.0, 93.0);
        const bool reversedCylinderNormalOk =
            drw_evaluateAcisCylinderFaceNormal(
                reversedCylinderFace, DRW_Coord(6.0, 3.0, 9.0), 0.0,
                reversedCylinderNormal)
            && reversedCylinderNormal.x == -1.0
            && reversedCylinderNormal.y == 0.0
            && reversedCylinderNormal.z == 0.0;
        DRW_AcisFace obliqueCylinderFace = forwardCylinderFace;
        obliqueCylinderFace.p1 = DRW_Coord(0.0, 0.0, 7.0);
        const double cylinderDiagonal = 4.0 / std::sqrt(2.0);
        DRW_Coord obliqueCylinderNormal(91.0, 92.0, 93.0);
        const bool obliqueCylinderNormalOk =
            drw_evaluateAcisCylinderFaceNormal(
                obliqueCylinderFace,
                DRW_Coord(2.0 + cylinderDiagonal,
                          3.0 + cylinderDiagonal, 10.0),
                0.0, obliqueCylinderNormal)
            && std::fabs(obliqueCylinderNormal.x - 1.0 / std::sqrt(2.0))
                < 1e-14
            && std::fabs(obliqueCylinderNormal.y - 1.0 / std::sqrt(2.0))
                < 1e-14
            && obliqueCylinderNormal.z == 0.0;
        const double maxCylinderNormalCoordinate =
            std::numeric_limits<double>::max();
        DRW_AcisFace overflowingObliqueCylinder = forwardCylinderFace;
        overflowingObliqueCylinder.p0 = DRW_Coord(
            -0.75 * maxCylinderNormalCoordinate,
            -0.75 * maxCylinderNormalCoordinate, 0.0);
        overflowingObliqueCylinder.p1 = DRW_Coord(1.0, 1.0, 0.0);
        overflowingObliqueCylinder.p2 = DRW_Coord(
            0.125 * maxCylinderNormalCoordinate,
            -0.125 * maxCylinderNormalCoordinate, 0.0);
        DRW_Coord overflowingObliqueCylinderNormal(91.0, 92.0, 93.0);
        const bool overflowingObliqueCylinderNormalOk =
            drw_evaluateAcisCylinderFaceNormal(
                overflowingObliqueCylinder,
                DRW_Coord(maxCylinderNormalCoordinate,
                          0.75 * maxCylinderNormalCoordinate, 0.0),
                1e293, overflowingObliqueCylinderNormal)
            && std::fabs(overflowingObliqueCylinderNormal.x
                         - 1.0 / std::sqrt(2.0)) < 1e-14
            && std::fabs(overflowingObliqueCylinderNormal.y
                         + 1.0 / std::sqrt(2.0)) < 1e-14
            && overflowingObliqueCylinderNormal.z == 0.0;
        DRW_Coord unchangedCylinderNormal(91.0, 92.0, 93.0);
        DRW_AcisFace unknownCylinderSense = forwardCylinderFace;
        unknownCylinderSense.hasSense = false;
        const bool cylinderNormalRefusals =
            !drw_evaluateAcisCylinderFaceNormal(
                forwardCylinderFace, DRW_Coord(2.0, 3.0, 9.0), 4.0,
                unchangedCylinderNormal)
            && !drw_evaluateAcisCylinderFaceNormal(
                forwardCylinderFace, DRW_Coord(8.0, 3.0, 9.0),
                std::nextafter(2.0, 0.0), unchangedCylinderNormal)
            && !drw_evaluateAcisCylinderFaceNormal(
                unknownCylinderSense, DRW_Coord(6.0, 3.0, 9.0), 0.0,
                unchangedCylinderNormal)
            && !drw_evaluateAcisCylinderFaceNormal(
                forwardCylinderFace,
                DRW_Coord(std::numeric_limits<double>::quiet_NaN(), 3.0, 9.0),
                0.0, unchangedCylinderNormal)
            && unchangedCylinderNormal.x == 91.0
            && unchangedCylinderNormal.y == 92.0
            && unchangedCylinderNormal.z == 93.0;
        t.expect(forwardCylinderNormalOk && reversedCylinderNormalOk
                     && obliqueCylinderNormalOk
                     && overflowingObliqueCylinderNormalOk,
                 "parser-fed cylinder face normal handles forward/reversed sense, oblique and overflow-scaled axes");
        t.expect(cylinderNormalRefusals,
                 "cylinder face normal refuses axis singularities, outside tolerance, unknown sense and non-finite points atomically");
        DRW_AcisFace nonUnitCylinderAxis = *projectedCylinderFace;
        nonUnitCylinderAxis.p1 = DRW_Coord(0.0, 0.0, 7.0);
        const double radiusOverRootTwo = 4.0 / std::sqrt(2.0);
        const bool obliqueCylinderProjection =
            drw_projectPointToAcisCylinderSurface(
                nonUnitCylinderAxis, DRW_Coord(10.0, 11.0, 10.0),
                cylinderProjection)
            && std::fabs(cylinderProjection.x - (2.0 + radiusOverRootTwo))
                < 1e-12
            && std::fabs(cylinderProjection.y - (3.0 + radiusOverRootTwo))
                < 1e-12
            && cylinderProjection.z == 10.0;

        const auto refusesCylinderProjectionAtomically = [](
            const DRW_AcisFace& face, const DRW_Coord& point) {
            DRW_Coord output(7.0, 8.0, 9.0);
            return !drw_projectPointToAcisCylinderSurface(face, point, output)
                && acisCoordNear(output, 7.0, 8.0, 9.0);
        };
        DRW_AcisFace wrongCylinderType = *projectedCylinderFace;
        wrongCylinderType.surfaceType = DRW_AcisSurface::Torus;
        DRW_AcisFace missingCylinderSurface = *projectedCylinderFace;
        missingCylinderSurface.hasSurface = false;
        DRW_AcisFace zeroCylinderAxis = *projectedCylinderFace;
        zeroCylinderAxis.p1 = DRW_Coord(0.0, 0.0, 0.0);
        DRW_AcisFace zeroCylinderRadius = *projectedCylinderFace;
        zeroCylinderRadius.p2 = DRW_Coord(0.0, 0.0, 0.0);
        DRW_AcisFace ellipticConeProfile = *projectedCylinderFace;
        ellipticConeProfile.ratio = 0.5;
        DRW_AcisFace slopedConeProfile = *projectedCylinderFace;
        slopedConeProfile.sineAngle = 0.5;
        DRW_AcisFace nonCanonicalCylinderProfile = *projectedCylinderFace;
        nonCanonicalCylinderProfile.cosineAngle = -1.0;
        DRW_AcisFace nonFiniteCylinderAxis = *projectedCylinderFace;
        nonFiniteCylinderAxis.p1.y =
            std::numeric_limits<double>::quiet_NaN();
        const bool cylinderAmbiguityAndInvalidRefusals =
            refusesCylinderProjectionAtomically(
                *projectedCylinderFace, DRW_Coord(2.0, 3.0, 10.0))
            && refusesCylinderProjectionAtomically(
                wrongCylinderType, DRW_Coord(10.0, 3.0, 9.0))
            && refusesCylinderProjectionAtomically(
                missingCylinderSurface, DRW_Coord(10.0, 3.0, 9.0))
            && refusesCylinderProjectionAtomically(
                zeroCylinderAxis, DRW_Coord(10.0, 3.0, 9.0))
            && refusesCylinderProjectionAtomically(
                zeroCylinderRadius, DRW_Coord(10.0, 3.0, 9.0))
            && refusesCylinderProjectionAtomically(
                ellipticConeProfile, DRW_Coord(10.0, 3.0, 9.0))
            && refusesCylinderProjectionAtomically(
                slopedConeProfile, DRW_Coord(10.0, 3.0, 9.0))
            && refusesCylinderProjectionAtomically(
                nonCanonicalCylinderProfile, DRW_Coord(10.0, 3.0, 9.0))
            && refusesCylinderProjectionAtomically(
                nonFiniteCylinderAxis, DRW_Coord(10.0, 3.0, 9.0))
            && refusesCylinderProjectionAtomically(
                *projectedCylinderFace,
                DRW_Coord(std::numeric_limits<double>::infinity(), 3.0, 9.0));

        const double maxCylinderCoordinate =
            std::numeric_limits<double>::max();
        DRW_AcisFace overflowCylinder = *projectedCylinderFace;
        overflowCylinder.p0 =
            DRW_Coord(-0.75 * maxCylinderCoordinate, 0.0, 0.0);
        overflowCylinder.p1 = DRW_Coord(0.0, 0.0, 1.0);
        overflowCylinder.p2 =
            DRW_Coord(0.25 * maxCylinderCoordinate, 0.0, 0.0);
        const bool overflowingDifferenceProjection =
            drw_projectPointToAcisCylinderSurface(
                overflowCylinder,
                DRW_Coord(maxCylinderCoordinate, 0.0, 1.0),
                cylinderProjection)
            && std::fabs(cylinderProjection.x / maxCylinderCoordinate + 0.5)
                < 1e-15
            && cylinderProjection.y == 0.0
            && std::fabs(cylinderProjection.z - 1.0) < 1e-12;

        DRW_AcisFace overflowDistanceCylinder = *projectedCylinderFace;
        overflowDistanceCylinder.p0 =
            DRW_Coord(-0.25 * maxCylinderCoordinate, 0.0, 0.0);
        overflowDistanceCylinder.p1 = DRW_Coord(0.0, 0.0, 1.0);
        overflowDistanceCylinder.p2 =
            DRW_Coord(0.5 * maxCylinderCoordinate, 0.0, 0.0);
        const bool overflowingDifferenceDistance =
            drw_pointWithinToleranceOfAcisCylinderSurface(
                overflowDistanceCylinder,
                DRW_Coord(0.9 * maxCylinderCoordinate, 0.0, 1.0),
                maxCylinderCoordinate, cylinderSignedDistance)
            && std::fabs(cylinderSignedDistance / maxCylinderCoordinate - 0.65)
                < 1e-14;

        DRW_AcisFace unrepresentableCylinder = *projectedCylinderFace;
        unrepresentableCylinder.p0 =
            DRW_Coord(0.5 * maxCylinderCoordinate, 0.0, 0.0);
        unrepresentableCylinder.p2 =
            DRW_Coord(maxCylinderCoordinate, 0.0, 0.0);
        const bool unrepresentableProjectionRefused =
            refusesCylinderProjectionAtomically(
                unrepresentableCylinder,
                DRW_Coord(maxCylinderCoordinate, 0.0, 1.0));

        DRW_AcisFace tinyRadiusCylinder = *projectedCylinderFace;
        tinyRadiusCylinder.p0 = DRW_Coord(0.0, 0.0,
                                          -maxCylinderCoordinate);
        tinyRadiusCylinder.p1 = DRW_Coord(0.0, 0.0, 1.0);
        tinyRadiusCylinder.p2 = DRW_Coord(1e-300, 0.0, 0.0);
        const bool tinyRadiusProjectionSurvivesScaling =
            drw_projectPointToAcisCylinderSurface(
                tinyRadiusCylinder,
                DRW_Coord(1e300, 0.0, maxCylinderCoordinate),
                cylinderProjection)
            && cylinderProjection.x == 1e-300
            && cylinderProjection.y == 0.0
            && cylinderProjection.z == maxCylinderCoordinate;

        DRW_AcisFace tinyRadialLargeAxialCylinder = tinyRadiusCylinder;
        tinyRadialLargeAxialCylinder.p0 = DRW_Coord(0.0, 0.0, 0.0);
        const DRW_Coord tinyRadialLargeAxialPoint(
            1e-300, 0.0, maxCylinderCoordinate);
        const bool tinyRadialLargeAxialProjection =
            drw_projectPointToAcisCylinderSurface(
                tinyRadialLargeAxialCylinder, tinyRadialLargeAxialPoint,
                cylinderProjection)
            && cylinderProjection.x == 1e-300
            && cylinderProjection.y == 0.0
            && cylinderProjection.z == maxCylinderCoordinate;
        const bool tinyRadialLargeAxialDistance =
            drw_pointWithinToleranceOfAcisCylinderSurface(
                tinyRadialLargeAxialCylinder, tinyRadialLargeAxialPoint, 0.0,
                cylinderSignedDistance)
            && cylinderSignedDistance == 0.0;
        const DRW_Coord tinyRadialOverflowAxialPoint(
            1e-300, 0.0, maxCylinderCoordinate);
        const bool tinyRadialOverflowAxialProjection =
            drw_projectPointToAcisCylinderSurface(
                tinyRadiusCylinder, tinyRadialOverflowAxialPoint,
                cylinderProjection)
            && cylinderProjection.x == 1e-300
            && cylinderProjection.y == 0.0
            && cylinderProjection.z == maxCylinderCoordinate;
        const bool tinyRadialOverflowAxialDistance =
            drw_pointWithinToleranceOfAcisCylinderSurface(
                tinyRadiusCylinder, tinyRadialOverflowAxialPoint, 0.0,
                cylinderSignedDistance)
            && cylinderSignedDistance == 0.0;

        DRW_AcisFace tinyXAxisCylinder = tinyRadialLargeAxialCylinder;
        tinyXAxisCylinder.p1 = DRW_Coord(3.0, 0.0, 0.0);
        tinyXAxisCylinder.p2 = DRW_Coord(0.0, 1e-300, 0.0);
        const DRW_Coord tinyXAxisPoint(maxCylinderCoordinate, 1e-300, 0.0);
        const bool tinyXAxisProjection =
            drw_projectPointToAcisCylinderSurface(
                tinyXAxisCylinder, tinyXAxisPoint, cylinderProjection)
            && cylinderProjection.x == maxCylinderCoordinate
            && cylinderProjection.y == 1e-300
            && cylinderProjection.z == 0.0;
        const bool tinyXAxisDistance =
            drw_pointWithinToleranceOfAcisCylinderSurface(
                tinyXAxisCylinder, tinyXAxisPoint, 0.0,
                cylinderSignedDistance)
            && cylinderSignedDistance == 0.0;

        DRW_AcisFace tinyYAxisCylinder = tinyRadialLargeAxialCylinder;
        tinyYAxisCylinder.p1 = DRW_Coord(0.0, -5.0, 0.0);
        tinyYAxisCylinder.p2 = DRW_Coord(0.0, 0.0, 1e-300);
        const DRW_Coord tinyYAxisPoint(0.0, maxCylinderCoordinate, 1e-300);
        const bool tinyYAxisProjection =
            drw_projectPointToAcisCylinderSurface(
                tinyYAxisCylinder, tinyYAxisPoint, cylinderProjection)
            && cylinderProjection.x == 0.0
            && cylinderProjection.y == maxCylinderCoordinate
            && cylinderProjection.z == 1e-300;
        const bool tinyYAxisDistance =
            drw_pointWithinToleranceOfAcisCylinderSurface(
                tinyYAxisCylinder, tinyYAxisPoint, 0.0,
                cylinderSignedDistance)
            && cylinderSignedDistance == 0.0;

        DRW_AcisFace obliqueCylinderAxis = *projectedCylinderFace;
        obliqueCylinderAxis.p1 = DRW_Coord(2.0, 4.0, 6.0);
        const double inverseRootFourteen = 1.0 / std::sqrt(14.0);
        const double inverseRootFive = 1.0 / std::sqrt(5.0);
        const DRW_Coord obliqueAxisOffset(
            2.0 * inverseRootFourteen + 10.0 * inverseRootFive,
            4.0 * inverseRootFourteen - 5.0 * inverseRootFive,
            6.0 * inverseRootFourteen);
        const DRW_Coord obliqueCylinderPoint(
            2.0 + obliqueAxisOffset.x,
            3.0 + obliqueAxisOffset.y,
            4.0 + obliqueAxisOffset.z);
        const bool obliqueCylinderAxisProjection =
            drw_projectPointToAcisCylinderSurface(
                obliqueCylinderAxis, obliqueCylinderPoint,
                cylinderProjection)
            && std::fabs(cylinderProjection.x
                         - (2.0 + 2.0 * inverseRootFourteen
                            + 8.0 * inverseRootFive)) < 1e-12
            && std::fabs(cylinderProjection.y
                         - (3.0 + 4.0 * inverseRootFourteen
                            - 4.0 * inverseRootFive)) < 1e-12
            && std::fabs(cylinderProjection.z
                         - (4.0 + 6.0 * inverseRootFourteen)) < 1e-12;
        const bool obliqueCylinderAxisDistance =
            drw_pointWithinToleranceOfAcisCylinderSurface(
                obliqueCylinderAxis, obliqueCylinderPoint, 1.0,
                cylinderSignedDistance)
            && std::fabs(cylinderSignedDistance - 1.0) < 1e-12;

        t.expect(parserFedRadialProjection,
                 "parser-fed cylinder projection preserves radial position and axial offset");
        t.expect(cylinderSurfaceDistance && cylinderOutsideBoundary
                     && cylinderInsideBoundary && cylinderAxisSignedDistance,
                 "cylinder signed distance handles its locus, both sides, and the axis");
        t.expect(cylinderJustOutsideTolerance,
                 "cylinder tolerance predicate refuses just-outside input atomically");
        t.expect(obliqueCylinderProjection,
                 "cylinder projection handles oblique radial queries and non-unit axes");
        t.expect(cylinderAmbiguityAndInvalidRefusals,
                 "cylinder projection refuses axis ambiguity, unsupported cone profiles, and malformed inputs atomically");
        t.expect(overflowingDifferenceProjection
                     && unrepresentableProjectionRefused,
                 "cylinder projection handles overflowing input differences and refuses unrepresentable output atomically");
        t.expect(overflowingDifferenceDistance,
                 "cylinder signed distance preserves a representable result when point-origin subtraction overflows");
        t.expect(tinyRadiusProjectionSurvivesScaling,
                 "cylinder projection preserves a representable tiny radius alongside extreme axial coordinates");
        t.expect(tinyRadialLargeAxialProjection,
                 "cylinder projection retains a tiny radial component beside an extreme finite axial component");
        t.expect(tinyRadialLargeAxialDistance,
                 "cylinder distance retains a tiny radial component beside an extreme finite axial component");
        t.expect(tinyRadialOverflowAxialProjection,
                 "cylinder projection retains a tiny radial component when axial point-origin subtraction overflows");
        t.expect(tinyRadialOverflowAxialDistance,
                 "cylinder distance retains a tiny radial component when axial point-origin subtraction overflows");
        t.expect(tinyXAxisProjection && tinyXAxisDistance
                     && tinyYAxisProjection && tinyYAxisDistance,
                 "cylinder exact-axis fast path handles X/Y directions and negative axes with tiny radii");
        t.expect(obliqueCylinderAxisProjection
                     && obliqueCylinderAxisDistance,
                 "cylinder scaled general-axis path handles an oblique non-unit axis with analytic expectations");
    }

}

void testAcisRootedConeSurfaceProfiles(TestContext& t, const AcisGraphFixture& complexFixture, int unsupportedSurface) {
    AcisGraphFixture coneEvaluationFixture = complexFixture;
    DRW_SabRecord& coneEvaluationRecord =
        coneEvaluationFixture.data.records[
            static_cast<std::size_t>(unsupportedSurface)];
    coneEvaluationRecord.type = "cone-surface";
    coneEvaluationRecord.tokens = acisRecord(
        "cone-surface",
        {acisPointer(-1), acisLocation(2.0, 3.0, 4.0),
         acisDirection(0.0, 0.0, 2.0), acisDirection(0.0, 4.0, 0.0),
         acisDouble(0.5), acisDouble(0.6), acisDouble(0.8)}).tokens;
    const std::vector<std::uint8_t> coneEvaluationBytes =
        sab21800FromGraph(coneEvaluationFixture.data);
    DRW_SabData parsedConeEvaluation;
    const bool coneEvaluationParsed = !coneEvaluationBytes.empty()
        && drw_parseSab(coneEvaluationBytes.data(), coneEvaluationBytes.size(),
                        parsedConeEvaluation);
    std::vector<DRW_AcisBodyProjection> coneEvaluationProjections;
    DRW_AcisRootedProjectionReport coneEvaluationReport;
    const bool coneEvaluationProjected = drw_extractAcisBodyWireframes(
        drw_buildAcisModel(parsedConeEvaluation), coneEvaluationProjections,
        coneEvaluationReport);
    const DRW_AcisFace* projectedConeFace = nullptr;
    if (coneEvaluationProjections.size() == 1u) {
        const std::vector<DRW_AcisFace>& faces =
            coneEvaluationProjections.front().wireframe.faces;
        const auto found = std::find_if(
            faces.begin(), faces.end(), [unsupportedSurface](
                const DRW_AcisFace& face) {
                    return face.surfaceNodeIndex == unsupportedSurface;
                });
        if (found != faces.end())
            projectedConeFace = &*found;
    }
    const bool coneFieldsParsed = coneEvaluationParsed
        && coneEvaluationProjected && projectedConeFace
        && projectedConeFace->hasSurface
        && projectedConeFace->surfaceType == DRW_AcisSurface::Cone
        && projectedConeFace->ratio == 0.5
        && projectedConeFace->sineAngle == 0.6
        && projectedConeFace->cosineAngle == 0.8;
    t.expect(coneFieldsParsed,
             "SAB 21800 cone surface fields feed the analytic evaluator");
    if (projectedConeFace) {
        const double pi = std::acos(-1.0);
        DRW_Coord conePoint(91.0, 92.0, 93.0);
        const bool referenceSection = drw_evaluateAcisConeSurface(
            *projectedConeFace, 0.0, 0.0, 1e-14, conePoint)
            && acisCoordNear(conePoint, 2.0, 7.0, 4.0);
        const bool majorGenerator = drw_evaluateAcisConeSurface(
            *projectedConeFace, 0.0, 5.0, 1e-14, conePoint)
            && acisCoordNear(conePoint, 2.0, 10.0, 8.0);
        const bool minorGenerator = drw_evaluateAcisConeSurface(
            *projectedConeFace, pi / 2.0, 5.0, 1e-14, conePoint)
            && acisCoordNear(conePoint, -1.5, 3.0, 8.0);
        const bool signedGeneratorParameter = drw_evaluateAcisConeSurface(
            *projectedConeFace, 0.0, -5.0, 1e-14, conePoint)
            && acisCoordNear(conePoint, 2.0, 4.0, 0.0);

        DRW_AcisFace obliqueConeFrame = *projectedConeFace;
        obliqueConeFrame.p1 = DRW_Coord(0.0, 3.0, 3.0);
        obliqueConeFrame.p2 = DRW_Coord(2.0, 0.0, 0.0);
        const double inverseRootTwo = 1.0 / std::sqrt(2.0);
        const bool obliqueConeEvaluation = drw_evaluateAcisConeSurface(
            obliqueConeFrame, pi / 2.0, 5.0, 1e-14, conePoint)
            && std::fabs(conePoint.x - 2.0) < 1e-12
            && std::fabs(conePoint.y
                         - (3.0 + 6.5 * inverseRootTwo)) < 1e-12
            && std::fabs(conePoint.z
                         - (4.0 + 1.5 * inverseRootTwo)) < 1e-12;

        DRW_Coord reversedConeFaceNormal(91.0, 92.0, 93.0);
        const bool reversedConeFaceNormalOk =
            drw_evaluateAcisConeFaceNormal(
                *projectedConeFace, 0.0, 0.0, 1e-14,
                reversedConeFaceNormal)
            && projectedConeFace->hasSense
            && projectedConeFace->senseReversed
            && std::fabs(reversedConeFaceNormal.x) < 1e-15
            && std::fabs(reversedConeFaceNormal.y + 0.8) < 1e-15
            && std::fabs(reversedConeFaceNormal.z - 0.6) < 1e-15;
        DRW_AcisFace forwardConeFace = *projectedConeFace;
        forwardConeFace.senseReversed = false;
        DRW_Coord forwardConeFaceNormal(91.0, 92.0, 93.0);
        const bool forwardConeFaceNormalOk =
            drw_evaluateAcisConeFaceNormal(
                forwardConeFace, 0.0, 0.0, 1e-14,
                forwardConeFaceNormal)
            && std::fabs(forwardConeFaceNormal.x) < 1e-15
            && std::fabs(forwardConeFaceNormal.y - 0.8) < 1e-15
            && std::fabs(forwardConeFaceNormal.z + 0.6) < 1e-15;
        DRW_Coord unchangedConeFaceNormal(91.0, 92.0, 93.0);
        DRW_AcisFace unknownConeSense = forwardConeFace;
        unknownConeSense.hasSense = false;
        const bool coneNormalRefusals =
            !drw_evaluateAcisConeFaceNormal(
                *projectedConeFace, 0.0, -4.0 / 0.6, 1e-14,
                unchangedConeFaceNormal)
            && !drw_evaluateAcisConeFaceNormal(
                unknownConeSense, 0.0, 0.0, 1e-14,
                unchangedConeFaceNormal)
            && !drw_evaluateAcisConeFaceNormal(
                *projectedConeFace,
                std::numeric_limits<double>::quiet_NaN(), 0.0, 1e-14,
                unchangedConeFaceNormal)
            && unchangedConeFaceNormal.x == 91.0
            && unchangedConeFaceNormal.y == 92.0
            && unchangedConeFaceNormal.z == 93.0;

        DRW_AcisFace cylinderProfile = *projectedConeFace;
        cylinderProfile.ratio = 1.0;
        cylinderProfile.sineAngle = 0.0;
        cylinderProfile.cosineAngle = 1.0;
        const bool cylinderSpecialCase = drw_evaluateAcisConeSurface(
            cylinderProfile, 0.0, 3.0, 0.0, conePoint)
            && acisCoordNear(conePoint, 2.0, 7.0, 7.0);

        const auto refusesConeAtomically = [](
            const DRW_AcisFace& face, double u, double v, double tolerance) {
            DRW_Coord output(91.0, 92.0, 93.0);
            return !drw_evaluateAcisConeSurface(
                       face, u, v, tolerance, output)
                && output.x == 91.0 && output.y == 92.0
                && output.z == 93.0;
        };
        DRW_AcisFace zeroConeRatio = *projectedConeFace;
        zeroConeRatio.ratio = 0.0;
        DRW_AcisFace nonOrthogonalConeFrame = *projectedConeFace;
        nonOrthogonalConeFrame.p2 = DRW_Coord(0.0, 1.0, 1.0);
        DRW_AcisFace invalidConeAngle = *projectedConeFace;
        invalidConeAngle.cosineAngle = 0.5;
        DRW_AcisFace missingConeSurface = *projectedConeFace;
        missingConeSurface.hasSurface = false;
        const bool invalidConeRefusals =
            refusesConeAtomically(zeroConeRatio, 0.0, 1.0, 1e-14)
            && refusesConeAtomically(
                nonOrthogonalConeFrame, 0.0, 1.0, 1e-6)
            && refusesConeAtomically(invalidConeAngle, 0.0, 1.0, 1e-14)
            && refusesConeAtomically(missingConeSurface, 0.0, 1.0, 1e-14)
            && refusesConeAtomically(*projectedConeFace,
                                     std::numeric_limits<double>::quiet_NaN(),
                                     1.0, 1e-14)
            && refusesConeAtomically(*projectedConeFace, 0.0,
                                     std::numeric_limits<double>::infinity(),
                                     1e-14)
            && refusesConeAtomically(*projectedConeFace, 0.0, 1.0, -1.0);

        const double maximumConeCoordinate =
            std::numeric_limits<double>::max();
        DRW_AcisFace cancellingCone = cylinderProfile;
        cancellingCone.p0 = DRW_Coord(-maximumConeCoordinate, 0.0, 0.0);
        cancellingCone.p1 = DRW_Coord(1.0, 0.0, 0.0);
        cancellingCone.p2 = DRW_Coord(0.0, 1.0, 0.0);
        const bool scaledCancellation = drw_evaluateAcisConeSurface(
            cancellingCone, 0.0, maximumConeCoordinate, 0.0, conePoint)
            && conePoint.x == 0.0 && conePoint.y == 1.0
            && conePoint.z == 0.0;
        DRW_AcisFace overflowingCone = cancellingCone;
        overflowingCone.p0.x = maximumConeCoordinate;
        DRW_Coord unchangedConePoint(91.0, 92.0, 93.0);
        const bool unrepresentableConeRefusal =
            !drw_evaluateAcisConeSurface(
                overflowingCone, 0.0, maximumConeCoordinate, 0.0,
                unchangedConePoint)
            && unchangedConePoint.x == 91.0
            && unchangedConePoint.y == 92.0
            && unchangedConePoint.z == 93.0;

        t.expect(referenceSection && majorGenerator && minorGenerator
                     && signedGeneratorParameter && obliqueConeEvaluation,
                 "cone evaluation covers both ellipse axes, oblique frames, and signed generator parameters");
        t.expect(reversedConeFaceNormalOk && forwardConeFaceNormalOk,
                 "parser-fed cone differential normal follows local parameter order and retained face sense");
        t.expect(coneNormalRefusals,
                 "cone face normal refuses the apex, unknown sense, and non-finite parameter atomically");
        t.expect(cylinderSpecialCase,
                 "cone evaluation retains the circular-cylinder limiting profile");
        t.expect(invalidConeRefusals,
                 "cone evaluation refuses invalid ratios, frames, angles, and parameters atomically");
        t.expect(scaledCancellation && unrepresentableConeRefusal,
                 "cone evaluation preserves representable cancellation and refuses overflow atomically");
    }

    AcisGraphFixture circularConeProjectionFixture = coneEvaluationFixture;
    DRW_SabRecord& circularConeProjectionRecord =
        circularConeProjectionFixture.data.records[
            static_cast<std::size_t>(unsupportedSurface)];
    circularConeProjectionRecord.tokens = acisRecord(
        "cone-surface",
        {acisPointer(-1), acisLocation(2.0, 3.0, 4.0),
         acisDirection(0.0, 0.0, 2.0), acisDirection(0.0, 4.0, 0.0),
         acisDouble(1.0), acisDouble(0.6), acisDouble(0.8)}).tokens;
    const std::vector<std::uint8_t> circularConeProjectionBytes =
        sab21800FromGraph(circularConeProjectionFixture.data);
    DRW_SabData parsedCircularConeProjection;
    const bool circularConeProjectionParsed =
        !circularConeProjectionBytes.empty()
        && drw_parseSab(circularConeProjectionBytes.data(),
                        circularConeProjectionBytes.size(),
                        parsedCircularConeProjection);
    std::vector<DRW_AcisBodyProjection> circularConeProjections;
    DRW_AcisRootedProjectionReport circularConeReport;
    const bool circularConeProjectionExtracted = drw_extractAcisBodyWireframes(
        drw_buildAcisModel(parsedCircularConeProjection),
        circularConeProjections, circularConeReport);
    const DRW_AcisFace* projectedCircularConeFace = nullptr;
    if (circularConeProjections.size() == 1u) {
        const std::vector<DRW_AcisFace>& faces =
            circularConeProjections.front().wireframe.faces;
        const auto found = std::find_if(
            faces.begin(), faces.end(), [unsupportedSurface](
                const DRW_AcisFace& face) {
                    return face.surfaceNodeIndex == unsupportedSurface;
                });
        if (found != faces.end())
            projectedCircularConeFace = &*found;
    }
    const bool circularConeParserFed = circularConeProjectionParsed
        && circularConeProjectionExtracted && projectedCircularConeFace
        && projectedCircularConeFace->surfaceType == DRW_AcisSurface::Cone
        && projectedCircularConeFace->ratio == 1.0
        && projectedCircularConeFace->sineAngle == 0.6
        && projectedCircularConeFace->cosineAngle == 0.8;
    t.expect(circularConeParserFed,
             "SAB 21800 circular cone fields feed closest-point projection");
    if (projectedCircularConeFace) {
        DRW_Coord coneProjection(91.0, 92.0, 93.0);
        const bool exactConeLocusProjection =
            drw_projectPointToAcisConeSurface(
                *projectedCircularConeFace, DRW_Coord(2.0, 10.0, 8.0),
                1e-14, coneProjection)
            && acisCoordNear(coneProjection, 2.0, 10.0, 8.0);
        const bool analyticConeProjection =
            drw_projectPointToAcisConeSurface(
                *projectedCircularConeFace, DRW_Coord(2.0, 13.0, 8.0),
                1e-14, coneProjection)
            && std::fabs(coneProjection.x - 2.0) < 1e-12
            && std::fabs(coneProjection.y - 11.08) < 1e-12
            && std::fabs(coneProjection.z - 9.44) < 1e-12;
        const bool negativeNappeProjection =
            drw_projectPointToAcisConeSurface(
                *projectedCircularConeFace, DRW_Coord(2.0, 2.2, -2.4),
                1e-14, coneProjection)
            && acisCoordNear(coneProjection, 2.0, 2.2, -2.4);
        const double coneApexAxial = -4.0 * 0.8 / 0.6;
        const DRW_Coord coneApexQuery(2.0, 3.0, 4.0 + coneApexAxial);
        const bool coneApexProjectionResult = drw_projectPointToAcisConeSurface(
            *projectedCircularConeFace, coneApexQuery, 1e-14, coneProjection);
        const bool uniqueApexProjection = coneApexProjectionResult
            && std::fabs(coneProjection.x - coneApexQuery.x) < 1e-12
            && std::fabs(coneProjection.y - coneApexQuery.y) < 1e-12
            && std::fabs(coneProjection.z - coneApexQuery.z) < 1e-12;
        const bool coneLocusDistance =
            drw_pointWithinToleranceOfAcisConeSurface(
                *projectedCircularConeFace, DRW_Coord(2.0, 10.0, 8.0),
                1e-14, 0.0)
            && drw_pointWithinToleranceOfAcisConeSurface(
                *projectedCircularConeFace, DRW_Coord(2.0, 13.0, 8.0),
                1e-14, 2.4000000001)
            && !drw_pointWithinToleranceOfAcisConeSurface(
                *projectedCircularConeFace, DRW_Coord(2.0, 13.0, 8.0),
                1e-14, 2.399);
        coneProjection = DRW_Coord(2.0, 11.08, 9.44);
        const bool axialProjectionRefused =
            !drw_projectPointToAcisConeSurface(
                *projectedCircularConeFace, DRW_Coord(2.0, 3.0, 4.0),
                1e-14, coneProjection);
        const bool axialProjectionOutputUnchanged =
            std::fabs(coneProjection.x - 2.0) < 1e-12
            && std::fabs(coneProjection.y - 11.08) < 1e-12
            && std::fabs(coneProjection.z - 9.44) < 1e-12;
        const bool axialDistanceWithinTolerance =
            drw_pointWithinToleranceOfAcisConeSurface(
                *projectedCircularConeFace, DRW_Coord(2.0, 3.0, 4.0),
                1e-14, 3.2000001);
        const bool axialDistanceOutsideTolerance =
            !drw_pointWithinToleranceOfAcisConeSurface(
                *projectedCircularConeFace, DRW_Coord(2.0, 3.0, 4.0),
                1e-14, 3.199);

        DRW_AcisFace obliqueConeProjection = *projectedCircularConeFace;
        obliqueConeProjection.p1 = DRW_Coord(0.0, 3.0, 3.0);
        obliqueConeProjection.p2 = DRW_Coord(2.0, 0.0, 0.0);
        const double inverseRootTwo = 1.0 / std::sqrt(2.0);
        const DRW_Coord obliqueConeExpected(
            2.0, 3.0 + 9.0 * inverseRootTwo,
            4.0 - inverseRootTwo);
        const bool obliqueConeProjectionOk =
            drw_projectPointToAcisConeSurface(
                obliqueConeProjection, obliqueConeExpected, 1e-14,
                coneProjection)
            && std::fabs(coneProjection.x - obliqueConeExpected.x) < 1e-12
            && std::fabs(coneProjection.y - obliqueConeExpected.y) < 1e-12
            && std::fabs(coneProjection.z - obliqueConeExpected.z) < 1e-12;

        DRW_AcisFace cylinderLimit = *projectedCircularConeFace;
        cylinderLimit.sineAngle = 0.0;
        cylinderLimit.cosineAngle = 1.0;
        const bool cylinderProjectionAndBoundary =
            drw_projectPointToAcisConeSurface(
                cylinderLimit, DRW_Coord(10.0, 3.0, 9.0), 0.0,
                coneProjection)
            && acisCoordNear(coneProjection, 6.0, 3.0, 9.0)
            && drw_pointWithinToleranceOfAcisConeSurface(
                cylinderLimit, DRW_Coord(8.0, 3.0, 9.0), 0.0, 2.0)
            && !drw_pointWithinToleranceOfAcisConeSurface(
                cylinderLimit, DRW_Coord(8.0, 3.0, 9.0), 0.0,
                std::nextafter(2.0, 0.0));

        const auto refusesConeProjectionAtomically = [](
            const DRW_AcisFace& face, const DRW_Coord& query,
            double frameTolerance) {
            DRW_Coord output(91.0, 92.0, 93.0);
            return !drw_projectPointToAcisConeSurface(
                       face, query, frameTolerance, output)
                && output.x == 91.0 && output.y == 92.0
                && output.z == 93.0;
        };
        DRW_AcisFace noncircularCone = *projectedCircularConeFace;
        noncircularCone.ratio = 0.0;
        DRW_AcisFace wrongConeType = *projectedCircularConeFace;
        wrongConeType.surfaceType = DRW_AcisSurface::Sphere;
        DRW_AcisFace missingConeProjectionSurface =
            *projectedCircularConeFace;
        missingConeProjectionSurface.hasSurface = false;
        const bool unsupportedConeRefusals =
            refusesConeProjectionAtomically(
                noncircularCone, DRW_Coord(2.0, 10.0, 8.0), 1e-14)
            && refusesConeProjectionAtomically(
                wrongConeType, DRW_Coord(2.0, 10.0, 8.0), 1e-14)
            && refusesConeProjectionAtomically(
                missingConeProjectionSurface,
                DRW_Coord(2.0, 10.0, 8.0), 1e-14)
            && refusesConeProjectionAtomically(
                *projectedCircularConeFace,
                DRW_Coord(std::numeric_limits<double>::infinity(), 0.0, 0.0),
                1e-14)
            && refusesConeProjectionAtomically(
                *projectedCircularConeFace,
                DRW_Coord(2.0, 10.0, 8.0), -1.0)
            && !drw_pointWithinToleranceOfAcisConeSurface(
                *projectedCircularConeFace, DRW_Coord(2.0, 10.0, 8.0),
                1e-14, -1.0)
            && !drw_pointWithinToleranceOfAcisConeSurface(
                *projectedCircularConeFace, DRW_Coord(2.0, 10.0, 8.0),
                std::numeric_limits<double>::quiet_NaN(), 1.0);

        const double maximumConeProjectionCoordinate =
            std::numeric_limits<double>::max();
        DRW_AcisFace overflowingConeProjection =
            *projectedCircularConeFace;
        overflowingConeProjection.p0 = DRW_Coord(
            maximumConeProjectionCoordinate, 0.0, 0.0);
        overflowingConeProjection.p1 = DRW_Coord(1.0, 0.0, 0.0);
        overflowingConeProjection.p2 = DRW_Coord(
            0.0, 0.1 * maximumConeProjectionCoordinate, 0.0);
        DRW_Coord unchangedConeProjection(91.0, 92.0, 93.0);
        const bool unrepresentableConeProjectionRefused =
            !drw_projectPointToAcisConeSurface(
                overflowingConeProjection,
                DRW_Coord(maximumConeProjectionCoordinate,
                          0.9 * maximumConeProjectionCoordinate, 0.0),
                0.0, unchangedConeProjection)
            && unchangedConeProjection.x == 91.0
            && unchangedConeProjection.y == 92.0
            && unchangedConeProjection.z == 93.0;

        t.expect(exactConeLocusProjection && analyticConeProjection,
                 "circular-cone projection handles exact and off-locus queries");
        t.expect(negativeNappeProjection,
                 "circular-cone projection handles the opposite nappe");
        t.expect(uniqueApexProjection,
                 "circular-cone projection recognizes the unique cone apex");
        t.expect(coneApexProjectionResult,
                 "circular-cone apex closest point is publishable");
        t.expect(coneLocusDistance,
                 "circular-cone distance accepts locus and tolerance-boundary queries");
        t.expect(axialProjectionRefused && axialProjectionOutputUnchanged,
                 "circular-cone projection refuses non-unique axial queries atomically");
        t.expect(axialDistanceWithinTolerance && axialDistanceOutsideTolerance,
                 "circular-cone distance accepts non-unique axial queries by their Euclidean distance");
        t.expect(obliqueConeProjectionOk && cylinderProjectionAndBoundary,
                 "circular-cone projection handles oblique axes and the cylinder limit");
        t.expect(unsupportedConeRefusals
                     && unrepresentableConeProjectionRefused,
                 "circular-cone projection refuses ambiguity, invalid profiles, and overflow atomically");
    }

    AcisGraphFixture ellipticConeFixture = circularConeProjectionFixture;
    ellipticConeFixture.data.records[
        static_cast<std::size_t>(unsupportedSurface)] = acisRecord(
            "cone-surface",
            {acisPointer(-1), acisLocation(2.0, 3.0, 4.0),
             acisDirection(0.0, 0.0, 2.0), acisDirection(0.0, 4.0, 0.0),
             acisDouble(0.5), acisDouble(0.6), acisDouble(0.8)});
    const std::vector<std::uint8_t> ellipticConeBytes =
        sab21800FromGraph(ellipticConeFixture.data);
    DRW_SabData parsedEllipticCone;
    const bool ellipticConeParsed = !ellipticConeBytes.empty()
        && drw_parseSab(ellipticConeBytes.data(), ellipticConeBytes.size(),
                        parsedEllipticCone);
    std::vector<DRW_AcisBodyProjection> ellipticConeProjections;
    DRW_AcisRootedProjectionReport ellipticConeReport;
    const bool ellipticConeExtracted = drw_extractAcisBodyWireframes(
        drw_buildAcisModel(parsedEllipticCone), ellipticConeProjections,
        ellipticConeReport);
    const DRW_AcisFace* projectedEllipticConeFace = nullptr;
    if (ellipticConeProjections.size() == 1u) {
        const std::vector<DRW_AcisFace>& faces =
            ellipticConeProjections.front().wireframe.faces;
        const auto found = std::find_if(faces.begin(), faces.end(),
            [unsupportedSurface](const DRW_AcisFace& face) {
                return face.surfaceNodeIndex == unsupportedSurface;
            });
        if (found != faces.end())
            projectedEllipticConeFace = &*found;
    }
    const bool ellipticConeParserFed = ellipticConeParsed
        && ellipticConeExtracted && projectedEllipticConeFace
        && projectedEllipticConeFace->surfaceType == DRW_AcisSurface::Cone
        && projectedEllipticConeFace->ratio == 0.5;
    t.expect(ellipticConeParserFed,
             "SAB 21800 elliptic cone ratio feeds closest-point projection");
    if (projectedEllipticConeFace) {
        const double ellipticPi = std::acos(-1.0);
        const double ellipticNormalLength = std::sqrt(0.73);
        DRW_Coord ellipticConeNormal(91.0, 92.0, 93.0);
        const bool ellipticConeNormalOk =
            drw_evaluateAcisConeFaceNormal(
                *projectedEllipticConeFace, ellipticPi / 2.0, 5.0,
                1e-14, ellipticConeNormal)
            && projectedEllipticConeFace->hasSense
            && projectedEllipticConeFace->senseReversed
            && std::fabs(ellipticConeNormal.x
                         - 0.8 / ellipticNormalLength) < 1e-14
            && std::fabs(ellipticConeNormal.y) < 1e-14
            && std::fabs(ellipticConeNormal.z
                         - 0.3 / ellipticNormalLength) < 1e-14;
        DRW_Coord negativeNappeConeNormal(91.0, 92.0, 93.0);
        const bool negativeNappeConeNormalOk =
            drw_evaluateAcisConeFaceNormal(
                *projectedEllipticConeFace, 0.0, -10.0, 1e-14,
                negativeNappeConeNormal)
            && std::fabs(negativeNappeConeNormal.x) < 1e-14
            && std::fabs(negativeNappeConeNormal.y - 0.8) < 1e-14
            && std::fabs(negativeNappeConeNormal.z + 0.6) < 1e-14;
        DRW_Coord unchangedEllipticConeNormal(91.0, 92.0, 93.0);
        const bool ellipticApexNormalRefused =
            !drw_evaluateAcisConeFaceNormal(
                *projectedEllipticConeFace, 0.0, -4.0 / 0.6, 1e-14,
                unchangedEllipticConeNormal)
            && unchangedEllipticConeNormal.x == 91.0
            && unchangedEllipticConeNormal.y == 92.0
            && unchangedEllipticConeNormal.z == 93.0;
        t.expect(ellipticConeNormalOk && negativeNappeConeNormalOk,
                 "elliptic-cone differential normals cover ratio scaling, reversed faces, and the negative nappe");
        t.expect(ellipticApexNormalRefused,
                 "elliptic-cone face normal refuses its singular apex atomically");

        DRW_Coord ellipticProjection(91.0, 92.0, 93.0);
        const DRW_Coord exactEllipticPoint(2.0, 8.2, 5.6);
        const bool exactEllipticLocusProjection =
            drw_projectPointToAcisConeSurface(
                *projectedEllipticConeFace, exactEllipticPoint, 1e-14,
                ellipticProjection)
            && std::fabs(ellipticProjection.x - exactEllipticPoint.x) < 1e-11
            && std::fabs(ellipticProjection.y - exactEllipticPoint.y) < 1e-11
            && std::fabs(ellipticProjection.z - exactEllipticPoint.z) < 1e-11;

        const DRW_Coord normalOffsetQuery(2.0, 9.8, 4.4);
        const bool ellipticNormalProjection =
            drw_projectPointToAcisConeSurface(
                *projectedEllipticConeFace, normalOffsetQuery, 1e-14,
                ellipticProjection)
            && std::fabs(ellipticProjection.x - exactEllipticPoint.x) < 1e-10
            && std::fabs(ellipticProjection.y - exactEllipticPoint.y) < 1e-10
            && std::fabs(ellipticProjection.z - exactEllipticPoint.z) < 1e-10
            && drw_pointWithinToleranceOfAcisConeSurface(
                *projectedEllipticConeFace, normalOffsetQuery, 1e-14,
                2.00000001)
            && !drw_pointWithinToleranceOfAcisConeSurface(
                *projectedEllipticConeFace, normalOffsetQuery, 1e-14,
                1.99999999);

        DRW_Coord ellipticApex;
        const bool ellipticApexEvaluated = drw_evaluateAcisConeSurface(
            *projectedEllipticConeFace, 0.0, -4.0 / 0.6, 1e-14,
            ellipticApex);
        DRW_Coord ellipticApexProjection(91.0, 92.0, 93.0);
        const bool ellipticApexProjectionOk = ellipticApexEvaluated
            && drw_projectPointToAcisConeSurface(
                *projectedEllipticConeFace, ellipticApex, 1e-14,
                ellipticApexProjection)
            && std::hypot(
                   std::hypot(ellipticApexProjection.x - ellipticApex.x,
                              ellipticApexProjection.y - ellipticApex.y),
                   ellipticApexProjection.z - ellipticApex.z) < 1e-10;

        const DRW_Coord arbitraryQuery(7.3, -9.2, 15.7);
        const bool arbitraryProjection = drw_projectPointToAcisConeSurface(
            *projectedEllipticConeFace, arbitraryQuery, 1e-14,
            ellipticProjection);
        double projectedMajor = ellipticProjection.y - 3.0;
        double projectedMinor = -(ellipticProjection.x - 2.0);
        double projectedAxial = ellipticProjection.z - 4.0;
        const double projectedGeneratorParameter = projectedAxial / 0.8;
        const double projectedRadialScale =
            4.0 + projectedGeneratorParameter * 0.6;
        const double projectedEllipseEquation =
            projectedMajor * projectedMajor
                / (projectedRadialScale * projectedRadialScale)
            + projectedMinor * projectedMinor
                / (0.25 * projectedRadialScale * projectedRadialScale);

        const double coneSlope = 0.8 / 0.6;
        const double queryMajor = arbitraryQuery.y - 3.0;
        const double queryMinor = -(arbitraryQuery.x - 2.0);
        const double queryAxial = arbitraryQuery.z - 4.0 + 4.0 * coneSlope;
        double sampledMinimum = std::numeric_limits<double>::infinity();
        for (unsigned int sample = 0u; sample < 8192u; ++sample) {
            const double angle = 6.28318530717958647692
                * static_cast<double>(sample) / 8192.0;
            const double directionMajor = std::cos(angle);
            const double directionMinor = 0.5 * std::sin(angle);
            const double directionAxial = coneSlope;
            const double denominator = directionMajor * directionMajor
                + directionMinor * directionMinor
                + directionAxial * directionAxial;
            const double numerator = queryMajor * directionMajor
                + queryMinor * directionMinor + queryAxial * directionAxial;
            const double parameter = numerator / denominator;
            const double residualMajor = queryMajor
                - parameter * directionMajor;
            const double residualMinor = queryMinor
                - parameter * directionMinor;
            const double residualAxial = queryAxial
                - parameter * directionAxial;
            sampledMinimum = std::min(
                sampledMinimum,
                std::hypot(std::hypot(residualMajor, residualMinor),
                           residualAxial));
        }
        const double arbitraryProjectionDistance = std::hypot(
            std::hypot(arbitraryQuery.x - ellipticProjection.x,
                       arbitraryQuery.y - ellipticProjection.y),
            arbitraryQuery.z - ellipticProjection.z);
        const bool ellipticGlobalMinimumControl = arbitraryProjection
            && std::fabs(projectedEllipseEquation - 1.0) < 1e-9
            && arbitraryProjectionDistance <= sampledMinimum + 1e-9
            && sampledMinimum - arbitraryProjectionDistance < 1e-3;

        DRW_Coord unchangedAmbiguousEllipticProjection(91.0, 92.0, 93.0);
        const bool ambiguousEllipticProjectionRefused =
            !drw_projectPointToAcisConeSurface(
                *projectedEllipticConeFace, DRW_Coord(2.0, 3.0, 6.0),
                1e-14, unchangedAmbiguousEllipticProjection)
            && unchangedAmbiguousEllipticProjection.x == 91.0
            && unchangedAmbiguousEllipticProjection.y == 92.0
            && unchangedAmbiguousEllipticProjection.z == 93.0
            && drw_pointWithinToleranceOfAcisConeSurface(
                *projectedEllipticConeFace, DRW_Coord(2.0, 3.0, 6.0),
                1e-14, 20.0);

        DRW_AcisFace unsupportedEllipticCylinder =
            *projectedEllipticConeFace;
        unsupportedEllipticCylinder.sineAngle = 0.0;
        unsupportedEllipticCylinder.cosineAngle = 1.0;
        const bool ellipticCylinderProjectionOk =
            drw_projectPointToAcisConeSurface(
                unsupportedEllipticCylinder, DRW_Coord(2.0, 12.0, 9.0),
                1e-14, ellipticProjection)
            && std::fabs(ellipticProjection.x - 2.0) < 1e-10
            && std::fabs(ellipticProjection.y - 7.0) < 1e-10
            && std::fabs(ellipticProjection.z - 9.0) < 1e-10
            && drw_pointWithinToleranceOfAcisConeSurface(
                unsupportedEllipticCylinder, DRW_Coord(2.0, 12.0, 9.0),
                1e-14, 5.00000001)
            && !drw_pointWithinToleranceOfAcisConeSurface(
                unsupportedEllipticCylinder, DRW_Coord(2.0, 12.0, 9.0),
                1e-14, 4.99999999);
        const bool ellipticCylinderAmbiguityRefused =
            !drw_projectPointToAcisConeSurface(
                unsupportedEllipticCylinder, DRW_Coord(2.0, 3.0, 9.0),
                1e-14, unchangedAmbiguousEllipticProjection)
            && unchangedAmbiguousEllipticProjection.x == 91.0
            && unchangedAmbiguousEllipticProjection.y == 92.0
            && unchangedAmbiguousEllipticProjection.z == 93.0
            && drw_pointWithinToleranceOfAcisConeSurface(
                unsupportedEllipticCylinder, DRW_Coord(2.0, 3.0, 9.0),
                1e-14, 2.00000001);

        DRW_AcisFace unresolvableRatioCone = *projectedEllipticConeFace;
        unresolvableRatioCone.ratio = 1e-200;
        const bool unresolvableRatioRefusedAtomically =
            !drw_projectPointToAcisConeSurface(
                unresolvableRatioCone, arbitraryQuery, 1e-14,
                unchangedAmbiguousEllipticProjection)
            && unchangedAmbiguousEllipticProjection.x == 91.0
            && unchangedAmbiguousEllipticProjection.y == 92.0
            && unchangedAmbiguousEllipticProjection.z == 93.0;

        const double testRatios[] = {0.2, 0.5, 1.75, 3.0};
        const DRW_Coord testQueries[] = {
            DRW_Coord(-8.0, 4.0, 2.0), DRW_Coord(7.3, -9.2, 15.7),
            DRW_Coord(3.1, 0.4, -5.0), DRW_Coord(8.3, 5.9, 12.2)};
        bool ellipticConeRatioMatrix = true;
        for (double ratio : testRatios) {
            DRW_AcisFace ratioFace = *projectedEllipticConeFace;
            ratioFace.ratio = ratio;
            for (const DRW_Coord& query : testQueries) {
                DRW_Coord candidateProjection;
                if (!drw_projectPointToAcisConeSurface(
                        ratioFace, query, 1e-14, candidateProjection)) {
                    ellipticConeRatioMatrix = false;
                    continue;
                }

                const double queryMajor = query.y - 3.0;
                const double queryMinor = -(query.x - 2.0);
                const double queryAxial = query.z - 4.0
                    + 4.0 * coneSlope;
                double sampledMinimum = std::numeric_limits<double>::infinity();
                for (unsigned int sample = 0u; sample < 2048u; ++sample) {
                    const double angle = 6.28318530717958647692
                        * static_cast<double>(sample) / 2048.0;
                    const double directionMajor = std::cos(angle);
                    const double directionMinor = ratio * std::sin(angle);
                    const double denominator = directionMajor * directionMajor
                        + directionMinor * directionMinor
                        + coneSlope * coneSlope;
                    const double numerator = queryMajor * directionMajor
                        + queryMinor * directionMinor
                        + queryAxial * coneSlope;
                    const double parameter = numerator / denominator;
                    const double residualMajor = queryMajor
                        - parameter * directionMajor;
                    const double residualMinor = queryMinor
                        - parameter * directionMinor;
                    const double residualAxial = queryAxial
                        - parameter * coneSlope;
                    sampledMinimum = std::min(
                        sampledMinimum,
                        std::hypot(std::hypot(residualMajor, residualMinor),
                                   residualAxial));
                }
                const double resultDistance = std::hypot(
                    std::hypot(query.x - candidateProjection.x,
                               query.y - candidateProjection.y),
                    query.z - candidateProjection.z);
                const double projectedMajor = candidateProjection.y - 3.0;
                const double projectedMinor = -(candidateProjection.x - 2.0);
                const double projectedAxial = candidateProjection.z - 4.0;
                const double generator = projectedAxial / 0.8;
                const double radial = 4.0 + generator * 0.6;
                const double surfaceEquation =
                    projectedMajor * projectedMajor / (radial * radial)
                    + projectedMinor * projectedMinor
                        / (ratio * ratio * radial * radial);
                ellipticConeRatioMatrix = ellipticConeRatioMatrix
                    && std::isfinite(resultDistance)
                    && std::fabs(surfaceEquation - 1.0) < 1e-8
                    && resultDistance <= sampledMinimum + 1e-8
                    && sampledMinimum - resultDistance < 2e-3;
            }
        }

        DRW_AcisFace obliqueEllipticCone = *projectedEllipticConeFace;
        obliqueEllipticCone.p1 = DRW_Coord(0.0, 3.0, 3.0);
        obliqueEllipticCone.p2 = DRW_Coord(2.0, 0.0, 0.0);
        DRW_Coord obliqueEllipticPoint;
        const bool obliqueEllipticPointEvaluated =
            drw_evaluateAcisConeSurface(
                obliqueEllipticCone, 0.37, -1.2, 1e-14,
                obliqueEllipticPoint);
        DRW_Coord obliqueEllipticProjection(91.0, 92.0, 93.0);
        const bool obliqueEllipticProjectionOk =
            obliqueEllipticPointEvaluated
            && drw_projectPointToAcisConeSurface(
                obliqueEllipticCone, obliqueEllipticPoint, 1e-14,
                obliqueEllipticProjection)
            && std::hypot(
                   std::hypot(obliqueEllipticProjection.x
                                  - obliqueEllipticPoint.x,
                              obliqueEllipticProjection.y
                                  - obliqueEllipticPoint.y),
                   obliqueEllipticProjection.z
                       - obliqueEllipticPoint.z) < 1e-9;

        t.expect(exactEllipticLocusProjection && ellipticNormalProjection,
                 "elliptic-cone projection handles exact and normal-offset points");
        t.expect(ellipticApexProjectionOk,
                 "elliptic-cone projection returns its unique apex");
        t.expect(ellipticGlobalMinimumControl,
                 "elliptic-cone projection matches an independent angular minimum scan");
        t.expect(ambiguousEllipticProjectionRefused,
                 "elliptic-cone projection refuses symmetric non-unique points but retains distance");
        t.expect(ellipticCylinderProjectionOk
                     && ellipticCylinderAmbiguityRefused,
                 "elliptic-cylinder limit projects as an ellipse with atomic ambiguity refusal");
        t.expect(unresolvableRatioRefusedAtomically,
                 "elliptic-cone projection refuses underflowed directions atomically");
        t.expect(ellipticConeRatioMatrix,
                 "elliptic-cone projections across ratios match independent angular scans");
        t.expect(obliqueEllipticProjectionOk,
                 "elliptic-cone projection handles an oblique non-unit frame");
    }

}

struct AcisRootedBodyProjectionBaseState {
    SyntheticAcisBody first;
    SyntheticAcisBody second;
    DRW_AcisModel model;
    std::vector<DRW_AcisBodyProjection> projections;
    DRW_AcisRootedProjectionReport report;
    std::array<double, 12> expectedTransformComponents {{
        11.0, 22.0, 33.0, 44.0, 55.0, 66.0,
        77.0, 88.0, 99.0, 111.0, 122.0, 133.0
    }};
};

AcisRootedBodyProjectionBaseState makeAcisRootedBodyProjectionBase() {
    AcisRootedBodyProjectionBaseState state;
    AcisGraphFixture fixture;
    state.first = addSyntheticAcisBody(fixture, 1.25);
    state.second = addSyntheticAcisBody(fixture, 101.25);
    fixture.addNode("vertex", 3u);
    fixture.addNode("edge", 5u);
    fixture.addNode("face", 6u);
    state.model = drw_buildAcisModel(fixture.data);
    return state;
}

bool testAcisRootedBodyProjectionBase(TestContext& t,
                                      AcisRootedBodyProjectionBaseState& base) {
    const SyntheticAcisBody& first = base.first;
    const SyntheticAcisBody& second = base.second;
    const DRW_AcisModel& model = base.model;
    std::vector<DRW_AcisBodyProjection>& projections = base.projections;
    DRW_AcisRootedProjectionReport& report = base.report;
    const auto& expectedTransformComponents = base.expectedTransformComponents;
    t.expect(drw_extractAcisBodyWireframes(model, projections, report)
                 && report.failure == DRW_AcisProjectionFailure::NoFailure
                 && report.bodyCount == 2u
                 && report.multiplyRootedNodeCount == 0u
                 && report.verticesOutsideBodyRoots == 1u
                 && report.edgesOutsideBodyRoots == 1u
                 && report.facesOutsideBodyRoots == 1u
                 && projections.size() == 2u,
             "ACIS rooted projection isolates two bodies and counts outside nodes");
    if (projections.size() != 2u)
        return false;

    const DRW_AcisBodyProjection& firstProjection = projections[0];
    const DRW_AcisBodyProjection& secondProjection = projections[1];
    DRW_AcisModel nullCoedgeEdge = model;
    setModelPointer(nullCoedgeEdge, first.coedge, 4u, -1);
    std::vector<DRW_AcisBodyProjection> nullCoedgeEdgeProjections;
    DRW_AcisRootedProjectionReport nullCoedgeEdgeReport;
    t.expect(drw_extractAcisBodyWireframes(
                 nullCoedgeEdge, nullCoedgeEdgeProjections,
                 nullCoedgeEdgeReport)
                 && nullCoedgeEdgeProjections.size() == 2u
                 && !nullCoedgeEdgeProjections.front().wireframe.faces.empty()
                 && !nullCoedgeEdgeProjections.front().wireframe.faces.front()
                         .loops.empty()
                 && nullCoedgeEdgeProjections.front().wireframe.faces.front()
                         .loops.front().coedgeNodeIndices
                    == std::vector<int>{first.coedge}
                 && nullCoedgeEdgeProjections.front().wireframe.faces.front()
                         .loops.front().coedgeEdgeNodeIndices
                    == std::vector<int>{-1}
                 && drw_acisProjectionCoverage(
                        nullCoedgeEdgeProjections.front())
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
             "ACIS face-loop edge incidence preserves a null coedge edge slot");
    DRW_AcisModel nullCoedgeLoop = model;
    setModelPointer(nullCoedgeLoop, first.coedge, 5u, -1);
    std::vector<DRW_AcisBodyProjection> nullCoedgeLoopProjections;
    DRW_AcisRootedProjectionReport nullCoedgeLoopReport;
    t.expect(drw_extractAcisBodyWireframes(
                 nullCoedgeLoop, nullCoedgeLoopProjections,
                 nullCoedgeLoopReport)
                 && nullCoedgeLoopProjections.size() == 2u
                 && !nullCoedgeLoopProjections.front().wireframe.faces.empty()
                 && !nullCoedgeLoopProjections.front().wireframe.faces.front()
                         .loops.empty()
                 && nullCoedgeLoopProjections.front().wireframe.faces.front()
                         .loops.front().coedgeLoopNodeIndices
                    == std::vector<int>{-1}
                 && drw_acisProjectionCoverage(
                        nullCoedgeLoopProjections.front())
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
             "ACIS face-loop projection exposes a missing coedge owning-loop link");
    t.expect(firstProjection.bodyNodeIndex == first.body
                 && secondProjection.bodyNodeIndex == second.body
                 && firstProjection.bodyGraphProjected
                 && secondProjection.bodyGraphProjected
                 && firstProjection.hasLumpChainObservation
                 && firstProjection.lumpChainNullTerminated
                 && firstProjection.lumpNodeIndices
                    == std::vector<int>{first.lump}
                 && firstProjection.lumpChainMatchesUseIndex
                 && firstProjection.wireframe.vertices.size() == 2u
                 && firstProjection.wireframe.edges.size() == 1u
                 && firstProjection.wireframe.faces.size() == 1u
                 && acisCoordNear(firstProjection.wireframe.vertices[0].point,
                                  1.25, 2.0, 3.0)
                 && acisCoordNear(secondProjection.wireframe.vertices[0].point,
                                  101.25, 2.0, 3.0),
             "ACIS rooted projections retain independent source identities and raw coordinates");
    t.expect(firstProjection.wireframe.edges.size() == 1u
                 && firstProjection.wireframe.edges.front().nodeIndex
                        == first.edge
                 && firstProjection.wireframe.edges.front()
                        .startVertexNodeIndex == first.vertex0
                 && firstProjection.wireframe.edges.front()
                        .endVertexNodeIndex == first.vertex1
                 && firstProjection.wireframe.edges.front().coedgeNodeIndex
                        == first.coedge
                 && firstProjection.wireframe.edges.front()
                        .hasReciprocalCoedgeLink,
             "ACIS rooted edge projection retains exact endpoint and reciprocal edge/coedge identities");
    DRW_AcisModel nullEdgeCoedge = model;
    setModelPointer(nullEdgeCoedge, first.edge, 3u, -1);
    std::vector<DRW_AcisBodyProjection> nullEdgeCoedgeProjections;
    DRW_AcisRootedProjectionReport nullEdgeCoedgeReport;
    t.expect(drw_extractAcisBodyWireframes(
                 nullEdgeCoedge, nullEdgeCoedgeProjections,
                 nullEdgeCoedgeReport)
                 && nullEdgeCoedgeProjections.size() == 2u
                 && !nullEdgeCoedgeProjections.front().wireframe.edges.empty()
                 && nullEdgeCoedgeProjections.front().wireframe.edges.front()
                         .coedgeNodeIndex == -1
                 && drw_acisProjectionCoverage(
                        nullEdgeCoedgeProjections.front())
                    == DRW_AcisProjectionCoverage::ProjectedSubsetWithKnownGaps,
             "ACIS rooted edge projection retains a null coedge pointer target as a known gap");
    t.expect(firstProjection.bodyTransformNodeIndex == first.transform
                 && firstProjection.report.bodyRootSelected
                 && firstProjection.report.bodyTransformPresent
                 && firstProjection.transform.sourceNodeIndex == first.transform
                 && firstProjection.transform.pointerResolved
                 && firstProjection.transform.state
                        == DRW_AcisTransformState::ParsedUnapplied
                 && firstProjection.transform.rawLiteralPresent
                 && firstProjection.transform.rawLiteral
                        == "11 22 33 44 55 66 77 88 99 111 122 133"
                 && firstProjection.transform.rawLiteralTokenIndex == 1u
                 && firstProjection.transform.rawTokens.size() == 5u
                 && firstProjection.transform.rawTokens[2].ival == 7
                 && std::fabs(
                        firstProjection.transform.rawTokens[3].dval - 0.25)
                        < 1e-9
                 && firstProjection.transform.rawTokens[4].sval
                        == "vendor-hint"
                 && firstProjection.transform.candidateComponentsPresent
                 && firstProjection.transform.candidateComponents
                        == expectedTransformComponents
                 && !firstProjection.report.bodyTransformsApplied
                 && !firstProjection.report.sourceUnitScaleApplied
                 && !firstProjection.report.brepValidityChecked
                 && firstProjection.report.coordinateSpace
                        == DRW_AcisCoordinateSpace::RawRecordValues,
             "ACIS rooted projection reports transform presence without applying placement or units");
    t.expect(firstProjection.coedgeNextCycleCount == 1u
                 && firstProjection.coedgePartnerCycleCount == 1u
                 && firstProjection.nextListCycleCount == 0u,
             "ACIS rooted projection reports but preserves coedge cycles");
    return true;
}



bool setProjectionGraphLinkTarget(
        DRW_AcisBodyProjection& projection, int sourceNodeIndex,
        std::size_t pointerOrdinal, int targetNodeIndex) {
    for (DRW_AcisBodyGraphLink& link : projection.graphLinks) {
        if (link.sourceNodeIndex == sourceNodeIndex
            && link.pointerOrdinal == pointerOrdinal) {
            link.targetNodeIndex = targetNodeIndex;
            return true;
        }
    }
    return false;
}

struct AcisRootedProjectionCoverageState {
    bool projectionReady {false};
    DRW_AcisBodyProjection noProjection;
    DRW_AcisBodyProjection gapFreeSubset;
};

AcisRootedProjectionCoverageState makeAcisRootedProjectionCoverageState(
        TestContext& t) {
    AcisRootedProjectionCoverageState state;
    AcisGraphFixture sourceLinkFixture;
    const SyntheticAcisBody sourceLinkBody =
        addSyntheticAcisBody(sourceLinkFixture, 1.25);
    const int sourceLinkCurve = sourceLinkFixture.addNode(
        "straight-curve", 1u,
        {acisLocation(1.25, 2.0, 3.0), acisDirection(4.0, 3.0, 3.0)});
    sourceLinkFixture.link(sourceLinkBody.edge, 4u, sourceLinkCurve);
    const DRW_AcisModel sourceLinkModel =
        drw_buildAcisModel(sourceLinkFixture.data);
    std::vector<DRW_AcisBodyProjection> sourceLinkProjections;
    DRW_AcisRootedProjectionReport sourceLinkReport;
    const bool sourceLinkProjectionReady = drw_extractAcisBodyWireframes(
        sourceLinkModel, sourceLinkProjections, sourceLinkReport)
        && sourceLinkReport.failure == DRW_AcisProjectionFailure::NoFailure
        && sourceLinkProjections.size() == 1u;
    t.expect(sourceLinkProjectionReady,
             "ACIS coverage positive control retains graph-linked analytic geometry");
    DRW_AcisBodyProjection gapFreeSubset = sourceLinkProjectionReady
        ? sourceLinkProjections.front() : DRW_AcisBodyProjection();
    gapFreeSubset.report.edgesWithoutCurveFlag = 0u;
    for (DRW_AcisFace& face : gapFreeSubset.wireframe.faces) {
        for (DRW_AcisFaceLoop& loop : face.loops) {
            for (std::size_t index = 0u;
                 index < loop.coedgeNodeIndices.size(); ++index) {
                loop.coedgeEdgeStartVertexNodeIndices[index] =
                    sourceLinkBody.vertex0;
                loop.coedgeEdgeEndVertexNodeIndices[index] =
                    sourceLinkBody.vertex0;
                loop.coedgeOrientedStartVertexNodeIndices[index] =
                    sourceLinkBody.vertex0;
                loop.coedgeOrientedEndVertexNodeIndices[index] =
                    sourceLinkBody.vertex0;
            }
            loop.hasCoedgeEndpointChainObservation =
                !loop.coedgeNodeIndices.empty()
                && (loop.coedgeRingClosed || loop.coedgeRingOpen)
                && loop.coedgeLinksReciprocal;
            loop.coedgeEndpointChainContinuous =
                loop.hasCoedgeEndpointChainObservation;
            loop.coedgeEndpointDiscontinuityCount = 0u;
            loop.firstCoedgeEndpointDiscontinuityNodeIndex = -1;
        }
    }
    gapFreeSubset.hasLumpChainObservation = true;
    gapFreeSubset.lumpChainNullTerminated = true;
    gapFreeSubset.lumpChainCycleDetected = false;
    gapFreeSubset.firstRepeatedLumpChainNodeIndex = -1;
    gapFreeSubset.lumpChainUnclassifiedLinkCount = 0u;
    gapFreeSubset.firstUnclassifiedLumpLinkSourceNodeIndex = -1;
    gapFreeSubset.hasLumpUseIndexObservation = true;
    gapFreeSubset.lumpUseIndexCoversParsedLumps = true;
    gapFreeSubset.lumpUseIndexUnclassifiedLumpCount = 0u;
    gapFreeSubset.firstUnclassifiedLumpOwnerNodeIndex = -1;
    gapFreeSubset.lumpChainMatchesUseIndex = true;
    for (DRW_AcisShell& shell : gapFreeSubset.wireframe.shells) {
        // The fixture intentionally includes an unrelated face without a
        // shell owner. Normalize that external-model census state here so the
        // isolated coverage mutations start from a coherent positive shell.
        shell.faceUseIndexCoversParsedFaces = true;
        shell.faceUseIndexUnclassifiedFaceCount = 0u;
        shell.firstUnclassifiedFaceOwnerNodeIndex = -1;
        shell.faceChainMatchesUseIndex = true;
    }
    for (DRW_AcisLump& lump : gapFreeSubset.wireframe.lumps) {
        lump.shellUseIndexCoversParsedShells = true;
        lump.shellUseIndexUnclassifiedShellCount = 0u;
        lump.firstUnclassifiedShellOwnerNodeIndex = -1;
        lump.shellChainMatchesUseIndex = true;
    }
    state.projectionReady = sourceLinkProjectionReady;
    state.gapFreeSubset = std::move(gapFreeSubset);
    return state;
}
}
