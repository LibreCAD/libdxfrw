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

#ifndef DRW_ACIS_DETAIL_H
#define DRW_ACIS_DETAIL_H

#include "drw_acis.h"

#include <array>
#include <exception>
#include <limits>
#include <set>

namespace drw_detail {

// Thrown internally on any malformed/truncated read or exhausted parse cap.
struct SabError : std::exception {
    explicit SabError(bool resourceLimit = false)
        : resourceLimitExceeded(resourceLimit) {}

    bool resourceLimitExceeded;
};

class SabParseBudget {
public:
    explicit SabParseBudget(const DRW_SabParseLimits& limits)
        : m_limits(limits) {}

    void checkInput(std::size_t bytes) const {
        if (bytes > m_limits.maxInputBytes)
            throw SabError(true);
    }

    void consumeRecord() {
        if (recordsProcessed >= m_limits.maxRecords)
            throw SabError(true);
        ++recordsProcessed;
    }

    void consumeTag() {
        if (tagsProcessed >= m_limits.maxTags)
            throw SabError(true);
        ++tagsProcessed;
    }

    void accountString(std::size_t bytes) {
        if (bytes > m_limits.maxStringBytes
            || stringBytesAccounted > m_limits.maxCumulativeStringBytes
            || bytes > m_limits.maxCumulativeStringBytes
                            - stringBytesAccounted)
            throw SabError(true);
        stringBytesAccounted += bytes;
    }

    void accountGraphWork(std::size_t units) {
        if (graphWorkUnitsProcessed > m_limits.maxGraphWorkUnits
            || units > m_limits.maxGraphWorkUnits
                            - graphWorkUnitsProcessed)
            throw SabError(true);
        graphWorkUnitsProcessed += units;
    }

    void accountGraphItems(std::size_t items) {
        if (graphItemsAccounted > m_limits.maxGraphItems
            || items > m_limits.maxGraphItems - graphItemsAccounted)
            throw SabError(true);
        graphItemsAccounted += items;
    }

    void accountExtractionWork(std::size_t units = 1u) {
        if (extractionWorkUnitsProcessed
                > m_limits.maxExtractionWorkUnits
            || units > m_limits.maxExtractionWorkUnits
                            - extractionWorkUnitsProcessed)
            throw SabError(true);
        extractionWorkUnitsProcessed += units;
    }

    void accountOutputItems(std::size_t items = 1u) {
        if (outputItemsAccounted > m_limits.maxOutputItems
            || items > m_limits.maxOutputItems - outputItemsAccounted)
            throw SabError(true);
        outputItemsAccounted += items;
    }

    std::size_t tokenCapacityTarget(std::size_t oldCapacity,
                                    std::size_t needed) const {
        if (tokenCapacityItemsAccounted < oldCapacity)
            throw SabError();
        const std::size_t otherCapacity =
            tokenCapacityItemsAccounted - oldCapacity;
        if (otherCapacity > m_limits.maxTokenCapacityItems)
            throw SabError(true);
        const std::size_t available =
            m_limits.maxTokenCapacityItems - otherCapacity;
        if (needed > available)
            throw SabError(true);

        std::size_t target = needed;
        if (oldCapacity != 0u) {
            target = oldCapacity
                > std::numeric_limits<std::size_t>::max() - oldCapacity
                ? std::numeric_limits<std::size_t>::max()
                : oldCapacity * 2u;
            target = std::max(target, needed);
        }
        return std::min(target, available);
    }

    void accountTokenCapacity(std::size_t oldCapacity,
                             std::size_t newCapacity) {
        if (tokenCapacityItemsAccounted < oldCapacity)
            throw SabError();
        const std::size_t otherCapacity =
            tokenCapacityItemsAccounted - oldCapacity;
        if (otherCapacity > m_limits.maxTokenCapacityItems
            || newCapacity
                   > m_limits.maxTokenCapacityItems - otherCapacity)
            throw SabError(true);
        tokenCapacityItemsAccounted = otherCapacity + newCapacity;
    }

    std::size_t typePartCapacityTarget(std::size_t oldCapacity,
                                       std::size_t needed) const {
        if (oldCapacity > m_limits.maxTypePartCapacityItems
            || needed > m_limits.maxTypePartCapacityItems)
            throw SabError(true);
        std::size_t target = needed;
        if (oldCapacity != 0u) {
            target = oldCapacity
                > std::numeric_limits<std::size_t>::max() - oldCapacity
                ? std::numeric_limits<std::size_t>::max()
                : oldCapacity * 2u;
            target = std::max(target, needed);
        }
        return std::min(target, m_limits.maxTypePartCapacityItems);
    }

