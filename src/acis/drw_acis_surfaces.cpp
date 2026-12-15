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

using drw_detail::ScaledAcisProduct;
using drw_detail::scaledAcisProduct5;
using drw_detail::finiteScaledAcisSum6;
using drw_detail::acisConeSurfaceFrame;

namespace drw_detail {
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

} // namespace drw_detail

namespace {

// Scale before taking the norm to preserve finite axes near the double limits.
bool acisScaledVector(const DRW_Coord& vector, double& scale,
                      DRW_Coord& scaled, double& length) noexcept {
    scale = std::max(std::fabs(vector.x),
        std::max(std::fabs(vector.y), std::fabs(vector.z)));
    if (scale == 0.0)
        return false;
    scaled = DRW_Coord(vector.x / scale, vector.y / scale, vector.z / scale);
    length = std::sqrt(scaled.x * scaled.x + scaled.y * scaled.y
                       + scaled.z * scaled.z);
    return std::isfinite(length) && length != 0.0;
}

bool acisNormalizeVector(const DRW_Coord& vector, DRW_Coord& unit) noexcept {
    double scale = 0.0, length = 0.0;
    DRW_Coord scaled;
    if (!acisScaledVector(vector, scale, scaled, length))
        return false;
    unit = DRW_Coord(scaled.x / length, scaled.y / length, scaled.z / length);
    return true;
}

bool acisPlaneUnitNormal(const DRW_AcisFace& face,
                         DRW_Coord& unitNormal) noexcept {
    return face.hasSurface && face.surfaceType == DRW_AcisSurface::Plane
        && isFinite(face.p0) && isFinite(face.p1)
        && acisNormalizeVector(face.p1, unitNormal);
}

bool acisTorusUnitAxis(const DRW_AcisFace& face,
                       DRW_Coord& unitAxis) noexcept {
    return face.hasSurface && face.surfaceType == DRW_AcisSurface::Torus
        && isFinite(face.p0) && isFinite(face.p1)
        && std::isfinite(face.majorRadius) && std::isfinite(face.minorRadius)
        && face.majorRadius > 0.0 && face.minorRadius > 0.0
        && acisNormalizeVector(face.p1, unitAxis);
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

    DRW_Coord candidateAxis;
    if (!acisNormalizeVector(face.p1, candidateAxis))
        return false;

    double radiusScale = 0.0, scaledRadius = 0.0;
    DRW_Coord scaledMajorAxis;
    if (!acisScaledVector(face.p2, radiusScale, scaledMajorAxis, scaledRadius))
        return false;
    double candidateRadius = 0.0;
    if (!finiteProductQuotient3(radiusScale, scaledRadius, 1.0,
                                   1.0, 1.0, candidateRadius)
        || candidateRadius <= 0.0)
        return false;

    unitAxis = candidateAxis;
    radius = candidateRadius;
    return true;
}

} // namespace

namespace drw_detail {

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

    DRW_Coord candidateAxis, scaledMajor;
    double majorLength = 0.0;
    if (!acisNormalizeVector(face.p1, candidateAxis)
        || !acisScaledVector(face.p2, majorScale, scaledMajor, majorLength))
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

} // namespace drw_detail

namespace {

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

namespace drw_detail {
namespace {
class TokenCursor {
public:
    TokenCursor(const std::vector<DRW_SabToken>& tokens,
                std::size_t start, SabParseBudget& budget)
        : m_tokens(tokens), m_budget(budget),
          m_i(std::min(start, tokens.size())) {}

