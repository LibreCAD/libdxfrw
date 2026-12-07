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

using drw_detail::finiteProductQuotient3;
using drw_detail::isFinite;
using drw_detail::projectPointToAcisEllipseCurveImpl;

namespace {

struct ScaledAcisProduct {
    double mantissa = 0.0;
    int exponent = 0;
};

bool scaledAcisProduct5(double first, double second, double third,
                        double fourth, double fifth,
                        ScaledAcisProduct& result) {
    const double factors[5] = {first, second, third, fourth, fifth};
    double mantissa = 1.0;
    int exponent = 0;
    for (double factor : factors) {
        if (!std::isfinite(factor))
            return false;
        if (factor == 0.0) {
            result = ScaledAcisProduct();
            return true;
        }
        int factorExponent = 0;
        mantissa *= std::frexp(factor, &factorExponent);
        exponent += factorExponent;
    }

    int adjustment = 0;
    mantissa = std::frexp(mantissa, &adjustment);
    result.mantissa = mantissa;
    result.exponent = exponent + adjustment;
    return true;
}

bool finiteScaledAcisSum6(const std::array<ScaledAcisProduct, 6>& terms,
                          double& result) {
    int largestExponent = std::numeric_limits<int>::min();
    for (const ScaledAcisProduct& term : terms) {
        if (term.mantissa != 0.0)
            largestExponent = std::max(largestExponent, term.exponent);
    }
    if (largestExponent == std::numeric_limits<int>::min()) {
        result = 0.0;
        return true;
    }

    double sum = 0.0;
    double correction = 0.0;
    for (const ScaledAcisProduct& term : terms) {
        if (term.mantissa == 0.0)
            continue;
        const double scaledTerm = std::ldexp(
            term.mantissa, term.exponent - largestExponent);
        const double adjustedTerm = scaledTerm - correction;
        const double nextSum = sum + adjustedTerm;
        correction = (nextSum - sum) - adjustedTerm;
        sum = nextSum;
    }
    const double candidate = std::ldexp(sum, largestExponent);
    if (!std::isfinite(candidate) || (sum != 0.0 && candidate == 0.0))
        return false;
    result = candidate;
    return true;
}

bool acisPlaneUnitNormal(const DRW_AcisFace& face,
                         DRW_Coord& unitNormal) noexcept {
    if (!face.hasSurface || face.surfaceType != DRW_AcisSurface::Plane
        || !isFinite(face.p0) || !isFinite(face.p1))
        return false;
    const double normalScale = std::max(
        std::fabs(face.p1.x),
        std::max(std::fabs(face.p1.y), std::fabs(face.p1.z)));
    if (normalScale == 0.0)
        return false;

    const DRW_Coord scaledNormal(face.p1.x / normalScale,
                                 face.p1.y / normalScale,
                                 face.p1.z / normalScale);
    const double normalLength = std::sqrt(
        scaledNormal.x * scaledNormal.x
        + scaledNormal.y * scaledNormal.y
        + scaledNormal.z * scaledNormal.z);
    if (!std::isfinite(normalLength) || normalLength == 0.0)
        return false;
    const DRW_Coord candidateNormal(scaledNormal.x / normalLength,
                                    scaledNormal.y / normalLength,
                                    scaledNormal.z / normalLength);
    unitNormal = candidateNormal;
    return true;
}

bool acisTorusUnitAxis(const DRW_AcisFace& face,
                       DRW_Coord& unitAxis) noexcept {
    if (!face.hasSurface || face.surfaceType != DRW_AcisSurface::Torus
        || !isFinite(face.p0) || !isFinite(face.p1)
        || !std::isfinite(face.majorRadius)
        || !std::isfinite(face.minorRadius)
        || face.majorRadius <= 0.0
        || face.minorRadius <= 0.0)
        return false;

    const double axisScale = std::max(
        std::fabs(face.p1.x),
        std::max(std::fabs(face.p1.y), std::fabs(face.p1.z)));
    if (axisScale == 0.0)
        return false;

    const DRW_Coord scaledAxis(face.p1.x / axisScale,
                               face.p1.y / axisScale,
                               face.p1.z / axisScale);
    const double axisLength = std::sqrt(
        scaledAxis.x * scaledAxis.x + scaledAxis.y * scaledAxis.y
        + scaledAxis.z * scaledAxis.z);
    if (!std::isfinite(axisLength) || axisLength == 0.0)
        return false;

    unitAxis = DRW_Coord(scaledAxis.x / axisLength,
                         scaledAxis.y / axisLength,
                         scaledAxis.z / axisLength);
    return true;
}

bool acisCylinderSurfaceFrame(const DRW_AcisFace& face,
                              DRW_Coord& unitAxis,
                              double& radius) noexcept {
    // The ACIS cone-surface representation also covers the circular-cylinder
    // special case. Keep this helper on the exact profile emitted by the
    // pinned peer writer; other ratios/angles remain unsupported here.
    if (!face.hasSurface || face.surfaceType != DRW_AcisSurface::Cone
        || !isFinite(face.p0) || !isFinite(face.p1) || !isFinite(face.p2)
        || !std::isfinite(face.ratio) || face.ratio != 1.0
        || !std::isfinite(face.sineAngle) || face.sineAngle != 0.0
        || !std::isfinite(face.cosineAngle) || face.cosineAngle != 1.0)
        return false;

    const double axisScale = std::max(
        std::fabs(face.p1.x),
        std::max(std::fabs(face.p1.y), std::fabs(face.p1.z)));
    if (axisScale == 0.0)
        return false;
    const DRW_Coord scaledAxis(face.p1.x / axisScale,
                               face.p1.y / axisScale,
                               face.p1.z / axisScale);
    const double axisLength = std::sqrt(
        scaledAxis.x * scaledAxis.x + scaledAxis.y * scaledAxis.y
        + scaledAxis.z * scaledAxis.z);
    if (!std::isfinite(axisLength) || axisLength == 0.0)
        return false;

    const double radiusScale = std::max(
        std::fabs(face.p2.x),
        std::max(std::fabs(face.p2.y), std::fabs(face.p2.z)));
    if (radiusScale == 0.0)
        return false;
    const DRW_Coord scaledMajorAxis(face.p2.x / radiusScale,
                                    face.p2.y / radiusScale,
                                    face.p2.z / radiusScale);
    const double scaledRadius = std::sqrt(
        scaledMajorAxis.x * scaledMajorAxis.x
        + scaledMajorAxis.y * scaledMajorAxis.y
        + scaledMajorAxis.z * scaledMajorAxis.z);
    double candidateRadius = 0.0;
    if (!std::isfinite(scaledRadius) || scaledRadius == 0.0
        || !finiteProductQuotient3(radiusScale, scaledRadius, 1.0,
                                   1.0, 1.0, candidateRadius)
        || candidateRadius <= 0.0)
        return false;

    unitAxis = DRW_Coord(scaledAxis.x / axisLength,
                         scaledAxis.y / axisLength,
                         scaledAxis.z / axisLength);
    radius = candidateRadius;
    return true;
}

bool acisConeSurfaceFrame(const DRW_AcisFace& face, double frameTolerance,
                          DRW_Coord& unitAxis, DRW_Coord& unitMajor,
                          DRW_Coord& unitMinor,
                          DRW_Coord& scaledProjectedMajor,
                          double& majorScale,
                          double& projectedMajorLength) noexcept {
    if (!face.hasSurface || face.surfaceType != DRW_AcisSurface::Cone
        || !isFinite(face.p0) || !isFinite(face.p1) || !isFinite(face.p2)
        || !std::isfinite(face.ratio) || face.ratio <= 0.0
        || !std::isfinite(face.sineAngle)
        || !std::isfinite(face.cosineAngle)
        || face.cosineAngle <= 0.0
        || !std::isfinite(frameTolerance) || frameTolerance < 0.0)
        return false;

    const double angleLength = std::hypot(face.sineAngle,
                                          face.cosineAngle);
    if (!std::isfinite(angleLength)
        || std::fabs(angleLength - 1.0) > frameTolerance)
        return false;

    const double axisScale = std::max(
        std::fabs(face.p1.x),
        std::max(std::fabs(face.p1.y), std::fabs(face.p1.z)));
    majorScale = std::max(
        std::fabs(face.p2.x),
        std::max(std::fabs(face.p2.y), std::fabs(face.p2.z)));
    if (axisScale == 0.0 || majorScale == 0.0)
        return false;

    const DRW_Coord scaledAxis(face.p1.x / axisScale,
                               face.p1.y / axisScale,
                               face.p1.z / axisScale);
    const double axisLength = std::sqrt(
        scaledAxis.x * scaledAxis.x + scaledAxis.y * scaledAxis.y
        + scaledAxis.z * scaledAxis.z);
    if (!std::isfinite(axisLength) || axisLength == 0.0)
        return false;
    const DRW_Coord candidateAxis(scaledAxis.x / axisLength,
                                  scaledAxis.y / axisLength,
                                  scaledAxis.z / axisLength);

    const DRW_Coord scaledMajor(face.p2.x / majorScale,
                                face.p2.y / majorScale,
                                face.p2.z / majorScale);
    const double majorLength = std::sqrt(
        scaledMajor.x * scaledMajor.x + scaledMajor.y * scaledMajor.y
        + scaledMajor.z * scaledMajor.z);
    if (!std::isfinite(majorLength) || majorLength == 0.0)
        return false;
    const double axialMajorComponent = scaledMajor.x * candidateAxis.x
        + scaledMajor.y * candidateAxis.y
        + scaledMajor.z * candidateAxis.z;
    if (!std::isfinite(axialMajorComponent)
        || std::fabs(axialMajorComponent) / majorLength > frameTolerance)
        return false;

    const DRW_Coord projectedMajor(
        scaledMajor.x - axialMajorComponent * candidateAxis.x,
        scaledMajor.y - axialMajorComponent * candidateAxis.y,
        scaledMajor.z - axialMajorComponent * candidateAxis.z);
    projectedMajorLength = std::sqrt(
        projectedMajor.x * projectedMajor.x
        + projectedMajor.y * projectedMajor.y
        + projectedMajor.z * projectedMajor.z);
    if (!std::isfinite(projectedMajorLength)
        || projectedMajorLength == 0.0)
        return false;

    const DRW_Coord candidateMajor(
        projectedMajor.x / projectedMajorLength,
        projectedMajor.y / projectedMajorLength,
        projectedMajor.z / projectedMajorLength);
    DRW_Coord candidateMinor(
        candidateAxis.y * candidateMajor.z
            - candidateAxis.z * candidateMajor.y,
        candidateAxis.z * candidateMajor.x
            - candidateAxis.x * candidateMajor.z,
        candidateAxis.x * candidateMajor.y
            - candidateAxis.y * candidateMajor.x);
    const double minorLength = std::sqrt(
        candidateMinor.x * candidateMinor.x
        + candidateMinor.y * candidateMinor.y
        + candidateMinor.z * candidateMinor.z);
    if (!std::isfinite(minorLength) || minorLength == 0.0)
        return false;
    candidateMinor.x /= minorLength;
    candidateMinor.y /= minorLength;
    candidateMinor.z /= minorLength;

    unitAxis = candidateAxis;
    unitMajor = candidateMajor;
    unitMinor = candidateMinor;
    scaledProjectedMajor = projectedMajor;
    return true;
}

bool acisCylinderAxisAlignedCoordinate(const DRW_Coord& unitAxis,
                                       unsigned int& axisCoordinate) noexcept {
    if (std::fabs(unitAxis.x) == 1.0 && unitAxis.y == 0.0
        && unitAxis.z == 0.0) {
        axisCoordinate = 0u;
        return true;
    }
    if (unitAxis.x == 0.0 && std::fabs(unitAxis.y) == 1.0
        && unitAxis.z == 0.0) {
        axisCoordinate = 1u;
        return true;
    }
    if (unitAxis.x == 0.0 && unitAxis.y == 0.0
        && std::fabs(unitAxis.z) == 1.0) {
        axisCoordinate = 2u;
        return true;
    }
    return false;
}

bool acisCylinderAxisAlignedRadial(const DRW_Coord& point,
                                   const DRW_Coord& origin,
                                   unsigned int axisCoordinate,
                                   DRW_Coord& radialDirection,
                                   double* radialDistance) noexcept {
    if (axisCoordinate > 2u || !isFinite(point) || !isFinite(origin))
        return false;

    // Isolate perpendicular components before normalization. Scaling the full
    // delta by a much larger axial coordinate can underflow a valid radius.
    const DRW_Coord radial = axisCoordinate == 0u
        ? DRW_Coord(0.0, point.y - origin.y, point.z - origin.z)
        : axisCoordinate == 1u
            ? DRW_Coord(point.x - origin.x, 0.0, point.z - origin.z)
            : DRW_Coord(point.x - origin.x, point.y - origin.y, 0.0);
    if (!isFinite(radial))
        return false;
    const double radialScale = std::max(
        std::fabs(radial.x),
        std::max(std::fabs(radial.y), std::fabs(radial.z)));
    if (radialScale == 0.0) {
        radialDirection = DRW_Coord(0.0, 0.0, 0.0);
        if (radialDistance)
            *radialDistance = 0.0;
        return true;
    }

    const DRW_Coord scaledRadial(radial.x / radialScale,
                                 radial.y / radialScale,
                                 radial.z / radialScale);
    const double scaledLength = std::sqrt(
        scaledRadial.x * scaledRadial.x
        + scaledRadial.y * scaledRadial.y
        + scaledRadial.z * scaledRadial.z);
    if (!std::isfinite(scaledLength) || scaledLength == 0.0)
        return false;
    if (radialDistance
        && !finiteProductQuotient3(radialScale, scaledLength, 1.0,
                                   1.0, 1.0, *radialDistance))
        return false;

    radialDirection = DRW_Coord(scaledRadial.x / scaledLength,
                                scaledRadial.y / scaledLength,
                                scaledRadial.z / scaledLength);
    return isFinite(radialDirection);
}

bool acisCylinderSignedDistance(const DRW_AcisFace& face,
                                const DRW_Coord& point,
                                const DRW_Coord& unitAxis, double radius,
                                double& signedDistance) noexcept {
    const DRW_Coord delta(point.x - face.p0.x,
                          point.y - face.p0.y,
                          point.z - face.p0.z);
    unsigned int axisCoordinate = 0u;
    if (acisCylinderAxisAlignedCoordinate(unitAxis, axisCoordinate)) {
        DRW_Coord radialDirection;
        double radialDistance = 0.0;
        if (acisCylinderAxisAlignedRadial(point, face.p0, axisCoordinate,
                                          radialDirection,
                                          &radialDistance)) {
            const double candidateDistance = radialDistance - radius;
            if (std::isfinite(candidateDistance)) {
                signedDistance = candidateDistance;
                return true;
            }
        }
    }

    if (isFinite(delta)) {
        const double deltaScale = std::max(
            std::fabs(delta.x),
            std::max(std::fabs(delta.y), std::fabs(delta.z)));
        if (deltaScale == 0.0) {
            signedDistance = -radius;
            return true;
        }
        const DRW_Coord scaledDelta(delta.x / deltaScale,
                                    delta.y / deltaScale,
                                    delta.z / deltaScale);
        const double axial = scaledDelta.x * unitAxis.x
            + scaledDelta.y * unitAxis.y + scaledDelta.z * unitAxis.z;
        const DRW_Coord radial(scaledDelta.x - axial * unitAxis.x,
                               scaledDelta.y - axial * unitAxis.y,
                               scaledDelta.z - axial * unitAxis.z);
        const double radialFractionLength = std::sqrt(
            radial.x * radial.x + radial.y * radial.y
            + radial.z * radial.z);
        double radialDistance = 0.0;
        if (std::isfinite(radialFractionLength)
            && finiteProductQuotient3(deltaScale, radialFractionLength, 1.0,
                                      1.0, 1.0, radialDistance)) {
            const double candidateDistance = radialDistance - radius;
            if (std::isfinite(candidateDistance)) {
                signedDistance = candidateDistance;
                return true;
            }
        }
    }

    const double coordinateScale = std::max(
        std::max(std::fabs(point.x),
                 std::max(std::fabs(point.y), std::fabs(point.z))),
        std::max(
            std::max(std::fabs(face.p0.x),
                     std::max(std::fabs(face.p0.y), std::fabs(face.p0.z))),
            radius));
    if (coordinateScale == 0.0 || !std::isfinite(coordinateScale))
        return false;

    const DRW_Coord scaledDelta = isFinite(delta)
        ? DRW_Coord(delta.x / coordinateScale, delta.y / coordinateScale,
                    delta.z / coordinateScale)
        : DRW_Coord(point.x / coordinateScale - face.p0.x / coordinateScale,
                    point.y / coordinateScale - face.p0.y / coordinateScale,
                    point.z / coordinateScale - face.p0.z / coordinateScale);
    const double deltaScale = std::max(
        std::fabs(scaledDelta.x),
        std::max(std::fabs(scaledDelta.y), std::fabs(scaledDelta.z)));
    if (!isFinite(scaledDelta) || deltaScale == 0.0
        || !std::isfinite(deltaScale))
        return false;

    const DRW_Coord normalizedDelta(scaledDelta.x / deltaScale,
                                    scaledDelta.y / deltaScale,
                                    scaledDelta.z / deltaScale);
    const double axial = normalizedDelta.x * unitAxis.x
        + normalizedDelta.y * unitAxis.y
        + normalizedDelta.z * unitAxis.z;
    const DRW_Coord radial(normalizedDelta.x - axial * unitAxis.x,
                           normalizedDelta.y - axial * unitAxis.y,
                           normalizedDelta.z - axial * unitAxis.z);
    const double radialFractionLength = std::sqrt(
        radial.x * radial.x + radial.y * radial.y
        + radial.z * radial.z);
    const double scaledRadialDistance = deltaScale * radialFractionLength;
    const double scaledSignedDistance = scaledRadialDistance
        - radius / coordinateScale;
    if (!std::isfinite(scaledSignedDistance))
        return false;

    double candidateDistance = 0.0;
    if (!finiteProductQuotient3(coordinateScale, scaledSignedDistance, 1.0,
                                1.0, 1.0, candidateDistance))
        return false;
    signedDistance = candidateDistance;
    return true;
}

bool acisProjectPointToCylinder(const DRW_AcisFace& face,
                                const DRW_Coord& point,
                                const DRW_Coord& unitAxis, double radius,
                                DRW_Coord& projectedPoint) noexcept {
    const DRW_Coord delta(point.x - face.p0.x,
                          point.y - face.p0.y,
                          point.z - face.p0.z);
    const double pointScale = std::max(
        std::fabs(point.x), std::max(std::fabs(point.y), std::fabs(point.z)));
    const double originScale = std::max(
        std::fabs(face.p0.x),
        std::max(std::fabs(face.p0.y), std::fabs(face.p0.z)));
    double workScale = std::max(std::max(pointScale, originScale), radius);
    if (isFinite(delta)) {
        workScale = std::max(
            workScale,
            std::max(std::fabs(delta.x),
                     std::max(std::fabs(delta.y), std::fabs(delta.z))));
    }
    if (workScale == 0.0 || !std::isfinite(workScale))
        return false;

    const DRW_Coord scaledDelta = isFinite(delta)
        ? DRW_Coord(delta.x / workScale, delta.y / workScale,
                    delta.z / workScale)
        : DRW_Coord(point.x / workScale - face.p0.x / workScale,
                    point.y / workScale - face.p0.y / workScale,
                    point.z / workScale - face.p0.z / workScale);
    if (!isFinite(scaledDelta))
        return false;

    const double axial = scaledDelta.x * unitAxis.x
        + scaledDelta.y * unitAxis.y + scaledDelta.z * unitAxis.z;
    unsigned int axisCoordinate = 0u;
    DRW_Coord radialDirection;
    if (acisCylinderAxisAlignedCoordinate(unitAxis, axisCoordinate)
        && acisCylinderAxisAlignedRadial(point, face.p0, axisCoordinate,
                                         radialDirection, nullptr)) {
        if (radialDirection.x == 0.0 && radialDirection.y == 0.0
            && radialDirection.z == 0.0)
            return false;
    } else {
        const DRW_Coord radial(scaledDelta.x - axial * unitAxis.x,
                               scaledDelta.y - axial * unitAxis.y,
                               scaledDelta.z - axial * unitAxis.z);
        const double radialLength = std::sqrt(
            radial.x * radial.x + radial.y * radial.y
            + radial.z * radial.z);
        const double deltaLength = std::sqrt(
            scaledDelta.x * scaledDelta.x
            + scaledDelta.y * scaledDelta.y
            + scaledDelta.z * scaledDelta.z);
        const double ambiguityFloor =
            8.0 * std::numeric_limits<double>::epsilon() * deltaLength;
        if (!std::isfinite(radialLength) || !std::isfinite(deltaLength)
            || radialLength <= ambiguityFloor)
            return false;

        radialDirection = DRW_Coord(radial.x / radialLength,
                                    radial.y / radialLength,
                                    radial.z / radialLength);
    }

    const double radiusFraction = radius / workScale;
    const DRW_Coord base(
        face.p0.x / workScale + axial * unitAxis.x,
        face.p0.y / workScale + axial * unitAxis.y,
        face.p0.z / workScale + axial * unitAxis.z);
    DRW_Coord candidate;
    if (radiusFraction == 0.0) {
        // Preserve a tiny but representable radius when it is far below the
        // scale of a large origin/axial coordinate and normalized addition
        // would underflow it to zero.
        DRW_Coord basePoint;
        const auto scaleBase = [workScale](double value,
                                           double& result) noexcept {
            return finiteProductQuotient3(workScale, value, 1.0,
                                          1.0, 1.0, result);
        };
        if (!scaleBase(base.x, basePoint.x)
            || !scaleBase(base.y, basePoint.y)
            || !scaleBase(base.z, basePoint.z))
            return false;
        candidate = DRW_Coord(
            basePoint.x + radius * radialDirection.x,
            basePoint.y + radius * radialDirection.y,
            basePoint.z + radius * radialDirection.z);
        if (!isFinite(candidate))
            return false;
    } else {
        const DRW_Coord normalizedCandidate(
            base.x + radiusFraction * radialDirection.x,
            base.y + radiusFraction * radialDirection.y,
            base.z + radiusFraction * radialDirection.z);
        if (!finiteProductQuotient3(workScale, normalizedCandidate.x, 1.0,
                                    1.0, 1.0, candidate.x)
            || !finiteProductQuotient3(workScale, normalizedCandidate.y, 1.0,
                                       1.0, 1.0, candidate.y)
            || !finiteProductQuotient3(workScale, normalizedCandidate.z, 1.0,
                                       1.0, 1.0, candidate.z)
            || !isFinite(candidate))
            return false;
    }

    projectedPoint = candidate;
    return true;
}

bool acisTorusSignedDistance(const DRW_AcisFace& face,
                             const DRW_Coord& point,
                             const DRW_Coord& unitAxis,
                             double& signedDistance) noexcept {
    if (face.majorRadius <= face.minorRadius)
        return false;

    const DRW_Coord delta(point.x - face.p0.x,
                          point.y - face.p0.y,
                          point.z - face.p0.z);
    if (isFinite(delta)) {
        const double deltaScale = std::max(
            std::fabs(delta.x),
            std::max(std::fabs(delta.y), std::fabs(delta.z)));
        if (deltaScale == 0.0) {
            signedDistance = face.majorRadius - face.minorRadius;
            return true;
        }

        const DRW_Coord scaledDelta(delta.x / deltaScale,
                                    delta.y / deltaScale,
                                    delta.z / deltaScale);
        const double axialFraction = scaledDelta.x * unitAxis.x
            + scaledDelta.y * unitAxis.y
            + scaledDelta.z * unitAxis.z;
        const DRW_Coord radialFraction(
            scaledDelta.x - axialFraction * unitAxis.x,
            scaledDelta.y - axialFraction * unitAxis.y,
            scaledDelta.z - axialFraction * unitAxis.z);
        const double radialFractionLength = std::sqrt(
            radialFraction.x * radialFraction.x
            + radialFraction.y * radialFraction.y
            + radialFraction.z * radialFraction.z);
        const double radialDistance = deltaScale * radialFractionLength;
        const double axialDistance = deltaScale * axialFraction;
        if (std::isfinite(radialDistance) && std::isfinite(axialDistance)) {
            const double crossSectionDistance = std::hypot(
                radialDistance - face.majorRadius, axialDistance);
            if (std::isfinite(crossSectionDistance)) {
                const double candidateDistance =
                    crossSectionDistance - face.minorRadius;
                if (std::isfinite(candidateDistance)) {
                    signedDistance = candidateDistance;
                    return true;
                }
            }
        }
    }

    // Scale the overflowing coordinate difference and radii together. This
    // path is used only when direct differences or derived coordinates cannot
    // be represented as doubles.
    const double coordinateScale = std::max(
        std::max(std::fabs(point.x),
                 std::max(std::fabs(point.y), std::fabs(point.z))),
        std::max(
            std::max(std::fabs(face.p0.x),
                     std::max(std::fabs(face.p0.y), std::fabs(face.p0.z))),
            std::max(face.majorRadius, face.minorRadius)));
    if (coordinateScale == 0.0 || !std::isfinite(coordinateScale))
        return false;

    const DRW_Coord scaledDelta(
        point.x / coordinateScale - face.p0.x / coordinateScale,
        point.y / coordinateScale - face.p0.y / coordinateScale,
        point.z / coordinateScale - face.p0.z / coordinateScale);
    const double deltaScale = std::max(
        std::fabs(scaledDelta.x),
        std::max(std::fabs(scaledDelta.y), std::fabs(scaledDelta.z)));
    if (deltaScale == 0.0 || !std::isfinite(deltaScale))
        return false;

    const DRW_Coord normalizedDelta(scaledDelta.x / deltaScale,
                                   scaledDelta.y / deltaScale,
                                   scaledDelta.z / deltaScale);
    const double axialFraction = normalizedDelta.x * unitAxis.x
        + normalizedDelta.y * unitAxis.y
        + normalizedDelta.z * unitAxis.z;
    const DRW_Coord radialFraction(
        normalizedDelta.x - axialFraction * unitAxis.x,
        normalizedDelta.y - axialFraction * unitAxis.y,
        normalizedDelta.z - axialFraction * unitAxis.z);
    const double radialFractionLength = std::sqrt(
        radialFraction.x * radialFraction.x
        + radialFraction.y * radialFraction.y
        + radialFraction.z * radialFraction.z);
    const double scaledMajorRadius = face.majorRadius / coordinateScale;
    const double scaledMinorRadius = face.minorRadius / coordinateScale;
    const double scaledRadialDistance = deltaScale * radialFractionLength;
    const double scaledAxialDistance = deltaScale * axialFraction;
    const double scaledCrossSectionDistance = std::hypot(
        scaledRadialDistance - scaledMajorRadius, scaledAxialDistance);
    const double scaledSignedDistance =
        scaledCrossSectionDistance - scaledMinorRadius;
    if (!std::isfinite(scaledSignedDistance))
        return false;

    double candidateDistance = 0.0;
    if (!finiteProductQuotient3(coordinateScale, scaledSignedDistance,
                                1.0, 1.0, 1.0, candidateDistance))
        return false;
    signedDistance = candidateDistance;
    return true;
}

bool acisProjectPointToTorus(const DRW_AcisFace& face,
                             const DRW_Coord& point,
                             const DRW_Coord& unitAxis,
                             DRW_Coord& projectedPoint) noexcept {
    const DRW_Coord delta(point.x - face.p0.x,
                          point.y - face.p0.y,
                          point.z - face.p0.z);
    const double pointScale = std::max(
        std::fabs(point.x),
        std::max(std::fabs(point.y), std::fabs(point.z)));
    const double centerScale = std::max(
        std::fabs(face.p0.x),
        std::max(std::fabs(face.p0.y), std::fabs(face.p0.z)));
    double workScale = std::max(
        std::max(pointScale, centerScale),
        std::max(face.majorRadius, face.minorRadius));

    DRW_Coord unitDelta;
    double relativeDeltaMagnitude = 0.0;
    if (isFinite(delta)) {
        const double deltaScale = std::max(
            std::fabs(delta.x),
            std::max(std::fabs(delta.y), std::fabs(delta.z)));
        if (deltaScale == 0.0) {
            if (face.majorRadius == face.minorRadius) {
                projectedPoint = face.p0;
                return true;
            }
            return false;
        }
        unitDelta = DRW_Coord(delta.x / deltaScale,
                              delta.y / deltaScale,
                              delta.z / deltaScale);
        workScale = std::max(workScale, deltaScale);
        relativeDeltaMagnitude = deltaScale / workScale;
    } else {
        if (workScale == 0.0 || !std::isfinite(workScale))
            return false;
        const DRW_Coord scaledDelta(
            point.x / workScale - face.p0.x / workScale,
            point.y / workScale - face.p0.y / workScale,
            point.z / workScale - face.p0.z / workScale);
        const double deltaScale = std::max(
            std::fabs(scaledDelta.x),
            std::max(std::fabs(scaledDelta.y), std::fabs(scaledDelta.z)));
        if (deltaScale == 0.0 || !std::isfinite(deltaScale))
            return false;
        unitDelta = DRW_Coord(scaledDelta.x / deltaScale,
                              scaledDelta.y / deltaScale,
                              scaledDelta.z / deltaScale);
        relativeDeltaMagnitude = deltaScale;
    }

    if (workScale == 0.0 || !std::isfinite(workScale)
        || !std::isfinite(relativeDeltaMagnitude))
        return false;

    const double axialFraction = unitDelta.x * unitAxis.x
        + unitDelta.y * unitAxis.y + unitDelta.z * unitAxis.z;
    const DRW_Coord radialFraction(
        unitDelta.x - axialFraction * unitAxis.x,
        unitDelta.y - axialFraction * unitAxis.y,
        unitDelta.z - axialFraction * unitAxis.z);
    const double radialFractionLength = std::sqrt(
        radialFraction.x * radialFraction.x
        + radialFraction.y * radialFraction.y
        + radialFraction.z * radialFraction.z);
    if (!std::isfinite(radialFractionLength))
        return false;
    const bool hasRadialDirection = radialFractionLength != 0.0;
    const DRW_Coord radialDirection = hasRadialDirection
        ? DRW_Coord(radialFraction.x / radialFractionLength,
                    radialFraction.y / radialFractionLength,
                    radialFraction.z / radialFractionLength)
        : DRW_Coord();

    const double scaledMajorRadius = face.majorRadius / workScale;
    const double scaledMinorRadius = face.minorRadius / workScale;
    const double geometryScale = std::max(
        relativeDeltaMagnitude,
        std::max(scaledMajorRadius, scaledMinorRadius));
    if (geometryScale == 0.0 || !std::isfinite(geometryScale))
        return false;

    const double normalizedDeltaMagnitude =
        relativeDeltaMagnitude / geometryScale;
    const double majorRadius = scaledMajorRadius / geometryScale;
    const double minorRadius = scaledMinorRadius / geometryScale;
    if (!std::isfinite(normalizedDeltaMagnitude)
        || !std::isfinite(majorRadius) || !std::isfinite(minorRadius)
        || minorRadius == 0.0)
        return false;

    const double radialCoordinate =
        normalizedDeltaMagnitude * radialFractionLength;
    const double axialCoordinate = normalizedDeltaMagnitude * axialFraction;
    const double crossSectionRadial = radialCoordinate - majorRadius;
    const double crossSectionDistance =
        std::hypot(crossSectionRadial, axialCoordinate);
    if (!std::isfinite(crossSectionDistance)
        || crossSectionDistance == 0.0)
        return false;

    const double projectedRadial = majorRadius
        + minorRadius * (crossSectionRadial / crossSectionDistance);
    const double projectedAxial =
        minorRadius * (axialCoordinate / crossSectionDistance);
    if (!hasRadialDirection && projectedRadial != 0.0)
        return false;
    const double offsetX = geometryScale
        * (radialDirection.x * projectedRadial
           + unitAxis.x * projectedAxial);
    const double offsetY = geometryScale
        * (radialDirection.y * projectedRadial
           + unitAxis.y * projectedAxial);
    const double offsetZ = geometryScale
        * (radialDirection.z * projectedRadial
           + unitAxis.z * projectedAxial);
    const double centerX = face.p0.x / workScale;
    const double centerY = face.p0.y / workScale;
    const double centerZ = face.p0.z / workScale;
    const double normalizedX = centerX + offsetX;
    const double normalizedY = centerY + offsetY;
    const double normalizedZ = centerZ + offsetZ;
    DRW_Coord candidatePoint;
    if (!finiteProductQuotient3(workScale, normalizedX, 1.0, 1.0, 1.0,
                                candidatePoint.x)
        || !finiteProductQuotient3(workScale, normalizedY, 1.0, 1.0, 1.0,
                                   candidatePoint.y)
        || !finiteProductQuotient3(workScale, normalizedZ, 1.0, 1.0, 1.0,
                                   candidatePoint.z)
        || !isFinite(candidatePoint))
        return false;

    projectedPoint = candidatePoint;
    return true;
}

} // namespace

