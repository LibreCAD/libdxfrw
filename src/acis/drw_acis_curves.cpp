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

// Port of d:/data/dli/dwg-parser/src/dwg/acis/{sab,entities,geometry}.ts.
// Three layers: SAB byte decode -> record graph -> wireframe extraction.

#include "drw_acis_detail.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <exception>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
#include <new>
#include <set>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using drw_detail::SabError;
using drw_detail::SabParseBudget;
using drw_detail::TransformCandidateProfile;
using drw_detail::admitSetItem;
using drw_detail::bodyLumpChainMatchesUseIndex;
using drw_detail::endsWith;
using drw_detail::extractAcisWireframeImpl;
using drw_detail::finiteProductQuotient3;
using drw_detail::isEndMarker;
using drw_detail::isFinite;
using drw_detail::isFiniteProjection;
using drw_detail::isObservedAcis21500;
using drw_detail::nodeAt;
using drw_detail::parseTransformComponents;
using drw_detail::projectPointToAcisEllipseCurveImpl;
using drw_detail::semanticTokenStart;

namespace drw_detail {

bool isFinite(const DRW_Coord& point) {
    return std::isfinite(point.x) && std::isfinite(point.y)
        && std::isfinite(point.z);
}

// Evaluate a product of three factors divided by two positive, finite factors
// without overflowing an intermediate when the final result is representable.
// frexp/ldexp keep exponent arithmetic bounded even for subnormal vectors.
bool finiteProductQuotient3(double first, double second, double third,
                            double firstDenominator,
                            double secondDenominator, double& result) {
    if (!std::isfinite(first) || !std::isfinite(second)
        || !std::isfinite(third) || !std::isfinite(firstDenominator)
        || !std::isfinite(secondDenominator)
        || firstDenominator <= 0.0 || secondDenominator <= 0.0)
        return false;
    if (first == 0.0 || second == 0.0 || third == 0.0) {
        result = 0.0;
        return true;
    }

    int firstExponent = 0;
    int secondExponent = 0;
    int thirdExponent = 0;
    int firstDenominatorExponent = 0;
    int secondDenominatorExponent = 0;
    const double firstMantissa = std::frexp(first, &firstExponent);
    const double secondMantissa = std::frexp(second, &secondExponent);
    const double thirdMantissa = std::frexp(third, &thirdExponent);
    const double firstDenominatorMantissa =
        std::frexp(firstDenominator, &firstDenominatorExponent);
    const double secondDenominatorMantissa =
        std::frexp(secondDenominator, &secondDenominatorExponent);
    const int resultExponent = firstExponent + secondExponent + thirdExponent
        - firstDenominatorExponent - secondDenominatorExponent;
    const double resultMantissa = firstMantissa * secondMantissa
        * thirdMantissa / firstDenominatorMantissa
        / secondDenominatorMantissa;
    const double candidate = std::ldexp(resultMantissa, resultExponent);
    if (!std::isfinite(candidate))
        return false;
    result = candidate;
    return true;
}

bool projectPointToAcisEllipseCurveImpl(
    const DRW_AcisEdge& edge, const DRW_Coord& point,
    double frameTolerance, bool allowNonUnique,
    DRW_Coord& projectedPoint) noexcept {
    if (!edge.hasCurve || edge.curveType != DRW_AcisCurve::Ellipse
        || !isFinite(point) || !std::isfinite(frameTolerance)
        || frameTolerance < 0.0 || !isFinite(edge.p0)
        || !isFinite(edge.p1) || !isFinite(edge.p2)
        || !std::isfinite(edge.ratio) || edge.ratio <= 0.0)
        return false;

    const double normalScale = std::max(
        std::fabs(edge.p1.x),
        std::max(std::fabs(edge.p1.y), std::fabs(edge.p1.z)));
    const double majorScale = std::max(
        std::fabs(edge.p2.x),
        std::max(std::fabs(edge.p2.y), std::fabs(edge.p2.z)));
    if (normalScale == 0.0 || majorScale == 0.0)
        return false;

    const DRW_Coord scaledNormal(edge.p1.x / normalScale,
                                 edge.p1.y / normalScale,
                                 edge.p1.z / normalScale);
    const double normalLength = std::sqrt(
        scaledNormal.x * scaledNormal.x
        + scaledNormal.y * scaledNormal.y
        + scaledNormal.z * scaledNormal.z);
    if (!std::isfinite(normalLength) || normalLength == 0.0)
        return false;
    const DRW_Coord unitNormal(scaledNormal.x / normalLength,
                               scaledNormal.y / normalLength,
                               scaledNormal.z / normalLength);

    const DRW_Coord scaledMajor(edge.p2.x / majorScale,
                                edge.p2.y / majorScale,
                                edge.p2.z / majorScale);
    const double majorLength = std::sqrt(
        scaledMajor.x * scaledMajor.x
        + scaledMajor.y * scaledMajor.y
        + scaledMajor.z * scaledMajor.z);
    if (!std::isfinite(majorLength) || majorLength == 0.0)
        return false;
    const double normalComponent = scaledMajor.x * unitNormal.x
        + scaledMajor.y * unitNormal.y + scaledMajor.z * unitNormal.z;
    if (!std::isfinite(normalComponent)
        || std::fabs(normalComponent) / majorLength > frameTolerance)
        return false;

    const DRW_Coord projectedMajor(
        scaledMajor.x - normalComponent * unitNormal.x,
        scaledMajor.y - normalComponent * unitNormal.y,
        scaledMajor.z - normalComponent * unitNormal.z);
    const double projectedMajorLength = std::sqrt(
        projectedMajor.x * projectedMajor.x
        + projectedMajor.y * projectedMajor.y
        + projectedMajor.z * projectedMajor.z);
    if (!std::isfinite(projectedMajorLength)
        || projectedMajorLength == 0.0)
        return false;
    const DRW_Coord unitMajor(projectedMajor.x / projectedMajorLength,
                              projectedMajor.y / projectedMajorLength,
                              projectedMajor.z / projectedMajorLength);
    const DRW_Coord crossMinor(
        unitNormal.y * unitMajor.z - unitNormal.z * unitMajor.y,
        unitNormal.z * unitMajor.x - unitNormal.x * unitMajor.z,
        unitNormal.x * unitMajor.y - unitNormal.y * unitMajor.x);
    const double minorDirectionLength = std::sqrt(
        crossMinor.x * crossMinor.x + crossMinor.y * crossMinor.y
        + crossMinor.z * crossMinor.z);
    if (!std::isfinite(minorDirectionLength)
        || minorDirectionLength == 0.0)
        return false;
    const DRW_Coord unitMinor(crossMinor.x / minorDirectionLength,
                              crossMinor.y / minorDirectionLength,
                              crossMinor.z / minorDirectionLength);

    double majorRadius = 0.0;
    double minorRadius = 0.0;
    if (!finiteProductQuotient3(majorScale, projectedMajorLength, 1.0,
                                1.0, 1.0, majorRadius)
        || !finiteProductQuotient3(majorRadius, edge.ratio, 1.0,
                                   1.0, 1.0, minorRadius)
        || majorRadius <= 0.0 || minorRadius <= 0.0)
        return false;

    const DRW_Coord delta(point.x - edge.p0.x,
                          point.y - edge.p0.y,
                          point.z - edge.p0.z);
    if (!isFinite(delta))
        return false;
    const double deltaScale = std::max(
        std::fabs(delta.x), std::max(std::fabs(delta.y), std::fabs(delta.z)));
    double projectedMajorCoordinate = 0.0;
    double projectedMinorCoordinate = 0.0;
    if (deltaScale != 0.0) {
        const DRW_Coord scaledDelta(delta.x / deltaScale,
                                    delta.y / deltaScale,
                                    delta.z / deltaScale);
        const double majorDot = scaledDelta.x * unitMajor.x
            + scaledDelta.y * unitMajor.y + scaledDelta.z * unitMajor.z;
        const double minorDot = scaledDelta.x * unitMinor.x
            + scaledDelta.y * unitMinor.y + scaledDelta.z * unitMinor.z;
        if (!finiteProductQuotient3(deltaScale, majorDot, 1.0,
                                    1.0, 1.0, projectedMajorCoordinate)
            || !finiteProductQuotient3(deltaScale, minorDot, 1.0,
                                      1.0, 1.0, projectedMinorCoordinate))
            return false;
    }

    // The closest-point equation is symmetric in the two axes. Sort them so
    // the minor radius is always the smaller one, including unusual ratios
    // above one, while keeping the returned point in the original 3D frame.
    const bool swapAxes = minorRadius > majorRadius;
    const double a = swapAxes ? minorRadius : majorRadius;
    const double b = swapAxes ? majorRadius : minorRadius;
    const DRW_Coord& longAxis = swapAxes ? unitMinor : unitMajor;
    const DRW_Coord& shortAxis = swapAxes ? unitMajor : unitMinor;
    const double x = swapAxes ? projectedMinorCoordinate
                              : projectedMajorCoordinate;
    const double y = swapAxes ? projectedMajorCoordinate
                              : projectedMinorCoordinate;

    const double solveScale = std::max(
        a, std::max(b, std::max(std::fabs(x), std::fabs(y))));
    if (!std::isfinite(solveScale) || solveScale == 0.0)
        return false;
    const double scaledA = a / solveScale;
    const double scaledB = b / solveScale;
    const double scaledX = std::fabs(x) / solveScale;
    const double scaledY = std::fabs(y) / solveScale;
    if (scaledA == 0.0 || scaledB == 0.0)
        return false;
    const double aSquared = scaledA * scaledA;
    const double bSquared = scaledB * scaledB;
    if (aSquared == 0.0 || bSquared == 0.0)
        return false;

    const auto constraint = [=](double lambda) noexcept {
        const double xNumerator = scaledA * scaledX;
        const double yNumerator = scaledB * scaledY;
        const double xDenominator = aSquared + lambda;
        const double yDenominator = bSquared + lambda;
        if (xDenominator <= 0.0 || yDenominator <= 0.0)
            return 2.0;
        if ((xNumerator != 0.0 && xNumerator > xDenominator)
            || (yNumerator != 0.0 && yNumerator > yDenominator))
            return 2.0;
        const double xTerm = xNumerator == 0.0
            ? 0.0 : xNumerator / xDenominator;
        const double yTerm = yNumerator == 0.0
            ? 0.0 : yNumerator / yDenominator;
        return xTerm * xTerm + yTerm * yTerm;
    };

    double xOnEllipse = 0.0;
    double yOnEllipse = 0.0;
    const double atZero = constraint(0.0);
    if (atZero == 1.0) {
        xOnEllipse = std::copysign(scaledX, x);
        yOnEllipse = std::copysign(scaledY, y);
    } else if (atZero < 1.0 && y == 0.0) {
        if (a == b) {
            if (x == 0.0) {
                if (!allowNonUnique)
                    return false;
                xOnEllipse = scaledA;
            } else {
                xOnEllipse = std::copysign(scaledA, x);
            }
        } else {
            const double cuspDenominator = aSquared - bSquared;
            if (cuspDenominator <= 0.0)
                return false;
            const double cuspCoordinate =
                scaledA * scaledX / cuspDenominator;
            if (cuspCoordinate < 1.0) {
                if (!allowNonUnique)
                    return false;
                // The two closest points are mirror images across the major
                // axis. Either has the same distance; choose +shortAxis only
                // for this distance-only caller.
                const double closestMajor =
                    aSquared * scaledX / cuspDenominator;
                const double normalizedMajor = closestMajor / scaledA;
                const double minorSquared =
                    1.0 - normalizedMajor * normalizedMajor;
                if (minorSquared < 0.0)
                    return false;
                xOnEllipse = std::copysign(closestMajor, x);
                yOnEllipse = scaledB * std::sqrt(minorSquared);
            } else if (cuspCoordinate == 1.0) {
                xOnEllipse = std::copysign(scaledA, x);
            } else {
                // The axis case has a root strictly above -b^2; the same
                // monotone solve below handles it without dividing by zero.
                double low = -bSquared;
                double high = 0.0;
                for (unsigned int iteration = 0u; iteration < 128u;
                     ++iteration) {
                    const double middle = low + (high - low) * 0.5;
                    if (middle == low || middle == high)
                        break;
                    if (constraint(middle) > 1.0)
                        low = middle;
                    else
                        high = middle;
                }
                const double denominator = aSquared + high;
                if (denominator <= 0.0)
                    return false;
                xOnEllipse = std::copysign(
                    aSquared * scaledX / denominator, x);
            }
        }
    } else {
        const bool outside = atZero > 1.0;
        double low = outside ? 0.0 : -bSquared;
        double high = outside
            ? 2.0 * (scaledA * scaledX + scaledB * scaledY) : 0.0;
        if (outside && (!std::isfinite(high) || high <= 0.0))
            return false;
        for (unsigned int iteration = 0u; iteration < 128u; ++iteration) {
            const double middle = low + (high - low) * 0.5;
            if (middle == low || middle == high)
                break;
            if (constraint(middle) > 1.0)
                low = middle;
            else
                high = middle;
        }
        const double xDenominator = aSquared + high;
        const double yDenominator = bSquared + high;
        if (xDenominator <= 0.0 || yDenominator <= 0.0)
            return false;
        xOnEllipse = std::copysign(
            aSquared * scaledX / xDenominator, x);
        yOnEllipse = std::copysign(
            bSquared * scaledY / yDenominator, y);
    }

    const double axisRoundoff = 64.0
        * std::numeric_limits<double>::epsilon();
    if (!std::isfinite(xOnEllipse) || !std::isfinite(yOnEllipse)
        || std::fabs(xOnEllipse) - scaledA > axisRoundoff * scaledA
        || std::fabs(yOnEllipse) - scaledB > axisRoundoff * scaledB)
        return false;
    if (std::fabs(xOnEllipse) > scaledA)
        xOnEllipse = std::copysign(scaledA, xOnEllipse);
    if (std::fabs(yOnEllipse) > scaledB)
        yOnEllipse = std::copysign(scaledB, yOnEllipse);
    const double ellipseRadius = std::hypot(
        xOnEllipse / scaledA, yOnEllipse / scaledB);
    if (!std::isfinite(ellipseRadius)
        || std::fabs(ellipseRadius - 1.0) > 64.0
            * std::numeric_limits<double>::epsilon())
        return false;

    const double centerScale = std::max(
        std::fabs(edge.p0.x),
        std::max(std::fabs(edge.p0.y), std::fabs(edge.p0.z)));
    const double outputScale = std::max(centerScale, solveScale);
    if (outputScale == 0.0 || !std::isfinite(outputScale))
        return false;
    const double offsetScale = solveScale / outputScale;
    const double center[3] = {edge.p0.x, edge.p0.y, edge.p0.z};
    const double longComponents[3] = {
        longAxis.x, longAxis.y, longAxis.z};
    const double shortComponents[3] = {
        shortAxis.x, shortAxis.y, shortAxis.z};
    double coordinates[3] = {0.0, 0.0, 0.0};
    for (std::size_t axis = 0u; axis < 3u; ++axis) {
        const double normalized = center[axis] / outputScale
            + offsetScale * (xOnEllipse * longComponents[axis]
                + yOnEllipse * shortComponents[axis]);
        if (!finiteProductQuotient3(outputScale, normalized, 1.0,
                                    1.0, 1.0, coordinates[axis]))
            return false;
    }
    const DRW_Coord candidate(coordinates[0], coordinates[1], coordinates[2]);
    if (!isFinite(candidate))
        return false;
    projectedPoint = candidate;
    return true;
}

} // namespace drw_detail