    void accountTypePartCapacity(std::size_t capacity) {
        if (capacity > m_limits.maxTypePartCapacityItems)
            throw SabError(true);
        typePartCapacityPeakItems = std::max(
            typePartCapacityPeakItems, capacity);
    }

    void checkSubtypeDepth(std::size_t depth) const {
        if (depth > m_limits.maxSubtypeDepth)
            throw SabError(true);
    }

    const DRW_SabParseLimits& limits() const { return m_limits; }

    std::size_t recordsProcessed = 0;
    std::size_t tagsProcessed = 0;
    std::size_t stringBytesAccounted = 0;
    std::size_t graphWorkUnitsProcessed = 0;
    std::size_t graphItemsAccounted = 0;
    std::size_t extractionWorkUnitsProcessed = 0;
    std::size_t outputItemsAccounted = 0;
    std::size_t tokenCapacityItemsAccounted = 0;
    std::size_t typePartCapacityPeakItems = 0;

private:
    const DRW_SabParseLimits& m_limits;
};

enum class TransformCandidateProfile {
    Invalid,
    TwelveValues,
    ThirteenValues
};

bool isEndMarker(const std::string& t);

std::size_t semanticTokenStart(const DRW_SabHeader& header,
                               const DRW_SabRecord& record);

bool admitSetItem(std::set<int>& values, int value,
                  SabParseBudget& budget);

TransformCandidateProfile parseTransformComponents(
    const std::string& literal, std::array<double, 12>& components,
    SabParseBudget& budget);

bool endsWith(const std::string& s, const std::string& suffix);

const DRW_AcisNode* nodeAt(const DRW_AcisModel& m, int idx);

bool isObservedAcis21500(const DRW_SabHeader& header);

bool bodyLumpChainMatchesUseIndex(
    const std::vector<int>& lumpNodeIndices,
    const std::vector<int>& lumpNextNodeIndices,
    const std::vector<int>& lumpUseNodeIndices,
    bool lumpChainNullTerminated, bool lumpChainCycleDetected,
    std::size_t lumpChainUnclassifiedLinkCount,
    bool lumpUseIndexCoversParsedLumps, SabParseBudget& budget);

bool isFinite(const DRW_Coord& point);

bool finiteProductQuotient3(double first, double second, double third,
                            double firstDenominator,
                            double secondDenominator, double& result);

bool isFiniteProjection(const DRW_AcisBrep& brep, SabParseBudget& budget);

void captureBudget(DRW_SabParseOutcome& outcome,
                   const SabParseBudget& budget);

bool buildAcisModelImpl(const DRW_SabData& sab, DRW_AcisModel& out,
                        SabParseBudget& budget);

bool extractAcisWireframeImpl(const DRW_AcisModel& model,
                             DRW_AcisBrep& out,
                             SabParseBudget& budget,
                             const std::vector<int>* selectedNodes = nullptr,
                             int* invalidSurfaceNodeIndex = nullptr,
                             int* invalidCurveNodeIndex = nullptr,
                             int* invalidPointNodeIndex = nullptr);

inline bool isStrictAcis21800(const DRW_SabHeader& header) {
    return header.signature == "ACIS BinaryFile" && header.version == 21800;
}

std::vector<DRW_Coord> intcurveControlPoints(
    const std::vector<DRW_SabToken>& tokens, std::size_t start, SabParseBudget& budget);
bool curveParams(const DRW_SabHeader& header, const DRW_AcisNode& curve,
                 DRW_AcisEdge& edge, SabParseBudget& budget);
bool surfaceParams(const DRW_SabHeader& header, const DRW_AcisNode& surface,
                   DRW_AcisFace& face, SabParseBudget& budget);

bool projectPointToAcisEllipseCurveImpl(
    const DRW_AcisEdge& edge, const DRW_Coord& point,
    double frameTolerance, bool allowNonUnique,
    DRW_Coord& projectedPoint) noexcept;

struct ScaledAcisProduct {
    double mantissa = 0.0;
    int exponent = 0;
};
bool scaledAcisProduct5(double first, double second, double third,
                        double fourth, double fifth, ScaledAcisProduct& result);
bool finiteScaledAcisSum6(const std::array<ScaledAcisProduct, 6>& terms,
                          double& result);
bool acisConeSurfaceFrame(const DRW_AcisFace& face, double frameTolerance,
                          DRW_Coord& unitAxis, DRW_Coord& unitMajor,
                          DRW_Coord& unitMinor, DRW_Coord& scaledProjectedMajor,
                          double& majorScale, double& projectedMajorLength) noexcept;

} // namespace drw_detail

#endif