bool drw_pointWithinToleranceOfAcisPlaneSurface(
    const DRW_AcisFace& face, const DRW_Coord& point,
    double linearTolerance, double& signedDistance) noexcept {
    if (!isFinite(point) || !std::isfinite(linearTolerance)
        || linearTolerance < 0.0)
        return false;
    DRW_Coord unitNormal;
    if (!acisPlaneUnitNormal(face, unitNormal))
        return false;

    const DRW_Coord delta(point.x - face.p0.x, point.y - face.p0.y,
                          point.z - face.p0.z);
    double candidateDistance = 0.0;
    double normalizedDot = 0.0;
    double distanceScale = 0.0;
    bool useScaledCoordinates = !isFinite(delta);
    DRW_Coord scaledDelta;
    if (!useScaledCoordinates) {
        distanceScale = std::max(
            std::fabs(delta.x),
            std::max(std::fabs(delta.y), std::fabs(delta.z)));
        if (distanceScale != 0.0) {
            scaledDelta = DRW_Coord(delta.x / distanceScale,
                                    delta.y / distanceScale,
                                    delta.z / distanceScale);
        }
    } else {
        const double coordinateScale = std::max(
            std::max(std::fabs(point.x),
                     std::max(std::fabs(point.y), std::fabs(point.z))),
            std::max(std::fabs(face.p0.x),
                     std::max(std::fabs(face.p0.y),
                              std::fabs(face.p0.z))));
        if (coordinateScale == 0.0)
            return false;
        scaledDelta = DRW_Coord(
            point.x / coordinateScale - face.p0.x / coordinateScale,
            point.y / coordinateScale - face.p0.y / coordinateScale,
            point.z / coordinateScale - face.p0.z / coordinateScale);
        distanceScale = std::max(
            std::fabs(scaledDelta.x),
            std::max(std::fabs(scaledDelta.y), std::fabs(scaledDelta.z)));
        if (distanceScale == 0.0)
            return false;
        scaledDelta.x /= distanceScale;
        scaledDelta.y /= distanceScale;
        scaledDelta.z /= distanceScale;
        normalizedDot = scaledDelta.x * unitNormal.x
            + scaledDelta.y * unitNormal.y
            + scaledDelta.z * unitNormal.z;
        if (!finiteProductQuotient3(coordinateScale, distanceScale,
                                    normalizedDot, 1.0, 1.0,
                                    candidateDistance))
            return false;
    }

    if (!useScaledCoordinates && distanceScale != 0.0) {
        normalizedDot = scaledDelta.x * unitNormal.x
            + scaledDelta.y * unitNormal.y
            + scaledDelta.z * unitNormal.z;
        if (!finiteProductQuotient3(distanceScale, normalizedDot, 1.0,
                                    1.0, 1.0, candidateDistance))
            return false;
    }
    if (candidateDistance == 0.0 && normalizedDot != 0.0
        && linearTolerance == 0.0)
        return false;
    if (std::fabs(candidateDistance) > linearTolerance)
        return false;

    signedDistance = candidateDistance;
    return true;
}