namespace {

bool acisStraightEdgeParameterEndpoints(
    const DRW_AcisEdge& edge, double endpointCurveTolerance,
    double& startParameter, double& endParameter) noexcept {
    if (!std::isfinite(endpointCurveTolerance)
        || endpointCurveTolerance < 0.0 || !edge.hasStart || !edge.hasEnd
        || !isFinite(edge.start) || !isFinite(edge.end))
        return false;

    double candidateStartParameter = 0.0;
    double candidateEndParameter = 0.0;
    if (!drw_pointWithinToleranceOfAcisStraightCurve(
            edge, edge.start, endpointCurveTolerance,
            candidateStartParameter)
        || !drw_pointWithinToleranceOfAcisStraightCurve(
            edge, edge.end, endpointCurveTolerance,
            candidateEndParameter))
        return false;

    startParameter = candidateStartParameter;
    endParameter = candidateEndParameter;
    return true;
}

bool acisStraightEdgeFractionForParameter(
    double startParameter, double endParameter, double parameter,
    double& endpointFraction) noexcept {
    if (!std::isfinite(startParameter) || !std::isfinite(endParameter)
        || !std::isfinite(parameter))
        return false;
    if (startParameter == endParameter)
        return false;
    if (parameter == startParameter) {
        endpointFraction = 0.0;
        return true;
    }
    if (parameter == endParameter) {
        endpointFraction = 1.0;
        return true;
    }

    double candidateFraction = 0.0;
    const double parameterDelta = endParameter - startParameter;
    const double offset = parameter - startParameter;
    if (std::isfinite(parameterDelta) && std::isfinite(offset)) {
        if (parameterDelta == 0.0)
            return false;
        candidateFraction = offset / parameterDelta;
    } else {
        const double scale = std::max(
            std::fabs(startParameter),
            std::max(std::fabs(endParameter), std::fabs(parameter)));
        if (scale == 0.0)
            return false;
        const double scaledDelta = endParameter / scale
            - startParameter / scale;
        if (scaledDelta == 0.0)
            return false;
        const double scaledOffset = parameter / scale
            - startParameter / scale;
        candidateFraction = scaledOffset / scaledDelta;
    }

    if (!std::isfinite(candidateFraction) || candidateFraction < 0.0
        || candidateFraction > 1.0)
        return false;
    endpointFraction = candidateFraction;
    return true;
}

} // namespace

bool drw_orientAcisFaceNormal(const DRW_AcisFace& face,
                              const DRW_Coord& surfaceNormal,
                              DRW_Coord& faceNormal) noexcept {
    if (!face.hasSense || !isFinite(surfaceNormal))
        return false;

    const double scale = std::max(
        std::fabs(surfaceNormal.x),
        std::max(std::fabs(surfaceNormal.y), std::fabs(surfaceNormal.z)));
    if (scale == 0.0)
        return false;

    const DRW_Coord scaled(surfaceNormal.x / scale,
                           surfaceNormal.y / scale,
                           surfaceNormal.z / scale);
    const double length = std::hypot(std::hypot(scaled.x, scaled.y),
                                     scaled.z);
    if (!std::isfinite(length) || length == 0.0)
        return false;

    const double direction = face.senseReversed ? -1.0 : 1.0;
    const DRW_Coord candidate(direction * (scaled.x / length),
                              direction * (scaled.y / length),
                              direction * (scaled.z / length));
    if (!isFinite(candidate))
        return false;

    faceNormal = candidate;
    return true;
}

bool drw_evaluateAcisStraightCurve(const DRW_AcisEdge& edge,
                                   double parameter,
                                   DRW_Coord& point) noexcept {
    if (!edge.hasCurve || edge.curveType != DRW_AcisCurve::Straight
        || !std::isfinite(parameter) || !isFinite(edge.p0)
        || !isFinite(edge.p1)
        || (edge.p1.x == 0.0 && edge.p1.y == 0.0 && edge.p1.z == 0.0)) {
        return false;
    }

    const DRW_Coord evaluated(
        edge.p0.x + parameter * edge.p1.x,
        edge.p0.y + parameter * edge.p1.y,
        edge.p0.z + parameter * edge.p1.z);
    if (!isFinite(evaluated))
        return false;

    point = evaluated;
    return true;
}

