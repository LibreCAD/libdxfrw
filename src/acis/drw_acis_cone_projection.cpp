/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2026 LibreCAD (librecad.org)                                **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#include "drw_acis_detail.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

using drw_detail::isFinite;
using drw_detail::finiteProductQuotient3;
using drw_detail::projectPointToAcisEllipseCurveImpl;
using drw_detail::ScaledAcisProduct;
using drw_detail::scaledAcisProduct5;
using drw_detail::finiteScaledAcisSum6;
using drw_detail::acisConeSurfaceFrame;

namespace {

struct AcisConeMeridianProjection {
    double radial = 0.0;
    double axial = 0.0;
    double distance = 0.0;
    bool valid = false;
};

bool acisCircularConeMeridianCandidate(
    double branch, double radialQuery, double axialQuery,
    double scaledRadius, double sineAngle, double cosineAngle,
    AcisConeMeridianProjection& candidate) noexcept {
    const double branchSine = branch * sineAngle;
    const double baseRadial = branch * scaledRadius;
    const double denominator = branchSine * branchSine
        + cosineAngle * cosineAngle;
    if (!std::isfinite(denominator) || denominator == 0.0)
        return false;
    const double numerator = (radialQuery - baseRadial) * branchSine
        + axialQuery * cosineAngle;
    if (!std::isfinite(numerator))
        return false;
    double parameter = numerator / denominator;
    if (!std::isfinite(parameter))
        return false;

    double radial = branch * (scaledRadius + sineAngle * parameter);
    if (!std::isfinite(radial))
        return false;
    if (radial < 0.0) {
        if (sineAngle == 0.0)
            return false;
        parameter = -scaledRadius / sineAngle;
        if (!std::isfinite(parameter))
            return false;
        radial = 0.0;
    }
    const double axial = cosineAngle * parameter;
    if (!std::isfinite(axial))
        return false;
    const double radialResidual = radialQuery - radial;
    const double axialResidual = axialQuery - axial;
    if (!std::isfinite(radialResidual) || !std::isfinite(axialResidual))
        return false;
    const double distance = std::hypot(radialResidual, axialResidual);
    if (!std::isfinite(distance))
        return false;

    candidate.radial = radial;
    candidate.axial = axial;
    candidate.distance = distance;
    candidate.valid = true;
    return true;
}

bool acisCircularConeClosestPoint(
    const DRW_AcisFace& face, const DRW_Coord& point,
    double frameTolerance, DRW_Coord* projectedPoint,
    bool& projectionUnique, double& distanceScale,
    double& normalizedDistance) noexcept {
    if (!isFinite(point) || !std::isfinite(frameTolerance)
        || frameTolerance < 0.0 || face.ratio != 1.0)
        return false;

    DRW_Coord unitAxis;
    DRW_Coord unitMajor;
    DRW_Coord unitMinor;
    DRW_Coord scaledProjectedMajor;
    double majorScale = 0.0;
    double projectedMajorLength = 0.0;
    if (!acisConeSurfaceFrame(face, frameTolerance, unitAxis, unitMajor,
                              unitMinor, scaledProjectedMajor, majorScale,
                              projectedMajorLength))
        return false;

    double radius = 0.0;
    if (!finiteProductQuotient3(majorScale, projectedMajorLength, 1.0,
                                1.0, 1.0, radius)
        || radius <= 0.0)
        return false;
    distanceScale = std::max(
        radius,
        std::max(
            std::max(std::fabs(point.x),
                     std::max(std::fabs(point.y), std::fabs(point.z))),
            std::max(std::fabs(face.p0.x),
                     std::max(std::fabs(face.p0.y),
                              std::fabs(face.p0.z)))));
    if (distanceScale == 0.0 || !std::isfinite(distanceScale))
        return false;
    const double scaledRadius = radius / distanceScale;
    if (!std::isfinite(scaledRadius) || scaledRadius == 0.0)
        return false;

    const DRW_Coord delta(point.x - face.p0.x,
                          point.y - face.p0.y,
                          point.z - face.p0.z);
    const DRW_Coord scaledDelta = isFinite(delta)
        ? DRW_Coord(delta.x / distanceScale, delta.y / distanceScale,
                    delta.z / distanceScale)
        : DRW_Coord(point.x / distanceScale - face.p0.x / distanceScale,
                    point.y / distanceScale - face.p0.y / distanceScale,
                    point.z / distanceScale - face.p0.z / distanceScale);
    if (!isFinite(scaledDelta))
        return false;

    const double localMajor = scaledDelta.x * unitMajor.x
        + scaledDelta.y * unitMajor.y + scaledDelta.z * unitMajor.z;
    const double localMinor = scaledDelta.x * unitMinor.x
        + scaledDelta.y * unitMinor.y + scaledDelta.z * unitMinor.z;
    const double localAxial = scaledDelta.x * unitAxis.x
        + scaledDelta.y * unitAxis.y + scaledDelta.z * unitAxis.z;
    if (!std::isfinite(localMajor) || !std::isfinite(localMinor)
        || !std::isfinite(localAxial))
        return false;
    const double radialQuery = std::hypot(localMajor, localMinor);
    if (!std::isfinite(radialQuery))
        return false;

    AcisConeMeridianProjection candidates[2];
    acisCircularConeMeridianCandidate(
        1.0, radialQuery, localAxial, scaledRadius, face.sineAngle,
        face.cosineAngle, candidates[0]);
    acisCircularConeMeridianCandidate(
        -1.0, radialQuery, localAxial, scaledRadius, face.sineAngle,
        face.cosineAngle, candidates[1]);
    if (!candidates[0].valid && !candidates[1].valid)
        return false;

    if (radialQuery == 0.0 && face.sineAngle != 0.0) {
        const double apexParameter = -scaledRadius / face.sineAngle;
        const double apexAxial = face.cosineAngle * apexParameter;
        const double apexResidual = std::fabs(localAxial - apexAxial);
        const double apexScale = std::max(
            1.0, std::max(std::fabs(localAxial), std::fabs(apexAxial)));
        const double apexRoundoff = 16.0
            * std::numeric_limits<double>::epsilon() * apexScale;
        if (std::isfinite(apexParameter) && std::isfinite(apexAxial)
            && apexResidual <= apexRoundoff) {
            candidates[0].radial = 0.0;
            candidates[0].axial = apexAxial;
            candidates[0].distance = apexResidual;
            candidates[0].valid = true;
            candidates[1] = candidates[0];
        }
    }

    std::size_t selected = candidates[0].valid ? 0u : 1u;
    projectionUnique = true;
    if (candidates[0].valid && candidates[1].valid) {
        const double distanceDifference = std::fabs(
            candidates[0].distance - candidates[1].distance);
        const double comparisonScale = std::max(
            1.0, std::max(candidates[0].distance,
                          candidates[1].distance));
        const double tieBound = 128.0
            * std::numeric_limits<double>::epsilon() * comparisonScale;
        if (distanceDifference <= tieBound) {
            const bool sameMeridianPoint =
                candidates[0].radial == candidates[1].radial
                && candidates[0].axial == candidates[1].axial;
            projectionUnique = sameMeridianPoint;
        } else {
            selected = candidates[1].distance < candidates[0].distance
                ? 1u : 0u;
        }
    }

    AcisConeMeridianProjection closest = candidates[selected];
    if (radialQuery == 0.0 && closest.radial != 0.0) {
        projectionUnique = false;
        if (face.sineAngle != 0.0) {
            const double apexParameter = -scaledRadius / face.sineAngle;
            const double apexAxial = face.cosineAngle * apexParameter;
            const double apexResidual = std::fabs(localAxial - apexAxial);
            const double apexScale = std::max(
                1.0, std::max(std::fabs(localAxial),
                               std::fabs(apexAxial)));
            const double apexRoundoff = 16.0
                * std::numeric_limits<double>::epsilon() * apexScale;
            if (std::isfinite(apexParameter) && std::isfinite(apexAxial)
                && apexResidual <= apexRoundoff) {
                closest.radial = 0.0;
                closest.axial = apexAxial;
                closest.distance = apexResidual;
                projectionUnique = true;
            }
        }
    }
    normalizedDistance = closest.distance;
    if (!projectedPoint || !projectionUnique)
        return true;

    DRW_Coord radialDirection;
    if (closest.radial != 0.0) {
        if (radialQuery == 0.0)
            return false;
        const double majorFraction = localMajor / radialQuery;
        const double minorFraction = localMinor / radialQuery;
        radialDirection = DRW_Coord(
            majorFraction * unitMajor.x + minorFraction * unitMinor.x,
            majorFraction * unitMajor.y + minorFraction * unitMinor.y,
            majorFraction * unitMajor.z + minorFraction * unitMinor.z);
        if (!isFinite(radialDirection))
            return false;
    }

    const double origin[3] = {face.p0.x, face.p0.y, face.p0.z};
    const double axis[3] = {unitAxis.x, unitAxis.y, unitAxis.z};
    const double radial[3] = {
        radialDirection.x, radialDirection.y, radialDirection.z};
    double coordinates[3] = {0.0, 0.0, 0.0};
    for (std::size_t coordinate = 0u; coordinate < 3u; ++coordinate) {
        std::array<ScaledAcisProduct, 6> terms;
        if (!scaledAcisProduct5(origin[coordinate], 1.0, 1.0, 1.0, 1.0,
                                terms[0])
            || !scaledAcisProduct5(distanceScale, closest.axial,
                                   axis[coordinate], 1.0, 1.0, terms[1])
            || !scaledAcisProduct5(distanceScale, closest.radial,
                                   radial[coordinate], 1.0, 1.0, terms[2])
            || !finiteScaledAcisSum6(terms, coordinates[coordinate]))
            return false;
    }

    const DRW_Coord candidatePoint(coordinates[0], coordinates[1],
                                   coordinates[2]);
    if (!isFinite(candidatePoint))
        return false;
    *projectedPoint = candidatePoint;
    return true;
}

struct AcisPolynomialRootSet {
    double values[4] = {0.0, 0.0, 0.0, 0.0};
    std::size_t count = 0u;
    bool identicallyZero = false;
};

double acisPolynomialValue(const double* coefficients, std::size_t degree,
                           double x) noexcept {
    double value = coefficients[degree];
    while (degree != 0u)
        value = value * x + coefficients[--degree];
    return value;
}

double acisPolynomialMagnitudeBound(const double* coefficients,
                                    std::size_t degree,
                                    double x) noexcept {
    const double absoluteX = std::fabs(x);
    double value = std::fabs(coefficients[degree]);
    while (degree != 0u)
        value = value * absoluteX + std::fabs(coefficients[--degree]);
    return value;
}

void acisAppendPolynomialRoot(AcisPolynomialRootSet& roots,
                              double value) noexcept {
    if (!std::isfinite(value) || value < -1.0 || value > 1.0)
        return;
    const double duplicateBound = 64.0
        * std::numeric_limits<double>::epsilon()
        * std::max(1.0, std::fabs(value));
    for (std::size_t index = 0u; index < roots.count; ++index) {
        if (std::fabs(roots.values[index] - value) <= duplicateBound)
            return;
    }
    if (roots.count < 4u)
        roots.values[roots.count++] = value;
}

bool acisPolynomialRootsInUnitInterval(
    const std::array<double, 5>& input, std::size_t inputDegree,
    AcisPolynomialRootSet& roots) noexcept {
    roots = AcisPolynomialRootSet();
    if (inputDegree > 4u)
        return false;

    double coefficients[5] = {0.0, 0.0, 0.0, 0.0, 0.0};
    double coefficientScale = 0.0;
    for (std::size_t index = 0u; index <= inputDegree; ++index) {
        if (!std::isfinite(input[index]))
            return false;
        coefficientScale = std::max(coefficientScale,
                                    std::fabs(input[index]));
    }
    if (coefficientScale == 0.0) {
        roots.identicallyZero = true;
        return true;
    }
    for (std::size_t index = 0u; index <= inputDegree; ++index)
        coefficients[index] = input[index] / coefficientScale;

    std::size_t degree = inputDegree;
    while (degree != 0u && coefficients[degree] == 0.0)
        --degree;
    if (degree == 0u)
        return true;

    if (degree == 1u) {
        const double root = -coefficients[0] / coefficients[1];
        if (root >= -1.0 && root <= 1.0)
            acisAppendPolynomialRoot(roots, root);
        return true;
    }

    std::array<double, 5> derivative = {{0.0, 0.0, 0.0, 0.0, 0.0}};
    for (std::size_t index = 1u; index <= degree; ++index)
        derivative[index - 1u] = static_cast<double>(index)
            * coefficients[index];
    AcisPolynomialRootSet criticalPoints;
    if (!acisPolynomialRootsInUnitInterval(derivative, degree - 1u,
                                           criticalPoints))
        return false;

    double boundaries[6] = {-1.0, 0.0, 0.0, 0.0, 0.0, 1.0};
    std::size_t boundaryCount = 1u;
    for (std::size_t index = 0u; index < criticalPoints.count; ++index) {
        const double critical = criticalPoints.values[index];
        if (critical > -1.0 && critical < 1.0)
            boundaries[boundaryCount++] = critical;
    }
    boundaries[boundaryCount++] = 1.0;
    // The polynomial degree is at most four, so this list has at most five
    // entries. Keep the bounded insertion sort explicit: GCC 13's optimized
    // std::sort emits a false-positive array-bounds warning for this small
    // fixed array under -Werror.
    for (std::size_t index = 1u; index < boundaryCount; ++index) {
        const double value = boundaries[index];
        std::size_t insertion = index;
        while (insertion > 0u && boundaries[insertion - 1u] > value) {
            boundaries[insertion] = boundaries[insertion - 1u];
            --insertion;
        }
        boundaries[insertion] = value;
    }

    const double zeroTolerance = 128.0
        * std::numeric_limits<double>::epsilon();
    for (std::size_t index = 0u; index < boundaryCount; ++index) {
        const double value = acisPolynomialValue(
            coefficients, degree, boundaries[index]);
        const double bound = acisPolynomialMagnitudeBound(
            coefficients, degree, boundaries[index]);
        if (!std::isfinite(value) || !std::isfinite(bound))
            return false;
        if (std::fabs(value) <= zeroTolerance * bound)
            acisAppendPolynomialRoot(roots, boundaries[index]);
    }

    for (std::size_t interval = 1u; interval < boundaryCount; ++interval) {
        double low = boundaries[interval - 1u];
        double high = boundaries[interval];
        double lowValue = acisPolynomialValue(coefficients, degree, low);
        double highValue = acisPolynomialValue(coefficients, degree, high);
        if (lowValue == 0.0 || highValue == 0.0
            || std::signbit(lowValue) == std::signbit(highValue))
            continue;
        for (unsigned int iteration = 0u; iteration < 128u; ++iteration) {
            const double middle = low + (high - low) * 0.5;
            if (middle == low || middle == high)
                break;
            const double middleValue = acisPolynomialValue(
                coefficients, degree, middle);
            if (middleValue == 0.0) {
                low = middle;
                high = middle;
                break;
            }
            if (std::signbit(lowValue) != std::signbit(middleValue)) {
                high = middle;
                highValue = middleValue;
            } else {
                low = middle;
                lowValue = middleValue;
            }
        }
        (void)highValue;
        acisAppendPolynomialRoot(roots, low + (high - low) * 0.5);
    }

    std::sort(roots.values, roots.values + roots.count);
    return true;
}

struct AcisEllipticConeCandidate {
    double localMajor = 0.0;
    double localMinor = 0.0;
    double localAxial = 0.0;
    double distance = 0.0;
    bool valid = false;
};

bool acisEllipticConeClosestPoint(
    const DRW_AcisFace& face, const DRW_Coord& point,
    double frameTolerance, DRW_Coord* projectedPoint,
    bool& projectionUnique, double& distanceScale,
    double& normalizedDistance) noexcept {
    if (!isFinite(point) || !std::isfinite(frameTolerance)
        || frameTolerance < 0.0 || face.ratio == 1.0
        || face.sineAngle == 0.0)
        return false;

    DRW_Coord unitAxis;
    DRW_Coord unitMajor;
    DRW_Coord unitMinor;
    DRW_Coord scaledProjectedMajor;
    double majorScale = 0.0;
    double projectedMajorLength = 0.0;
    if (!acisConeSurfaceFrame(face, frameTolerance, unitAxis, unitMajor,
                              unitMinor, scaledProjectedMajor, majorScale,
                              projectedMajorLength))
        return false;

    double radius = 0.0;
    if (!finiteProductQuotient3(majorScale, projectedMajorLength, 1.0,
                                1.0, 1.0, radius)
        || radius <= 0.0)
        return false;

    const double coordinateScale = std::max(
        std::max(std::fabs(point.x),
                 std::max(std::fabs(point.y), std::fabs(point.z))),
        std::max(
            std::max(std::fabs(face.p0.x),
                     std::max(std::fabs(face.p0.y),
                              std::fabs(face.p0.z))), radius));
    if (coordinateScale == 0.0 || !std::isfinite(coordinateScale))
        return false;

    const DRW_Coord delta(point.x - face.p0.x,
                          point.y - face.p0.y,
                          point.z - face.p0.z);
    const DRW_Coord scaledDelta = isFinite(delta)
        ? DRW_Coord(delta.x / coordinateScale,
                    delta.y / coordinateScale,
                    delta.z / coordinateScale)
        : DRW_Coord(point.x / coordinateScale - face.p0.x / coordinateScale,
                    point.y / coordinateScale - face.p0.y / coordinateScale,
                    point.z / coordinateScale - face.p0.z / coordinateScale);
    if (!isFinite(scaledDelta))
        return false;

    const double localMajor = scaledDelta.x * unitMajor.x
        + scaledDelta.y * unitMajor.y + scaledDelta.z * unitMajor.z;
    const double localMinor = scaledDelta.x * unitMinor.x
        + scaledDelta.y * unitMinor.y + scaledDelta.z * unitMinor.z;
    const double localAxial = scaledDelta.x * unitAxis.x
        + scaledDelta.y * unitAxis.y + scaledDelta.z * unitAxis.z;
    const double scaledRadius = radius / coordinateScale;
    const double coneSlope = face.cosineAngle / face.sineAngle;
    if (!std::isfinite(localMajor) || !std::isfinite(localMinor)
        || !std::isfinite(localAxial) || scaledRadius == 0.0
        || !std::isfinite(coneSlope))
        return false;

    const double apexAxial = scaledRadius * coneSlope;
    if (!std::isfinite(apexAxial))
        return false;
    const double relativeMajor = localMajor;
    const double relativeMinor = localMinor;
    const double relativeAxial = localAxial + apexAxial;
    const double geometryScale = std::max(
        scaledRadius,
        std::max(std::fabs(relativeMajor),
                 std::max(std::fabs(relativeMinor),
                          std::fabs(relativeAxial))));
    if (geometryScale == 0.0 || !std::isfinite(geometryScale))
        return false;

    const double queryMajor = relativeMajor / geometryScale;
    const double queryMinor = relativeMinor / geometryScale;
    const double queryAxial = relativeAxial / geometryScale;
    const double normalizedRadius = scaledRadius / geometryScale;
    const double directionScale = std::max(
        1.0, std::max(face.ratio, std::fabs(coneSlope)));
    const double majorDirection = 1.0 / directionScale;
    const double minorDirection = face.ratio / directionScale;
    const double axialDirection = coneSlope / directionScale;
    if (!std::isfinite(queryMajor) || !std::isfinite(queryMinor)
        || !std::isfinite(queryAxial) || normalizedRadius == 0.0
        || majorDirection == 0.0 || minorDirection == 0.0
        || axialDirection == 0.0)
        return false;

    if (queryMajor == 0.0 && queryMinor == 0.0 && queryAxial == 0.0) {
        projectionUnique = true;
        distanceScale = coordinateScale;
        normalizedDistance = 0.0;
        if (projectedPoint) {
            const double origin[3] = {face.p0.x, face.p0.y, face.p0.z};
            const double axis[3] = {unitAxis.x, unitAxis.y, unitAxis.z};
            double coordinates[3] = {0.0, 0.0, 0.0};
            for (std::size_t coordinate = 0u; coordinate < 3u;
                 ++coordinate) {
                std::array<ScaledAcisProduct, 6> terms;
                if (!scaledAcisProduct5(
                        coordinateScale, geometryScale, normalizedRadius,
                        coneSlope, -axis[coordinate], terms[0])
                    || !scaledAcisProduct5(origin[coordinate], 1.0, 1.0,
                                           1.0, 1.0, terms[1])
                    || !finiteScaledAcisSum6(terms,
                                             coordinates[coordinate]))
                    return false;
            }
            const DRW_Coord candidate(coordinates[0], coordinates[1],
                                      coordinates[2]);
            if (!isFinite(candidate))
                return false;
            *projectedPoint = candidate;
        }
        return true;
    }

    const double majorSquared = majorDirection * majorDirection;
    const double minorSquared = minorDirection * minorDirection;
    const double axialSquared = axialDirection * axialDirection;
    const double denominatorConstant = majorSquared + axialSquared;
    const double denominatorQuadratic = 2.0
        * (axialSquared + 2.0 * minorSquared - majorSquared);
    if (majorSquared == 0.0 || minorSquared == 0.0 || axialSquared == 0.0
        || denominatorConstant == 0.0
        || !std::isfinite(denominatorConstant)
        || !std::isfinite(denominatorQuadratic))
        return false;

    const double linearMajor = majorDirection * queryMajor;
    const double linearMinor = minorDirection * queryMinor;
    const double linearAxial = axialDirection * queryAxial;
    double bestDistance = std::numeric_limits<double>::infinity();
    AcisEllipticConeCandidate best;
    projectionUnique = true;
    bool sawCandidate = false;
    bool stationaryPolynomialFlat = false;

    const auto considerAngle = [&](double angle) noexcept {
        const double cosine = std::cos(angle);
        const double sine = std::sin(angle);
        const double directionMajor = majorDirection * cosine;
        const double directionMinor = minorDirection * sine;
        const double denominator = directionMajor * directionMajor
            + directionMinor * directionMinor + axialSquared;
        const double numerator = linearMajor * cosine
            + linearMinor * sine + linearAxial;
        if (!std::isfinite(denominator) || denominator == 0.0
            || !std::isfinite(numerator))
            return false;
        const double parameter = numerator / denominator;
        if (!std::isfinite(parameter))
            return false;
        const double closestMajor = parameter * directionMajor;
        const double closestMinor = parameter * directionMinor;
        const double closestAxial = parameter * axialDirection;
        const double residualMajor = queryMajor - closestMajor;
        const double residualMinor = queryMinor - closestMinor;
        const double residualAxial = queryAxial - closestAxial;
        const double distance = std::hypot(
            std::hypot(residualMajor, residualMinor), residualAxial);
        if (!std::isfinite(closestMajor) || !std::isfinite(closestMinor)
            || !std::isfinite(closestAxial) || !std::isfinite(distance))
            return false;

        AcisEllipticConeCandidate candidate;
        candidate.localMajor = closestMajor;
        candidate.localMinor = closestMinor;
        candidate.localAxial = closestAxial
            - normalizedRadius * coneSlope;
        candidate.distance = distance;
        candidate.valid = true;
        if (!sawCandidate) {
            best = candidate;
            bestDistance = distance;
            sawCandidate = true;
            return true;
        }

        const double comparisonScale = std::max(
            1.0, std::max(bestDistance, distance));
        const double tieBound = 256.0
            * std::numeric_limits<double>::epsilon() * comparisonScale;
        if (distance < bestDistance - tieBound) {
            best = candidate;
            bestDistance = distance;
            projectionUnique = true;
            return true;
        }
        if (std::fabs(distance - bestDistance) <= tieBound) {
            const double pointDifference = std::hypot(
                std::hypot(candidate.localMajor - best.localMajor,
                           candidate.localMinor - best.localMinor),
                candidate.localAxial - best.localAxial);
            const double pointScale = std::max(
                1.0, std::max(
                    std::hypot(std::hypot(best.localMajor, best.localMinor),
                               best.localAxial),
                    std::hypot(std::hypot(candidate.localMajor,
                                          candidate.localMinor),
                               candidate.localAxial)));
            if (pointDifference > 512.0
                    * std::numeric_limits<double>::epsilon() * pointScale)
                projectionUnique = false;
        }
        return true;
    };

    for (unsigned int chart = 0u; chart < 2u; ++chart) {
        const double sign = chart == 0u ? 1.0 : -1.0;
        const double chartMajor = sign * linearMajor;
        const double chartMinor = sign * linearMinor;
        const double n0 = chartMajor + linearAxial;
        const double n1 = 2.0 * chartMinor;
        const double n2 = linearAxial - chartMajor;
        const double p0 = 2.0 * n1 * denominatorConstant;
        const double p1 = 4.0 * n2 * denominatorConstant
            - 2.0 * n0 * denominatorQuadratic;
        const double p3 = 2.0 * n2 * denominatorQuadratic
            - 4.0 * n0 * denominatorConstant;
        const double p4 = -2.0 * n1 * denominatorConstant;
        const std::array<double, 5> stationary = {{p0, p1, 0.0, p3, p4}};
        AcisPolynomialRootSet roots;
        if (!acisPolynomialRootsInUnitInterval(stationary, 4u, roots))
            return false;
        stationaryPolynomialFlat = stationaryPolynomialFlat
            || roots.identicallyZero;
        for (std::size_t root = 0u; root < roots.count; ++root) {
            const double angle = (chart == 0u ? 0.0 : 3.14159265358979323846)
                + 2.0 * std::atan(roots.values[root]);
            if (!considerAngle(angle))
                return false;
        }
        const double chartCenter = chart == 0u ? 0.0
            : 3.14159265358979323846;
        if (!considerAngle(chartCenter - 1.57079632679489661923)
            || !considerAngle(chartCenter + 1.57079632679489661923))
            return false;
    }

    if (!sawCandidate)
        return false;
    if (stationaryPolynomialFlat
        && (queryMajor != 0.0 || queryMinor != 0.0 || queryAxial != 0.0))
        projectionUnique = false;

    const double scaledDistance = geometryScale * bestDistance;
    if (!std::isfinite(scaledDistance)
        || (bestDistance != 0.0 && scaledDistance == 0.0))
        return false;
    distanceScale = coordinateScale;
    normalizedDistance = scaledDistance;
    if (!projectedPoint || !projectionUnique)
        return true;

    const double origin[3] = {face.p0.x, face.p0.y, face.p0.z};
    const double major[3] = {unitMajor.x, unitMajor.y, unitMajor.z};
    const double minor[3] = {unitMinor.x, unitMinor.y, unitMinor.z};
    const double axis[3] = {unitAxis.x, unitAxis.y, unitAxis.z};
    double coordinates[3] = {0.0, 0.0, 0.0};
    for (std::size_t coordinate = 0u; coordinate < 3u; ++coordinate) {
        std::array<ScaledAcisProduct, 6> terms;
        if (!scaledAcisProduct5(origin[coordinate], 1.0, 1.0, 1.0, 1.0,
                                terms[0])
            || !scaledAcisProduct5(coordinateScale, geometryScale,
                                   best.localMajor, major[coordinate], 1.0,
                                   terms[1])
            || !scaledAcisProduct5(coordinateScale, geometryScale,
                                   best.localMinor, minor[coordinate], 1.0,
                                   terms[2])
            || !scaledAcisProduct5(coordinateScale, geometryScale,
                                   best.localAxial, axis[coordinate], 1.0,
                                   terms[3])
            || !finiteScaledAcisSum6(terms, coordinates[coordinate]))
            return false;
    }
    const DRW_Coord candidatePoint(coordinates[0], coordinates[1],
                                   coordinates[2]);
    if (!isFinite(candidatePoint))
        return false;
    *projectedPoint = candidatePoint;
    return true;
}

bool acisEllipticCylinderClosestPoint(
    const DRW_AcisFace& face, const DRW_Coord& point,
    double frameTolerance, DRW_Coord* projectedPoint,
    bool& projectionUnique, double& distanceScale,
    double& normalizedDistance) noexcept {
    if (!isFinite(point) || !std::isfinite(frameTolerance)
        || frameTolerance < 0.0 || face.ratio == 1.0
        || face.sineAngle != 0.0 || face.cosineAngle != 1.0)
        return false;

    DRW_Coord unitAxis;
    DRW_Coord unitMajor;
    DRW_Coord unitMinor;
    DRW_Coord scaledProjectedMajor;
    double majorScale = 0.0;
    double projectedMajorLength = 0.0;
    if (!acisConeSurfaceFrame(face, frameTolerance, unitAxis, unitMajor,
                              unitMinor, scaledProjectedMajor, majorScale,
                              projectedMajorLength))
        return false;

    double radius = 0.0;
    if (!finiteProductQuotient3(majorScale, projectedMajorLength, 1.0,
                                1.0, 1.0, radius)
        || radius <= 0.0)
        return false;
    const double coordinateScale = std::max(
        std::max(std::fabs(point.x),
                 std::max(std::fabs(point.y), std::fabs(point.z))),
        std::max(
            std::max(std::fabs(face.p0.x),
                     std::max(std::fabs(face.p0.y),
                              std::fabs(face.p0.z))), radius));
    if (coordinateScale == 0.0 || !std::isfinite(coordinateScale))
        return false;

    const DRW_Coord delta(point.x - face.p0.x,
                          point.y - face.p0.y,
                          point.z - face.p0.z);
    const DRW_Coord scaledDelta = isFinite(delta)
        ? DRW_Coord(delta.x / coordinateScale,
                    delta.y / coordinateScale,
                    delta.z / coordinateScale)
        : DRW_Coord(point.x / coordinateScale - face.p0.x / coordinateScale,
                    point.y / coordinateScale - face.p0.y / coordinateScale,
                    point.z / coordinateScale - face.p0.z / coordinateScale);
    if (!isFinite(scaledDelta))
        return false;
    const double axialFraction = scaledDelta.x * unitAxis.x
        + scaledDelta.y * unitAxis.y + scaledDelta.z * unitAxis.z;
    if (!std::isfinite(axialFraction))
        return false;

    const double origin[3] = {face.p0.x, face.p0.y, face.p0.z};
    const double axis[3] = {unitAxis.x, unitAxis.y, unitAxis.z};
    DRW_AcisEdge ellipse;
    ellipse.hasCurve = true;
    ellipse.curveType = DRW_AcisCurve::Ellipse;
    ellipse.p1 = face.p1;
    ellipse.p2 = face.p2;
    ellipse.ratio = face.ratio;
    double centerCoordinates[3] = {0.0, 0.0, 0.0};
    for (std::size_t coordinate = 0u; coordinate < 3u; ++coordinate) {
        std::array<ScaledAcisProduct, 6> terms;
        if (!scaledAcisProduct5(coordinateScale, axialFraction,
                                axis[coordinate], 1.0, 1.0, terms[0])
            || !scaledAcisProduct5(origin[coordinate], 1.0, 1.0, 1.0,
                                   1.0, terms[1])
            || !finiteScaledAcisSum6(terms,
                                     centerCoordinates[coordinate]))
            return false;
    }
    ellipse.p0 = DRW_Coord(centerCoordinates[0], centerCoordinates[1],
                           centerCoordinates[2]);
    if (!isFinite(ellipse.p0))
        return false;

    DRW_Coord candidatePoint;
    if (!projectPointToAcisEllipseCurveImpl(
            ellipse, point, frameTolerance, projectedPoint == nullptr,
            candidatePoint))
        return false;
    const DRW_Coord pointDelta(point.x - candidatePoint.x,
                               point.y - candidatePoint.y,
                               point.z - candidatePoint.z);
    if (isFinite(pointDelta)) {
        distanceScale = std::max(
            std::fabs(pointDelta.x),
            std::max(std::fabs(pointDelta.y), std::fabs(pointDelta.z)));
        if (distanceScale == 0.0) {
            distanceScale = 1.0;
            normalizedDistance = 0.0;
        } else {
            normalizedDistance = std::hypot(
                std::hypot(pointDelta.x / distanceScale,
                           pointDelta.y / distanceScale),
                pointDelta.z / distanceScale);
        }
    } else {
        distanceScale = std::max(
            std::max(std::fabs(point.x),
                     std::max(std::fabs(point.y), std::fabs(point.z))),
            std::max(
                std::max(std::fabs(candidatePoint.x),
                         std::max(std::fabs(candidatePoint.y),
                                  std::fabs(candidatePoint.z))), 1.0));
        const DRW_Coord scaledDifference(
            point.x / distanceScale - candidatePoint.x / distanceScale,
            point.y / distanceScale - candidatePoint.y / distanceScale,
            point.z / distanceScale - candidatePoint.z / distanceScale);
        normalizedDistance = std::hypot(
            std::hypot(scaledDifference.x, scaledDifference.y),
            scaledDifference.z);
    }
    if (!std::isfinite(distanceScale) || !std::isfinite(normalizedDistance)
        || (normalizedDistance != 0.0 && distanceScale == 0.0))
        return false;

    projectionUnique = true;
    if (projectedPoint)
        *projectedPoint = candidatePoint;
    return true;
}

} // namespace