namespace {
struct PlanarLoopPoint {
    long double x, y;
};

long double planarCross(const PlanarLoopPoint& a, const PlanarLoopPoint& b,
                        const PlanarLoopPoint& c) noexcept {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

long double planarSegmentDistance(const PlanarLoopPoint& a, const PlanarLoopPoint& b,
                                  const PlanarLoopPoint& p) noexcept {
    const long double dx = b.x - a.x, dy = b.y - a.y;
    const long double n = dx * dx + dy * dy;
    if (!(n > 0) || !std::isfinite(n))
        return std::numeric_limits<long double>::quiet_NaN();
    const long double t =
        std::max(0.L, std::min(1.L, ((p.x - a.x) * dx + (p.y - a.y) * dy) / n));
    return std::hypot(p.x - a.x - t * dx, p.y - a.y - t * dy);
}

bool planarSegmentsConflict(const PlanarLoopPoint& a, const PlanarLoopPoint& b,
                            const PlanarLoopPoint& c, const PlanarLoopPoint& d,
                            long double tolerance) noexcept {
    const long double x = planarCross(a, b, c), y = planarCross(a, b, d);
    const long double z = planarCross(c, d, a), w = planarCross(c, d, b);
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || !std::isfinite(w))
        return true;
    if (((x > 0 && y < 0) || (x < 0 && y > 0)) && ((z > 0 && w < 0) || (z < 0 && w > 0)))
        return true;
    const long double ds[] = {
        planarSegmentDistance(a, b, c), planarSegmentDistance(a, b, d),
        planarSegmentDistance(c, d, a), planarSegmentDistance(c, d, b)};
    for (long double distance : ds)
        if (!std::isfinite(distance) || distance <= tolerance)
            return true;
    return false;
}

bool planarInside(const std::vector<PlanarLoopPoint>& ring, const PlanarLoopPoint& p,
                  bool& result) noexcept {
    bool inside = false;
    for (std::size_t i = 0; i < ring.size(); ++i) {
        const auto& a = ring[i];
        const auto& b = ring[(i + 1) % ring.size()];
        if ((a.y > p.y) != (b.y > p.y)) {
            const long double x = a.x + (p.y - a.y) * (b.x - a.x) / (b.y - a.y);
            if (!std::isfinite(x))
                return false;
            if (p.x < x)
                inside = !inside;
        }
    }
    result = inside;
    return true;
}
} // namespace