    bool nextVec(DRW_Coord& out) {
        const DRW_SabToken* t = next2(DRW_SabTag::LocationVec, DRW_SabTag::DirectionVec);
        if (!t) return false;
        out = t->vec;
        return true;
    }
    bool nextDouble(double& out) {
        const DRW_SabToken* t = next2(DRW_SabTag::Double, DRW_SabTag::Double);
        if (!t) return false;
        out = t->dval;
        return true;
    }

private:
    const std::vector<DRW_SabToken>& m_tokens;
    SabParseBudget& m_budget;
    std::size_t m_i = 0;
    const DRW_SabToken* next2(int a, int b) {
        while (m_i < m_tokens.size()) {
            m_budget.accountExtractionWork();
            const DRW_SabToken& t = m_tokens[m_i++];
            if (t.tag == a || t.tag == b) return &t;
        }
        return nullptr;
    }
};

// Exact-field cursor for record layouts whose admitted field order is known.
// Pointer slots are skipped because graph references are validated separately;
// other token kinds stop the read instead of being silently scanned past.
class OrderedTokenCursor {
public:
    OrderedTokenCursor(const DRW_SabHeader& header,
                       const DRW_SabRecord& record,
                       SabParseBudget& budget)
        : m_tokens(record.tokens), m_budget(budget),
          m_i(std::min(semanticTokenStart(header, record),
                       record.tokens.size())) {
        // Hand-built records retain semantic offset zero, but may still carry
        // the public entity-identity marker before their fields.
        if (m_i == 0u && !m_tokens.empty()
            && m_tokens.front().tag == DRW_SabTag::EntityType
            && m_tokens.front().sval == record.type)
            m_i = 1u;
    }

    const DRW_SabToken* nextExact(int expectedTag) {
        const DRW_SabToken* token = nextToken();
        return token && token->tag == expectedTag ? token : nullptr;
    }

    const DRW_SabToken* nextVector() {
        const DRW_SabToken* token = nextToken();
        return token && (token->tag == DRW_SabTag::LocationVec
                         || token->tag == DRW_SabTag::DirectionVec)
            ? token : nullptr;
    }

    const DRW_SabToken* nextOptionalVector() {
        skipPointers();
        if (m_i >= m_tokens.size()
            || (m_tokens[m_i].tag != DRW_SabTag::LocationVec
                && m_tokens[m_i].tag != DRW_SabTag::DirectionVec))
            return nullptr;
        m_budget.accountExtractionWork();
        return &m_tokens[m_i++];
    }

private:
    const std::vector<DRW_SabToken>& m_tokens;
    SabParseBudget& m_budget;
    std::size_t m_i = 0u;

    const DRW_SabToken* nextToken() {
        skipPointers();
        if (m_i >= m_tokens.size())
            return nullptr;
        m_budget.accountExtractionWork();
        return &m_tokens[m_i++];
    }