bool drw_projectPointToAcisConeSurface(
    const DRW_AcisFace& face, const DRW_Coord& point,
    double frameTolerance, DRW_Coord& projectedPoint) noexcept {
    DRW_Coord candidatePoint;
    bool projectionUnique = false;
    double distanceScale = 0.0;
    double normalizedDistance = 0.0;
    const bool accepted = face.ratio == 1.0
        ? acisCircularConeClosestPoint(
              face, point, frameTolerance, &candidatePoint,
              projectionUnique, distanceScale, normalizedDistance)
        : face.sineAngle == 0.0
        ? acisEllipticCylinderClosestPoint(
              face, point, frameTolerance, &candidatePoint,
              projectionUnique, distanceScale, normalizedDistance)
        : acisEllipticConeClosestPoint(
              face, point, frameTolerance, &candidatePoint,
              projectionUnique, distanceScale, normalizedDistance);
    if (!accepted || !projectionUnique)
        return false;
    projectedPoint = candidatePoint;
    return true;
}

bool drw_pointWithinToleranceOfAcisConeSurface(
    const DRW_AcisFace& face, const DRW_Coord& point,
    double frameTolerance, double linearTolerance) noexcept {
    if (!std::isfinite(linearTolerance) || linearTolerance < 0.0)
        return false;
    bool projectionUnique = false;
    double distanceScale = 0.0;
    double normalizedDistance = 0.0;
    const bool accepted = face.ratio == 1.0
        ? acisCircularConeClosestPoint(
              face, point, frameTolerance, nullptr, projectionUnique,
              distanceScale, normalizedDistance)
        : face.sineAngle == 0.0
        ? acisEllipticCylinderClosestPoint(
              face, point, frameTolerance, nullptr, projectionUnique,
              distanceScale, normalizedDistance)
        : acisEllipticConeClosestPoint(
              face, point, frameTolerance, nullptr, projectionUnique,
              distanceScale, normalizedDistance);
    if (!accepted)
        return false;
    double distance = 0.0;
    if (!finiteProductQuotient3(distanceScale, normalizedDistance, 1.0,
                                1.0, 1.0, distance))
        return false;
    if (distance == 0.0 && normalizedDistance != 0.0
        && linearTolerance == 0.0)
        return false;
    return distance <= linearTolerance;
}