bool drw_classifyAcisPlanarLoops(const DRW_AcisFace& face, const DRW_AcisBrep& brep,
                                 const DRW_Coord& point, double tolerance,
                                 DRW_AcisPlanarLoopLocation& location) noexcept {
    try {
        if (!std::isfinite(tolerance) || tolerance < 0 || face.loops.empty() ||
            face.loops.size() > 2 || brep.edges.size() > 4096 ||
            brep.vertices.size() > 4096 || !face.hasDoubleSided || face.doubleSided ||
            !face.hasLoopChainObservation || !face.loopChainNullTerminated ||
            face.loopChainCycleDetected || face.loopChainUnclassifiedNextLinkCount != 0 ||
            face.firstRepeatedLoopChainNodeIndex != -1 ||
            face.firstUnclassifiedLoopNextNodeIndex != -1 ||
            !face.hasLoopUseIndexObservation || !face.loopUseIndexCoversParsedLoops ||
            face.loopUseIndexUnclassifiedLoopCount != 0 ||
            face.firstUnclassifiedLoopOwnerNodeIndex != -1 ||
            !face.faceLoopChainMatchesUseIndex ||
            face.loopNextNodeIndices.size() != face.loops.size() ||
            face.loopUseNodeIndices.size() != face.loops.size())
            return false;
        for (std::size_t i = 0; i < face.loops.size(); ++i) {
            const int next = i + 1 < face.loops.size() ? face.loops[i + 1].nodeIndex : -1;
            if (face.loopNextNodeIndices[i] != next ||
                std::count(face.loopUseNodeIndices.begin(), face.loopUseNodeIndices.end(),
                           face.loops[i].nodeIndex) != 1)
                return false;
        }
        DRW_Coord normal;
        double planeDistance = 0;
        if (!acisPlaneUnitNormal(face, normal) ||
            !drw_pointWithinToleranceOfAcisPlaneSurface(face, point, tolerance,
                                                        planeDistance))
            return false;
        DRW_Coord projectedQuery;
        if (!drw_projectPointToAcisPlaneSurface(face, point, projectedQuery))
            return false;
        const double ax = std::fabs(normal.x), ay = std::fabs(normal.y),
                     az = std::fabs(normal.z);
        const int drop = ax >= ay && ax >= az ? 0 : (ay >= az ? 1 : 2);
        const auto project = [&](const DRW_Coord& p) -> PlanarLoopPoint {
            if (drop == 0)
                return {static_cast<long double>(p.y) - face.p0.y,
                        static_cast<long double>(p.z) - face.p0.z};
            if (drop == 1)
                return {static_cast<long double>(p.x) - face.p0.x,
                        static_cast<long double>(p.z) - face.p0.z};
            return {static_cast<long double>(p.x) - face.p0.x,
                    static_cast<long double>(p.y) - face.p0.y};
        };
        const PlanarLoopPoint query = project(projectedQuery);
        if (!std::isfinite(query.x) || !std::isfinite(query.y))
            return false;
        std::vector<std::vector<PlanarLoopPoint>> rings;
        std::set<int> usedEdges;
        std::set<int> usedCoedges;
        bool onBoundary = false;
        std::size_t total = 0;
        for (const auto& loop : face.loops) {
            const std::size_t n = loop.coedgeEdgeNodeIndices.size();
            if (n < 3 || n > 128 || total > 128 - n || loop.nodeIndex < 0 ||
                loop.coedgeCount != static_cast<int>(n) || !loop.hasCoedgeRingClosure ||
                !loop.coedgeRingClosed || !loop.coedgeLinksReciprocal ||
                !loop.hasCoedgeEndpointChainObservation ||
                !loop.coedgeEndpointChainContinuous ||
                loop.coedgeEndpointDiscontinuityCount != 0 ||
                loop.firstCoedgeEndpointDiscontinuityNodeIndex != -1 ||
                !loop.hasCoedgeUseIndexObservation ||
                !loop.coedgeUseIndexCoversParsedCoedges ||
                loop.coedgeUseIndexUnclassifiedCoedgeCount != 0 ||
                loop.firstUnclassifiedCoedgeOwnerNodeIndex != -1 ||
                !loop.coedgeChainMatchesUseIndex || loop.coedgeUseNodeIndices.size() != n ||
                loop.coedgeNodeIndices.size() != n ||
                loop.coedgeNextNodeIndices.size() != n ||
                loop.coedgePreviousNodeIndices.size() != n ||
                loop.coedgeLoopNodeIndices.size() != n ||
                loop.coedgeSenseFlags.size() != n ||
                loop.coedgePCurveNodeIndices.size() != n ||
                loop.coedgeOrientedStartVertexNodeIndices.size() != n ||
                loop.coedgeOrientedEndVertexNodeIndices.size() != n)
                return false;
            total += n;
            std::vector<PlanarLoopPoint> ring;
            for (std::size_t i = 0; i < n; ++i) {
                if (loop.coedgePCurveNodeIndices[i] != -1 ||
                    loop.coedgeEdgeNodeIndices[i] < 0 || loop.coedgeNodeIndices[i] < 0 ||
                    std::count(loop.coedgeUseNodeIndices.begin(),
                               loop.coedgeUseNodeIndices.end(),
                               loop.coedgeNodeIndices[i]) != 1 ||
                    !usedCoedges.insert(loop.coedgeNodeIndices[i]).second ||
                    loop.coedgeLoopNodeIndices[i] != loop.nodeIndex ||
                    loop.coedgeNextNodeIndices[i] !=
                        loop.coedgeNodeIndices[(i + 1) % n] ||
                    loop.coedgePreviousNodeIndices[i] !=
                        loop.coedgeNodeIndices[(i + n - 1) % n] ||
                    !usedEdges.insert(loop.coedgeEdgeNodeIndices[i]).second ||
                    loop.coedgeOrientedEndVertexNodeIndices[i] !=
                        loop.coedgeOrientedStartVertexNodeIndices[(i + 1) % n])
                    return false;
                const DRW_AcisEdge* edge = nullptr;
                for (const auto& candidate : brep.edges) {
                    if (candidate.nodeIndex == loop.coedgeEdgeNodeIndices[i]) {
                        if (edge)
                            return false;
                        edge = &candidate;
                    }
                }
                if (!edge || !edge->hasCurve ||
                    edge->curveType != DRW_AcisCurve::Straight)
                    return false;
                const auto sense = loop.coedgeSenseFlags[i];
                const int start =
                    sense == 0 ? edge->startVertexNodeIndex : edge->endVertexNodeIndex;
                const int end =
                    sense == 0 ? edge->endVertexNodeIndex : edge->startVertexNodeIndex;
                if ((sense != 0 && sense != 1) || start < 0 || end < 0 || start == end ||
                    start != loop.coedgeOrientedStartVertexNodeIndices[i] ||
                    end != loop.coedgeOrientedEndVertexNodeIndices[i])
                    return false;
                DRW_Coord a, b;
                if (!drw_evaluateAcisStraightCoedge(*edge, sense, 0, tolerance, a) ||
                    !drw_evaluateAcisStraightCoedge(*edge, sense, 1, tolerance, b) ||
                    !drw_pointWithinToleranceOfAcisPlaneSurface(face, a, tolerance,
                                                                planeDistance) ||
                    !drw_pointWithinToleranceOfAcisPlaneSurface(face, b, tolerance,
                                                                planeDistance))
                    return false;
                const auto matchesVertex = [&](int index, const DRW_Coord& value) {
                    const DRW_AcisVertex* vertex = nullptr;
                    for (const auto& candidate : brep.vertices)
                        if (candidate.nodeIndex == index) {
                            if (vertex)
                                return false;
                            vertex = &candidate;
                        }
                    if (!vertex || !vertex->valid || !isFinite(vertex->point))
                        return false;
                    const double dx = vertex->point.x - value.x,
                                 dy = vertex->point.y - value.y;
                    const double dz = vertex->point.z - value.z;
                    const double distance = std::hypot(std::hypot(dx, dy), dz);
                    return std::isfinite(distance) && distance <= tolerance;
                };
                if (!matchesVertex(start, a) || !matchesVertex(end, b))
                    return false;
                const auto q = project(a);
                if (!std::isfinite(q.x) || !std::isfinite(q.y))
                    return false;
                ring.push_back(q);
                double parameter = 0;
                DRW_Coord nearest;
                if (!drw_projectPointToAcisStraightEdge(*edge, point, tolerance,
                                                       parameter, nearest))
                    return false;
                const long double dx = static_cast<long double>(point.x) - nearest.x;
                const long double dy = static_cast<long double>(point.y) - nearest.y;
                const long double dz = static_cast<long double>(point.z) - nearest.z;
                const long double distance = std::hypot(std::hypot(dx, dy), dz);
                if (!std::isfinite(distance))
                    return false;
                if (distance <= tolerance)
                    onBoundary = true;
            }
            for (std::size_t i = 0; i < n; ++i) {
                const auto& a = ring[i];
                const auto& b = ring[(i + 1) % n];
                const auto& c = ring[(i + 2) % n];
                const long double cross = planarCross(a, b, c);
                const long double distance = planarSegmentDistance(a, b, c);
                if (!std::isfinite(cross) || cross == 0 || !std::isfinite(distance) ||
                    distance <= tolerance)
                    return false;
                for (std::size_t j = i + 1; j < n; ++j) {
                    if (j == i + 1 || (i == 0 && j == n - 1))
                        continue;
                    if (planarSegmentsConflict(a, b, ring[j], ring[(j + 1) % n],
                                               tolerance))
                        return false;
                }
            }
            rings.push_back(std::move(ring));
        }
        std::size_t outer = 0;
        if (rings.size() == 2) {
            for (std::size_t i = 0; i < rings[0].size(); ++i)
                for (std::size_t j = 0; j < rings[1].size(); ++j)
                    if (planarSegmentsConflict(
                            rings[0][i], rings[0][(i + 1) % rings[0].size()], rings[1][j],
                            rings[1][(j + 1) % rings[1].size()], tolerance))
                        return false;
            bool aInB = false, bInA = false;
            if (!planarInside(rings[0], rings[1][0], bInA) ||
                !planarInside(rings[1], rings[0][0], aInB) || aInB == bInA)
                return false;
            outer = aInB ? 1 : 0;
        }
        bool inOuter = false, inHole = false;
        if (!planarInside(rings[outer], query, inOuter))
            return false;
        if (rings.size() == 2 && !planarInside(rings[1 - outer], query, inHole))
            return false;
        location = onBoundary
                       ? DRW_AcisPlanarLoopLocation::Boundary
                       : (inOuter && !inHole ? DRW_AcisPlanarLoopLocation::Inside
                                             : DRW_AcisPlanarLoopLocation::Outside);
        return true;
    } catch (...) {
        return false;
    }
}