bool drw_evaluateAcisEllipseCurve(const DRW_AcisEdge& edge,
                                  double parameter,
                                  double frameTolerance,
                                  DRW_Coord& point) noexcept {
    if (!edge.hasCurve || edge.curveType != DRW_AcisCurve::Ellipse
        || !std::isfinite(parameter) || !std::isfinite(frameTolerance)
        || frameTolerance < 0.0 || !isFinite(edge.p0)
        || !isFinite(edge.p1) || !isFinite(edge.p2)
        || !std::isfinite(edge.ratio) || edge.ratio <= 0.0)
        return false;

    const double normalScale = std::max(
        std::fabs(edge.p1.x),
        std::max(std::fabs(edge.p1.y), std::fabs(edge.p1.z)));
    const double majorScale = std::max(
        std::fabs(edge.p2.x),
        std::max(std::fabs(edge.p2.y), std::fabs(edge.p2.z)));
    if (normalScale == 0.0 || majorScale == 0.0)
        return false;

    const DRW_Coord scaledNormal(edge.p1.x / normalScale,
                                 edge.p1.y / normalScale,
                                 edge.p1.z / normalScale);
    const double normalLength = std::sqrt(
        scaledNormal.x * scaledNormal.x
        + scaledNormal.y * scaledNormal.y
        + scaledNormal.z * scaledNormal.z);
    if (!std::isfinite(normalLength) || normalLength == 0.0)
        return false;
    const DRW_Coord unitNormal(scaledNormal.x / normalLength,
                               scaledNormal.y / normalLength,
                               scaledNormal.z / normalLength);

    const DRW_Coord scaledMajor(edge.p2.x / majorScale,
                                edge.p2.y / majorScale,
                                edge.p2.z / majorScale);
    const double majorLength = std::sqrt(
        scaledMajor.x * scaledMajor.x
        + scaledMajor.y * scaledMajor.y
        + scaledMajor.z * scaledMajor.z);
    if (!std::isfinite(majorLength) || majorLength == 0.0)
        return false;
    const double normalComponent = scaledMajor.x * unitNormal.x
        + scaledMajor.y * unitNormal.y + scaledMajor.z * unitNormal.z;
    if (!std::isfinite(normalComponent)
        || std::fabs(normalComponent) / majorLength > frameTolerance)
        return false;

    // Remove only a caller-tolerated frame discrepancy. This gives the
    // evaluated minor axis an exactly in-plane, right-handed direction.
    const DRW_Coord projectedMajor(
        scaledMajor.x - normalComponent * unitNormal.x,
        scaledMajor.y - normalComponent * unitNormal.y,
        scaledMajor.z - normalComponent * unitNormal.z);
    const double projectedMajorLength = std::sqrt(
        projectedMajor.x * projectedMajor.x
        + projectedMajor.y * projectedMajor.y
        + projectedMajor.z * projectedMajor.z);
    if (!std::isfinite(projectedMajorLength)
        || projectedMajorLength == 0.0)
        return false;
    // Keep the projected major vector and its right-handed cross basis in the
    // same scaled coordinates. Renormalizing either can introduce a tiny
    // frame mismatch that becomes a huge spurious offset for large ellipses.
    const DRW_Coord minorDirection(
        unitNormal.y * projectedMajor.z
            - unitNormal.z * projectedMajor.y,
        unitNormal.z * projectedMajor.x
            - unitNormal.x * projectedMajor.z,
        unitNormal.x * projectedMajor.y
            - unitNormal.y * projectedMajor.x);
    if (!isFinite(minorDirection)
        || (minorDirection.x == 0.0 && minorDirection.y == 0.0
            && minorDirection.z == 0.0))
        return false;

    const double cosine = std::cos(parameter);
    const double sine = std::sin(parameter);
    if (!std::isfinite(cosine) || !std::isfinite(sine))
        return false;

    const double center[3] = {edge.p0.x, edge.p0.y, edge.p0.z};
    const double majorDirection[3] = {
        projectedMajor.x, projectedMajor.y, projectedMajor.z};
    const double minorDirectionComponents[3] = {
        minorDirection.x, minorDirection.y, minorDirection.z};
    double coordinates[3] = {0.0, 0.0, 0.0};
    for (std::size_t axis = 0u; axis < 3u; ++axis) {
        double majorAxisComponent = 0.0;
        double minorAxisComponent = 0.0;
        if (!finiteProductQuotient3(majorScale, majorDirection[axis], 1.0,
                                    1.0, 1.0, majorAxisComponent)
            || !finiteProductQuotient3(
                majorScale, edge.ratio,
                minorDirectionComponents[axis],
                1.0, 1.0, minorAxisComponent))
            return false;

        const double majorTerm = majorAxisComponent * cosine;
        const double minorTerm = minorAxisComponent * sine;
        if (!std::isfinite(majorTerm) || !std::isfinite(minorTerm))
            return false;
        const double scale = std::max(
            std::fabs(center[axis]),
            std::max(std::fabs(majorTerm), std::fabs(minorTerm)));
        if (scale == 0.0) {
            coordinates[axis] = 0.0;
            continue;
        }
        // Preserve a small center when the two large in-plane offsets cancel.
        const double normalized = majorTerm / scale + minorTerm / scale
            + center[axis] / scale;
        if (!finiteProductQuotient3(scale, normalized, 1.0, 1.0, 1.0,
                                    coordinates[axis]))
            return false;
    }

    const DRW_Coord evaluated(coordinates[0], coordinates[1], coordinates[2]);
    if (!isFinite(evaluated))
        return false;
    point = evaluated;
    return true;
}

bool drw_projectPointToAcisEllipseCurve(
    const DRW_AcisEdge& edge, const DRW_Coord& point,
    double frameTolerance, DRW_Coord& projectedPoint) noexcept {
    return projectPointToAcisEllipseCurveImpl(
        edge, point, frameTolerance, false, projectedPoint);
}

bool drw_pointWithinToleranceOfAcisEllipseCurve(
    const DRW_AcisEdge& edge, const DRW_Coord& point,
    double frameTolerance, double linearTolerance) noexcept {
    if (!std::isfinite(linearTolerance) || linearTolerance < 0.0)
        return false;
    DRW_Coord projectedPoint;
    if (!projectPointToAcisEllipseCurveImpl(
            edge, point, frameTolerance, true, projectedPoint))
        return false;
    const DRW_Coord delta(point.x - projectedPoint.x,
                          point.y - projectedPoint.y,
                          point.z - projectedPoint.z);
    if (!isFinite(delta))
        return false;
    const double distance = std::hypot(std::hypot(delta.x, delta.y), delta.z);
    return std::isfinite(distance) && distance <= linearTolerance;
}

bool drw_acisEllipseEdgeEndpointsWithinTolerance(
    const DRW_AcisEdge& edge, double frameTolerance,
    double endpointCurveTolerance) noexcept {
    if (!edge.hasCurve || edge.curveType != DRW_AcisCurve::Ellipse
        || !edge.hasStart || !edge.hasEnd || !isFinite(edge.start)
        || !isFinite(edge.end) || !std::isfinite(frameTolerance)
        || frameTolerance < 0.0 || !std::isfinite(endpointCurveTolerance)
        || endpointCurveTolerance < 0.0)
        return false;

    return drw_pointWithinToleranceOfAcisEllipseCurve(
               edge, edge.start, frameTolerance, endpointCurveTolerance)
        && drw_pointWithinToleranceOfAcisEllipseCurve(
               edge, edge.end, frameTolerance, endpointCurveTolerance);
}

bool drw_evaluateAcisStraightEdge(
    const DRW_AcisEdge& edge, double endpointFraction,
    double endpointCurveTolerance, DRW_Coord& point) noexcept {
    if (!std::isfinite(endpointFraction)
        || endpointFraction < 0.0 || endpointFraction > 1.0)
        return false;

    double startParameter = 0.0;
    double endParameter = 0.0;
    if (!acisStraightEdgeParameterEndpoints(
            edge, endpointCurveTolerance, startParameter, endParameter))
        return false;

    double curveParameter = startParameter;
    if (endpointFraction == 1.0) {
        curveParameter = endParameter;
    } else if (endpointFraction != 0.0) {
        const double parameterDelta = endParameter - startParameter;
        if (std::isfinite(parameterDelta)) {
            curveParameter = std::fma(
                endpointFraction, parameterDelta, startParameter);
        } else {
            curveParameter = (1.0 - endpointFraction) * startParameter
                + endpointFraction * endParameter;
        }
    }

    if (!std::isfinite(curveParameter))
        return false;

    DRW_Coord candidatePoint;
    if (!drw_evaluateAcisStraightCurve(
            edge, curveParameter, candidatePoint))
        return false;

    point = candidatePoint;
    return true;
}

bool drw_evaluateAcisStraightCoedge(
    const DRW_AcisEdge& edge, std::int8_t coedgeSense,
    double traversalFraction, double endpointCurveTolerance,
    DRW_Coord& point) noexcept {
    if ((coedgeSense != 0 && coedgeSense != 1)
        || !std::isfinite(traversalFraction)
        || traversalFraction < 0.0 || traversalFraction > 1.0)
        return false;

    const double edgeFraction = coedgeSense == 0
        ? traversalFraction : 1.0 - traversalFraction;
    return drw_evaluateAcisStraightEdge(
        edge, edgeFraction, endpointCurveTolerance, point);
}