    void skipPointers() {
        while (m_i < m_tokens.size()
               && m_tokens[m_i].tag == DRW_SabTag::Pointer) {
            m_budget.accountExtractionWork();
            ++m_i;
        }
    }
};

} // namespace

// Extract the nubs/nurbs B-spline control polygon from an intcurve's subtype
// tokens (see geometry.ts intcurveControlPoints).
std::vector<DRW_Coord> intcurveControlPoints(
    const std::vector<DRW_SabToken>& tokens, std::size_t start,
    SabParseBudget& budget) {
    std::vector<DRW_Coord> out;
    int nubs = -1;
    for (std::size_t k = std::min(start, tokens.size()); k < tokens.size(); ++k) {
        budget.accountExtractionWork();
        if (tokens[k].tag == DRW_SabTag::EntityType
            && (tokens[k].sval == "nubs" || tokens[k].sval == "nurbs")) {
            nubs = static_cast<int>(k);
            break;
        }
    }
    if (nubs < 0) return out;
    std::size_t i = static_cast<std::size_t>(nubs) + 1;
    long long numKnots = -1;
    for (; i < tokens.size(); ++i) {
        budget.accountExtractionWork();
        const DRW_SabToken& t = tokens[i];
        if (t.tag == DRW_SabTag::Double) break;
        if (t.tag == DRW_SabTag::Int) numKnots = t.ival;
        if (t.tag == DRW_SabTag::EntityType || t.tag == DRW_SabTag::SubtypeEnd) return out;
    }
    if (numKnots < 0) return out;
    for (long long k = 0; k < numKnots; ++k) {
        budget.accountExtractionWork();
        if (i >= tokens.size() || tokens[i].tag != DRW_SabTag::Double) return out;
        i += 1;
        if (i < tokens.size() && tokens[i].tag == DRW_SabTag::Int) {
            budget.accountExtractionWork();
            i += 1;
        }
    }
    DRW_Coord point;
    unsigned coordinate = 0;
    while (i < tokens.size() && tokens[i].tag == DRW_SabTag::Double) {
        budget.accountExtractionWork();
        if (coordinate == 0u) {
            point.x = tokens[i].dval;
            coordinate = 1u;
        } else if (coordinate == 1u) {
            point.y = tokens[i].dval;
            coordinate = 2u;
        } else {
            point.z = tokens[i].dval;
            budget.accountOutputItems();
            out.push_back(point);
            coordinate = 0u;
        }
        i += 1;
    }
    return out;
}

// Fill an edge's scalar analytic curve params from its curve node.
bool curveParams(const DRW_SabHeader& header, const DRW_AcisNode& curve,
                 DRW_AcisEdge& edge,
                 SabParseBudget& budget) {
    const bool strict21800 = isStrictAcis21800(header);
    if (strict21800
        && (curve.type == "straight-curve"
            || curve.type == "ellipse-curve")) {
        OrderedTokenCursor ordered(header, curve.record, budget);
        const DRW_SabToken* origin = ordered.nextVector();
        const DRW_SabToken* direction = ordered.nextVector();
        if (!origin || !direction)
            return false;

        if (curve.type == "straight-curve") {
            if (!isFinite(origin->vec) || !isFinite(direction->vec))
                return false;
            edge.curveType = DRW_AcisCurve::Straight;
            edge.p0 = origin->vec;
            edge.p1 = direction->vec;
            edge.hasCurve = true;
            return true;
        }

        const DRW_SabToken* majorAxis = ordered.nextVector();
        const DRW_SabToken* ratio =
            ordered.nextExact(DRW_SabTag::Double);
        if (!majorAxis || !ratio || !isFinite(origin->vec)
            || !isFinite(direction->vec) || !isFinite(majorAxis->vec)
            || !std::isfinite(ratio->dval))
            return false;
        edge.curveType = DRW_AcisCurve::Ellipse;
        edge.p0 = origin->vec;
        edge.p1 = direction->vec;
        edge.p2 = majorAxis->vec;
        edge.ratio = ratio->dval;
        edge.hasCurve = true;
        return true;
    }

    TokenCursor c(curve.record.tokens,
                  semanticTokenStart(header, curve.record), budget);
    if (curve.type == "straight-curve") {
        DRW_Coord origin, direction;
        if (c.nextVec(origin) && c.nextVec(direction)) {
            edge.curveType = DRW_AcisCurve::Straight;
            edge.p0 = origin;
            edge.p1 = direction;
            edge.hasCurve = true;
        }
    } else if (curve.type == "ellipse-curve") {
        DRW_Coord center, normal, majorAxis;
        double ratio;
        if (c.nextVec(center) && c.nextVec(normal) && c.nextVec(majorAxis) && c.nextDouble(ratio)) {
            edge.curveType = DRW_AcisCurve::Ellipse;
            edge.p0 = center;
            edge.p1 = normal;
            edge.p2 = majorAxis;
            edge.ratio = ratio;
            edge.hasCurve = true;
        }
    }
    return true;
}

// Fill a face's analytic surface params from its surface node.
bool surfaceParams(const DRW_SabHeader& header,
                   const DRW_AcisNode& surface, DRW_AcisFace& face,
                   SabParseBudget& budget) {
    const bool strict21800 = isStrictAcis21800(header);
    OrderedTokenCursor ordered(header, surface.record, budget);
    TokenCursor legacy(surface.record.tokens,
                       semanticTokenStart(header, surface.record), budget);
    if (surface.type == "plane-surface") {
        if (!strict21800) {
            DRW_Coord origin, normal, uDirection;
            if (legacy.nextVec(origin) && legacy.nextVec(normal)) {
                face.p0 = origin;
                face.p1 = normal;
                if (legacy.nextVec(uDirection)) {
                    face.p2 = uDirection;
                    face.hasUDir = true;
                }
                face.hasSurface = true;
            }
            return true;
        }
        const DRW_SabToken* origin =
            ordered.nextVector();
        const DRW_SabToken* normal =
            ordered.nextVector();
        if (!origin || !normal)
            return false;
        if (!isFinite(origin->vec) || !isFinite(normal->vec))
            return false;
        face.p0 = origin->vec;
        face.p1 = normal->vec;
        const DRW_SabToken* uDirection =
            ordered.nextOptionalVector();
        if (uDirection) {
            if (!isFinite(uDirection->vec))
                return false;
            face.p2 = uDirection->vec;
            face.hasUDir = true;
        }
        face.hasSurface = true;
        return true;
    } else if (surface.type == "cone-surface") {
        // The cone record includes version-specific continuation markers;
        // retain the established scan for this unresolved layout variant.
        DRW_Coord origin, axis, majorAxis;
        double ratio, sineAngle, cosineAngle;
        if (legacy.nextVec(origin) && legacy.nextVec(axis)
            && legacy.nextVec(majorAxis) && legacy.nextDouble(ratio)
            && legacy.nextDouble(sineAngle)
            && legacy.nextDouble(cosineAngle)) {
            if (strict21800
                && (!isFinite(origin) || !isFinite(axis)
                    || !isFinite(majorAxis) || !std::isfinite(ratio)
                    || !std::isfinite(sineAngle)
                    || !std::isfinite(cosineAngle)))
                return false;
            face.p0 = origin;
            face.p1 = axis;
            face.p2 = majorAxis;
            face.ratio = ratio;
            face.sineAngle = sineAngle;
            face.cosineAngle = cosineAngle;
            face.hasSurface = true;
        }
        return true;
    } else if (surface.type == "torus-surface") {
        if (!strict21800) {
            DRW_Coord center, axis;
            double majorRadius, minorRadius;
            if (legacy.nextVec(center) && legacy.nextVec(axis)
                && legacy.nextDouble(majorRadius)
                && legacy.nextDouble(minorRadius)) {
                face.p0 = center;
                face.p1 = axis;
                face.majorRadius = majorRadius;
                face.minorRadius = minorRadius;
                face.hasSurface = true;
            }
            return true;
        }
        const DRW_SabToken* center =
            ordered.nextVector();
        const DRW_SabToken* axis =
            ordered.nextVector();
        const DRW_SabToken* majorRadius =
            ordered.nextExact(DRW_SabTag::Double);
        const DRW_SabToken* minorRadius =
            ordered.nextExact(DRW_SabTag::Double);
        const DRW_SabToken* uDirection =
            ordered.nextVector();
        if (!center || !axis || !majorRadius || !minorRadius
            || !uDirection || !isFinite(center->vec) || !isFinite(axis->vec)
            || !std::isfinite(majorRadius->dval)
            || !std::isfinite(minorRadius->dval)
            || !isFinite(uDirection->vec))
            return false;
        face.p0 = center->vec;
        face.p1 = axis->vec;
        face.p2 = uDirection->vec;
        face.hasUDir = true;
        face.majorRadius = majorRadius->dval;
        face.minorRadius = minorRadius->dval;
        face.hasSurface = true;
        return true;
    } else if (surface.type == "sphere-surface") {
        if (strict21800) {
            const DRW_SabToken* center =
                ordered.nextVector();
            const DRW_SabToken* radius = ordered.nextExact(DRW_SabTag::Double);
            const DRW_SabToken* uDirection =
                ordered.nextVector();
            const DRW_SabToken* pole =
                ordered.nextVector();
            if (!center || !radius || !uDirection || !pole
                || !isFinite(center->vec) || !std::isfinite(radius->dval)
                || !isFinite(uDirection->vec) || !isFinite(pole->vec))
                return false;

            face.p0 = center->vec;
            face.p1 = pole->vec;
            face.p2 = uDirection->vec;
            face.hasUDir = true;
            // DRW_AcisFace predates sphere support. Keep its signed radius in the
            // shared radius slot and document the sphere-specific meaning.
            face.majorRadius = radius->dval;
            face.hasSurface = true;
            return true;
        }
        DRW_Coord center, uDirection, pole;
        double radius;
        if (legacy.nextVec(center) && legacy.nextDouble(radius)
            && legacy.nextVec(uDirection) && legacy.nextVec(pole)) {
            face.p0 = center;
            face.p1 = pole;
            face.p2 = uDirection;
            face.hasUDir = true;
            face.majorRadius = radius;
            face.hasSurface = true;
        }
        return true;
    }
    // Unknown surface records remain raw/unresolved in this diagnostic view.
    return true;
}

} // namespace drw_detail