bool drw_projectPointToAcisPlaneSurface(
    const DRW_AcisFace& face, const DRW_Coord& point,
    DRW_Coord& projectedPoint) noexcept {
    if (!isFinite(point))
        return false;
    DRW_Coord unitNormal;
    if (!acisPlaneUnitNormal(face, unitNormal))
        return false;

    const auto projectComponent = [](
        double value, double correctionScale, double signedScale,
        double normalComponent, double& result) noexcept {
        double correction = 0.0;
        if (finiteProductQuotient3(correctionScale, signedScale,
                                   normalComponent, 1.0, 1.0,
                                   correction)) {
            const double candidate = value - correction;
            if (!std::isfinite(candidate))
                return false;
            result = candidate;
            return true;
        }

        const double scale = std::max(std::fabs(value), correctionScale);
        if (scale == 0.0) {
            result = 0.0;
            return true;
        }
        const double normalizedProjection = value / scale
            - (correctionScale / scale) * signedScale * normalComponent;
        return finiteProductQuotient3(scale, normalizedProjection, 1.0,
                                      1.0, 1.0, result);
    };

    const DRW_Coord delta(point.x - face.p0.x, point.y - face.p0.y,
                          point.z - face.p0.z);
    DRW_Coord candidatePoint = point;
    if (isFinite(delta)) {
        const double deltaScale = std::max(
            std::fabs(delta.x),
            std::max(std::fabs(delta.y), std::fabs(delta.z)));
        if (deltaScale != 0.0) {
            const DRW_Coord normalizedDelta(delta.x / deltaScale,
                                            delta.y / deltaScale,
                                            delta.z / deltaScale);
            const double signedScale = normalizedDelta.x * unitNormal.x
                + normalizedDelta.y * unitNormal.y
                + normalizedDelta.z * unitNormal.z;
            if (!projectComponent(point.x, deltaScale, signedScale,
                                  unitNormal.x, candidatePoint.x)
                || !projectComponent(point.y, deltaScale, signedScale,
                                     unitNormal.y, candidatePoint.y)
                || !projectComponent(point.z, deltaScale, signedScale,
                                     unitNormal.z, candidatePoint.z))
                return false;
        }
    } else {
        const double coordinateScale = std::max(
            std::max(std::fabs(point.x),
                     std::max(std::fabs(point.y), std::fabs(point.z))),
            std::max(std::fabs(face.p0.x),
                     std::max(std::fabs(face.p0.y),
                              std::fabs(face.p0.z))));
        if (coordinateScale == 0.0)
            return false;
        const DRW_Coord scaledDelta(
            point.x / coordinateScale - face.p0.x / coordinateScale,
            point.y / coordinateScale - face.p0.y / coordinateScale,
            point.z / coordinateScale - face.p0.z / coordinateScale);
        const double deltaScale = std::max(
            std::fabs(scaledDelta.x),
            std::max(std::fabs(scaledDelta.y), std::fabs(scaledDelta.z)));
        if (deltaScale == 0.0)
            return false;
        const DRW_Coord normalizedDelta(scaledDelta.x / deltaScale,
                                        scaledDelta.y / deltaScale,
                                        scaledDelta.z / deltaScale);
        const double signedScale = deltaScale
            * (normalizedDelta.x * unitNormal.x
               + normalizedDelta.y * unitNormal.y
               + normalizedDelta.z * unitNormal.z);
        if (!projectComponent(point.x, coordinateScale, signedScale,
                              unitNormal.x, candidatePoint.x)
            || !projectComponent(point.y, coordinateScale, signedScale,
                                 unitNormal.y, candidatePoint.y)
            || !projectComponent(point.z, coordinateScale, signedScale,
                                 unitNormal.z, candidatePoint.z))
            return false;
    }

    projectedPoint = candidatePoint;
    return true;
}

bool drw_evaluateAcisPlaneFaceNormal(
    const DRW_AcisFace& face, DRW_Coord& faceNormal) noexcept {
    if (!face.hasSense)
        return false;

    DRW_Coord surfaceNormal;
    if (!acisPlaneUnitNormal(face, surfaceNormal))
        return false;
    return drw_orientAcisFaceNormal(face, surfaceNormal, faceNormal);
}

bool drw_evaluateAcisConeSurface(const DRW_AcisFace& face,
                                 double uParameter, double vParameter,
                                 double frameTolerance,
                                 DRW_Coord& point) noexcept {
    if (!std::isfinite(uParameter) || !std::isfinite(vParameter))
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

    const double cosineU = std::cos(uParameter);
    const double sineU = std::sin(uParameter);
    if (!std::isfinite(cosineU) || !std::isfinite(sineU))
        return false;

    const double origin[3] = {face.p0.x, face.p0.y, face.p0.z};
    const double major[3] = {scaledProjectedMajor.x,
                             scaledProjectedMajor.y,
                             scaledProjectedMajor.z};
    const double unitMajorComponents[3] = {
        unitMajor.x, unitMajor.y, unitMajor.z};
    const double unitMinorComponents[3] = {
        unitMinor.x, unitMinor.y, unitMinor.z};
    const double unitAxisComponents[3] = {
        unitAxis.x, unitAxis.y, unitAxis.z};
    double coordinates[3] = {0.0, 0.0, 0.0};
    for (std::size_t coordinate = 0u; coordinate < 3u; ++coordinate) {
        std::array<ScaledAcisProduct, 6> terms;
        if (!scaledAcisProduct5(origin[coordinate], 1.0, 1.0, 1.0, 1.0,
                                terms[0])
            || !scaledAcisProduct5(majorScale, major[coordinate], cosineU,
                                   1.0, 1.0, terms[1])
            || !scaledAcisProduct5(majorScale, projectedMajorLength,
                                   face.ratio, sineU,
                                   unitMinorComponents[coordinate],
                                   terms[2])
            || !scaledAcisProduct5(vParameter, face.sineAngle, cosineU,
                                   unitMajorComponents[coordinate], 1.0,
                                   terms[3])
            || !scaledAcisProduct5(vParameter, face.sineAngle, face.ratio,
                                   sineU, unitMinorComponents[coordinate],
                                   terms[4])
            || !scaledAcisProduct5(vParameter, face.cosineAngle,
                                   unitAxisComponents[coordinate], 1.0, 1.0,
                                   terms[5])
            || !finiteScaledAcisSum6(terms, coordinates[coordinate]))
            return false;
    }

    const DRW_Coord candidatePoint(coordinates[0], coordinates[1],
                                   coordinates[2]);
    if (!isFinite(candidatePoint))
        return false;
    point = candidatePoint;
    return true;
}