bool drw_projectPointToAcisStraightCurve(
    const DRW_AcisEdge& edge, const DRW_Coord& point,
    double& parameter, DRW_Coord& projectedPoint) noexcept {
    if (!edge.hasCurve || edge.curveType != DRW_AcisCurve::Straight
        || !isFinite(point) || !isFinite(edge.p0) || !isFinite(edge.p1))
        return false;

    const double directionScale = std::max(
        std::fabs(edge.p1.x),
        std::max(std::fabs(edge.p1.y), std::fabs(edge.p1.z)));
    if (directionScale == 0.0)
        return false;

    const DRW_Coord scaledDirection(
        edge.p1.x / directionScale, edge.p1.y / directionScale,
        edge.p1.z / directionScale);
    const double directionNormSquared =
        scaledDirection.x * scaledDirection.x
        + scaledDirection.y * scaledDirection.y
        + scaledDirection.z * scaledDirection.z;
    if (!std::isfinite(directionNormSquared)
        || directionNormSquared <= 0.0)
        return false;

    const DRW_Coord delta(point.x - edge.p0.x, point.y - edge.p0.y,
                          point.z - edge.p0.z);
    if (!isFinite(delta))
        return false;
    const double deltaScale = std::max(
        std::fabs(delta.x), std::max(std::fabs(delta.y), std::fabs(delta.z)));

    double candidateParameter = 0.0;
    DRW_Coord candidatePoint = edge.p0;
    if (deltaScale != 0.0) {
        const DRW_Coord scaledDelta(delta.x / deltaScale,
                                    delta.y / deltaScale,
                                    delta.z / deltaScale);
        const double dot = scaledDelta.x * scaledDirection.x
            + scaledDelta.y * scaledDirection.y
            + scaledDelta.z * scaledDirection.z;
        if (!finiteProductQuotient3(deltaScale, dot, 1.0,
                                   directionNormSquared, directionScale,
                                   candidateParameter))
            return false;

        double projectedDeltaX = 0.0;
        double projectedDeltaY = 0.0;
        double projectedDeltaZ = 0.0;
        if (!finiteProductQuotient3(deltaScale, dot, scaledDirection.x,
                                    directionNormSquared, 1.0,
                                    projectedDeltaX)
            || !finiteProductQuotient3(deltaScale, dot, scaledDirection.y,
                                       directionNormSquared, 1.0,
                                       projectedDeltaY)
            || !finiteProductQuotient3(deltaScale, dot, scaledDirection.z,
                                       directionNormSquared, 1.0,
                                       projectedDeltaZ))
            return false;

        candidatePoint = DRW_Coord(
            edge.p0.x + projectedDeltaX,
            edge.p0.y + projectedDeltaY,
            edge.p0.z + projectedDeltaZ);
        if (!isFinite(candidatePoint))
            return false;
    }

    parameter = candidateParameter;
    projectedPoint = candidatePoint;
    return true;
}

bool drw_pointWithinToleranceOfAcisStraightCurve(
    const DRW_AcisEdge& edge, const DRW_Coord& point,
    double linearTolerance, double& parameter) noexcept {
    if (!std::isfinite(linearTolerance) || linearTolerance < 0.0
        || !isFinite(point))
        return false;

    double candidateParameter = 0.0;
    DRW_Coord projectedPoint;
    if (!drw_projectPointToAcisStraightCurve(
            edge, point, candidateParameter, projectedPoint))
        return false;

    const DRW_Coord residual(point.x - projectedPoint.x,
                             point.y - projectedPoint.y,
                             point.z - projectedPoint.z);
    if (!isFinite(residual))
        return false;

    const double maxResidual = std::max(
        std::fabs(residual.x),
        std::max(std::fabs(residual.y), std::fabs(residual.z)));
    if (maxResidual > linearTolerance)
        return false;
    if (maxResidual != 0.0) {
        const double normalizedX = residual.x / maxResidual;
        const double normalizedY = residual.y / maxResidual;
        const double normalizedZ = residual.z / maxResidual;
        const double normalizedDistanceSquared =
            normalizedX * normalizedX + normalizedY * normalizedY
            + normalizedZ * normalizedZ;
        const double normalizedTolerance = linearTolerance / maxResidual;
        if (normalizedTolerance < std::sqrt(3.0)
            && normalizedDistanceSquared
                > normalizedTolerance * normalizedTolerance)
            return false;
    }

    parameter = candidateParameter;
    return true;
}

bool drw_projectPointToAcisStraightEdge(
    const DRW_AcisEdge& edge, const DRW_Coord& point,
    double endpointCurveTolerance, double& parameter,
    DRW_Coord& projectedPoint) noexcept {
    if (!isFinite(point))
        return false;

    double startParameter = 0.0;
    double endParameter = 0.0;
    if (!acisStraightEdgeParameterEndpoints(
            edge, endpointCurveTolerance, startParameter, endParameter))
        return false;

    double unboundedParameter = 0.0;
    DRW_Coord unboundedPoint;
    if (!drw_projectPointToAcisStraightCurve(
            edge, point, unboundedParameter, unboundedPoint))
        return false;

    const double lowerParameter = std::min(startParameter, endParameter);
    const double upperParameter = std::max(startParameter, endParameter);
    const double candidateParameter = std::max(
        lowerParameter, std::min(unboundedParameter, upperParameter));
    DRW_Coord candidatePoint = unboundedPoint;
    if (candidateParameter != unboundedParameter
        && !drw_evaluateAcisStraightCurve(
            edge, candidateParameter, candidatePoint))
        return false;

    parameter = candidateParameter;
    projectedPoint = candidatePoint;
    return true;
}

bool drw_pointWithinToleranceOfAcisStraightEdge(
    const DRW_AcisEdge& edge, const DRW_Coord& point,
    double endpointCurveTolerance, double linearTolerance,
    double& parameter) noexcept {
    if (!std::isfinite(linearTolerance) || linearTolerance < 0.0
        || !isFinite(point))
        return false;

    double candidateParameter = 0.0;
    DRW_Coord projectedPoint;
    if (!drw_projectPointToAcisStraightEdge(
            edge, point, endpointCurveTolerance, candidateParameter,
            projectedPoint))
        return false;

    const DRW_Coord residual(point.x - projectedPoint.x,
                             point.y - projectedPoint.y,
                             point.z - projectedPoint.z);
    if (!isFinite(residual))
        return false;

    const double maxResidual = std::max(
        std::fabs(residual.x),
        std::max(std::fabs(residual.y), std::fabs(residual.z)));
    if (maxResidual > linearTolerance)
        return false;
    if (maxResidual != 0.0) {
        const double normalizedX = residual.x / maxResidual;
        const double normalizedY = residual.y / maxResidual;
        const double normalizedZ = residual.z / maxResidual;
        const double normalizedDistanceSquared =
            normalizedX * normalizedX + normalizedY * normalizedY
            + normalizedZ * normalizedZ;
        const double normalizedTolerance = linearTolerance / maxResidual;
        if (normalizedTolerance < std::sqrt(3.0)
            && normalizedDistanceSquared
                > normalizedTolerance * normalizedTolerance)
            return false;
    }

    parameter = candidateParameter;
    return true;
}

bool drw_projectPointToAcisStraightCoedge(
    const DRW_AcisEdge& edge, std::int8_t coedgeSense,
    const DRW_Coord& point, double endpointCurveTolerance,
    double& traversalFraction, DRW_Coord& projectedPoint) noexcept {
    if (coedgeSense != 0 && coedgeSense != 1)
        return false;

    double candidateParameter = 0.0;
    DRW_Coord candidatePoint;
    if (!drw_projectPointToAcisStraightEdge(
            edge, point, endpointCurveTolerance, candidateParameter,
            candidatePoint))
        return false;

    double startParameter = 0.0;
    double endParameter = 0.0;
    if (!acisStraightEdgeParameterEndpoints(
            edge, endpointCurveTolerance, startParameter, endParameter))
        return false;
    double candidateFraction = 0.0;
    if (!acisStraightEdgeFractionForParameter(
            startParameter, endParameter, candidateParameter,
            candidateFraction))
        return false;
    if (coedgeSense == 1)
        candidateFraction = 1.0 - candidateFraction;

    traversalFraction = candidateFraction;
    projectedPoint = candidatePoint;
    return true;
}

bool drw_pointWithinToleranceOfAcisStraightCoedge(
    const DRW_AcisEdge& edge, std::int8_t coedgeSense,
    const DRW_Coord& point, double endpointCurveTolerance,
    double linearTolerance, double& traversalFraction) noexcept {
    if (coedgeSense != 0 && coedgeSense != 1)
        return false;

    double candidateParameter = 0.0;
    if (!drw_pointWithinToleranceOfAcisStraightEdge(
            edge, point, endpointCurveTolerance, linearTolerance,
            candidateParameter))
        return false;

    double startParameter = 0.0;
    double endParameter = 0.0;
    if (!acisStraightEdgeParameterEndpoints(
            edge, endpointCurveTolerance, startParameter, endParameter))
        return false;
    double candidateFraction = 0.0;
    if (!acisStraightEdgeFractionForParameter(
            startParameter, endParameter, candidateParameter,
            candidateFraction))
        return false;
    if (coedgeSense == 1)
        candidateFraction = 1.0 - candidateFraction;

    traversalFraction = candidateFraction;
    return true;
}

bool drw_extractAcisWireframeWithReport(
    const DRW_AcisModel& model, DRW_AcisBrep& out,
    DRW_AcisProjectionReport& report) {
    out = DRW_AcisBrep();
    report = DRW_AcisProjectionReport();
    const DRW_SabParseLimits limits;
    SabParseBudget budget(limits);
    try {
        DRW_AcisBrep extracted;
        if (!extractAcisWireframeImpl(model, extracted, budget)
            || !isFiniteProjection(extracted, budget))
            return false;

        DRW_AcisProjectionReport observed;
        observed.modelNodeCount = model.nodes.size();
        observed.vertexCount = extracted.vertices.size();
        observed.edgeCount = extracted.edges.size();
        observed.faceCount = extracted.faces.size();
        for (const DRW_AcisVertex& vertex : extracted.vertices) {
            budget.accountExtractionWork();
            if (!vertex.valid)
                ++observed.verticesWithoutResolvedPoint;
        }
        for (const DRW_AcisEdge& edge : extracted.edges) {
            budget.accountExtractionWork();
            if (!edge.hasStart || !edge.hasEnd)
                ++observed.edgesWithoutResolvedEndpointPair;
            if (!edge.hasCurve)
                ++observed.edgesWithoutCurveFlag;
        }
        for (const DRW_AcisFace& face : extracted.faces) {
            budget.accountExtractionWork();
            if (!face.hasSurface)
                ++observed.facesWithoutSurfaceFlag;
        }
        out = std::move(extracted);
        report = observed;
        return true;
    } catch (...) {
        out = DRW_AcisBrep();
        report = DRW_AcisProjectionReport();
        return false;
    }
}