bool drw_evaluateAcisConeFaceNormal(
    const DRW_AcisFace& face, double uParameter, double vParameter,
    double frameTolerance, DRW_Coord& faceNormal) noexcept {
    if (!face.hasSense || !std::isfinite(uParameter)
        || !std::isfinite(vParameter))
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

    std::array<ScaledAcisProduct, 6> radialTerms;
    double radialScale = 0.0;
    if (!scaledAcisProduct5(majorScale, projectedMajorLength, 1.0, 1.0,
                            1.0, radialTerms[0])
        || !scaledAcisProduct5(vParameter, face.sineAngle, 1.0, 1.0,
                               1.0, radialTerms[1])
        || !finiteScaledAcisSum6(radialTerms, radialScale)
        || radialScale == 0.0)
        return false;

    const double cosineU = std::cos(uParameter);
    const double sineU = std::sin(uParameter);
    if (!std::isfinite(cosineU) || !std::isfinite(sineU))
        return false;

    const double majorCoefficient =
        face.ratio * face.cosineAngle * cosineU;
    const double minorCoefficient = face.cosineAngle * sineU;
    const double axisCoefficient = -face.ratio * face.sineAngle;
    if (!std::isfinite(majorCoefficient)
        || !std::isfinite(minorCoefficient)
        || !std::isfinite(axisCoefficient))
        return false;
    const double coefficientScale = std::max(
        std::fabs(majorCoefficient),
        std::max(std::fabs(minorCoefficient),
                 std::fabs(axisCoefficient)));
    if (coefficientScale == 0.0)
        return false;

    const double nappeDirection = radialScale < 0.0 ? -1.0 : 1.0;
    const double scaledMajorCoefficient =
        nappeDirection * majorCoefficient / coefficientScale;
    const double scaledMinorCoefficient =
        nappeDirection * minorCoefficient / coefficientScale;
    const double scaledAxisCoefficient =
        nappeDirection * axisCoefficient / coefficientScale;
    const DRW_Coord surfaceNormal(
        scaledMajorCoefficient * unitMajor.x
            + scaledMinorCoefficient * unitMinor.x
            + scaledAxisCoefficient * unitAxis.x,
        scaledMajorCoefficient * unitMajor.y
            + scaledMinorCoefficient * unitMinor.y
            + scaledAxisCoefficient * unitAxis.y,
        scaledMajorCoefficient * unitMajor.z
            + scaledMinorCoefficient * unitMinor.z
            + scaledAxisCoefficient * unitAxis.z);
    if (!isFinite(surfaceNormal))
        return false;

    return drw_orientAcisFaceNormal(face, surfaceNormal, faceNormal);
}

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

bool drw_projectPointToAcisCylinderSurface(
    const DRW_AcisFace& face, const DRW_Coord& point,
    DRW_Coord& projectedPoint) noexcept {
    if (!isFinite(point))
        return false;

    DRW_Coord unitAxis;
    double radius = 0.0;
    if (!acisCylinderSurfaceFrame(face, unitAxis, radius))
        return false;

    DRW_Coord candidatePoint;
    if (!acisProjectPointToCylinder(face, point, unitAxis, radius,
                                    candidatePoint))
        return false;

    projectedPoint = candidatePoint;
    return true;
}

bool drw_pointWithinToleranceOfAcisCylinderSurface(
    const DRW_AcisFace& face, const DRW_Coord& point,
    double linearTolerance, double& signedDistance) noexcept {
    if (!isFinite(point) || !std::isfinite(linearTolerance)
        || linearTolerance < 0.0)
        return false;

    DRW_Coord unitAxis;
    double radius = 0.0;
    if (!acisCylinderSurfaceFrame(face, unitAxis, radius))
        return false;

    double candidateDistance = 0.0;
    if (!acisCylinderSignedDistance(face, point, unitAxis, radius,
                                    candidateDistance)
        || std::fabs(candidateDistance) > linearTolerance)
        return false;

    signedDistance = candidateDistance;
    return true;
}

bool drw_evaluateAcisCylinderFaceNormal(
    const DRW_AcisFace& face, const DRW_Coord& point,
    double linearTolerance, DRW_Coord& faceNormal) noexcept {
    if (!face.hasSense || !isFinite(point)
        || !std::isfinite(linearTolerance) || linearTolerance < 0.0)
        return false;

    DRW_Coord unitAxis;
    double radius = 0.0;
    if (!acisCylinderSurfaceFrame(face, unitAxis, radius))
        return false;

    double signedDistance = 0.0;
    if (!drw_pointWithinToleranceOfAcisCylinderSurface(
            face, point, linearTolerance, signedDistance))
        return false;

    DRW_Coord radial;
    unsigned int axisCoordinate = 0u;
    if (acisCylinderAxisAlignedCoordinate(unitAxis, axisCoordinate)) {
        if (!acisCylinderAxisAlignedRadial(point, face.p0, axisCoordinate,
                                           radial, nullptr))
            return false;
    } else {
        DRW_Coord delta(point.x - face.p0.x, point.y - face.p0.y,
                        point.z - face.p0.z);
        if (!isFinite(delta)) {
            const double coordinateScale = std::max(
                std::max(std::fabs(point.x),
                         std::max(std::fabs(point.y), std::fabs(point.z))),
                std::max(std::fabs(face.p0.x),
                         std::max(std::fabs(face.p0.y),
                                  std::fabs(face.p0.z))));
            if (coordinateScale == 0.0)
                return false;
            delta = DRW_Coord(
                point.x / coordinateScale - face.p0.x / coordinateScale,
                point.y / coordinateScale - face.p0.y / coordinateScale,
                point.z / coordinateScale - face.p0.z / coordinateScale);
        }
        if (!isFinite(delta))
            return false;
        const double deltaScale = std::max(
            std::fabs(delta.x),
            std::max(std::fabs(delta.y), std::fabs(delta.z)));
        if (deltaScale == 0.0)
            return false;
        const DRW_Coord scaledDelta(delta.x / deltaScale,
                                    delta.y / deltaScale,
                                    delta.z / deltaScale);
        const double axial = scaledDelta.x * unitAxis.x
            + scaledDelta.y * unitAxis.y
            + scaledDelta.z * unitAxis.z;
        radial = DRW_Coord(scaledDelta.x - axial * unitAxis.x,
                           scaledDelta.y - axial * unitAxis.y,
                           scaledDelta.z - axial * unitAxis.z);
    }

    if (!isFinite(radial)
        || (radial.x == 0.0 && radial.y == 0.0 && radial.z == 0.0))
        return false;
    return drw_orientAcisFaceNormal(face, radial, faceNormal);
}

bool drw_pointWithinToleranceOfAcisTorusSurface(
    const DRW_AcisFace& face, const DRW_Coord& point,
    double linearTolerance, double& signedDistance) noexcept {
    if (!isFinite(point) || !std::isfinite(linearTolerance)
        || linearTolerance < 0.0)
        return false;

    DRW_Coord unitAxis;
    if (!acisTorusUnitAxis(face, unitAxis))
        return false;

    double candidateDistance = 0.0;
    if (!acisTorusSignedDistance(face, point, unitAxis, candidateDistance)
        || std::fabs(candidateDistance) > linearTolerance)
        return false;

    signedDistance = candidateDistance;
    return true;
}

bool drw_projectPointToAcisTorusSurface(
    const DRW_AcisFace& face, const DRW_Coord& point,
    DRW_Coord& projectedPoint) noexcept {
    if (!isFinite(point))
        return false;

    DRW_Coord unitAxis;
    if (!acisTorusUnitAxis(face, unitAxis))
        return false;

    DRW_Coord candidatePoint;
    if (!acisProjectPointToTorus(face, point, unitAxis, candidatePoint))
        return false;

    projectedPoint = candidatePoint;
    return true;
}

bool drw_evaluateAcisTorusSurface(
    const DRW_AcisFace& face, double uParameter, double vParameter,
    double frameTolerance, DRW_Coord& point) noexcept {
    if (!std::isfinite(uParameter) || !std::isfinite(vParameter)
        || !std::isfinite(frameTolerance) || frameTolerance < 0.0
        || !face.hasUDir || !isFinite(face.p2))
        return false;

    DRW_Coord unitAxis;
    if (!acisTorusUnitAxis(face, unitAxis))
        return false;

    const double majorDirectionScale = std::max(
        std::fabs(face.p2.x),
        std::max(std::fabs(face.p2.y), std::fabs(face.p2.z)));
    if (majorDirectionScale == 0.0)
        return false;
    const DRW_Coord scaledMajorDirection(
        face.p2.x / majorDirectionScale,
        face.p2.y / majorDirectionScale,
        face.p2.z / majorDirectionScale);
    const double majorDirectionLength = std::sqrt(
        scaledMajorDirection.x * scaledMajorDirection.x
        + scaledMajorDirection.y * scaledMajorDirection.y
        + scaledMajorDirection.z * scaledMajorDirection.z);
    if (!std::isfinite(majorDirectionLength)
        || majorDirectionLength == 0.0)
        return false;
    const double axialComponent = scaledMajorDirection.x * unitAxis.x
        + scaledMajorDirection.y * unitAxis.y
        + scaledMajorDirection.z * unitAxis.z;
    if (!std::isfinite(axialComponent)
        || std::fabs(axialComponent) / majorDirectionLength
            > frameTolerance)
        return false;

    const DRW_Coord projectedMajorDirection(
        scaledMajorDirection.x - axialComponent * unitAxis.x,
        scaledMajorDirection.y - axialComponent * unitAxis.y,
        scaledMajorDirection.z - axialComponent * unitAxis.z);
    const double projectedMajorLength = std::sqrt(
        projectedMajorDirection.x * projectedMajorDirection.x
        + projectedMajorDirection.y * projectedMajorDirection.y
        + projectedMajorDirection.z * projectedMajorDirection.z);
    if (!std::isfinite(projectedMajorLength)
        || projectedMajorLength == 0.0)
        return false;
    const DRW_Coord unitMajor(
        projectedMajorDirection.x / projectedMajorLength,
        projectedMajorDirection.y / projectedMajorLength,
        projectedMajorDirection.z / projectedMajorLength);
    DRW_Coord crossMinor(
        unitAxis.y * unitMajor.z - unitAxis.z * unitMajor.y,
        unitAxis.z * unitMajor.x - unitAxis.x * unitMajor.z,
        unitAxis.x * unitMajor.y - unitAxis.y * unitMajor.x);
    if (!isFinite(crossMinor)
        || (crossMinor.x == 0.0 && crossMinor.y == 0.0
            && crossMinor.z == 0.0))
        return false;
    const DRW_Coord unitMinor(crossMinor.x, crossMinor.y, crossMinor.z);

    const double cosineU = std::cos(uParameter);
    const double sineU = std::sin(uParameter);
    const double cosineV = std::cos(vParameter);
    const double sineV = std::sin(vParameter);
    if (!std::isfinite(cosineU) || !std::isfinite(sineU)
        || !std::isfinite(cosineV) || !std::isfinite(sineV))
        return false;

    const double origin[3] = {face.p0.x, face.p0.y, face.p0.z};
    const double majorComponents[3] = {
        unitMajor.x, unitMajor.y, unitMajor.z};
    const double minorComponents[3] = {
        unitMinor.x, unitMinor.y, unitMinor.z};
    const double axisComponents[3] = {
        unitAxis.x, unitAxis.y, unitAxis.z};
    double coordinates[3] = {0.0, 0.0, 0.0};
    for (std::size_t coordinate = 0u; coordinate < 3u; ++coordinate) {
        std::array<ScaledAcisProduct, 6> terms;
        if (!scaledAcisProduct5(face.majorRadius, cosineU,
                                majorComponents[coordinate], 1.0, 1.0,
                                terms[0])
            || !scaledAcisProduct5(face.majorRadius, sineU,
                                   minorComponents[coordinate], 1.0, 1.0,
                                   terms[1])
            || !scaledAcisProduct5(face.minorRadius, cosineV, cosineU,
                                   majorComponents[coordinate], 1.0,
                                   terms[2])
            || !scaledAcisProduct5(face.minorRadius, cosineV, sineU,
                                   minorComponents[coordinate], 1.0,
                                   terms[3])
            || !scaledAcisProduct5(face.minorRadius, sineV,
                                   axisComponents[coordinate], 1.0, 1.0,
                                   terms[4])
            || !scaledAcisProduct5(origin[coordinate], 1.0, 1.0, 1.0,
                                   1.0, terms[5])
            || !finiteScaledAcisSum6(terms, coordinates[coordinate]))
            return false;
    }

    const DRW_Coord candidatePoint(coordinates[0], coordinates[1],
                                   coordinates[2]);
    if (!isFinite(candidatePoint))
        return false;
    point = candidatePoint;
    return true;
}

bool drw_evaluateAcisTorusFaceNormal(
    const DRW_AcisFace& face, double uParameter, double vParameter,
    double frameTolerance, DRW_Coord& faceNormal) noexcept {
    if (!face.hasSense || !face.hasUDir
        || !std::isfinite(uParameter) || !std::isfinite(vParameter)
        || !std::isfinite(frameTolerance) || frameTolerance < 0.0
        || !isFinite(face.p2))
        return false;

    DRW_Coord unitAxis;
    if (!acisTorusUnitAxis(face, unitAxis))
        return false;

    const double majorDirectionScale = std::max(
        std::fabs(face.p2.x),
        std::max(std::fabs(face.p2.y), std::fabs(face.p2.z)));
    if (majorDirectionScale == 0.0)
        return false;
    const DRW_Coord scaledMajorDirection(
        face.p2.x / majorDirectionScale,
        face.p2.y / majorDirectionScale,
        face.p2.z / majorDirectionScale);
    const double majorDirectionLength = std::sqrt(
        scaledMajorDirection.x * scaledMajorDirection.x
        + scaledMajorDirection.y * scaledMajorDirection.y
        + scaledMajorDirection.z * scaledMajorDirection.z);
    if (!std::isfinite(majorDirectionLength)
        || majorDirectionLength == 0.0)
        return false;
    const double axialComponent = scaledMajorDirection.x * unitAxis.x
        + scaledMajorDirection.y * unitAxis.y
        + scaledMajorDirection.z * unitAxis.z;
    if (!std::isfinite(axialComponent)
        || std::fabs(axialComponent) / majorDirectionLength
            > frameTolerance)
        return false;

    const DRW_Coord projectedMajorDirection(
        scaledMajorDirection.x - axialComponent * unitAxis.x,
        scaledMajorDirection.y - axialComponent * unitAxis.y,
        scaledMajorDirection.z - axialComponent * unitAxis.z);
    const double projectedMajorLength = std::sqrt(
        projectedMajorDirection.x * projectedMajorDirection.x
        + projectedMajorDirection.y * projectedMajorDirection.y
        + projectedMajorDirection.z * projectedMajorDirection.z);
    if (!std::isfinite(projectedMajorLength)
        || projectedMajorLength == 0.0)
        return false;
    const DRW_Coord unitMajor(
        projectedMajorDirection.x / projectedMajorLength,
        projectedMajorDirection.y / projectedMajorLength,
        projectedMajorDirection.z / projectedMajorLength);
    const DRW_Coord unitMinor(
        unitAxis.y * unitMajor.z - unitAxis.z * unitMajor.y,
        unitAxis.z * unitMajor.x - unitAxis.x * unitMajor.z,
        unitAxis.x * unitMajor.y - unitAxis.y * unitMajor.x);
    if (!isFinite(unitMinor)
        || (unitMinor.x == 0.0 && unitMinor.y == 0.0
            && unitMinor.z == 0.0))
        return false;

    const double cosineU = std::cos(uParameter);
    const double sineU = std::sin(uParameter);
    const double cosineV = std::cos(vParameter);
    const double sineV = std::sin(vParameter);
    if (!std::isfinite(cosineU) || !std::isfinite(sineU)
        || !std::isfinite(cosineV) || !std::isfinite(sineV))
        return false;

    std::array<ScaledAcisProduct, 6> radialTerms;
    double radialScale = 0.0;
    if (!scaledAcisProduct5(face.majorRadius, 1.0, 1.0, 1.0, 1.0,
                            radialTerms[0])
        || !scaledAcisProduct5(face.minorRadius, cosineV, 1.0, 1.0, 1.0,
                               radialTerms[1])
        || !finiteScaledAcisSum6(radialTerms, radialScale)
        || radialScale == 0.0)
        return false;

    const double parameterDirection = radialScale < 0.0 ? -1.0 : 1.0;
    const double radialMajor = parameterDirection * cosineV * cosineU;
    const double radialMinor = parameterDirection * cosineV * sineU;
    const double axial = parameterDirection * sineV;
    const DRW_Coord surfaceNormal(
        radialMajor * unitMajor.x + radialMinor * unitMinor.x
            + axial * unitAxis.x,
        radialMajor * unitMajor.y + radialMinor * unitMinor.y
            + axial * unitAxis.y,
        radialMajor * unitMajor.z + radialMinor * unitMinor.z
            + axial * unitAxis.z);
    if (!isFinite(surfaceNormal))
        return false;

    return drw_orientAcisFaceNormal(face, surfaceNormal, faceNormal);
}

bool drw_pointWithinToleranceOfAcisSphereSurface(
    const DRW_AcisFace& face, const DRW_Coord& point,
    double linearTolerance, double& signedDistance) noexcept {
    if (!face.hasSurface || face.surfaceType != DRW_AcisSurface::Sphere
        || !isFinite(face.p0) || !isFinite(point)
        || !std::isfinite(face.majorRadius)
        || !std::isfinite(linearTolerance) || linearTolerance < 0.0)
        return false;
    const double radius = std::fabs(face.majorRadius);

    const DRW_Coord delta(point.x - face.p0.x, point.y - face.p0.y,
                          point.z - face.p0.z);
    double distanceScale = 0.0;
    double normalizedDistance = 0.0;
    if (isFinite(delta)) {
        distanceScale = std::max(
            std::fabs(delta.x),
            std::max(std::fabs(delta.y), std::fabs(delta.z)));
        if (distanceScale != 0.0) {
            const double x = delta.x / distanceScale;
            const double y = delta.y / distanceScale;
            const double z = delta.z / distanceScale;
            normalizedDistance = std::sqrt(x * x + y * y + z * z);
        }
    } else {
        distanceScale = std::max(
            std::max(std::fabs(point.x),
                     std::max(std::fabs(point.y), std::fabs(point.z))),
            std::max(std::fabs(face.p0.x),
                     std::max(std::fabs(face.p0.y),
                              std::fabs(face.p0.z))));
        if (distanceScale == 0.0)
            return false;
        const DRW_Coord scaledDelta(
            point.x / distanceScale - face.p0.x / distanceScale,
            point.y / distanceScale - face.p0.y / distanceScale,
            point.z / distanceScale - face.p0.z / distanceScale);
        const double deltaScale = std::max(
            std::fabs(scaledDelta.x),
            std::max(std::fabs(scaledDelta.y), std::fabs(scaledDelta.z)));
        if (deltaScale == 0.0)
            return false;
        const double x = scaledDelta.x / deltaScale;
        const double y = scaledDelta.y / deltaScale;
        const double z = scaledDelta.z / deltaScale;
        normalizedDistance = deltaScale * std::sqrt(x * x + y * y + z * z);
    }

    double candidateDistance = 0.0;
    double radialDistance = 0.0;
    if (finiteProductQuotient3(distanceScale, normalizedDistance, 1.0,
                               1.0, 1.0, radialDistance)) {
        candidateDistance = radialDistance - radius;
    } else {
        const double referenceScale = std::max(distanceScale, radius);
        const double normalizedSignedDistance =
            (distanceScale / referenceScale) * normalizedDistance
            - radius / referenceScale;
        if (!finiteProductQuotient3(referenceScale,
                                    normalizedSignedDistance, 1.0,
                                    1.0, 1.0, candidateDistance))
            return false;
        if (candidateDistance == 0.0
            && normalizedSignedDistance != 0.0 && linearTolerance == 0.0)
            return false;
    }
    if (!std::isfinite(candidateDistance))
        return false;
    if (std::fabs(candidateDistance) > linearTolerance)
        return false;

    signedDistance = candidateDistance;
    return true;
}

bool drw_projectPointToAcisSphereSurface(
    const DRW_AcisFace& face, const DRW_Coord& point,
    DRW_Coord& projectedPoint) noexcept {
    if (!face.hasSurface || face.surfaceType != DRW_AcisSurface::Sphere
        || !isFinite(face.p0) || !isFinite(point)
        || !std::isfinite(face.majorRadius))
        return false;
    const double radius = std::fabs(face.majorRadius);
    if (radius == 0.0) {
        projectedPoint = face.p0;
        return true;
    }

    const DRW_Coord delta(point.x - face.p0.x, point.y - face.p0.y,
                          point.z - face.p0.z);
    DRW_Coord normalizedDelta;
    if (isFinite(delta)) {
        const double deltaScale = std::max(
            std::fabs(delta.x),
            std::max(std::fabs(delta.y), std::fabs(delta.z)));
        if (deltaScale == 0.0)
            return false;
        normalizedDelta = DRW_Coord(delta.x / deltaScale,
                                     delta.y / deltaScale,
                                     delta.z / deltaScale);
    } else {
        const double coordinateScale = std::max(
            std::max(std::fabs(point.x),
                     std::max(std::fabs(point.y), std::fabs(point.z))),
            std::max(std::fabs(face.p0.x),
                     std::max(std::fabs(face.p0.y),
                              std::fabs(face.p0.z))));
        if (coordinateScale == 0.0)
            return false;
        const DRW_Coord scaledDelta(
            point.x / coordinateScale - face.p0.x / coordinateScale,
            point.y / coordinateScale - face.p0.y / coordinateScale,
            point.z / coordinateScale - face.p0.z / coordinateScale);
        const double deltaScale = std::max(
            std::fabs(scaledDelta.x),
            std::max(std::fabs(scaledDelta.y), std::fabs(scaledDelta.z)));
        if (deltaScale == 0.0)
            return false;
        normalizedDelta = DRW_Coord(scaledDelta.x / deltaScale,
                                    scaledDelta.y / deltaScale,
                                    scaledDelta.z / deltaScale);
    }

    const double directionLength = std::sqrt(
        normalizedDelta.x * normalizedDelta.x
        + normalizedDelta.y * normalizedDelta.y
        + normalizedDelta.z * normalizedDelta.z);
    if (!std::isfinite(directionLength) || directionLength == 0.0)
        return false;
    const DRW_Coord unitDirection(normalizedDelta.x / directionLength,
                                  normalizedDelta.y / directionLength,
                                  normalizedDelta.z / directionLength);
    const DRW_Coord candidatePoint(
        face.p0.x + radius * unitDirection.x,
        face.p0.y + radius * unitDirection.y,
        face.p0.z + radius * unitDirection.z);
    if (!isFinite(candidatePoint))
        return false;

    projectedPoint = candidatePoint;
    return true;
}