namespace {

bool makeObserved21500RootedView(const DRW_AcisModel& source,
                                 DRW_AcisModel& view,
                                 int& failedNodeIndex) {
    failedNodeIndex = -1;
    if (!isObservedAcis21500(source.header)
        || source.nodes.size()
            > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        return false;
    const auto rootedPointerCount = [](const std::string& type)
        -> std::size_t {
        if (type == "body" || type == "lump") return 4u;
        if (type == "shell" || type == "face") return 6u;
        if (type == "loop") return 4u;
        if (type == "coedge") return 7u;
        if (type == "edge") return 5u;
        if (type == "vertex") return 3u;
        if (type == "point") return 1u;
        // ACIS 21500 pcurve records have a source-profile-specific optional
        // intcurve dependency, validated separately below.
        if (type == "pcurve") return std::numeric_limits<std::size_t>::max();
        if (type == "transform") return 0u;
        if (type == "plane-surface" || type == "cone-surface"
            || type == "torus-surface" || type == "sphere-surface"
            || type == "straight-curve" || type == "ellipse-curve"
            || type == "intcurve-curve")
            return 1u;
        return std::numeric_limits<std::size_t>::max();
    };
    try {
        DRW_AcisModel candidate = source;
        for (std::size_t index = 0u; index < candidate.nodes.size(); ++index) {
            DRW_AcisNode& node = candidate.nodes[index];
            failedNodeIndex = static_cast<int>(index);
            if (node.index != failedNodeIndex || node.type != node.record.type)
                return false;

            const bool recordPrefix = !isEndMarker(node.type)
                && node.record.tokens.size() >= 3u
                && node.record.tokens[0].tag == DRW_SabTag::EntityType
                && node.record.tokens[0].sval == node.type
                && node.record.tokens[1].tag == DRW_SabTag::Pointer
                && node.record.tokens[2].tag == DRW_SabTag::Int;
            const std::size_t expected = rootedPointerCount(node.type);
            if (expected != std::numeric_limits<std::size_t>::max()
                && !recordPrefix)
                return false;
            if (node.type == "pcurve" && !recordPrefix)
                return false;
            if (!recordPrefix)
                continue;
            const long long rawAttributePointer =
                node.record.tokens[1].ival;
            const int expectedAttributePointer = rawAttributePointer >= 0
                    && static_cast<unsigned long long>(rawAttributePointer)
                        < candidate.nodes.size()
                ? static_cast<int>(rawAttributePointer) : -1;
            if (node.refs.empty()
                || node.refs.front() != expectedAttributePointer)
                return false;
            if (expected != std::numeric_limits<std::size_t>::max()
                && node.refs.size() != expected + 1u)
                return false;
            if (node.type == "pcurve") {
                // Three source-distinct AC1024/21500 SABs have two observed
                // raw pcurve rows: the common attribute pointer plus one
                // nullable slot, optionally followed by an intcurve-curve
                // dependency. Keep this strictly structural; the embedded
                // exp_par_cur/nubs data is not interpreted here.
                if (node.refs.size() != 2u && node.refs.size() != 3u)
                    return false;
                if (node.refs.size() == 3u) {
                    const int dependency = node.refs[2];
                    if (dependency < 0
                        || static_cast<std::size_t>(dependency)
                               >= candidate.nodes.size()
                        || candidate.nodes[static_cast<std::size_t>(dependency)]
                               .type != "intcurve-curve")
                        return false;
                }
            }

            // ACIS 21500 retains this common attribute pointer in the model's
            // reference vector. The rooted reader's already admitted 21800
            // view excludes it while keeping the raw tokens and record index
            // unchanged. Only exact source row shapes above are normalized.
            node.refs.erase(node.refs.begin());
        }
        candidate.header.version = 21800;
        view = std::move(candidate);
        failedNodeIndex = -1;
        return true;
    } catch (...) {
        return false;
    }
}

} // namespace

static bool drw_extractAcisBodyWireframesImpl(
    const DRW_AcisModel& model, std::vector<DRW_AcisBodyProjection>& out,
    DRW_AcisRootedProjectionReport& report,
    const DRW_SabParseLimits& limits, bool observed21500Profile) {
    out.clear();
    report = DRW_AcisRootedProjectionReport();
    report.failure = DRW_AcisProjectionFailure::InvalidModel;
    SabParseBudget budget(limits);
    const auto fail = [&](DRW_AcisProjectionFailure failure, int nodeIndex,
                          std::size_t pointerOrdinal =
                              std::numeric_limits<std::size_t>::max()) {
        report.failure = failure;
        report.failedNodeIndex = nodeIndex;
        report.failedPointerOrdinal = pointerOrdinal;
    };
    if (isObservedAcis21500(model.header)) {
        DRW_AcisModel rootedView;
        int failedNodeIndex = -1;
        if (!makeObserved21500RootedView(model, rootedView, failedNodeIndex)) {
            fail(failedNodeIndex < 0
                     ? DRW_AcisProjectionFailure::UnsupportedProfile
                     : DRW_AcisProjectionFailure::InvalidModel,
                 failedNodeIndex);
            return false;
        }
        const bool projected = drw_extractAcisBodyWireframesImpl(
            rootedView, out, report, limits, true);
        const auto hasObservedRecordPrefix = [&model](int nodeIndex) {
            if (nodeIndex < 0
                || static_cast<std::size_t>(nodeIndex) >= model.nodes.size())
                return false;
            const DRW_SabRecord& record =
                model.nodes[static_cast<std::size_t>(nodeIndex)].record;
            return !isEndMarker(record.type) && record.tokens.size() >= 3u
                && record.tokens[0].tag == DRW_SabTag::EntityType
                && record.tokens[0].sval == record.type
                && record.tokens[1].tag == DRW_SabTag::Pointer
                && record.tokens[2].tag == DRW_SabTag::Int;
        };
        // The internal rooted walker uses the 21800 semantic reference rows.
        // Restore the skipped common attribute-pointer slot in public source
        // ordinals so graph links and failures still address the 21500 row.
        for (DRW_AcisBodyProjection& body : out) {
            for (DRW_AcisBodyGraphLink& link : body.graphLinks) {
                if (hasObservedRecordPrefix(link.sourceNodeIndex))
                    ++link.pointerOrdinal;
            }
        }
        if (report.failedPointerOrdinal
                != std::numeric_limits<std::size_t>::max()
            && hasObservedRecordPrefix(report.failedNodeIndex))
            ++report.failedPointerOrdinal;
        return projected;
    }
    try {
        if (model.header.signature != "ACIS BinaryFile"
            || model.header.version != 21800) {
            fail(DRW_AcisProjectionFailure::UnsupportedProfile, -1);
            return false;
        }
        if (model.nodes.size()
            > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
            fail(DRW_AcisProjectionFailure::ResourceLimit, -1);
            return false;
        }

        // The resolved model already owns the ordered pointer vector for
        // every node. Validate its correspondence with the source tokens only
        // once, then reuse that immutable vector throughout the rooted walk.
        // The prior helper rebuilt a temporary vector on every owner check,
        // cycle pass, and body traversal, multiplying both scans and item
        // budget on shared graphs.
        struct PointerRowView {
            const std::vector<int>* refs = nullptr;

            explicit operator bool() const { return refs != nullptr; }
            std::size_t size() const { return refs ? refs->size() : 0u; }
            int operator[](std::size_t ordinal) const {
                return (*refs)[ordinal];
            }
        };
        std::set<int> validatedPointerRows;
        const auto readPointers = [&](int sourceIndex) -> PointerRowView {
            if (sourceIndex < 0
                || static_cast<std::size_t>(sourceIndex) >= model.nodes.size()) {
                fail(DRW_AcisProjectionFailure::InvalidReference, sourceIndex);
                return PointerRowView();
            }
            const DRW_AcisNode& source =
                model.nodes[static_cast<std::size_t>(sourceIndex)];
            if (source.index != sourceIndex
                || source.type != source.record.type) {
                fail(DRW_AcisProjectionFailure::InvalidModel, sourceIndex);
                return PointerRowView();
            }
            if (validatedPointerRows.find(sourceIndex)
                == validatedPointerRows.end()) {
                std::size_t ordinal = 0;
                const std::size_t dataTokenStart =
                    semanticTokenStart(model.header, source.record);
                for (std::size_t tokenIndex =
                         dataTokenStart;
                     tokenIndex < source.record.tokens.size(); ++tokenIndex) {
                    const DRW_SabToken& token =
                        source.record.tokens[tokenIndex];
                    budget.accountExtractionWork();
                    if (token.tag != DRW_SabTag::Pointer)
                        continue;
                    if (ordinal >= source.refs.size()) {
                        fail(DRW_AcisProjectionFailure::InvalidReference,
                             sourceIndex, ordinal);
                        return PointerRowView();
                    }
                    const int resolved = source.refs[ordinal];
                    if (token.ival == -1) {
                        if (resolved != -1) {
                            fail(DRW_AcisProjectionFailure::InvalidReference,
                                 sourceIndex, ordinal);
                            return PointerRowView();
                        }
                    } else if (token.ival < 0
                               || static_cast<unsigned long long>(token.ival)
                                      >= model.nodes.size()
                               || resolved != static_cast<int>(token.ival)) {
                        fail(DRW_AcisProjectionFailure::InvalidReference,
                             sourceIndex, ordinal);
                        return PointerRowView();
                    }
                    ++ordinal;
                }
                if (ordinal != source.refs.size()) {
                    fail(DRW_AcisProjectionFailure::InvalidReference,
                         sourceIndex, ordinal);
                    return PointerRowView();
                }
                if (!admitSetItem(validatedPointerRows, sourceIndex, budget)) {
                    fail(DRW_AcisProjectionFailure::InvalidModel, sourceIndex);
                    return PointerRowView();
                }
            }
            return PointerRowView{&source.refs};
        };

        const auto expectedPointerCount = [](const std::string& type)
            -> std::size_t {
            if (type == "body" || type == "lump") return 4u;
            if (type == "shell" || type == "face") return 6u;
            if (type == "loop") return 4u;
            if (type == "coedge") return 7u;
            if (type == "edge") return 5u;
            if (type == "vertex") return 3u;
            if (type == "point") return 1u;
            if (type == "transform") return 0u;
            if (type == "plane-surface" || type == "cone-surface"
                || type == "torus-surface" || type == "sphere-surface"
                || type == "straight-curve"
                || type == "ellipse-curve" || type == "intcurve-curve")
                return 1u;
            return std::numeric_limits<std::size_t>::max();
        };
        const auto typeMatches = [&](int index, const std::string& expected) {
            if (index < 0 || static_cast<std::size_t>(index) >= model.nodes.size())
                return false;
            const std::string& actual =
                model.nodes[static_cast<std::size_t>(index)].type;
            if (expected == "curve") return endsWith(actual, "curve");
            if (expected == "surface") return endsWith(actual, "surface");
            return actual == expected;
        };
        const auto supportedCurve = [](const std::string& type) {
            return type == "straight-curve" || type == "ellipse-curve"
                || type == "intcurve-curve";
        };
        const auto supportedSurface = [](const std::string& type) {
            return type == "plane-surface" || type == "cone-surface"
                || type == "torus-surface" || type == "sphere-surface";
        };
        const auto ownerMatches = [&](int childIndex, std::size_t ordinal,
                                      int expectedOwner) {
            const PointerRowView childPointers = readPointers(childIndex);
            if (!childPointers)
                return false;
            if (ordinal >= childPointers.size()) {
                fail(DRW_AcisProjectionFailure::InvalidReference,
                     childIndex, ordinal);
                return false;
            }
            const std::size_t expectedCount = expectedPointerCount(
                model.nodes[static_cast<std::size_t>(childIndex)].type);
            if (expectedCount != std::numeric_limits<std::size_t>::max()
                && childPointers.size() != expectedCount) {
                fail(DRW_AcisProjectionFailure::InvalidModel, childIndex);
                return false;
            }
            const int owner = childPointers[ordinal];
            if (owner >= 0 && expectedOwner >= 0
                && owner != expectedOwner) {
                fail(DRW_AcisProjectionFailure::OwnerMismatch, childIndex,
                     ordinal);
                return false;
            }
            return true;
        };

        // Index every parsed lump's exact ordinal-3 body owner once. The
        // source-ordered index is shared by all rooted body projections so a
        // partial model-wide census cannot accidentally match a body chain.
        std::map<int, std::vector<int>> lumpNodeIndicesByBody;
        std::size_t unclassifiedLumpOwnerCount = 0u;
        int firstUnclassifiedLumpOwnerNodeIndex = -1;
        for (std::size_t sourceIndex = 0u;
             sourceIndex < model.nodes.size(); ++sourceIndex) {
            budget.accountExtractionWork();
            const DRW_AcisNode& source = model.nodes[sourceIndex];
            if (source.type != "lump")
                continue;
            const auto markUnclassified = [&]() {
                ++unclassifiedLumpOwnerCount;
                if (firstUnclassifiedLumpOwnerNodeIndex < 0)
                    firstUnclassifiedLumpOwnerNodeIndex =
                        static_cast<int>(sourceIndex);
            };
            if (source.index != static_cast<int>(sourceIndex)
                || source.type != source.record.type
                || source.refs.size() != 4u) {
                markUnclassified();
                continue;
            }
            const int bodyIndex = source.refs[3u];
            const DRW_AcisNode* body = nodeAt(model, bodyIndex);
            if (!body || body->type != "body") {
                markUnclassified();
                continue;
            }
            auto indexed = lumpNodeIndicesByBody.find(bodyIndex);
            if (indexed == lumpNodeIndicesByBody.end()) {
                budget.accountOutputItems(2u); // map entry + vector object
                indexed = lumpNodeIndicesByBody.emplace(
                    bodyIndex, std::vector<int>()).first;
            }
            budget.accountOutputItems();
            indexed->second.push_back(static_cast<int>(sourceIndex));
        }

        DRW_AcisRootedProjectionReport observed;
        std::vector<DRW_AcisBodyProjection> projections;
        std::set<int> reachedByAnyBody;
        int activeNodeIndex = -1;
        for (std::size_t rootOrdinal = 0; rootOrdinal < model.nodes.size();
             ++rootOrdinal) {
            budget.accountExtractionWork();
            const DRW_AcisNode& root = model.nodes[rootOrdinal];
            if (root.type != "body")
                continue;
            const int bodyIndex = static_cast<int>(rootOrdinal);
            activeNodeIndex = bodyIndex;
            if (root.index != bodyIndex || root.type != root.record.type) {
                fail(DRW_AcisProjectionFailure::InvalidModel, bodyIndex);
                return false;
            }

            ++observed.bodyCount;
            DRW_AcisBodyProjection projection;
            projection.bodyNodeIndex = bodyIndex;
            projection.report.bodyRootSelected = true;
            std::set<int> discovered;
            std::set<int> queued;
            std::set<int> unsupportedPatterns;
            std::set<int> unsupportedWires;
            std::set<int> unsupportedSubshells;
            std::set<int> unsupportedPCurves;
            std::set<int> unsupportedCurves;
            std::set<int> unsupportedSurfaces;
            std::set<int> unsupportedLinkRows;
            std::vector<int> pending;
            std::size_t pendingIndex = 0;
            const auto admit = [&](int index, bool traverse) {
                if (index < 0)
                    return true;
                if (static_cast<std::size_t>(index) >= model.nodes.size()) {
                    fail(DRW_AcisProjectionFailure::InvalidReference,
                         activeNodeIndex);
                    return false;
                }
                if (admitSetItem(discovered, index, budget)) {
                    budget.accountOutputItems();
                    projection.reachableNodeIndices.push_back(index);
                    if (!admitSetItem(reachedByAnyBody, index, budget))
                        ++observed.multiplyRootedNodeCount;
                }
                if (traverse && admitSetItem(queued, index, budget)) {
                    budget.accountOutputItems();
                    pending.push_back(index);
                }
                return true;
            };
            const auto addTarget = [&](PointerRowView pointers,
                                       std::size_t ordinal,
                                       const std::string& expected,
                                       bool traverse) {
                if (ordinal >= pointers.size()) {
                    fail(DRW_AcisProjectionFailure::InvalidModel,
                         activeNodeIndex, ordinal);
                    return false;
                }
                const int target = pointers[ordinal];
                if (target < 0)
                    return true;
                if (!typeMatches(target, expected)) {
                    fail(DRW_AcisProjectionFailure::InvalidReference,
                         activeNodeIndex, ordinal);
                    return false;
                }
                return admit(target, traverse);
            };
            const auto mark = [&](int index, std::set<int>& values) {
                if (index >= 0) {
                    admitSetItem(values, index, budget);
                    admitSetItem(unsupportedLinkRows, index, budget);
                }
            };
            const auto checkOwner = [&](int child, std::size_t ordinal,
                                        int owner) {
                return ownerMatches(child, ordinal, owner);
            };

            PointerRowView bodyPointers;
            activeNodeIndex = bodyIndex;
            bodyPointers = readPointers(bodyIndex);
            if (!bodyPointers
                || bodyPointers.size() != 4u || !admit(bodyIndex, true)) {
                if (report.failure == DRW_AcisProjectionFailure::InvalidModel)
                    fail(DRW_AcisProjectionFailure::InvalidModel, bodyIndex);
                return false;
            }
            if (bodyPointers[1] < 0)
                ++observed.bodiesWithoutSupportedLump;
            if (bodyPointers[3] >= 0) {
                if (!typeMatches(bodyPointers[3], "transform")) {
                    fail(DRW_AcisProjectionFailure::InvalidReference,
                         bodyIndex, 3u);
                    return false;
                }
                projection.bodyTransformNodeIndex = bodyPointers[3];
                projection.report.bodyTransformPresent = true;
                const DRW_AcisNode& transformNode = model.nodes[
                    static_cast<std::size_t>(bodyPointers[3])];
                projection.transform.sourceNodeIndex = bodyPointers[3];
                projection.transform.state = DRW_AcisTransformState::NotParsed;
                projection.transform.pointerResolved = true;
                const std::size_t tokenCapacity =
                    budget.tokenCapacityTarget(
                        0u, transformNode.record.tokens.size());
                budget.accountTokenCapacity(0u, tokenCapacity);
                budget.accountOutputItems(
                    transformNode.record.tokens.size());
                projection.transform.rawTokens.reserve(
                    tokenCapacity);
                std::size_t tokenIndex = 0u;
                const std::size_t semanticTokenIndex =
                    semanticTokenStart(model.header, transformNode.record);
                std::size_t coordinateVectorCount = 0u;
                for (const DRW_SabToken& token : transformNode.record.tokens) {
                    budget.accountExtractionWork();
                    budget.accountString(token.sval.size());
                    projection.transform.rawTokens.push_back(token);
                    const bool semanticToken =
                        tokenIndex >= semanticTokenIndex;
                    if (semanticToken
                        && (token.tag == DRW_SabTag::LocationVec
                        || token.tag == DRW_SabTag::DirectionVec)
                        )
                        ++coordinateVectorCount;
                    if (semanticToken
                        && !projection.transform.rawLiteralPresent
                        && token.tag == DRW_SabTag::LiteralStr) {
                        budget.accountString(token.sval.size());
                        projection.transform.rawLiteral = token.sval;
                        projection.transform.rawLiteralPresent = true;
                        projection.transform.rawLiteralTokenIndex =
                            tokenIndex;
                    }
                    ++tokenIndex;
                }
                std::array<double, 12> candidateComponents {};
                const TransformCandidateProfile candidateProfile =
                    projection.transform.rawLiteralPresent
                        ? parseTransformComponents(
                              projection.transform.rawLiteral,
                              candidateComponents, budget)
                        : TransformCandidateProfile::Invalid;
                if (candidateProfile
                    == TransformCandidateProfile::TwelveValues) {
                    projection.transform.candidateComponents =
                        candidateComponents;
                    projection.transform.candidateComponentsPresent = true;
                    projection.transform.state =
                        DRW_AcisTransformState::ParsedUnapplied;
                } else if (coordinateVectorCount >= 3u) {
                    // A structured vector payload can also contain literal
                    // hint strings. Do not mistake its first string for the
                    // numeric long-string profile.
                    projection.transform.state =
                        DRW_AcisTransformState::UnsupportedVariant;
                } else if (candidateProfile
                           == TransformCandidateProfile::ThirteenValues) {
                    projection.transform.state =
                        DRW_AcisTransformState::UnsupportedVariant;
                } else if (projection.transform.rawLiteralPresent) {
                    projection.transform.state = DRW_AcisTransformState::Invalid;
                } else if (!projection.transform.rawTokens.empty()) {
                    // SAB implementations also expose transform data as
                    // coordinate triplets plus scalar/hint tokens. Keep this
                    // bounded decoded shape available without guessing how it
                    // maps to the twelve-value profile.
                    projection.transform.state =
                        DRW_AcisTransformState::UnsupportedVariant;
                } else {
                    projection.transform.state = DRW_AcisTransformState::Invalid;
                }
            }

            while (pendingIndex < pending.size()) {
                budget.accountExtractionWork();
                const int nodeIndex = pending[pendingIndex++];
                activeNodeIndex = nodeIndex;
                // queued admits each source index once before it enters this
                // worklist, so this traversal cannot dequeue duplicates.
                const DRW_AcisNode& node =
                    model.nodes[static_cast<std::size_t>(nodeIndex)];
                if (node.index != nodeIndex || node.type != node.record.type) {
                    fail(DRW_AcisProjectionFailure::InvalidModel, nodeIndex);
                    return false;
                }
                const PointerRowView pointers = readPointers(nodeIndex);
                if (!pointers)
                    return false;
                const std::size_t count = expectedPointerCount(node.type);
                if (count != std::numeric_limits<std::size_t>::max()
                    && pointers.size() != count) {
                    fail(DRW_AcisProjectionFailure::InvalidModel, nodeIndex);
                    return false;
                }
                for (std::size_t ordinal = 0; ordinal < pointers.size(); ++ordinal) {
                    budget.accountOutputItems();
                    projection.graphLinks.push_back(
                        {nodeIndex, ordinal, pointers[ordinal]});
                }

                // ACIS 21800 includes the leading pattern pointer on these
                // supported record families. Pattern semantics stay partial.
                if (node.type != "transform") {
                    if (!addTarget(pointers, 0u, "pattern", false))
                        return false;
                    mark(pointers[0], unsupportedPatterns);
                }

                if (node.type == "body") {
                    if (!addTarget(pointers, 1u, "lump", true)
                        || !addTarget(pointers, 3u, "transform", true))
                        return false;
                    if (pointers[2] >= 0) {
                        if (!addTarget(pointers, 2u, "wire", false))
                            return false;
                        mark(pointers[2], unsupportedWires);
                    }
                } else if (node.type == "lump") {
                    if (pointers[3] >= 0 && pointers[3] != bodyIndex) {
                        fail(DRW_AcisProjectionFailure::OwnerMismatch,
                             nodeIndex, 3u);
                        return false;
                    }
                    if (!addTarget(pointers, 1u, "lump", true)
                        || !addTarget(pointers, 2u, "shell", true))
                        return false;
                    if (pointers[1] >= 0
                        && !checkOwner(pointers[1], 3u, bodyIndex))
                        return false;
                    if (pointers[2] >= 0
                        && !checkOwner(pointers[2], 5u, nodeIndex))
                        return false;
                } else if (node.type == "shell") {
                    if (pointers[5] >= 0) {
                        if (!addTarget(pointers, 5u, "lump", false))
                            return false;
                        const PointerRowView lumpPointers =
                            readPointers(pointers[5]);
                        if (!lumpPointers
                            || lumpPointers.size() != 4u) {
                            if (report.failure
                                == DRW_AcisProjectionFailure::InvalidModel)
                                fail(DRW_AcisProjectionFailure::InvalidModel,
                                     pointers[5]);
                            return false;
                        }
                        if (lumpPointers[3] >= 0
                            && lumpPointers[3] != bodyIndex) {
                            fail(DRW_AcisProjectionFailure::OwnerMismatch,
                                 pointers[5], 3u);
                            return false;
                        }
                    }
                    if (!addTarget(pointers, 1u, "shell", true)
                        || !addTarget(pointers, 3u, "face", true))
                        return false;
                    if (pointers[1] >= 0
                        && !checkOwner(pointers[1], 5u, pointers[5]))
                        return false;
                    if (pointers[3] >= 0
                        && !checkOwner(pointers[3], 3u, nodeIndex))
                        return false;
                    if (pointers[2] >= 0) {
                        if (!addTarget(pointers, 2u, "subshell", false))
                            return false;
                        mark(pointers[2], unsupportedSubshells);
                    }
                    if (pointers[4] >= 0) {
                        if (!addTarget(pointers, 4u, "wire", false))
                            return false;
                        mark(pointers[4], unsupportedWires);
                    }
                } else if (node.type == "face") {
                    if (pointers[3] >= 0) {
                        if (!addTarget(pointers, 3u, "shell", false))
                            return false;
                        const PointerRowView shellPointers =
                            readPointers(pointers[3]);
                        if (!shellPointers
                            || shellPointers.size() != 6u) {
                            if (report.failure
                                == DRW_AcisProjectionFailure::InvalidModel)
                                fail(DRW_AcisProjectionFailure::InvalidModel,
                                     pointers[3]);
                            return false;
                        }
                        if (shellPointers[5] >= 0
                            && !checkOwner(shellPointers[5], 3u, bodyIndex))
                            return false;
                    }
                    if (!addTarget(pointers, 1u, "face", true)
                        || !addTarget(pointers, 2u, "loop", true))
                        return false;
                    if (pointers[1] >= 0
                        && !checkOwner(pointers[1], 3u, pointers[3]))
                        return false;
                    if (pointers[2] >= 0
                        && !checkOwner(pointers[2], 3u, nodeIndex))
                        return false;
                    if (pointers[4] >= 0) {
                        if (!addTarget(pointers, 4u, "subshell", false))
                            return false;
                        mark(pointers[4], unsupportedSubshells);
                    }
                    if (pointers[5] >= 0) {
                        if (!addTarget(pointers, 5u, "surface",
                                       supportedSurface(model.nodes[
                                           static_cast<std::size_t>(
                                               pointers[5])].type)))
                            return false;
                        const std::string& type = model.nodes[
                            static_cast<std::size_t>(pointers[5])].type;
                        if (!supportedSurface(type))
                            mark(pointers[5], unsupportedSurfaces);
                    }
                } else if (node.type == "loop") {
                    if (pointers[3] >= 0
                        && !addTarget(pointers, 3u, "face", false))
                        return false;
                    if (!addTarget(pointers, 1u, "loop", true)
                        || !addTarget(pointers, 2u, "coedge", true))
                        return false;
                    if (pointers[1] >= 0
                        && !checkOwner(pointers[1], 3u, pointers[3]))
                        return false;
                    if (pointers[2] >= 0
                        && !checkOwner(pointers[2], 5u, nodeIndex))
                        return false;
                } else if (node.type == "coedge") {
                    if (pointers[5] >= 0
                        && !addTarget(pointers, 5u, "loop", false))
                        return false;
                    for (std::size_t ordinal : {1u, 2u, 3u}) {
                        if (!addTarget(pointers, ordinal, "coedge", true))
                            return false;
                        if (ordinal != 3u && pointers[ordinal] >= 0
                            && !checkOwner(pointers[ordinal], 5u,
                                           pointers[5]))
                            return false;
                    }
                    if (!addTarget(pointers, 4u, "edge", true))
                        return false;
                    if (pointers[6] >= 0) {
                        if (!addTarget(pointers, 6u, "pcurve", false))
                            return false;
                        mark(pointers[6], unsupportedPCurves);
                        if (observed21500Profile) {
                            const PointerRowView pcurvePointers =
                                readPointers(pointers[6]);
                            if (!pcurvePointers
                                || (pcurvePointers.size() != 1u
                                    && pcurvePointers.size() != 2u)) {
                                fail(DRW_AcisProjectionFailure::InvalidModel,
                                     pointers[6]);
                                return false;
                            }
                            if (pcurvePointers.size() == 2u) {
                                if (!addTarget(pcurvePointers, 1u,
                                               "intcurve-curve", false))
                                    return false;
                                mark(pcurvePointers[1], unsupportedCurves);
                            }
                        }
                    }
                } else if (node.type == "edge") {
                    if (!addTarget(pointers, 1u, "vertex", true)
                        || !addTarget(pointers, 2u, "vertex", true)
                        || !addTarget(pointers, 3u, "coedge", true))
                        return false;
                    if (pointers[3] >= 0
                        && !checkOwner(pointers[3], 4u, nodeIndex))
                        return false;
                    if (pointers[4] >= 0) {
                        if (!addTarget(pointers, 4u, "curve",
                                       supportedCurve(model.nodes[
                                           static_cast<std::size_t>(
                                               pointers[4])].type)))
                            return false;
                        const std::string& type = model.nodes[
                            static_cast<std::size_t>(pointers[4])].type;
                        if (!supportedCurve(type))
                            mark(pointers[4], unsupportedCurves);
                    }
                } else if (node.type == "vertex") {
                    if (!addTarget(pointers, 1u, "edge", true)
                        || !addTarget(pointers, 2u, "point", true))
                        return false;
                } else if (node.type == "point"
                           || node.type == "transform"
                           || node.type == "straight-curve"
                           || node.type == "ellipse-curve"
                           || node.type == "intcurve-curve"
                           || node.type == "plane-surface"
                           || node.type == "cone-surface"
                           || node.type == "torus-surface"
                           || node.type == "sphere-surface") {
                    // Scalar/vector payloads remain source-indexed in model;
                    // this projection applies no transforms or units.
                } else {
                    fail(DRW_AcisProjectionFailure::InvalidModel, nodeIndex);
                    return false;
                }
            }

            // Unsupported nodes stay uninterpreted and are not traversed, but
            // their raw outgoing pointer rows are still part of the retained
            // body subgraph. Preserve each row once, including null slots.
            for (int nodeIndex : unsupportedLinkRows) {
                budget.accountExtractionWork();
                activeNodeIndex = nodeIndex;
                const PointerRowView pointers = readPointers(nodeIndex);
                if (!pointers)
                    return false;
                for (std::size_t ordinal = 0; ordinal < pointers.size();
                     ++ordinal) {
                    budget.accountOutputItems();
                    projection.graphLinks.push_back(
                        {nodeIndex, ordinal, pointers[ordinal]});
                }
            }
            activeNodeIndex = bodyIndex;

            // The ordered worklist and its membership set are traversal-only;
            // release their retained storage before cycle and geometry passes.
            std::set<int>().swap(queued);
            std::vector<int>().swap(pending);

            const auto countFunctionalCycles = [&](const std::string& type,
                                                   std::size_t pointerOrdinal,
                                                   std::size_t& cycleCount) {
                std::set<int> completed;
                for (int start : projection.reachableNodeIndices) {
                    budget.accountExtractionWork();
                    if (model.nodes[static_cast<std::size_t>(start)].type != type
                        || completed.find(start) != completed.end())
                        continue;
                    std::set<int> currentPath;
                    int current = start;
                    while (current >= 0
                           && discovered.find(current) != discovered.end()
                           && model.nodes[static_cast<std::size_t>(current)].type
                                  == type) {
                        budget.accountExtractionWork();
                        if (currentPath.find(current) != currentPath.end()) {
                            ++cycleCount;
                            budget.accountOutputItems();
                            break;
                        }
                        if (completed.find(current) != completed.end())
                            break;
                        budget.accountOutputItems();
                        currentPath.insert(current);
                        const PointerRowView pointers = readPointers(current);
                        if (!pointers
                            || pointerOrdinal >= pointers.size()) {
                            if (report.failure
                                == DRW_AcisProjectionFailure::InvalidModel)
                                fail(DRW_AcisProjectionFailure::InvalidReference,
                                     current, pointerOrdinal);
                            return false;
                        }
                        current = pointers[pointerOrdinal];
                    }
                    // currentPath already contains the unique visited nodes;
                    // replaying a parallel path vector only duplicated their
                    // retained indices before adding them to completed.
                    for (int visited : currentPath) {
                        budget.accountOutputItems();
                        completed.insert(visited);
                    }
                }
                return true;
            };
            for (const char* type : {"lump", "shell", "face", "loop"}) {
                if (!countFunctionalCycles(type, 1u,
                                           projection.nextListCycleCount))
                    return false;
            }
            if (!countFunctionalCycles("coedge", 1u,
                                       projection.coedgeNextCycleCount)
                || !countFunctionalCycles("coedge", 3u,
                                          projection.coedgePartnerCycleCount))
                return false;

            DRW_AcisBrep wireframe;
            int invalidSurfaceNodeIndex = -1;
            int invalidCurveNodeIndex = -1;
            int invalidPointNodeIndex = -1;
            if (!extractAcisWireframeImpl(model, wireframe, budget,
                                          &projection.reachableNodeIndices,
                                          &invalidSurfaceNodeIndex,
                                          &invalidCurveNodeIndex,
                                          &invalidPointNodeIndex)
                || !isFiniteProjection(wireframe, budget)) {
                fail(DRW_AcisProjectionFailure::InvalidModel,
                     invalidPointNodeIndex >= 0
                         ? invalidPointNodeIndex
                         : invalidSurfaceNodeIndex >= 0
                             ? invalidSurfaceNodeIndex
                             : invalidCurveNodeIndex >= 0
                                 ? invalidCurveNodeIndex : bodyIndex);
                return false;
            }

            projection.hasLumpChainObservation = true;
            projection.hasLumpUseIndexObservation = true;
            projection.lumpUseIndexCoversParsedLumps =
                unclassifiedLumpOwnerCount == 0u;
            projection.lumpUseIndexUnclassifiedLumpCount =
                unclassifiedLumpOwnerCount;
            projection.firstUnclassifiedLumpOwnerNodeIndex =
                firstUnclassifiedLumpOwnerNodeIndex;
            const auto lumpUses = lumpNodeIndicesByBody.find(bodyIndex);
            if (lumpUses != lumpNodeIndicesByBody.end()) {
                budget.accountOutputItems(lumpUses->second.size());
                projection.lumpUseNodeIndices = lumpUses->second;
            }

            if (!bodyPointers || bodyPointers.size() != 4u) {
                if (report.failure
                    == DRW_AcisProjectionFailure::InvalidModel)
                    fail(DRW_AcisProjectionFailure::InvalidModel, bodyIndex);
                return false;
            }
            int lumpIndex = bodyPointers[1u];
            if (lumpIndex < 0) {
                projection.lumpChainNullTerminated = true;
            } else {
                std::set<int> seenLumps;
                while (lumpIndex >= 0) {
                    budget.accountExtractionWork();
                    if (seenLumps.find(lumpIndex) != seenLumps.end()) {
                        projection.lumpChainCycleDetected = true;
                        projection.firstRepeatedLumpChainNodeIndex =
                            lumpIndex;
                        break;
                    }
                    budget.accountOutputItems(3u);
                    seenLumps.insert(lumpIndex);
                    projection.lumpNodeIndices.push_back(lumpIndex);

                    const PointerRowView lumpPointers =
                        readPointers(lumpIndex);
                    if (!lumpPointers || lumpPointers.size() != 4u) {
                        if (report.failure
                            == DRW_AcisProjectionFailure::InvalidModel)
                            fail(DRW_AcisProjectionFailure::InvalidModel,
                                 lumpIndex);
                        return false;
                    }
                    const int nextLumpIndex = lumpPointers[1u];
                    projection.lumpNextNodeIndices.push_back(nextLumpIndex);
                    if (nextLumpIndex < 0) {
                        projection.lumpChainNullTerminated = true;
                        break;
                    }
                    lumpIndex = nextLumpIndex;
                }
            }
            projection.lumpChainMatchesUseIndex =
                bodyLumpChainMatchesUseIndex(
                    projection.lumpNodeIndices,
                    projection.lumpNextNodeIndices,
                    projection.lumpUseNodeIndices,
                    projection.lumpChainNullTerminated,
                    projection.lumpChainCycleDetected,
                    projection.lumpChainUnclassifiedLinkCount,
                    projection.lumpUseIndexCoversParsedLumps, budget);

            projection.wireframe = std::move(wireframe);
            projection.report.modelNodeCount =
                projection.reachableNodeIndices.size();
            projection.report.vertexCount = projection.wireframe.vertices.size();
            projection.report.edgeCount = projection.wireframe.edges.size();
            projection.report.faceCount = projection.wireframe.faces.size();
            projection.report.unsupportedPatternNodeCount =
                unsupportedPatterns.size();
            projection.report.unsupportedWireNodeCount = unsupportedWires.size();
            projection.report.unsupportedSubshellNodeCount =
                unsupportedSubshells.size();
            projection.report.unsupportedPCurveNodeCount =
                unsupportedPCurves.size();
            projection.report.unsupportedCurveNodeCount =
                unsupportedCurves.size();
            projection.report.unsupportedSurfaceNodeCount =
                unsupportedSurfaces.size();
            for (const DRW_AcisVertex& vertex : projection.wireframe.vertices) {
                budget.accountExtractionWork();
                if (!vertex.valid)
                    ++projection.report.verticesWithoutResolvedPoint;
            }
            for (const DRW_AcisEdge& edge : projection.wireframe.edges) {
                budget.accountExtractionWork();
                if (!edge.hasStart || !edge.hasEnd)
                    ++projection.report.edgesWithoutResolvedEndpointPair;
                if (!edge.hasCurve)
                    ++projection.report.edgesWithoutCurveFlag;
            }
            for (const DRW_AcisFace& face : projection.wireframe.faces) {
                budget.accountExtractionWork();
                if (!face.hasSurface)
                    ++projection.report.facesWithoutSurfaceFlag;
                if (face.loops.empty())
                    ++projection.report.facesWithoutLoop;
            }
            projection.report.bodyTransformsApplied = false;
            projection.report.sourceUnitScaleApplied = false;
            projection.report.brepValidityChecked = false;
            projection.bodyGraphProjected = true;
            budget.accountOutputItems();
            projections.push_back(std::move(projection));
        }

        for (std::size_t index = 0; index < model.nodes.size(); ++index) {
            budget.accountExtractionWork();
            const int nodeIndex = static_cast<int>(index);
            if (reachedByAnyBody.find(nodeIndex) != reachedByAnyBody.end())
                continue;
            const std::string& type = model.nodes[index].type;
            if (type == "vertex")
                ++observed.verticesOutsideBodyRoots;
            else if (type == "edge")
                ++observed.edgesOutsideBodyRoots;
            else if (type == "face")
                ++observed.facesOutsideBodyRoots;
        }
        out = std::move(projections);
        report = observed;
        return true;
    } catch (const SabError& error) {
        out.clear();
        report = DRW_AcisRootedProjectionReport();
        report.failure = error.resourceLimitExceeded
            ? DRW_AcisProjectionFailure::ResourceLimit
            : DRW_AcisProjectionFailure::InvalidModel;
        return false;
    } catch (const std::bad_alloc&) {
        out.clear();
        report = DRW_AcisRootedProjectionReport();
        report.failure = DRW_AcisProjectionFailure::AllocationFailure;
        return false;
    } catch (...) {
        out.clear();
        report = DRW_AcisRootedProjectionReport();
        report.failure = DRW_AcisProjectionFailure::UnexpectedFailure;
        return false;
    }
}

bool drw_extractAcisBodyWireframes(
    const DRW_AcisModel& model, std::vector<DRW_AcisBodyProjection>& out,
    DRW_AcisRootedProjectionReport& report,
    const DRW_SabParseLimits& limits) {
    return drw_extractAcisBodyWireframesImpl(
        model, out, report, limits, isObservedAcis21500(model.header));
}

// ── Convenience entry: drw_decodeAcisWireframe ─────────────────────────────