bool drw_evaluateAcisSphereFaceNormal(
    const DRW_AcisFace& face, const DRW_Coord& point,
    double linearTolerance, DRW_Coord& faceNormal) noexcept {
    if (!face.hasSurface || face.surfaceType != DRW_AcisSurface::Sphere
        || !face.hasSense || !isFinite(face.p0) || !isFinite(point)
        || !std::isfinite(face.majorRadius) || face.majorRadius == 0.0
        || !std::isfinite(linearTolerance) || linearTolerance < 0.0)
        return false;

    double signedDistance = 0.0;
    if (!drw_pointWithinToleranceOfAcisSphereSurface(
            face, point, linearTolerance, signedDistance))
        return false;

    DRW_Coord radial(point.x - face.p0.x, point.y - face.p0.y,
                     point.z - face.p0.z);
    if (!isFinite(radial)) {
        const double coordinateScale = std::max(
            std::max(std::fabs(point.x),
                     std::max(std::fabs(point.y), std::fabs(point.z))),
            std::max(std::fabs(face.p0.x),
                     std::max(std::fabs(face.p0.y),
                              std::fabs(face.p0.z))));
        if (coordinateScale == 0.0)
            return false;
        radial = DRW_Coord(
            point.x / coordinateScale - face.p0.x / coordinateScale,
            point.y / coordinateScale - face.p0.y / coordinateScale,
            point.z / coordinateScale - face.p0.z / coordinateScale);
    }

    return drw_orientAcisFaceNormal(face, radial, faceNormal);
}

bool drw_evaluateAcisPlaneSurface(
    const DRW_AcisFace& face, double uParameter, double vParameter,
    double frameTolerance, DRW_Coord& point) noexcept {
    if (!std::isfinite(uParameter) || !std::isfinite(vParameter)
        || !std::isfinite(frameTolerance) || frameTolerance < 0.0
        || !face.hasUDir || !isFinite(face.p2))
        return false;

    DRW_Coord unitNormal;
    if (!acisPlaneUnitNormal(face, unitNormal))
        return false;

    const double uDirectionScale = std::max(
        std::fabs(face.p2.x),
        std::max(std::fabs(face.p2.y), std::fabs(face.p2.z)));
    if (uDirectionScale == 0.0)
        return false;
    const DRW_Coord scaledUDirection(face.p2.x / uDirectionScale,
                                     face.p2.y / uDirectionScale,
                                     face.p2.z / uDirectionScale);
    const double uDirectionLength = std::sqrt(
        scaledUDirection.x * scaledUDirection.x
        + scaledUDirection.y * scaledUDirection.y
        + scaledUDirection.z * scaledUDirection.z);
    if (!std::isfinite(uDirectionLength) || uDirectionLength == 0.0)
        return false;

    const double axialComponent = scaledUDirection.x * unitNormal.x
        + scaledUDirection.y * unitNormal.y
        + scaledUDirection.z * unitNormal.z;
    if (!std::isfinite(axialComponent)
        || std::fabs(axialComponent) / uDirectionLength > frameTolerance)
        return false;

    const DRW_Coord projectedUDirection(
        scaledUDirection.x - axialComponent * unitNormal.x,
        scaledUDirection.y - axialComponent * unitNormal.y,
        scaledUDirection.z - axialComponent * unitNormal.z);
    const double projectedUDirectionLength = std::sqrt(
        projectedUDirection.x * projectedUDirection.x
        + projectedUDirection.y * projectedUDirection.y
        + projectedUDirection.z * projectedUDirection.z);
    if (!std::isfinite(projectedUDirectionLength)
        || projectedUDirectionLength == 0.0)
        return false;
    const DRW_Coord unitU(
        projectedUDirection.x / projectedUDirectionLength,
        projectedUDirection.y / projectedUDirectionLength,
        projectedUDirection.z / projectedUDirectionLength);

    const DRW_Coord crossV(
        unitNormal.y * unitU.z - unitNormal.z * unitU.y,
        unitNormal.z * unitU.x - unitNormal.x * unitU.z,
        unitNormal.x * unitU.y - unitNormal.y * unitU.x);
    if (!isFinite(crossV)
        || (crossV.x == 0.0 && crossV.y == 0.0 && crossV.z == 0.0))
        return false;
    const DRW_Coord unitV(crossV.x, crossV.y, crossV.z);

    const double origin[3] = {face.p0.x, face.p0.y, face.p0.z};
    const double uComponents[3] = {unitU.x, unitU.y, unitU.z};
    const double vComponents[3] = {unitV.x, unitV.y, unitV.z};
    double coordinates[3] = {0.0, 0.0, 0.0};
    for (std::size_t coordinate = 0u; coordinate < 3u; ++coordinate) {
        std::array<ScaledAcisProduct, 6> terms;
        if (!scaledAcisProduct5(uParameter, uComponents[coordinate],
                                   1.0, 1.0, 1.0, terms[1])
            || !scaledAcisProduct5(vParameter, vComponents[coordinate],
                                   1.0, 1.0, 1.0, terms[0])
            || !scaledAcisProduct5(origin[coordinate], 1.0, 1.0, 1.0,
                                   1.0, terms[2])
            || !finiteScaledAcisSum6(terms, coordinates[coordinate]))
            return false;
    }

    const DRW_Coord candidatePoint(coordinates[0], coordinates[1],
                                   coordinates[2]);
    if (!isFinite(candidatePoint))
        return false;
    point = candidatePoint;
    return true;
}

bool drw_evaluateAcisSphereSurface(
    const DRW_AcisFace& face, double uParameter, double vParameter,
    double frameTolerance, DRW_Coord& point) noexcept {
    if (!face.hasSurface || face.surfaceType != DRW_AcisSurface::Sphere
        || !isFinite(face.p0) || !isFinite(face.p1) || !isFinite(face.p2)
        || !std::isfinite(face.majorRadius)
        || !std::isfinite(uParameter) || !std::isfinite(vParameter)
        || !std::isfinite(frameTolerance) || frameTolerance < 0.0
        || !face.hasUDir)
        return false;

    const double axisScale = std::max(
        std::fabs(face.p1.x),
        std::max(std::fabs(face.p1.y), std::fabs(face.p1.z)));
    if (axisScale == 0.0)
        return false;
    const DRW_Coord scaledAxis(face.p1.x / axisScale,
                               face.p1.y / axisScale,
                               face.p1.z / axisScale);
    const double axisLength = std::sqrt(
        scaledAxis.x * scaledAxis.x + scaledAxis.y * scaledAxis.y
        + scaledAxis.z * scaledAxis.z);
    if (!std::isfinite(axisLength) || axisLength == 0.0)
        return false;
    const DRW_Coord unitAxis(scaledAxis.x / axisLength,
                             scaledAxis.y / axisLength,
                             scaledAxis.z / axisLength);

    const double uDirectionScale = std::max(
        std::fabs(face.p2.x),
        std::max(std::fabs(face.p2.y), std::fabs(face.p2.z)));
    if (uDirectionScale == 0.0)
        return false;
    const DRW_Coord scaledUDirection(face.p2.x / uDirectionScale,
                                     face.p2.y / uDirectionScale,
                                     face.p2.z / uDirectionScale);
    const double uDirectionLength = std::sqrt(
        scaledUDirection.x * scaledUDirection.x
        + scaledUDirection.y * scaledUDirection.y
        + scaledUDirection.z * scaledUDirection.z);
    if (!std::isfinite(uDirectionLength) || uDirectionLength == 0.0)
        return false;
    const double axialComponent = scaledUDirection.x * unitAxis.x
        + scaledUDirection.y * unitAxis.y
        + scaledUDirection.z * unitAxis.z;
    if (!std::isfinite(axialComponent)
        || std::fabs(axialComponent) / uDirectionLength > frameTolerance)
        return false;

    const DRW_Coord projectedUDirection(
        scaledUDirection.x - axialComponent * unitAxis.x,
        scaledUDirection.y - axialComponent * unitAxis.y,
        scaledUDirection.z - axialComponent * unitAxis.z);
    const double projectedUDirectionLength = std::sqrt(
        projectedUDirection.x * projectedUDirection.x
        + projectedUDirection.y * projectedUDirection.y
        + projectedUDirection.z * projectedUDirection.z);
    if (!std::isfinite(projectedUDirectionLength)
        || projectedUDirectionLength == 0.0)
        return false;
    const DRW_Coord unitU(
        projectedUDirection.x / projectedUDirectionLength,
        projectedUDirection.y / projectedUDirectionLength,
        projectedUDirection.z / projectedUDirectionLength);
    const DRW_Coord crossV(
        unitAxis.y * unitU.z - unitAxis.z * unitU.y,
        unitAxis.z * unitU.x - unitAxis.x * unitU.z,
        unitAxis.x * unitU.y - unitAxis.y * unitU.x);
    if (!isFinite(crossV)
        || (crossV.x == 0.0 && crossV.y == 0.0 && crossV.z == 0.0))
        return false;
    const DRW_Coord unitV(crossV.x, crossV.y, crossV.z);

    const double cosineU = std::cos(uParameter);
    const double sineU = std::sin(uParameter);
    const double cosineV = std::cos(vParameter);
    const double sineV = std::sin(vParameter);
    if (!std::isfinite(cosineU) || !std::isfinite(sineU)
        || !std::isfinite(cosineV) || !std::isfinite(sineV))
        return false;

    const double origin[3] = {face.p0.x, face.p0.y, face.p0.z};
    const double uComponents[3] = {unitU.x, unitU.y, unitU.z};
    const double vComponents[3] = {unitV.x, unitV.y, unitV.z};
    const double axisComponents[3] = {
        unitAxis.x, unitAxis.y, unitAxis.z};
    double coordinates[3] = {0.0, 0.0, 0.0};
    for (std::size_t coordinate = 0u; coordinate < 3u; ++coordinate) {
        std::array<ScaledAcisProduct, 6> terms;
        if (!scaledAcisProduct5(face.majorRadius, cosineV, cosineU,
                                uComponents[coordinate], 1.0, terms[0])
            || !scaledAcisProduct5(face.majorRadius, cosineV, sineU,
                                   vComponents[coordinate], 1.0, terms[1])
            || !scaledAcisProduct5(face.majorRadius, sineV,
                                   axisComponents[coordinate], 1.0, 1.0,
                                   terms[2])
            || !scaledAcisProduct5(origin[coordinate], 1.0, 1.0, 1.0,
                                   1.0, terms[3])
            || !finiteScaledAcisSum6(terms, coordinates[coordinate]))
            return false;
    }

    const DRW_Coord candidatePoint(coordinates[0], coordinates[1],
                                   coordinates[2]);
    if (!isFinite(candidatePoint))
        return false;
    point = candidatePoint;
    return true;
}
