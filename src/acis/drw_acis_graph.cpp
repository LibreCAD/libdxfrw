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
using drw_detail::admitSetItem;
using drw_detail::buildAcisModelImpl;
using drw_detail::captureBudget;
using drw_detail::endsWith;
using drw_detail::extractAcisWireframeImpl;
using drw_detail::isEndMarker;
using drw_detail::isFinite;
using drw_detail::isFiniteProjection;
using drw_detail::isObservedAcis21500;
using drw_detail::nodeAt;
using drw_detail::semanticTokenStart;

namespace drw_detail {

bool admitSetItem(std::set<int>& values, int value,
                  SabParseBudget& budget) {
    if (values.find(value) != values.end())
        return false;
    // Charge before the set node is allocated. If insertion itself fails, the
    // operation reports the admitted work together with allocation failure.
    budget.accountOutputItems();
    values.insert(value);
    return true;
}

bool endsWith(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size()
        && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

const DRW_AcisNode* nodeAt(const DRW_AcisModel& m, int idx) {
    if (idx < 0 || idx >= static_cast<int>(m.nodes.size())) return nullptr;
    return &m.nodes[idx];
}

bool isObservedAcis21500(const DRW_SabHeader& header) {
    return header.signature == "ACIS BinaryFile" && header.version == 21500;
}

bool bodyLumpChainMatchesUseIndex(
    const std::vector<int>& lumpNodeIndices,
    const std::vector<int>& lumpNextNodeIndices,
    const std::vector<int>& lumpUseNodeIndices,
    bool lumpChainNullTerminated, bool lumpChainCycleDetected,
    std::size_t lumpChainUnclassifiedLinkCount,
    bool lumpUseIndexCoversParsedLumps, SabParseBudget& budget) {
    if (!lumpUseIndexCoversParsedLumps || lumpNodeIndices.empty()
        || lumpNodeIndices.size() != lumpNextNodeIndices.size()
        || lumpNodeIndices.size() != lumpUseNodeIndices.size()
        || !lumpChainNullTerminated || lumpChainCycleDetected
        || lumpChainUnclassifiedLinkCount != 0u)
        return false;

    for (std::size_t index = 0u; index < lumpNodeIndices.size(); ++index) {
        budget.accountExtractionWork();
        const int expectedNext = index + 1u < lumpNodeIndices.size()
            ? lumpNodeIndices[index + 1u] : -1;
        if (lumpNextNodeIndices[index] != expectedNext)
            return false;

        std::size_t low = 0u;
        std::size_t high = lumpUseNodeIndices.size();
        while (low < high) {
            budget.accountExtractionWork();
            const std::size_t middle = low + (high - low) / 2u;
            if (lumpUseNodeIndices[middle] < lumpNodeIndices[index])
                low = middle + 1u;
            else
                high = middle;
        }
        if (low >= lumpUseNodeIndices.size()
            || lumpUseNodeIndices[low] != lumpNodeIndices[index])
            return false;
    }
    return true;
}

bool isFiniteProjection(const DRW_AcisBrep& brep, SabParseBudget& budget) {
    if (brep.hasBBox
        && (!isFinite(brep.bboxMin) || !isFinite(brep.bboxMax)))
        return false;

    for (const DRW_AcisVertex& vertex : brep.vertices) {
        budget.accountExtractionWork();
        if (vertex.valid && !isFinite(vertex.point))
            return false;
    }
    for (const DRW_AcisEdge& edge : brep.edges) {
        budget.accountExtractionWork();
        if ((edge.hasStart && !isFinite(edge.start))
            || (edge.hasEnd && !isFinite(edge.end)))
            return false;
        if (!edge.hasCurve)
            continue;
        switch (edge.curveType) {
        case DRW_AcisCurve::Straight:
            if (!isFinite(edge.p0) || !isFinite(edge.p1))
                return false;
            break;
        case DRW_AcisCurve::Ellipse:
            if (!isFinite(edge.p0) || !isFinite(edge.p1)
                || !isFinite(edge.p2) || !std::isfinite(edge.ratio))
                return false;
            break;
        case DRW_AcisCurve::Intcurve:
            for (const DRW_Coord& point : edge.controlPoints) {
                budget.accountExtractionWork();
                if (!isFinite(point))
                    return false;
            }
            break;
        case DRW_AcisCurve::Unknown:
            break;
        }
    }
    for (const DRW_AcisFace& face : brep.faces) {
        budget.accountExtractionWork();
        if (!face.hasSurface)
            continue;
        if (!isFinite(face.p0) || !isFinite(face.p1))
            return false;
        switch (face.surfaceType) {
        case DRW_AcisSurface::Plane:
            if (face.hasUDir && !isFinite(face.p2))
                return false;
            break;
        case DRW_AcisSurface::Cone:
            if (!isFinite(face.p2) || !std::isfinite(face.ratio)
                || !std::isfinite(face.sineAngle)
                || !std::isfinite(face.cosineAngle))
                return false;
            break;
        case DRW_AcisSurface::Torus:
            if ((face.hasUDir && !isFinite(face.p2))
                || !std::isfinite(face.majorRadius)
                || !std::isfinite(face.minorRadius))
                return false;
            break;
        case DRW_AcisSurface::Sphere:
            if ((face.hasUDir && !isFinite(face.p2))
                || !std::isfinite(face.majorRadius))
                return false;
            break;
        case DRW_AcisSurface::Spline:
        case DRW_AcisSurface::Unknown:
            break;
        }
    }
    return true;
}

bool buildAcisModelImpl(const DRW_SabData& sab, DRW_AcisModel& out,
                        SabParseBudget& budget) {
    if (sab.records.size()
        > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        return false;

    budget.accountGraphItems(sab.records.size());
    budget.accountGraphWork(sab.records.size());
    budget.accountString(sab.header.signature.size());
    budget.accountString(sab.header.productId.size());
    budget.accountString(sab.header.acisVersion.size());
    budget.accountString(sab.header.creationDate.size());

    // The temporary planner vector retains one slot per record while the
    // reference vectors are sized. Include those slots in the aggregate graph
    // item budget before reserving storage.
    budget.accountGraphItems(sab.records.size());
    std::vector<std::size_t> referenceCounts;
    referenceCounts.reserve(sab.records.size());
    std::size_t totalTokenCount = 0;
    for (const DRW_SabRecord& record : sab.records) {
        const std::size_t dataTokenStart =
            semanticTokenStart(sab.header, record);
        budget.accountString(record.type.size());
        budget.accountString(record.type.size());
        budget.accountGraphItems(record.tokens.size());
        budget.accountGraphWork(record.tokens.size());
        if (record.tokens.size()
            > std::numeric_limits<std::size_t>::max() - totalTokenCount)
            throw SabError(true);
        totalTokenCount += record.tokens.size();

        std::size_t referenceCount = 0;
        for (std::size_t tokenIndex = 0;
             tokenIndex < record.tokens.size(); ++tokenIndex) {
            const DRW_SabToken& token = record.tokens[tokenIndex];
            if (tokenIndex >= dataTokenStart
                && token.tag == DRW_SabTag::Pointer) {
                if (referenceCount == std::numeric_limits<std::size_t>::max())
                    throw SabError(true);
                ++referenceCount;
            }
            budget.accountString(token.sval.size());
        }
        budget.accountGraphItems(referenceCount);
        referenceCounts.push_back(referenceCount);
    }

    // Account the copy pass and pointer-resolution pass before allocating the
    // graph. The earlier pass counts strings and pointer slots; these two
    // passes bound the work performed by vector/string copies and ref builds.
    budget.accountGraphWork(totalTokenCount);
    budget.accountGraphWork(totalTokenCount);

    DRW_AcisModel model;
    model.header = sab.header;
    model.nodes.resize(sab.records.size());
    const int nodeCount = static_cast<int>(model.nodes.size());
    for (std::size_t i = 0; i < sab.records.size(); ++i) {
        DRW_AcisNode& node = model.nodes[i];
        const DRW_SabRecord& source = sab.records[i];
        node.index = static_cast<int>(i);
        node.type = source.type;
        node.record = source;
        node.refs.reserve(referenceCounts[i]);
        for (std::size_t tokenIndex =
                 semanticTokenStart(sab.header, node.record);
             tokenIndex < node.record.tokens.size(); ++tokenIndex) {
            const DRW_SabToken& token = node.record.tokens[tokenIndex];
            if (token.tag != DRW_SabTag::Pointer)
                continue;
            const bool targetInRange = token.ival >= 0
                && static_cast<unsigned long long>(token.ival)
                    < static_cast<unsigned long long>(nodeCount);
            node.refs.push_back(targetInRange
                                    ? static_cast<int>(token.ival) : -1);
        }
    }
    out = std::move(model);
    return true;
}

} // namespace drw_detail

namespace {

// ── Layer 3 helpers: graph navigation (geometry.ts) ────────────────────────

// First non-null ref whose type == suffix or endsWith(suffix); -1 if none.
int refOfType(const DRW_AcisModel& m, const DRW_AcisNode& node,
              const std::string& suffix, SabParseBudget& budget) {
    for (int ref : node.refs) {
        budget.accountExtractionWork();
        const DRW_AcisNode* n = nodeAt(m, ref);
        if (n && (n->type == suffix || endsWith(n->type, suffix))) return ref;
    }
    return -1;
}

int exactRefOfType(const DRW_AcisModel& m, const DRW_AcisNode& node,
                   const std::string& type, SabParseBudget& budget) {
    for (int ref : node.refs) {
        budget.accountExtractionWork();
        const DRW_AcisNode* n = nodeAt(m, ref);
        if (n && n->type == type)
            return ref;
    }
    return -1;
}

bool isStrictAcis21800(const DRW_SabHeader& header) {
    return header.signature == "ACIS BinaryFile" && header.version == 21800;
}

int pointerRefOfType(const DRW_AcisModel& model, const DRW_AcisNode& node,
                     std::size_t ordinal, const char* type,
                     SabParseBudget& budget) {
    budget.accountExtractionWork();
    if (ordinal >= node.refs.size())
        return -1;
    const int index = node.refs[ordinal];
    const DRW_AcisNode* target = nodeAt(model, index);
    return target && target->type == type ? index : -1;
}

struct ParsedAcisUseIndexes {
    std::map<int, std::vector<int>> coedgeNodeIndicesByEdge;
    std::map<int, std::vector<int>> coedgeNodeIndicesByLoop;
    std::map<int, std::vector<int>> loopNodeIndicesByFace;
    std::map<int, std::vector<int>> faceNodeIndicesByShell;
    std::map<int, std::vector<int>> shellNodeIndicesByLump;
    std::size_t unclassifiedCoedgeCount = 0u;
    int firstUnclassifiedCoedgeNodeIndex = -1;
    std::size_t unclassifiedCoedgeOwnerCount = 0u;
    int firstUnclassifiedCoedgeOwnerNodeIndex = -1;
    std::size_t unclassifiedLoopCount = 0u;
    int firstUnclassifiedLoopNodeIndex = -1;
    std::size_t unclassifiedFaceCount = 0u;
    int firstUnclassifiedFaceNodeIndex = -1;
    std::size_t unclassifiedShellCount = 0u;
    int firstUnclassifiedShellNodeIndex = -1;

    bool coversParsedCoedges() const {
        return unclassifiedCoedgeCount == 0u;
    }

    bool coversParsedCoedgeOwners() const {
        return unclassifiedCoedgeOwnerCount == 0u;
    }

    bool coversParsedLoops() const {
        return unclassifiedLoopCount == 0u;
    }

    bool coversParsedFaces() const {
        return unclassifiedFaceCount == 0u;
    }

    bool coversParsedShells() const {
        return unclassifiedShellCount == 0u;
    }
};

ParsedAcisUseIndexes indexParsedAcisUses(
    const DRW_AcisModel& model, const std::set<int>& projectedEdgeIndices,
    const std::set<int>& projectedLoopIndices,
    const std::set<int>& projectedFaceIndices,
    const std::set<int>& projectedShellIndices,
    const std::set<int>& projectedLumpIndices, SabParseBudget& budget) {
    ParsedAcisUseIndexes parsedUses;
    const bool strict21800 = isStrictAcis21800(model.header);
    const bool observed21500 = isObservedAcis21500(model.header);
    if ((!strict21800 && !observed21500)
        || (projectedEdgeIndices.empty() && projectedLoopIndices.empty()
            && projectedFaceIndices.empty()
            && projectedShellIndices.empty() && projectedLumpIndices.empty()))
        return parsedUses;

    // Build source-ordered indexes for the incidence families in one pass.
    // Retain profile-scoped pointer roles. ACIS 21500 observations include
    // the common attribute pointer in the raw rows, shifting each data-role
    // slot by one from the rooted 21800 projection. Account for unclassified
    // records too, so a partial index is never reported as a complete census.
    const std::size_t coedgeEdgeOrdinal = observed21500 ? 5u : 4u;
    const std::size_t coedgeLoopOrdinal = observed21500 ? 6u : 5u;
    const std::size_t loopFaceOrdinal = observed21500 ? 4u : 3u;
    const std::size_t faceShellOrdinal = observed21500 ? 4u : 3u;
    const std::size_t shellLumpOrdinal = observed21500 ? 6u : 5u;
    for (std::size_t sourceIndex = 0u;
         sourceIndex < model.nodes.size(); ++sourceIndex) {
        budget.accountExtractionWork();
        const DRW_AcisNode& source = model.nodes[sourceIndex];
        if (!projectedEdgeIndices.empty() && source.type == "coedge") {
            const auto markUnclassified = [&parsedUses, sourceIndex]() {
                ++parsedUses.unclassifiedCoedgeCount;
                if (parsedUses.firstUnclassifiedCoedgeNodeIndex < 0)
                    parsedUses.firstUnclassifiedCoedgeNodeIndex =
                        static_cast<int>(sourceIndex);
            };
            if ((observed21500 && source.refs.size() != 8u)
                || source.refs.size() <= coedgeEdgeOrdinal) {
                markUnclassified();
            } else {
                const int edgeIndex = source.refs[coedgeEdgeOrdinal];
                const DRW_AcisNode* edge = nodeAt(model, edgeIndex);
                if (!edge || edge->type != "edge") {
                    markUnclassified();
                } else if (projectedEdgeIndices.find(edgeIndex)
                           != projectedEdgeIndices.end()) {
                    auto indexed =
                        parsedUses.coedgeNodeIndicesByEdge.find(edgeIndex);
                    if (indexed
                        == parsedUses.coedgeNodeIndicesByEdge.end()) {
                        budget.accountOutputItems(
                            2u); // map entry and vector object
                        indexed = parsedUses.coedgeNodeIndicesByEdge.emplace(
                            edgeIndex, std::vector<int>()).first;
                    }
                    budget.accountOutputItems();
                    indexed->second.push_back(
                        static_cast<int>(sourceIndex));
                }
            }
        }

        if (!projectedLoopIndices.empty() && source.type == "coedge") {
            const auto markUnclassified = [&parsedUses, sourceIndex]() {
                ++parsedUses.unclassifiedCoedgeOwnerCount;
                if (parsedUses.firstUnclassifiedCoedgeOwnerNodeIndex < 0)
                    parsedUses.firstUnclassifiedCoedgeOwnerNodeIndex =
                        static_cast<int>(sourceIndex);
            };
            if ((observed21500 && source.refs.size() != 8u)
                || source.refs.size() <= coedgeLoopOrdinal) {
                markUnclassified();
            } else {
                const int loopIndex = source.refs[coedgeLoopOrdinal];
                const DRW_AcisNode* loop = nodeAt(model, loopIndex);
                if (!loop || loop->type != "loop") {
                    markUnclassified();
                } else if (projectedLoopIndices.find(loopIndex)
                           != projectedLoopIndices.end()) {
                    auto indexed =
                        parsedUses.coedgeNodeIndicesByLoop.find(loopIndex);
                    if (indexed
                        == parsedUses.coedgeNodeIndicesByLoop.end()) {
                        budget.accountOutputItems(
                            2u); // map entry and vector object
                        indexed = parsedUses.coedgeNodeIndicesByLoop.emplace(
                            loopIndex, std::vector<int>()).first;
                    }
                    budget.accountOutputItems();
                    indexed->second.push_back(
                        static_cast<int>(sourceIndex));
                }
            }
        }

        if (!projectedFaceIndices.empty() && source.type == "loop") {
            const auto markUnclassified = [&parsedUses, sourceIndex]() {
                ++parsedUses.unclassifiedLoopCount;
                if (parsedUses.firstUnclassifiedLoopNodeIndex < 0)
                    parsedUses.firstUnclassifiedLoopNodeIndex =
                        static_cast<int>(sourceIndex);
            };
            if ((observed21500 && source.refs.size() != 5u)
                || source.refs.size() <= loopFaceOrdinal) {
                markUnclassified();
            } else {
                const int faceIndex = source.refs[loopFaceOrdinal];
                const DRW_AcisNode* face = nodeAt(model, faceIndex);
                if (!face || face->type != "face") {
                    markUnclassified();
                } else if (projectedFaceIndices.find(faceIndex)
                           != projectedFaceIndices.end()) {
                    auto indexed =
                        parsedUses.loopNodeIndicesByFace.find(faceIndex);
                    if (indexed
                        == parsedUses.loopNodeIndicesByFace.end()) {
                        budget.accountOutputItems(
                            2u); // map entry and vector object
                        indexed = parsedUses.loopNodeIndicesByFace.emplace(
                            faceIndex, std::vector<int>()).first;
                    }
                    budget.accountOutputItems();
                    indexed->second.push_back(
                        static_cast<int>(sourceIndex));
                }
            }
        }

        if (!projectedShellIndices.empty() && source.type == "face") {
            const auto markUnclassified = [&parsedUses, sourceIndex]() {
                ++parsedUses.unclassifiedFaceCount;
                if (parsedUses.firstUnclassifiedFaceNodeIndex < 0)
                    parsedUses.firstUnclassifiedFaceNodeIndex =
                        static_cast<int>(sourceIndex);
            };
            if ((observed21500 && source.refs.size() != 7u)
                || source.refs.size() <= faceShellOrdinal) {
                markUnclassified();
            } else {
                const int shellIndex = source.refs[faceShellOrdinal];
                const DRW_AcisNode* shell = nodeAt(model, shellIndex);
                if (!shell || shell->type != "shell") {
                    markUnclassified();
                } else if (projectedShellIndices.find(shellIndex)
                           != projectedShellIndices.end()) {
                    auto indexed =
                        parsedUses.faceNodeIndicesByShell.find(shellIndex);
                    if (indexed
                        == parsedUses.faceNodeIndicesByShell.end()) {
                        budget.accountOutputItems(
                            2u); // map entry and vector object
                        indexed = parsedUses.faceNodeIndicesByShell.emplace(
                            shellIndex, std::vector<int>()).first;
                    }
                    budget.accountOutputItems();
                    indexed->second.push_back(
                        static_cast<int>(sourceIndex));
                }
            }
        }

        if (!projectedLumpIndices.empty() && source.type == "shell") {
            const auto markUnclassified = [&parsedUses, sourceIndex]() {
                ++parsedUses.unclassifiedShellCount;
                if (parsedUses.firstUnclassifiedShellNodeIndex < 0)
                    parsedUses.firstUnclassifiedShellNodeIndex =
                        static_cast<int>(sourceIndex);
            };
            if ((observed21500 && source.refs.size() != 7u)
                || source.refs.size() <= shellLumpOrdinal) {
                markUnclassified();
            } else {
                const int lumpIndex = source.refs[shellLumpOrdinal];
                const DRW_AcisNode* lump = nodeAt(model, lumpIndex);
                if (!lump || lump->type != "lump") {
                    markUnclassified();
                } else if (projectedLumpIndices.find(lumpIndex)
                           != projectedLumpIndices.end()) {
                    auto indexed =
                        parsedUses.shellNodeIndicesByLump.find(lumpIndex);
                    if (indexed
                        == parsedUses.shellNodeIndicesByLump.end()) {
                        budget.accountOutputItems(
                            2u); // map entry and vector object
                        indexed = parsedUses.shellNodeIndicesByLump.emplace(
                            lumpIndex, std::vector<int>()).first;
                    }
                    budget.accountOutputItems();
                    indexed->second.push_back(
                        static_cast<int>(sourceIndex));
                }
            }
        }
    }
    return parsedUses;
}

void projectCoedgePartnerRing(
    const DRW_AcisModel& model, int startCoedgeIndex,
    SabParseBudget& budget, std::vector<int>& coedgeNodeIndices,
    std::vector<int>& nextCoedgeNodeIndices, bool& hasObservation,
    bool& ringClosed) {
    const bool strict21800 = isStrictAcis21800(model.header);
    const bool observed21500 = isObservedAcis21500(model.header);
    hasObservation = strict21800 || observed21500;
    ringClosed = false;
    coedgeNodeIndices.clear();
    nextCoedgeNodeIndices.clear();
    if (!hasObservation || startCoedgeIndex < 0)
        return;

    // Partner links form a circular list in this reviewed profile. Retain the
    // exact unique traversal and each outgoing target so a cycle that enters a
    // different coedge is distinguishable from a ring returning to its root.
    std::set<int> seen;
    int currentCoedgeIndex = startCoedgeIndex;
    while (currentCoedgeIndex >= 0) {
        budget.accountExtractionWork();
        if (seen.find(currentCoedgeIndex) != seen.end()) {
            ringClosed = currentCoedgeIndex == startCoedgeIndex;
            break;
        }

        // Account for the cycle guard and both retained identity rows before
        // allocating any of their entries.
        budget.accountOutputItems(3u);
        seen.insert(currentCoedgeIndex);
        coedgeNodeIndices.push_back(currentCoedgeIndex);

        const DRW_AcisNode* coedge = nodeAt(model, currentCoedgeIndex);
        const int nextCoedgeIndex = coedge
            ? pointerRefOfType(model, *coedge,
                               observed21500 ? 4u : 3u,
                               "coedge", budget) : -1;
        nextCoedgeNodeIndices.push_back(nextCoedgeIndex);
        if (nextCoedgeIndex < 0)
            break;
        currentCoedgeIndex = nextCoedgeIndex;
    }
}

bool coedgePartnerRingMatchesEdgeUseIndex(
    int startCoedgeIndex, const std::vector<int>& ringNodeIndices,
    const std::vector<int>& ringNextNodeIndices, bool ringClosed,
    const std::vector<int>& edgeUseNodeIndices,
    bool edgeUseIndexCoversParsedCoedges, SabParseBudget& budget) {
    if (!edgeUseIndexCoversParsedCoedges || !ringClosed
        || ringNodeIndices.empty()
        || ringNodeIndices.size() != ringNextNodeIndices.size()
        || ringNodeIndices.size() != edgeUseNodeIndices.size()
        || ringNodeIndices.front() != startCoedgeIndex)
        return false;

    for (std::size_t index = 0u; index < ringNodeIndices.size(); ++index) {
        budget.accountExtractionWork();
        const int expectedTarget = index + 1u < ringNodeIndices.size()
            ? ringNodeIndices[index + 1u] : ringNodeIndices.front();
        if (ringNextNodeIndices[index] != expectedTarget)
            return false;

        // The use index is assembled in model-node order, so binary search
        // proves set equality when combined with equal, duplicate-free sizes.
        std::size_t low = 0u;
        std::size_t high = edgeUseNodeIndices.size();
        while (low < high) {
            budget.accountExtractionWork();
            const std::size_t middle = low + (high - low) / 2u;
            if (edgeUseNodeIndices[middle] < ringNodeIndices[index])
                low = middle + 1u;
            else
                high = middle;
        }
        if (low >= edgeUseNodeIndices.size()
            || edgeUseNodeIndices[low] != ringNodeIndices[index])
            return false;
    }
    return true;
}

bool faceLoopChainMatchesUseIndex(
    const std::vector<DRW_AcisFaceLoop>& faceLoops,
    const std::vector<int>& loopUseNodeIndices,
    const std::vector<int>& loopNextNodeIndices,
    bool loopChainNullTerminated, bool loopChainCycleDetected,
    std::size_t loopChainUnclassifiedNextLinkCount,
    bool loopUseIndexCoversParsedLoops, SabParseBudget& budget) {
    if (!loopUseIndexCoversParsedLoops || faceLoops.empty()
        || faceLoops.size() != loopUseNodeIndices.size()
        || faceLoops.size() != loopNextNodeIndices.size()
        || !loopChainNullTerminated || loopChainCycleDetected
        || loopChainUnclassifiedNextLinkCount != 0u)
        return false;

    for (std::size_t index = 0u; index < faceLoops.size(); ++index) {
        const DRW_AcisFaceLoop& faceLoop = faceLoops[index];
        budget.accountExtractionWork();
        const int expectedNextLoop = index + 1u < faceLoops.size()
            ? faceLoops[index + 1u].nodeIndex : -1;
        if (loopNextNodeIndices[index] != expectedNextLoop)
            return false;
        std::size_t low = 0u;
        std::size_t high = loopUseNodeIndices.size();
        while (low < high) {
            budget.accountExtractionWork();
            const std::size_t middle = low + (high - low) / 2u;
            if (loopUseNodeIndices[middle] < faceLoop.nodeIndex)
                low = middle + 1u;
            else
                high = middle;
        }
        if (low >= loopUseNodeIndices.size()
            || loopUseNodeIndices[low] != faceLoop.nodeIndex)
            return false;
    }
    return true;
}

bool loopCoedgeChainMatchesUseIndex(
    int loopNodeIndex, const std::vector<int>& coedgeNodeIndices,
    const std::vector<int>& coedgeNextNodeIndices,
    const std::vector<int>& coedgeLoopNodeIndices,
    bool hasCoedgeRingClosure, bool coedgeRingClosed, bool coedgeRingOpen,
    bool coedgeLinksReciprocal,
    const std::vector<int>& coedgeUseNodeIndices,
    bool coedgeUseIndexCoversParsedCoedges, SabParseBudget& budget) {
    const std::size_t coedgeCount = coedgeNodeIndices.size();
    if (!coedgeUseIndexCoversParsedCoedges || coedgeCount == 0u
        || coedgeCount != coedgeUseNodeIndices.size()
        || coedgeCount != coedgeNextNodeIndices.size()
        || coedgeCount != coedgeLoopNodeIndices.size()
        || !hasCoedgeRingClosure
        || coedgeRingClosed == coedgeRingOpen
        || !coedgeLinksReciprocal)
        return false;

    for (std::size_t index = 0u; index < coedgeCount; ++index) {
        budget.accountExtractionWork();
        if (coedgeUseNodeIndices[index] < 0
            || (index > 0u
                && coedgeUseNodeIndices[index - 1u]
                    >= coedgeUseNodeIndices[index]))
            return false;

        const int expectedNext = index + 1u < coedgeCount
            ? coedgeNodeIndices[index + 1u]
            : (coedgeRingClosed ? coedgeNodeIndices.front() : -1);
        if (coedgeNextNodeIndices[index] != expectedNext
            || coedgeLoopNodeIndices[index] != loopNodeIndex)
            return false;

        // The parsed-model census is source ordered. Equal cardinality plus
        // unique chain nodes and exact membership proves identity-set equality
        // while allowing source order to differ from next-link traversal.
        std::size_t low = 0u;
        std::size_t high = coedgeUseNodeIndices.size();
        while (low < high) {
            budget.accountExtractionWork();
            const std::size_t middle = low + (high - low) / 2u;
            if (coedgeUseNodeIndices[middle]
                < coedgeNodeIndices[index])
                low = middle + 1u;
            else
                high = middle;
        }
        if (low >= coedgeUseNodeIndices.size()
            || coedgeUseNodeIndices[low]
                != coedgeNodeIndices[index])
            return false;
    }
    return true;
}

bool shellFaceChainMatchesUseIndex(
    const std::vector<int>& faceNodeIndices,
    const std::vector<int>& faceNextNodeIndices,
    const std::vector<int>& faceUseNodeIndices,
    bool faceChainNullTerminated, bool faceChainCycleDetected,
    std::size_t faceChainUnclassifiedLinkCount,
    bool faceUseIndexCoversParsedFaces, SabParseBudget& budget) {
    if (!faceUseIndexCoversParsedFaces || faceNodeIndices.empty()
        || faceNodeIndices.size() != faceNextNodeIndices.size()
        || faceNodeIndices.size() != faceUseNodeIndices.size()
        || !faceChainNullTerminated || faceChainCycleDetected
        || faceChainUnclassifiedLinkCount != 0u)
        return false;

    for (std::size_t index = 0u; index < faceNodeIndices.size(); ++index) {
        budget.accountExtractionWork();
        const int expectedNext = index + 1u < faceNodeIndices.size()
            ? faceNodeIndices[index + 1u] : -1;
        if (faceNextNodeIndices[index] != expectedNext)
            return false;

        std::size_t low = 0u;
        std::size_t high = faceUseNodeIndices.size();
        while (low < high) {
            budget.accountExtractionWork();
            const std::size_t middle = low + (high - low) / 2u;
            if (faceUseNodeIndices[middle] < faceNodeIndices[index])
                low = middle + 1u;
            else
                high = middle;
        }
        if (low >= faceUseNodeIndices.size()
            || faceUseNodeIndices[low] != faceNodeIndices[index])
            return false;
    }
    return true;
}

bool lumpShellChainMatchesUseIndex(
    const std::vector<int>& shellNodeIndices,
    const std::vector<int>& shellNextNodeIndices,
    const std::vector<int>& shellUseNodeIndices,
    bool shellChainNullTerminated, bool shellChainCycleDetected,
    std::size_t shellChainUnclassifiedLinkCount,
    bool shellUseIndexCoversParsedShells, SabParseBudget& budget) {
    if (!shellUseIndexCoversParsedShells || shellNodeIndices.empty()
        || shellNodeIndices.size() != shellNextNodeIndices.size()
        || shellNodeIndices.size() != shellUseNodeIndices.size()
        || !shellChainNullTerminated || shellChainCycleDetected
        || shellChainUnclassifiedLinkCount != 0u)
        return false;

    for (std::size_t index = 0u; index < shellNodeIndices.size(); ++index) {
        budget.accountExtractionWork();
        const int expectedNext = index + 1u < shellNodeIndices.size()
            ? shellNodeIndices[index + 1u] : -1;
        if (shellNextNodeIndices[index] != expectedNext)
            return false;

        std::size_t low = 0u;
        std::size_t high = shellUseNodeIndices.size();
        while (low < high) {
            budget.accountExtractionWork();
            const std::size_t middle = low + (high - low) / 2u;
            if (shellUseNodeIndices[middle] < shellNodeIndices[index])
                low = middle + 1u;
            else
                high = middle;
        }
        if (low >= shellUseNodeIndices.size()
            || shellUseNodeIndices[low] != shellNodeIndices[index])
            return false;
    }
    return true;
}

int pointerRefWithSuffix(const DRW_AcisModel& model, const DRW_AcisNode& node,
                         std::size_t ordinal, const char* suffix,
                         SabParseBudget& budget) {
    budget.accountExtractionWork();
    if (ordinal >= node.refs.size())
        return -1;
    const int index = node.refs[ordinal];
    const DRW_AcisNode* target = nodeAt(model, index);
    return target && (target->type == suffix || endsWith(target->type, suffix))
        ? index : -1;
}

// All non-null refs whose type == `type` exactly.
bool vertexPoint(const DRW_AcisModel& m, int vertexIdx, DRW_Coord& out,
                 SabParseBudget& budget,
                 int* invalidPointNodeIndex = nullptr,
                 int* resolvedPointNodeIndex = nullptr,
                 bool exact21800PointReference = false) {
    const DRW_AcisNode* vertex = nodeAt(m, vertexIdx);
    if (!vertex) return false;
    const int pointIdx = exact21800PointReference
        ? pointerRefOfType(m, *vertex, 2u, "point", budget)
        : refOfType(m, *vertex, "point", budget);
    const DRW_AcisNode* point = nodeAt(m, pointIdx);
    if (!point) return false;
    if (resolvedPointNodeIndex)
        *resolvedPointNodeIndex = pointIdx;
    const std::size_t start = semanticTokenStart(m.header, point->record);
    for (std::size_t i = start; i < point->record.tokens.size(); ++i) {
        budget.accountExtractionWork();
        const DRW_SabToken& t = point->record.tokens[i];
        if (t.tag == DRW_SabTag::LocationVec) {
            if (!isFinite(t.vec) && invalidPointNodeIndex) {
                *invalidPointNodeIndex = pointIdx;
                return false;
            }
            out = t.vec;
            return true;
        }
    }
    return false;
}

// Walks a record's tokens in wire order, yielding the next token of a wanted tag.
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
        const DRW_SabToken* t = next1(DRW_SabTag::Double);
        if (!t) return false;
        out = t->dval;
        return true;
    }

private:
    const std::vector<DRW_SabToken>& m_tokens;
    SabParseBudget& m_budget;
    std::size_t m_i = 0;
    const DRW_SabToken* next1(int tag) {
        while (m_i < m_tokens.size()) {
            m_budget.accountExtractionWork();
            const DRW_SabToken& t = m_tokens[m_i++];
            if (t.tag == tag) return &t;
        }
        return nullptr;
    }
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
        skipPointers();
        if (m_i >= m_tokens.size())
            return nullptr;
        m_budget.accountExtractionWork();
        const DRW_SabToken& token = m_tokens[m_i++];
        return token.tag == expectedTag ? &token : nullptr;
    }

    const DRW_SabToken* nextVector() {
        skipPointers();
        if (m_i >= m_tokens.size())
            return nullptr;
        m_budget.accountExtractionWork();
        const DRW_SabToken& token = m_tokens[m_i++];
        return token.tag == DRW_SabTag::LocationVec
                || token.tag == DRW_SabTag::DirectionVec
            ? &token : nullptr;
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

    void skipPointers() {
        while (m_i < m_tokens.size()
               && m_tokens[m_i].tag == DRW_SabTag::Pointer) {
            m_budget.accountExtractionWork();
            ++m_i;
        }
    }
};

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
    const bool strict21800 = header.signature == "ACIS BinaryFile"
        && header.version == 21800;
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

bool sphereSurfaceParams(const DRW_SabHeader& header,
                         const DRW_AcisNode& surface, DRW_AcisFace& face,
                         SabParseBudget& budget);

// Fill a face's analytic surface params from its surface node.
bool surfaceParams(const DRW_SabHeader& header,
                   const DRW_AcisNode& surface, DRW_AcisFace& face,
                   SabParseBudget& budget) {
    const bool strict21800 = header.signature == "ACIS BinaryFile"
        && header.version == 21800;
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
        if (strict21800)
            return sphereSurfaceParams(header, surface, face, budget);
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

bool sphereSurfaceParams(const DRW_SabHeader& header,
                         const DRW_AcisNode& surface, DRW_AcisFace& face,
                         SabParseBudget& budget) {
    OrderedTokenCursor ordered(header, surface.record, budget);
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

DRW_AcisSurface surfaceKind(const std::string& type) {
    if (type == "plane-surface") return DRW_AcisSurface::Plane;
    if (type == "cone-surface") return DRW_AcisSurface::Cone;
    if (type == "torus-surface") return DRW_AcisSurface::Torus;
    if (type == "sphere-surface") return DRW_AcisSurface::Sphere;
    if (type == "spline-surface") return DRW_AcisSurface::Spline;
    return DRW_AcisSurface::Unknown;
}

DRW_AcisCurve curveKind(const std::string& type) {
    if (type == "straight-curve") return DRW_AcisCurve::Straight;
    if (type == "ellipse-curve") return DRW_AcisCurve::Ellipse;
    if (type == "intcurve-curve") return DRW_AcisCurve::Intcurve;
    return DRW_AcisCurve::Unknown;
}

// Capture coedge identities in a loop's next-link order, cycle-guarded. This
// preserves the source ring structure without deciding whether that ring is
// a geometrically valid B-rep boundary.
std::vector<int> loopCoedgeNodeIndices(const DRW_AcisModel& m,
                                      const DRW_AcisNode& loop,
                                      SabParseBudget& budget,
                                      bool& hasRingClosure,
                                      bool& ringClosed) {
    std::vector<int> indices;
    const bool strict21800 = isStrictAcis21800(m.header);
    const bool observed21500 = isObservedAcis21500(m.header)
        && loop.refs.size() == 5u;
    hasRingClosure = strict21800 || observed21500;
    ringClosed = false;
    int start = strict21800
        ? pointerRefOfType(m, loop, 2u, "coedge", budget)
        : observed21500
            ? pointerRefOfType(m, loop, 3u, "coedge", budget)
            : exactRefOfType(m, loop, "coedge", budget);
    if (start < 0) return indices;
    std::set<int> seen;
    int coedge = start;
    while (coedge >= 0) {
        budget.accountExtractionWork();
        if (seen.find(coedge) != seen.end()) {
            ringClosed = hasRingClosure && coedge == start;
            break;
        }
        // The cycle guard and retained ordered identity row occupy storage.
        budget.accountOutputItems(2u);
        seen.insert(coedge);
        indices.push_back(coedge);
        const DRW_AcisNode* c = nodeAt(m, coedge);
        if (!c) break;
        coedge = strict21800
            ? pointerRefOfType(m, *c, 1u, "coedge", budget)
            : observed21500 && c->refs.size() == 8u
                ? pointerRefOfType(m, *c, 2u, "coedge", budget)
                : exactRefOfType(m, *c, "coedge", budget);
    }
    return indices;
}

// Resolve an exact coedge pointer role for the admitted 21800 profile. Keep
// one slot per coedge and use -1 for null, absent, or untyped targets so
// consumers never infer a relation from entity-record order.
std::vector<int> loopCoedgePointerNodeIndices(
    const DRW_AcisModel& model, const std::vector<int>& coedgeNodeIndices,
    std::size_t pointerOrdinal, const char* expectedType,
    SabParseBudget& budget) {
    std::vector<int> nodeIndices;
    const bool strict21800 = model.header.signature == "ACIS BinaryFile"
        && model.header.version == 21800;
    const bool observed21500 = isObservedAcis21500(model.header);
    const std::size_t profileOrdinal = observed21500
        ? pointerOrdinal + 1u : pointerOrdinal;
    for (int coedgeIndex : coedgeNodeIndices) {
        budget.accountExtractionWork();
        int targetIndex = -1;
        const DRW_AcisNode* coedge = nodeAt(model, coedgeIndex);
        if ((strict21800 || observed21500) && coedge
            && (!observed21500 || coedge->refs.size() == 8u)
            && coedge->refs.size() > profileOrdinal) {
            const int candidate = coedge->refs[profileOrdinal];
            const DRW_AcisNode* target = nodeAt(model, candidate);
            if (target && target->type == expectedType)
                targetIndex = candidate;
        }
        budget.accountOutputItems();
        nodeIndices.push_back(targetIndex);
    }
    return nodeIndices;
}

std::vector<int> loopCoedgeEdgeNodeIndices(
    const DRW_AcisModel& model, const std::vector<int>& coedgeNodeIndices,
    SabParseBudget& budget) {
    return loopCoedgePointerNodeIndices(model, coedgeNodeIndices, 4u, "edge",
                                        budget);
}

std::vector<int> loopCoedgePreviousNodeIndices(
    const DRW_AcisModel& model, const std::vector<int>& coedgeNodeIndices,
    SabParseBudget& budget) {
    return loopCoedgePointerNodeIndices(model, coedgeNodeIndices, 2u,
                                        "coedge", budget);
}

std::vector<int> loopCoedgeNextNodeIndices(
    const DRW_AcisModel& model, const std::vector<int>& coedgeNodeIndices,
    SabParseBudget& budget) {
    return loopCoedgePointerNodeIndices(model, coedgeNodeIndices, 1u,
                                        "coedge", budget);
}

bool coedgeChainHasOpenEnds(const DRW_AcisModel& model,
                            const std::vector<int>& coedgeNodeIndices,
                            const std::vector<int>& nextNodeIndices,
                            const std::vector<int>& previousNodeIndices,
                            SabParseBudget& budget) {
    const std::size_t count = coedgeNodeIndices.size();
    if (count == 0u || nextNodeIndices.size() != count
        || previousNodeIndices.size() != count
        || previousNodeIndices.front() >= 0 || nextNodeIndices.back() >= 0)
        return false;

    const DRW_AcisNode* firstCoedge = nodeAt(model, coedgeNodeIndices.front());
    const DRW_AcisNode* lastCoedge = nodeAt(model, coedgeNodeIndices.back());
    if (!firstCoedge || !lastCoedge
        || firstCoedge->type != "coedge" || lastCoedge->type != "coedge"
        || firstCoedge->refs.size() != 7u || lastCoedge->refs.size() != 7u
        || firstCoedge->refs[2] != -1 || lastCoedge->refs[1] != -1)
        return false;

    for (std::size_t index = 0u; index < count; ++index) {
        budget.accountExtractionWork();
        const DRW_AcisNode* coedge =
            nodeAt(model, coedgeNodeIndices[index]);
        if (!coedge || coedge->type != "coedge"
            || coedge->refs.size() != 7u)
            return false;
        if (index + 1u == count)
            continue;
        if (nextNodeIndices[index] != coedgeNodeIndices[index + 1u]
            || previousNodeIndices[index + 1u]
                != coedgeNodeIndices[index])
            return false;
    }
    return true;
}

bool coedgeRingHasReciprocalLinks(
    const std::vector<int>& coedgeNodeIndices,
    const std::vector<int>& nextNodeIndices,
    const std::vector<int>& previousNodeIndices,
    bool ringClosed, bool ringOpen, SabParseBudget& budget) {
    const std::size_t count = coedgeNodeIndices.size();
    if (count == 0u || nextNodeIndices.size() != count
        || previousNodeIndices.size() != count
        || ringClosed == ringOpen)
        return false;
    // coedgeChainHasOpenEnds already verifies exact null endpoints and all
    // reciprocal interior links before setting ringOpen.
    if (ringOpen)
        return true;

    for (std::size_t index = 0u; index < count; ++index) {
        budget.accountExtractionWork();
        const int expectedNext = index + 1u < count
            ? coedgeNodeIndices[index + 1u] : coedgeNodeIndices.front();
        const int expectedPrevious = index == 0u
            ? coedgeNodeIndices.back() : coedgeNodeIndices[index - 1u];
        if (nextNodeIndices[index] != expectedNext
            || previousNodeIndices[index] != expectedPrevious)
            return false;
    }
    return true;
}

std::vector<int> loopCoedgePartnerNodeIndices(
    const DRW_AcisModel& model, const std::vector<int>& coedgeNodeIndices,
    SabParseBudget& budget) {
    return loopCoedgePointerNodeIndices(model, coedgeNodeIndices, 3u,
                                        "coedge", budget);
}

std::vector<int> loopEdgeEndpointVertexNodeIndices(
    const DRW_AcisModel& model, const std::vector<int>& edgeNodeIndices,
    std::size_t endpointPointerOrdinal, SabParseBudget& budget) {
    std::vector<int> nodeIndices;
    const bool strict21800 = isStrictAcis21800(model.header);
    const bool observed21500 = isObservedAcis21500(model.header);
    for (int edgeIndex : edgeNodeIndices) {
        int vertexIndex = -1;
        const DRW_AcisNode* edge = nodeAt(model, edgeIndex);
        if (strict21800 && edge) {
            vertexIndex = pointerRefOfType(
                model, *edge, endpointPointerOrdinal, "vertex", budget);
        } else if (observed21500 && edge && edge->refs.size() == 6u
                   && endpointPointerOrdinal <= 2u) {
            vertexIndex = pointerRefOfType(
                model, *edge, endpointPointerOrdinal + 1u, "vertex", budget);
        } else {
            budget.accountExtractionWork();
        }
        budget.accountOutputItems();
        nodeIndices.push_back(vertexIndex);
    }
    return nodeIndices;
}

std::vector<int> loopCoedgeLoopNodeIndices(
    const DRW_AcisModel& model, const std::vector<int>& coedgeNodeIndices,
    SabParseBudget& budget) {
    return loopCoedgePointerNodeIndices(model, coedgeNodeIndices, 5u, "loop",
                                        budget);
}

std::vector<int> loopCoedgePCurveNodeIndices(
    const DRW_AcisModel& model, const std::vector<int>& coedgeNodeIndices,
    SabParseBudget& budget) {
    return loopCoedgePointerNodeIndices(model, coedgeNodeIndices, 6u, "pcurve",
                                        budget);
}

struct AcisBooleanFields {
    std::array<std::int8_t, 3> values {{-1, -1, -1}};
    std::size_t count = 0u;
};

// Read only consecutive SAB boolean fields that follow an exact pointer prefix.
// This keeps face flags and the coedge sense from drifting across intervening
// pointer slots in the 21800 record layout.
AcisBooleanFields booleanFieldsAfterPointerCount(
    const DRW_SabHeader& header, const DRW_AcisNode& node,
    std::size_t requiredPointerCount, SabParseBudget& budget) {
    AcisBooleanFields fields;
    const std::vector<DRW_SabToken>& tokens = node.record.tokens;
    std::size_t tokenIndex = semanticTokenStart(header, node.record);
    if (tokenIndex == 0u && !tokens.empty()
        && tokens.front().tag == DRW_SabTag::EntityType
        && tokens.front().sval == node.type)
        tokenIndex = 1u;
    if (isObservedAcis21500(header) && tokens.size() >= 3u
        && tokens[0].tag == DRW_SabTag::EntityType
        && tokens[0].sval == node.type
        && tokens[1].tag == DRW_SabTag::Pointer
        && tokens[2].tag == DRW_SabTag::Int) {
        // The observed 21500 records carry the common attribute/entity-ID
        // prefix in their raw tokens. Pointer-role indexes retain that prefix;
        // field scans start after it.
        tokenIndex = 3u;
    }

    std::size_t pointerCount = 0u;
    for (; tokenIndex < tokens.size(); ++tokenIndex) {
        budget.accountExtractionWork();
        const DRW_SabToken& token = tokens[tokenIndex];
        if (token.tag == DRW_SabTag::Pointer) {
            if (pointerCount == requiredPointerCount)
                break;
            ++pointerCount;
            continue;
        }
        if (pointerCount != requiredPointerCount)
            break;
        if (token.tag == DRW_SabTag::BoolTrue
            || token.tag == DRW_SabTag::BoolFalse) {
            if (fields.count == fields.values.size())
                break;
            fields.values[fields.count++] = static_cast<std::int8_t>(
                token.tag == DRW_SabTag::BoolTrue ? 1 : 0);
            continue;
        }
        break;
    }
    return fields;
}

std::vector<std::int8_t> loopCoedgeSenseFlags(
    const DRW_AcisModel& model, const std::vector<int>& coedgeNodeIndices,
    SabParseBudget& budget) {
    std::vector<std::int8_t> senseFlags;
    const bool strict21800 = model.header.signature == "ACIS BinaryFile"
        && model.header.version == 21800;
    const bool observed21500 = isObservedAcis21500(model.header);
    for (int coedgeIndex : coedgeNodeIndices) {
        std::int8_t sense = -1;
        if (strict21800 || observed21500) {
            const DRW_AcisNode* coedge = nodeAt(model, coedgeIndex);
            if (coedge && (!observed21500 || coedge->refs.size() == 8u)) {
                const AcisBooleanFields fields = booleanFieldsAfterPointerCount(
                    model.header, *coedge, 5u, budget);
                if (fields.count != 0u)
                    sense = fields.values[0];
            }
        } else {
            budget.accountExtractionWork();
        }
        budget.accountOutputItems();
        senseFlags.push_back(sense);
    }
    return senseFlags;
}

struct CoedgeOrientedEndpointNodeIndices {
    std::vector<int> start;
    std::vector<int> end;
};

CoedgeOrientedEndpointNodeIndices loopCoedgeOrientedEndpointNodeIndices(
    const std::vector<int>& edgeStartVertexNodeIndices,
    const std::vector<int>& edgeEndVertexNodeIndices,
    const std::vector<std::int8_t>& coedgeSenseFlags,
    SabParseBudget& budget) {
    CoedgeOrientedEndpointNodeIndices endpoints;
    const std::size_t count = coedgeSenseFlags.size();
    if (edgeStartVertexNodeIndices.size() != count
        || edgeEndVertexNodeIndices.size() != count) {
        return endpoints;
    }
    endpoints.start.reserve(count);
    endpoints.end.reserve(count);
    for (std::size_t index = 0u; index < count; ++index) {
        budget.accountExtractionWork();
        budget.accountOutputItems(2u);
        if (coedgeSenseFlags[index] == 0) {
            endpoints.start.push_back(
                edgeStartVertexNodeIndices[index]);
            endpoints.end.push_back(edgeEndVertexNodeIndices[index]);
        } else if (coedgeSenseFlags[index] == 1) {
            endpoints.start.push_back(
                edgeEndVertexNodeIndices[index]);
            endpoints.end.push_back(
                edgeStartVertexNodeIndices[index]);
        } else {
            endpoints.start.push_back(-1);
            endpoints.end.push_back(-1);
        }
    }
    return endpoints;
}

struct CoedgeEndpointChainObservation {
    bool hasObservation = false;
    bool continuous = false;
    std::size_t discontinuityCount = 0u;
    int firstDiscontinuityNodeIndex = -1;
};

CoedgeEndpointChainObservation observeCoedgeEndpointChain(
    const std::vector<int>& coedgeNodeIndices,
    const std::vector<int>& orientedStartVertexNodeIndices,
    const std::vector<int>& orientedEndVertexNodeIndices,
    bool ringClosed, bool ringOpen, bool linksReciprocal,
    SabParseBudget& budget) {
    CoedgeEndpointChainObservation observation;
    const std::size_t count = coedgeNodeIndices.size();
    if ((!ringClosed && !ringOpen) || !linksReciprocal || count == 0u
        || orientedStartVertexNodeIndices.size() != count
        || orientedEndVertexNodeIndices.size() != count) {
        return observation;
    }

    const std::size_t joinCount = ringClosed ? count : count - 1u;
    for (std::size_t index = 0u; index < joinCount; ++index) {
        budget.accountExtractionWork();
        const std::size_t nextIndex = (index + 1u) % count;
        const int endVertex = orientedEndVertexNodeIndices[index];
        const int nextStartVertex =
            orientedStartVertexNodeIndices[nextIndex];
        if (endVertex < 0 || nextStartVertex < 0) {
            observation.discontinuityCount = 0u;
            observation.firstDiscontinuityNodeIndex = -1;
            return observation;
        }
        if (endVertex != nextStartVertex) {
            ++observation.discontinuityCount;
            if (observation.firstDiscontinuityNodeIndex < 0)
                observation.firstDiscontinuityNodeIndex =
                    coedgeNodeIndices[index];
        }
    }
    observation.hasObservation = true;
    observation.continuous = observation.discontinuityCount == 0u;
    return observation;
}

std::size_t decimalLength(int value) {
    std::size_t length = value < 0 ? 1u : 0u;
    unsigned long long magnitude = value < 0
        ? static_cast<unsigned long long>(-(static_cast<long long>(value)))
        : static_cast<unsigned long long>(value);
    do {
        ++length;
        magnitude /= 10u;
    } while (magnitude != 0u);
    return length;
}

void appendDiagnostic(std::vector<std::string>& diagnostics,
                      SabParseBudget& budget,
                      const char* prefix, int index, const char* suffix) {
    const std::size_t prefixLength = std::strlen(prefix);
    const std::size_t suffixLength = std::strlen(suffix);
    const std::size_t numberLength = decimalLength(index);
    if (prefixLength > std::numeric_limits<std::size_t>::max()
                           - numberLength
        || prefixLength + numberLength
               > std::numeric_limits<std::size_t>::max() - suffixLength)
        throw SabError(true);
    const std::size_t length = prefixLength + numberLength + suffixLength;
    budget.accountString(length);
    budget.accountOutputItems();
    std::string message;
    message.reserve(length);
    message.append(prefix, prefixLength);
    char digits[sizeof(int) * 3u + 2u];
    std::size_t position = sizeof(digits);
    const bool negative = index < 0;
    unsigned long long magnitude = negative
        ? static_cast<unsigned long long>(-(static_cast<long long>(index)))
        : static_cast<unsigned long long>(index);
    do {
        digits[--position] = static_cast<char>('0' + magnitude % 10u);
        magnitude /= 10u;
    } while (magnitude != 0u);
    if (negative)
        digits[--position] = '-';
    message.append(digits + position, sizeof(digits) - position);
    message.append(suffix, suffixLength);
    diagnostics.push_back(std::move(message));
}

} // namespace

// ── Layer 2 entry: drw_buildAcisModel ──────────────────────────────────────

std::vector<int> DRW_AcisModel::nodesOfType(const std::string& type) const {
    std::vector<int> out;
    for (const DRW_AcisNode& n : nodes) {
        if (isEndMarker(n.type)) continue;
        if (n.type == type) out.push_back(n.index);
    }
    return out;
}

DRW_AcisModel drw_buildAcisModel(const DRW_SabData& sab) {
    const DRW_SabParseLimits limits;
    DRW_AcisModel model;
    DRW_SabParseOutcome outcome;
    drw_buildAcisModelWithLimits(sab, model, outcome, limits);
    return model;
}

bool drw_buildAcisModelWithLimits(const DRW_SabData& sab,
                                  DRW_AcisModel& out,
                                  DRW_SabParseOutcome& outcome,
                                  const DRW_SabParseLimits& limits) {
    out = DRW_AcisModel();
    outcome = DRW_SabParseOutcome();
    SabParseBudget budget(limits);
    try {
        if (!buildAcisModelImpl(sab, out, budget)) {
            captureBudget(outcome, budget);
            out = DRW_AcisModel();
            return false;
        }
        captureBudget(outcome, budget);
        return true;
    } catch (const SabError& error) {
        captureBudget(outcome, budget);
        outcome.resourceLimitExceeded = error.resourceLimitExceeded;
    } catch (const std::bad_alloc&) {
        captureBudget(outcome, budget);
        outcome.allocationFailure = true;
    } catch (...) {
        captureBudget(outcome, budget);
    }
    out = DRW_AcisModel();
    return false;
}

// ── Layer 3 entry: drw_extractAcisWireframe ────────────────────────────────

namespace drw_detail {

bool extractAcisWireframeImpl(const DRW_AcisModel& model,
                             DRW_AcisBrep& out,
                             SabParseBudget& budget,
                             const std::vector<int>* selectedNodes,
                             int* invalidSurfaceNodeIndex,
                             int* invalidCurveNodeIndex,
                             int* invalidPointNodeIndex) {
    out = DRW_AcisBrep();
    if (model.nodes.size()
        > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        return false;
    const std::size_t candidateCount = selectedNodes
        ? selectedNodes->size() : model.nodes.size();
    const auto nodeIndexAt = [&](std::size_t ordinal, int& index) {
        if (selectedNodes) {
            if (ordinal >= selectedNodes->size())
                return false;
            index = (*selectedNodes)[ordinal];
        } else {
            if (ordinal >= model.nodes.size())
                return false;
            index = static_cast<int>(ordinal);
        }
        return index >= 0
            && static_cast<std::size_t>(index) < model.nodes.size();
    };

    double minX = std::numeric_limits<double>::infinity();
    double minY = minX, minZ = minX;
    double maxX = -minX, maxY = -minX, maxZ = -minX;
    bool grown = false;
    auto grow = [&](const DRW_Coord& p) {
        grown = true;
        if (p.x < minX)
            minX = p.x;
        if (p.x > maxX)
            maxX = p.x;
        if (p.y < minY)
            minY = p.y;
        if (p.y > maxY)
            maxY = p.y;
        if (p.z < minZ)
            minZ = p.z;
        if (p.z > maxZ)
            maxZ = p.z;
    };

    std::set<int> projectedEdgeIndices;
    std::set<int> projectedLoopIndices;
    std::set<int> projectedFaceIndices;
    std::set<int> projectedShellIndices;
    std::set<int> projectedLumpIndices;
    if (isStrictAcis21800(model.header)
        || isObservedAcis21500(model.header)) {
        for (std::size_t ordinal = 0u; ordinal < candidateCount; ++ordinal) {
            budget.accountExtractionWork();
            int nodeIndex = -1;
            if (!nodeIndexAt(ordinal, nodeIndex))
                return false;
            const std::string& type =
                model.nodes[static_cast<std::size_t>(nodeIndex)].type;
            std::set<int>* projectedIndices = nullptr;
            if (type == "edge")
                projectedIndices = &projectedEdgeIndices;
            else if (type == "loop")
                projectedIndices = &projectedLoopIndices;
            else if (type == "face")
                projectedIndices = &projectedFaceIndices;
            else if (type == "shell")
                projectedIndices = &projectedShellIndices;
            else if (type == "lump")
                projectedIndices = &projectedLumpIndices;
            if (projectedIndices
                && projectedIndices->find(nodeIndex)
                    == projectedIndices->end()) {
                budget.accountOutputItems();
                projectedIndices->insert(nodeIndex);
            }
        }
    }
    const ParsedAcisUseIndexes parsedAcisUseIndexes = indexParsedAcisUses(
        model, projectedEdgeIndices, projectedLoopIndices,
        projectedFaceIndices,
        projectedShellIndices, projectedLumpIndices, budget);

    // A source loop may be referenced by several faces. Its coedge-ring
    // cardinality and next-loop reference are invariant for this immutable
    // model, so resolve them once while still emitting one DRW_AcisFaceLoop
    // per face reference below. Cache nodes are charged before traversal;
    // projected rows and each face's cycle guard retain separate accounting.
    struct CachedLoopProjection {
        std::vector<int> coedgeNodeIndices;
        std::vector<int> coedgeNextNodeIndices;
        std::vector<int> coedgePreviousNodeIndices;
        std::vector<int> coedgePartnerNodeIndices;
        std::vector<int> coedgeEdgeNodeIndices;
        std::vector<int> coedgeEdgeStartVertexNodeIndices;
        std::vector<int> coedgeEdgeEndVertexNodeIndices;
        std::vector<int> coedgeOrientedStartVertexNodeIndices;
        std::vector<int> coedgeOrientedEndVertexNodeIndices;
        std::vector<int> coedgeLoopNodeIndices;
        std::vector<int> coedgePCurveNodeIndices;
        std::vector<std::int8_t> coedgeSenseFlags;
        bool hasCoedgeEndpointChainObservation = false;
        bool coedgeEndpointChainContinuous = false;
        std::size_t coedgeEndpointDiscontinuityCount = 0u;
        int firstCoedgeEndpointDiscontinuityNodeIndex = -1;
        bool hasCoedgeUseIndexObservation = false;
        bool coedgeUseIndexCoversParsedCoedges = false;
        std::size_t coedgeUseIndexUnclassifiedCoedgeCount = 0u;
        int firstUnclassifiedCoedgeOwnerNodeIndex = -1;
        bool coedgeChainMatchesUseIndex = false;
        std::vector<int> coedgeUseNodeIndices;
        int nextLoopIndex = -1;
        int nextLoopTargetNodeIndex = -1;
        bool nextLoopTargetClassified = false;
        bool nextLoopIsNull = false;
        bool hasCoedgeRingClosure = false;
        bool coedgeRingClosed = false;
        bool coedgeRingOpen = false;
        bool coedgeLinksReciprocal = false;
    };
    std::map<int, CachedLoopProjection> loopProjections;

    // A surface may be shared by several faces. Its scalar parameter projection
    // is invariant for this immutable model, so parse its token sequence once
    // and copy the result into each face. Cache nodes are charged before parse
    // or insertion; face rows remain separately charged and ordered.
    std::map<int, DRW_AcisFace> surfaceProjections;
    const auto projectSurface = [&](int surfaceIndex,
                                    const DRW_AcisNode& surface,
                                    DRW_AcisFace& face) -> bool {
        auto cached = surfaceProjections.find(surfaceIndex);
        if (cached == surfaceProjections.end()) {
            budget.accountOutputItems();
            DRW_AcisFace projected;
            projected.surfaceType = surfaceKind(surface.type);
            if (!surfaceParams(model.header, surface, projected, budget))
                return false;
            cached = surfaceProjections.emplace(
                surfaceIndex, std::move(projected)).first;
        }

        const DRW_AcisFace& projected = cached->second;
        face.surfaceType = projected.surfaceType;
        face.hasSurface = projected.hasSurface;
        face.p0 = projected.p0;
        face.p1 = projected.p1;
        face.p2 = projected.p2;
        face.hasUDir = projected.hasUDir;
        face.ratio = projected.ratio;
        face.sineAngle = projected.sineAngle;
        face.cosineAngle = projected.cosineAngle;
        face.majorRadius = projected.majorRadius;
        face.minorRadius = projected.minorRadius;
        return true;
    };

    // Scalar straight/ellipse curve parameters are immutable and can also be
    // shared by edges. Cache their token scan, while leaving vector-valued
    // intcurve output separately owned by each edge.
    std::map<int, DRW_AcisEdge> scalarCurveProjections;
    std::map<int, std::vector<DRW_Coord>> intcurveControlPointProjections;
    const auto projectCurve = [&](int curveIndex,
                                  const DRW_AcisNode& curve,
                                  DRW_AcisEdge& edge) -> bool {
        if (curve.type == "intcurve-curve") {
            auto cached = intcurveControlPointProjections.find(curveIndex);
            if (cached == intcurveControlPointProjections.end()) {
                budget.accountOutputItems();
                std::vector<DRW_Coord> projected = intcurveControlPoints(
                    curve.record.tokens,
                    semanticTokenStart(model.header, curve.record), budget);
                for (const DRW_Coord& point : projected) {
                    budget.accountExtractionWork();
                    if (!isFinite(point)) {
                        if (invalidCurveNodeIndex)
                            *invalidCurveNodeIndex = curveIndex;
                        return false;
                    }
                }
                cached = intcurveControlPointProjections.emplace(
                    curveIndex, std::move(projected)).first;
            }

            const std::vector<DRW_Coord>& controlPoints = cached->second;
            budget.accountExtractionWork(controlPoints.size());
            budget.accountOutputItems(controlPoints.size());
            edge.curveType = DRW_AcisCurve::Intcurve;
            edge.hasCurve = true;
            edge.controlPoints = controlPoints;
            return true;
        }

        if (curve.type != "straight-curve"
            && curve.type != "ellipse-curve") {
            edge.curveType = curveKind(curve.type);
            return curveParams(model.header, curve, edge, budget);
        }

        auto cached = scalarCurveProjections.find(curveIndex);
        if (cached == scalarCurveProjections.end()) {
            budget.accountOutputItems();
            DRW_AcisEdge projected;
            projected.curveType = curveKind(curve.type);
            if (!curveParams(model.header, curve, projected, budget)) {
                if (invalidCurveNodeIndex)
                    *invalidCurveNodeIndex = curveIndex;
                return false;
            }
            cached = scalarCurveProjections.emplace(
                curveIndex, std::move(projected)).first;
        }

        const DRW_AcisEdge& projected = cached->second;
        edge.curveType = projected.curveType;
        edge.hasCurve = projected.hasCurve;
        edge.p0 = projected.p0;
        edge.p1 = projected.p1;
        edge.p2 = projected.p2;
        edge.ratio = projected.ratio;
        return true;
    };

    struct CachedVertexPoint {
        DRW_Coord point;
        int pointNodeIndex = -1;
        bool resolved = false;
    };
    std::map<int, CachedVertexPoint> vertexPoints;
    const auto resolveVertexPoint = [&](int vertexIndex, DRW_Coord& point,
                                        int& pointNodeIndex) {
        const auto cached = vertexPoints.find(vertexIndex);
        if (cached != vertexPoints.end()) {
            if (cached->second.resolved)
                point = cached->second.point;
            pointNodeIndex = cached->second.pointNodeIndex;
            return cached->second.resolved;
        }

        budget.accountOutputItems();
        CachedVertexPoint value;
        value.resolved = vertexPoint(model, vertexIndex, point, budget,
                                     invalidPointNodeIndex,
                                     &value.pointNodeIndex,
                                     selectedNodes
                                         && isStrictAcis21800(model.header));
        if (value.resolved)
            value.point = point;
        pointNodeIndex = value.pointNodeIndex;
        vertexPoints.emplace(vertexIndex, value);
        return value.resolved;
    };

    std::vector<std::string> vertexDiagnostics;
    std::vector<std::string> edgeDiagnostics;
    std::vector<std::string> faceDiagnostics;
    const auto projectVertex = [&](int vertexIndex,
                                   const DRW_AcisNode* vertexNode) -> bool {
        DRW_AcisVertex vertex;
        vertex.nodeIndex = vertexIndex;
        DRW_Coord point;
        if (vertexNode
            && resolveVertexPoint(vertexIndex, point,
                                  vertex.pointNodeIndex)) {
            vertex.point = point;
            vertex.valid = true;
            grow(point);
        } else {
            if (invalidPointNodeIndex && *invalidPointNodeIndex >= 0)
                return false;
            appendDiagnostic(vertexDiagnostics, budget, "vertex#",
                             vertexIndex, ": no resolvable point");
        }
        budget.accountOutputItems();
        out.vertices.push_back(vertex);
        return true;
    };

    const auto projectEdge = [&](int edgeIndex,
                                 const DRW_AcisNode* edgeNode) -> bool {
        DRW_AcisEdge edge;
        edge.nodeIndex = edgeIndex;
        if (edgeNode) {
            const bool strict21800 = isStrictAcis21800(model.header);
            const bool observed21500 = isObservedAcis21500(model.header)
                && edgeNode->refs.size() == 6u;
            if (strict21800 || observed21500) {
                edge.coedgeNodeIndex = pointerRefOfType(
                    model, *edgeNode, observed21500 ? 4u : 3u,
                    "coedge", budget);
                const DRW_AcisNode* coedgeNode =
                    nodeAt(model, edge.coedgeNodeIndex);
                edge.hasReciprocalCoedgeLink = coedgeNode
                    && pointerRefOfType(
                           model, *coedgeNode,
                           observed21500 ? 5u : 4u, "edge", budget)
                        == edgeIndex;
                projectCoedgePartnerRing(
                    model, edge.coedgeNodeIndex, budget,
                    edge.coedgePartnerRingNodeIndices,
                    edge.coedgePartnerRingNextNodeIndices,
                    edge.hasCoedgePartnerRingObservation,
                    edge.coedgePartnerRingClosed);
                if (strict21800) {
                    edge.hasCoedgeEdgeUseIndexObservation = true;
                    edge.coedgeEdgeUseIndexCoversParsedCoedges =
                        parsedAcisUseIndexes.coversParsedCoedges();
                    edge.coedgeEdgeUseIndexUnclassifiedCoedgeCount =
                        parsedAcisUseIndexes.unclassifiedCoedgeCount;
                    edge.firstUnclassifiedCoedgeEdgeUseNodeIndex =
                        parsedAcisUseIndexes
                            .firstUnclassifiedCoedgeNodeIndex;
                    const auto edgeUses =
                        parsedAcisUseIndexes.coedgeNodeIndicesByEdge.find(
                            edgeIndex);
                    if (edgeUses
                        != parsedAcisUseIndexes.coedgeNodeIndicesByEdge.end()) {
                        budget.accountOutputItems(edgeUses->second.size());
                        edge.coedgeEdgeUseNodeIndices = edgeUses->second;
                    }
                }
                edge.coedgePartnerRingMatchesEdgeUseIndex =
                    coedgePartnerRingMatchesEdgeUseIndex(
                        edge.coedgeNodeIndex,
                        edge.coedgePartnerRingNodeIndices,
                        edge.coedgePartnerRingNextNodeIndices,
                        edge.coedgePartnerRingClosed,
                        edge.coedgeEdgeUseNodeIndices,
                        edge.coedgeEdgeUseIndexCoversParsedCoedges, budget);
            }
            std::size_t endpointCount = 0u;
            const bool exactRootedEdgeSlots = selectedNodes
                && isStrictAcis21800(model.header);
            int curveIndex = exactRootedEdgeSlots
                ? pointerRefWithSuffix(model, *edgeNode, 4u, "-curve", budget)
                : -1;
            const auto projectEndpoint = [&](int vertexIndex,
                                             bool startEndpoint) -> bool {
                if (vertexIndex < 0)
                    return true;
                DRW_Coord point;
                int pointNodeIndex = -1;
                const bool valid = resolveVertexPoint(
                    vertexIndex, point, pointNodeIndex);
                if (!valid && invalidPointNodeIndex
                    && *invalidPointNodeIndex >= 0)
                    return false;
                if (startEndpoint) {
                    edge.startVertexNodeIndex = vertexIndex;
                    if (valid) {
                        edge.start = point;
                        edge.hasStart = true;
                    }
                } else {
                    edge.endVertexNodeIndex = vertexIndex;
                    if (valid) {
                        edge.end = point;
                        edge.hasEnd = true;
                    }
                }
                return true;
            };
            if (exactRootedEdgeSlots) {
                const int startVertex = pointerRefOfType(
                    model, *edgeNode, 1u, "vertex", budget);
                const int endVertex = pointerRefOfType(
                    model, *edgeNode, 2u, "vertex", budget);
                if (!projectEndpoint(startVertex, true)
                    || !projectEndpoint(endVertex, false))
                    return false;
            } else {
                for (int ref : edgeNode->refs) {
                    budget.accountExtractionWork();
                    const DRW_AcisNode* referencedNode = nodeAt(model, ref);
                    if (!referencedNode)
                        continue;

                    if (endpointCount < 2u
                        && referencedNode->type == "vertex") {
                        if (endpointCount == 0u) {
                            if (!projectEndpoint(ref, true))
                                return false;
                        } else if (!projectEndpoint(ref, false)) {
                            return false;
                        }
                        ++endpointCount;
                    }

                    if (curveIndex < 0
                        && endsWith(referencedNode->type, "-curve"))
                        curveIndex = ref;

                    // Preserve the legacy flexible first-typed-reference
                    // behavior while avoiding a second scan after both
                    // endpoints and the first curve have been found.
                    if (endpointCount == 2u && curveIndex >= 0)
                        break;
                }
            }
            edge.curveNodeIndex = curveIndex;
            const DRW_AcisNode* curveNode = nodeAt(model, curveIndex);
            if (curveNode)
                if (!projectCurve(curveIndex, *curveNode, edge))
                    return false;
        }
        if (edge.hasStart && edge.hasEnd
            && edge.start.x == edge.end.x && edge.start.y == edge.end.y
            && edge.start.z == edge.end.z) {
            appendDiagnostic(edgeDiagnostics, budget, "edge#", edgeIndex,
                             ": degenerate (coincident endpoints)");
        }
        budget.accountOutputItems();
        out.edges.push_back(std::move(edge));
        return true;
    };

    const auto projectFace = [&](int faceIndex,
                                 const DRW_AcisNode* faceNode) -> bool {
        DRW_AcisFace face;
        face.nodeIndex = faceIndex;
        if (faceNode) {
            face.shellNodeIndex = isStrictAcis21800(model.header)
                ? pointerRefOfType(model, *faceNode, 3u, "shell", budget)
                : refOfType(model, *faceNode, "shell", budget);
            const bool strict21800Face =
                isStrictAcis21800(model.header);
            const bool observed21500Face =
                isObservedAcis21500(model.header)
                && faceNode->refs.size() == 7u;
            if (strict21800Face || observed21500Face) {
                const AcisBooleanFields flags = booleanFieldsAfterPointerCount(
                    model.header, *faceNode, 6u, budget);
                if (flags.count >= 1u) {
                    face.hasSense = true;
                    face.senseReversed = flags.values[0] != 0;
                }
                if (flags.count >= 2u) {
                    face.hasDoubleSided = true;
                    face.doubleSided = flags.values[1] != 0;
                }
                if (face.doubleSided && flags.count >= 3u) {
                    face.hasContainment = true;
                    face.containmentIn = flags.values[2] != 0;
                }
            }
            const bool strict21800 = isStrictAcis21800(model.header);
            const bool observed21500 = isObservedAcis21500(model.header)
                && faceNode->refs.size() == 7u;
            face.hasLoopChainObservation = strict21800 || observed21500;
            int surfaceIndex = strict21800
                ? pointerRefWithSuffix(model, *faceNode, 5u, "-surface", budget)
                : -1;
            int loopIndex = strict21800
                ? pointerRefOfType(model, *faceNode, 2u, "loop", budget)
                : observed21500
                    ? pointerRefOfType(model, *faceNode, 3u, "loop", budget)
                : -1;
            for (int ref : faceNode->refs) {
                budget.accountExtractionWork();
                const DRW_AcisNode* referencedNode = nodeAt(model, ref);
                if (!referencedNode)
                    continue;

                if (!strict21800 && surfaceIndex < 0
                    && (referencedNode->type == "-surface"
                        || endsWith(referencedNode->type, "-surface")))
                    surfaceIndex = ref;
                if (!strict21800 && !observed21500 && loopIndex < 0
                    && (referencedNode->type == "loop"
                        || endsWith(referencedNode->type, "loop")))
                    loopIndex = ref;

                // Preserve the first source-order match for both links while
                // avoiding the former second scan of this same ref list.
                if (surfaceIndex >= 0 && loopIndex >= 0)
                    break;
            }
            face.surfaceNodeIndex = surfaceIndex;
            const DRW_AcisNode* surfaceNode = nodeAt(model, surfaceIndex);
            if (surfaceNode
                && !projectSurface(surfaceIndex, *surfaceNode, face)) {
                if (invalidSurfaceNodeIndex)
                    *invalidSurfaceNodeIndex = surfaceIndex;
                return false;
            }

            // Walk the next-loop chain (loop-typed ref), cycle-guarded.
            std::set<int> seen;
            while (loopIndex >= 0) {
                budget.accountExtractionWork();
                if (seen.find(loopIndex) != seen.end()) {
                    face.loopChainCycleDetected = true;
                    face.firstRepeatedLoopChainNodeIndex = loopIndex;
                    break;
                }
                budget.accountOutputItems();
                seen.insert(loopIndex);
                const DRW_AcisNode* loop = nodeAt(model, loopIndex);
                if (!loop)
                    break;
                DRW_AcisFaceLoop faceLoop;
                faceLoop.nodeIndex = loopIndex;
                auto cachedLoop = loopProjections.find(loopIndex);
                if (cachedLoop == loopProjections.end()) {
                    budget.accountOutputItems();
                    CachedLoopProjection projected;
                    projected.coedgeNodeIndices = loopCoedgeNodeIndices(
                        model, *loop, budget,
                        projected.hasCoedgeRingClosure,
                        projected.coedgeRingClosed);
                    projected.coedgePreviousNodeIndices =
                        loopCoedgePreviousNodeIndices(
                            model, projected.coedgeNodeIndices, budget);
                    projected.coedgeNextNodeIndices =
                        loopCoedgeNextNodeIndices(
                            model, projected.coedgeNodeIndices, budget);
                    projected.coedgePartnerNodeIndices =
                        loopCoedgePartnerNodeIndices(
                            model, projected.coedgeNodeIndices, budget);
                    projected.coedgeRingOpen =
                        projected.hasCoedgeRingClosure
                        && !projected.coedgeRingClosed
                        && coedgeChainHasOpenEnds(
                            model,
                            projected.coedgeNodeIndices,
                            projected.coedgeNextNodeIndices,
                            projected.coedgePreviousNodeIndices, budget);
                    projected.coedgeLinksReciprocal =
                        projected.hasCoedgeRingClosure
                        && coedgeRingHasReciprocalLinks(
                            projected.coedgeNodeIndices,
                            projected.coedgeNextNodeIndices,
                            projected.coedgePreviousNodeIndices,
                            projected.coedgeRingClosed,
                            projected.coedgeRingOpen, budget);
                    projected.coedgeEdgeNodeIndices =
                        loopCoedgeEdgeNodeIndices(
                            model, projected.coedgeNodeIndices, budget);
                    projected.coedgeEdgeStartVertexNodeIndices =
                        loopEdgeEndpointVertexNodeIndices(
                            model, projected.coedgeEdgeNodeIndices, 1u, budget);
                    projected.coedgeEdgeEndVertexNodeIndices =
                        loopEdgeEndpointVertexNodeIndices(
                            model, projected.coedgeEdgeNodeIndices, 2u, budget);
                    projected.coedgeLoopNodeIndices =
                        loopCoedgeLoopNodeIndices(
                            model, projected.coedgeNodeIndices, budget);
                    projected.coedgePCurveNodeIndices =
                        loopCoedgePCurveNodeIndices(
                            model, projected.coedgeNodeIndices, budget);
                    projected.coedgeSenseFlags = loopCoedgeSenseFlags(
                        model, projected.coedgeNodeIndices, budget);
                    const CoedgeOrientedEndpointNodeIndices orientedEndpoints =
                        loopCoedgeOrientedEndpointNodeIndices(
                            projected.coedgeEdgeStartVertexNodeIndices,
                            projected.coedgeEdgeEndVertexNodeIndices,
                            projected.coedgeSenseFlags, budget);
                    projected.coedgeOrientedStartVertexNodeIndices =
                        orientedEndpoints.start;
                    projected.coedgeOrientedEndVertexNodeIndices =
                        orientedEndpoints.end;
                    const CoedgeEndpointChainObservation endpointChain =
                        observeCoedgeEndpointChain(
                            projected.coedgeNodeIndices,
                            projected.coedgeOrientedStartVertexNodeIndices,
                            projected.coedgeOrientedEndVertexNodeIndices,
                            projected.coedgeRingClosed,
                            projected.coedgeRingOpen,
                            projected.coedgeLinksReciprocal, budget);
                    projected.hasCoedgeEndpointChainObservation =
                        endpointChain.hasObservation;
                    projected.coedgeEndpointChainContinuous =
                        endpointChain.continuous;
                    projected.coedgeEndpointDiscontinuityCount =
                        endpointChain.discontinuityCount;
                    projected.firstCoedgeEndpointDiscontinuityNodeIndex =
                        endpointChain.firstDiscontinuityNodeIndex;
                    if (strict21800 || observed21500) {
                        projected.hasCoedgeUseIndexObservation = true;
                        projected.coedgeUseIndexCoversParsedCoedges =
                            parsedAcisUseIndexes.coversParsedCoedgeOwners();
                        projected.coedgeUseIndexUnclassifiedCoedgeCount =
                            parsedAcisUseIndexes.unclassifiedCoedgeOwnerCount;
                        projected.firstUnclassifiedCoedgeOwnerNodeIndex =
                            parsedAcisUseIndexes
                                .firstUnclassifiedCoedgeOwnerNodeIndex;
                        const auto coedgeUses =
                            parsedAcisUseIndexes.coedgeNodeIndicesByLoop.find(
                                loopIndex);
                        if (coedgeUses
                            != parsedAcisUseIndexes.coedgeNodeIndicesByLoop
                                   .end()) {
                            budget.accountOutputItems(
                                coedgeUses->second.size());
                            projected.coedgeUseNodeIndices =
                                coedgeUses->second;
                        }
                        projected.coedgeChainMatchesUseIndex =
                            loopCoedgeChainMatchesUseIndex(
                                loopIndex,
                                projected.coedgeNodeIndices,
                                projected.coedgeNextNodeIndices,
                                projected.coedgeLoopNodeIndices,
                                projected.hasCoedgeRingClosure,
                                projected.coedgeRingClosed,
                                projected.coedgeRingOpen,
                                projected.coedgeLinksReciprocal,
                                projected.coedgeUseNodeIndices,
                                projected
                                    .coedgeUseIndexCoversParsedCoedges,
                                budget);
                    }
                    const bool observed21500Loop =
                        isObservedAcis21500(model.header)
                        && loop->refs.size() == 5u;
                    if (isStrictAcis21800(model.header)
                        || observed21500Loop) {
                        budget.accountExtractionWork();
                        if (loop->refs.size() > 1u) {
                            projected.nextLoopTargetNodeIndex = loop->refs[1u];
                            if (projected.nextLoopTargetNodeIndex < 0) {
                                projected.nextLoopTargetClassified = true;
                                projected.nextLoopIsNull = true;
                            } else {
                                const DRW_AcisNode* nextLoop = nodeAt(
                                    model,
                                    projected.nextLoopTargetNodeIndex);
                                if (nextLoop && nextLoop->type == "loop") {
                                    projected.nextLoopTargetClassified = true;
                                    projected.nextLoopIndex =
                                        projected.nextLoopTargetNodeIndex;
                                }
                            }
                        }
                    } else {
                        projected.nextLoopIndex = refOfType(
                            model, *loop, "loop", budget);
                    }
                    cachedLoop = loopProjections.emplace(
                        loopIndex, std::move(projected)).first;
                }
                if (cachedLoop->second.coedgeNodeIndices.size()
                    > static_cast<std::size_t>(
                        std::numeric_limits<int>::max()))
                    throw SabError(true);
                faceLoop.coedgeCount = static_cast<int>(
                    cachedLoop->second.coedgeNodeIndices.size());
                faceLoop.hasCoedgeRingClosure =
                    cachedLoop->second.hasCoedgeRingClosure;
                faceLoop.coedgeRingClosed =
                    cachedLoop->second.coedgeRingClosed;
                faceLoop.coedgeRingOpen =
                    cachedLoop->second.coedgeRingOpen;
                faceLoop.coedgeLinksReciprocal =
                    cachedLoop->second.coedgeLinksReciprocal;
                if (strict21800 || observed21500) {
                    budget.accountOutputItems();
                    face.loopNextNodeIndices.push_back(
                        cachedLoop->second.nextLoopTargetNodeIndex);
                    if (!cachedLoop->second.nextLoopTargetClassified) {
                        ++face.loopChainUnclassifiedNextLinkCount;
                        if (face.firstUnclassifiedLoopNextNodeIndex < 0)
                            face.firstUnclassifiedLoopNextNodeIndex =
                                loopIndex;
                    } else if (cachedLoop->second.nextLoopIsNull) {
                        face.loopChainNullTerminated = true;
                    }
                }
                budget.accountOutputItems(
                    cachedLoop->second.coedgeNodeIndices.size());
                faceLoop.coedgeNodeIndices =
                    cachedLoop->second.coedgeNodeIndices;
                budget.accountOutputItems(
                    cachedLoop->second.coedgeNextNodeIndices.size());
                faceLoop.coedgeNextNodeIndices =
                    cachedLoop->second.coedgeNextNodeIndices;
                budget.accountOutputItems(
                    cachedLoop->second.coedgePreviousNodeIndices.size());
                faceLoop.coedgePreviousNodeIndices =
                    cachedLoop->second.coedgePreviousNodeIndices;
                budget.accountOutputItems(
                    cachedLoop->second.coedgePartnerNodeIndices.size());
                faceLoop.coedgePartnerNodeIndices =
                    cachedLoop->second.coedgePartnerNodeIndices;
                budget.accountOutputItems(
                    cachedLoop->second.coedgeEdgeNodeIndices.size());
                faceLoop.coedgeEdgeNodeIndices =
                    cachedLoop->second.coedgeEdgeNodeIndices;
                budget.accountOutputItems(
                    cachedLoop->second.coedgeEdgeStartVertexNodeIndices.size());
                faceLoop.coedgeEdgeStartVertexNodeIndices =
                    cachedLoop->second.coedgeEdgeStartVertexNodeIndices;
                budget.accountOutputItems(
                    cachedLoop->second.coedgeEdgeEndVertexNodeIndices.size());
                faceLoop.coedgeEdgeEndVertexNodeIndices =
                    cachedLoop->second.coedgeEdgeEndVertexNodeIndices;
                budget.accountOutputItems(
                    cachedLoop->second
                        .coedgeOrientedStartVertexNodeIndices.size());
                faceLoop.coedgeOrientedStartVertexNodeIndices =
                    cachedLoop->second
                        .coedgeOrientedStartVertexNodeIndices;
                budget.accountOutputItems(
                    cachedLoop->second
                        .coedgeOrientedEndVertexNodeIndices.size());
                faceLoop.coedgeOrientedEndVertexNodeIndices =
                    cachedLoop->second
                        .coedgeOrientedEndVertexNodeIndices;
                budget.accountOutputItems(
                    cachedLoop->second.coedgeLoopNodeIndices.size());
                faceLoop.coedgeLoopNodeIndices =
                    cachedLoop->second.coedgeLoopNodeIndices;
                budget.accountOutputItems(
                    cachedLoop->second.coedgePCurveNodeIndices.size());
                faceLoop.coedgePCurveNodeIndices =
                    cachedLoop->second.coedgePCurveNodeIndices;
                budget.accountOutputItems(
                    cachedLoop->second.coedgeSenseFlags.size());
                faceLoop.coedgeSenseFlags =
                    cachedLoop->second.coedgeSenseFlags;
                faceLoop.hasCoedgeEndpointChainObservation =
                    cachedLoop->second
                        .hasCoedgeEndpointChainObservation;
                faceLoop.coedgeEndpointChainContinuous =
                    cachedLoop->second.coedgeEndpointChainContinuous;
                faceLoop.coedgeEndpointDiscontinuityCount =
                    cachedLoop->second.coedgeEndpointDiscontinuityCount;
                faceLoop.firstCoedgeEndpointDiscontinuityNodeIndex =
                    cachedLoop->second
                        .firstCoedgeEndpointDiscontinuityNodeIndex;
                faceLoop.hasCoedgeUseIndexObservation =
                    cachedLoop->second.hasCoedgeUseIndexObservation;
                faceLoop.coedgeUseIndexCoversParsedCoedges =
                    cachedLoop->second.coedgeUseIndexCoversParsedCoedges;
                faceLoop.coedgeUseIndexUnclassifiedCoedgeCount =
                    cachedLoop->second
                        .coedgeUseIndexUnclassifiedCoedgeCount;
                faceLoop.firstUnclassifiedCoedgeOwnerNodeIndex =
                    cachedLoop->second
                        .firstUnclassifiedCoedgeOwnerNodeIndex;
                faceLoop.coedgeChainMatchesUseIndex =
                    cachedLoop->second.coedgeChainMatchesUseIndex;
                budget.accountOutputItems(
                    cachedLoop->second.coedgeUseNodeIndices.size());
                faceLoop.coedgeUseNodeIndices =
                    cachedLoop->second.coedgeUseNodeIndices;
                budget.accountOutputItems();
                face.loops.push_back(faceLoop);
                loopIndex = cachedLoop->second.nextLoopIndex;
            }
            if (strict21800 || observed21500) {
                face.hasLoopUseIndexObservation = true;
                face.loopUseIndexCoversParsedLoops =
                    parsedAcisUseIndexes.coversParsedLoops();
                face.loopUseIndexUnclassifiedLoopCount =
                    parsedAcisUseIndexes.unclassifiedLoopCount;
                face.firstUnclassifiedLoopOwnerNodeIndex =
                    parsedAcisUseIndexes.firstUnclassifiedLoopNodeIndex;
                const auto loopUses =
                    parsedAcisUseIndexes.loopNodeIndicesByFace.find(
                        faceIndex);
                if (loopUses
                    != parsedAcisUseIndexes.loopNodeIndicesByFace.end()) {
                    budget.accountOutputItems(loopUses->second.size());
                    face.loopUseNodeIndices = loopUses->second;
                }
                face.faceLoopChainMatchesUseIndex =
                    faceLoopChainMatchesUseIndex(
                        face.loops, face.loopUseNodeIndices,
                        face.loopNextNodeIndices,
                        face.loopChainNullTerminated,
                        face.loopChainCycleDetected,
                        face.loopChainUnclassifiedNextLinkCount,
                        face.loopUseIndexCoversParsedLoops, budget);
            }
            if (!surfaceNode) {
                appendDiagnostic(faceDiagnostics, budget, "face#",
                                 faceIndex, ": no surface");
            }
        }
        budget.accountOutputItems();
        out.faces.push_back(std::move(face));
        return true;
    };

    // Classify and project every candidate in one pass. Category vectors
    // retain source order; diagnostic buffers preserve the established
    // vertex/edge/face ordering independently of mixed source ordering.
    for (std::size_t i = 0; i < candidateCount; ++i) {
        budget.accountExtractionWork();
        int nodeIndex = -1;
        if (!nodeIndexAt(i, nodeIndex))
            return false;

        const DRW_AcisNode& candidate =
            model.nodes[static_cast<std::size_t>(nodeIndex)];
        if (candidate.type == "vertex") {
            if (!projectVertex(nodeIndex, nodeAt(model, nodeIndex)))
                return false;
        }
        else if (candidate.type == "edge"
                 && !projectEdge(nodeIndex, nodeAt(model, nodeIndex)))
            return false;
        else if (candidate.type == "face"
                 && !projectFace(nodeIndex, nodeAt(model, nodeIndex)))
            return false;
    }

    // Preserve each rooted lump's first-shell/next-shell chain and compare it
    // with the source-ordered parsed-model index of exact shell->lump links.
    // This is structural incidence only; it does not validate a lump or B-rep.
    if (selectedNodes && isStrictAcis21800(model.header)) {
        for (int lumpIndex : projectedLumpIndices) {
            budget.accountExtractionWork();
            const DRW_AcisNode* lumpNode = nodeAt(model, lumpIndex);
            if (!lumpNode)
                return false;

            budget.accountOutputItems();
            DRW_AcisLump lump;
            lump.nodeIndex = lumpIndex;
            lump.bodyNodeIndex = pointerRefOfType(
                model, *lumpNode, 3u, "body", budget);
            lump.hasShellChainObservation = true;
            lump.hasShellUseIndexObservation = true;
            lump.shellUseIndexCoversParsedShells =
                parsedAcisUseIndexes.coversParsedShells();
            lump.shellUseIndexUnclassifiedShellCount =
                parsedAcisUseIndexes.unclassifiedShellCount;
            lump.firstUnclassifiedShellOwnerNodeIndex =
                parsedAcisUseIndexes.firstUnclassifiedShellNodeIndex;

            const auto shellUses =
                parsedAcisUseIndexes.shellNodeIndicesByLump.find(lumpIndex);
            if (shellUses
                != parsedAcisUseIndexes.shellNodeIndicesByLump.end()) {
                budget.accountOutputItems(shellUses->second.size());
                lump.shellUseNodeIndices = shellUses->second;
            }

            int shellIndex = -1;
            if (lumpNode->refs.size() <= 2u) {
                ++lump.shellChainUnclassifiedLinkCount;
                lump.firstUnclassifiedShellLinkSourceNodeIndex = lumpIndex;
            } else {
                const int firstShellTarget = lumpNode->refs[2u];
                if (firstShellTarget < 0) {
                    lump.shellChainNullTerminated = true;
                } else {
                    const DRW_AcisNode* firstShell =
                        nodeAt(model, firstShellTarget);
                    if (firstShell && firstShell->type == "shell")
                        shellIndex = firstShellTarget;
                    else {
                        ++lump.shellChainUnclassifiedLinkCount;
                        lump.firstUnclassifiedShellLinkSourceNodeIndex =
                            lumpIndex;
                    }
                }
            }

            std::set<int> seenShells;
            while (shellIndex >= 0) {
                budget.accountExtractionWork();
                if (seenShells.find(shellIndex) != seenShells.end()) {
                    lump.shellChainCycleDetected = true;
                    lump.firstRepeatedShellChainNodeIndex = shellIndex;
                    break;
                }
                budget.accountOutputItems(3u);
                seenShells.insert(shellIndex);
                lump.shellNodeIndices.push_back(shellIndex);

                const DRW_AcisNode* shellNode = nodeAt(model, shellIndex);
                if (!shellNode || shellNode->type != "shell") {
                    ++lump.shellChainUnclassifiedLinkCount;
                    if (lump.firstUnclassifiedShellLinkSourceNodeIndex < 0)
                        lump.firstUnclassifiedShellLinkSourceNodeIndex =
                            shellIndex;
                    lump.shellNextNodeIndices.push_back(-1);
                    break;
                }
                if (shellNode->refs.size() <= 1u) {
                    ++lump.shellChainUnclassifiedLinkCount;
                    if (lump.firstUnclassifiedShellLinkSourceNodeIndex < 0)
                        lump.firstUnclassifiedShellLinkSourceNodeIndex =
                            shellIndex;
                    lump.shellNextNodeIndices.push_back(-1);
                    break;
                }

                const int nextShellTarget = shellNode->refs[1u];
                lump.shellNextNodeIndices.push_back(nextShellTarget);
                if (nextShellTarget < 0) {
                    lump.shellChainNullTerminated = true;
                    break;
                }
                const DRW_AcisNode* nextShell =
                    nodeAt(model, nextShellTarget);
                if (!nextShell || nextShell->type != "shell") {
                    ++lump.shellChainUnclassifiedLinkCount;
                    if (lump.firstUnclassifiedShellLinkSourceNodeIndex < 0)
                        lump.firstUnclassifiedShellLinkSourceNodeIndex =
                            shellIndex;
                    break;
                }
                shellIndex = nextShellTarget;
            }

            lump.shellChainMatchesUseIndex =
                lumpShellChainMatchesUseIndex(
                    lump.shellNodeIndices, lump.shellNextNodeIndices,
                    lump.shellUseNodeIndices,
                    lump.shellChainNullTerminated,
                    lump.shellChainCycleDetected,
                    lump.shellChainUnclassifiedLinkCount,
                    lump.shellUseIndexCoversParsedShells, budget);
            out.lumps.push_back(std::move(lump));
        }
    }

    // Preserve each rooted shell's observed first-face/next-face chain and
    // compare it with a single parsed-model index of exact face->shell links.
    // This is structural incidence only; a matching list is not shell or B-rep
    // validation. The generic/unrooted wireframe API leaves this extension
    // empty because it has no selected body graph to qualify.
    if (selectedNodes && isStrictAcis21800(model.header)) {
        for (int shellIndex : projectedShellIndices) {
            budget.accountExtractionWork();
            const DRW_AcisNode* shellNode = nodeAt(model, shellIndex);
            if (!shellNode)
                return false;

            budget.accountOutputItems();
            DRW_AcisShell shell;
            shell.nodeIndex = shellIndex;
            shell.lumpNodeIndex = pointerRefOfType(
                model, *shellNode, 5u, "lump", budget);
            shell.hasFaceChainObservation = true;
            shell.hasFaceUseIndexObservation = true;
            shell.faceUseIndexCoversParsedFaces =
                parsedAcisUseIndexes.coversParsedFaces();
            shell.faceUseIndexUnclassifiedFaceCount =
                parsedAcisUseIndexes.unclassifiedFaceCount;
            shell.firstUnclassifiedFaceOwnerNodeIndex =
                parsedAcisUseIndexes.firstUnclassifiedFaceNodeIndex;

            const auto faceUses =
                parsedAcisUseIndexes.faceNodeIndicesByShell.find(shellIndex);
            if (faceUses
                != parsedAcisUseIndexes.faceNodeIndicesByShell.end()) {
                budget.accountOutputItems(faceUses->second.size());
                shell.faceUseNodeIndices = faceUses->second;
            }

            int faceIndex = -1;
            if (shellNode->refs.size() <= 3u) {
                ++shell.faceChainUnclassifiedLinkCount;
                shell.firstUnclassifiedFaceLinkSourceNodeIndex = shellIndex;
            } else {
                const int firstFaceTarget = shellNode->refs[3u];
                if (firstFaceTarget < 0) {
                    shell.faceChainNullTerminated = true;
                } else {
                    const DRW_AcisNode* firstFace =
                        nodeAt(model, firstFaceTarget);
                    if (firstFace && firstFace->type == "face")
                        faceIndex = firstFaceTarget;
                    else {
                        ++shell.faceChainUnclassifiedLinkCount;
                        shell.firstUnclassifiedFaceLinkSourceNodeIndex =
                            shellIndex;
                    }
                }
            }

            std::set<int> seenFaces;
            while (faceIndex >= 0) {
                budget.accountExtractionWork();
                if (seenFaces.find(faceIndex) != seenFaces.end()) {
                    shell.faceChainCycleDetected = true;
                    shell.firstRepeatedFaceChainNodeIndex = faceIndex;
                    break;
                }
                budget.accountOutputItems(3u);
                seenFaces.insert(faceIndex);
                shell.faceNodeIndices.push_back(faceIndex);

                const DRW_AcisNode* faceNode = nodeAt(model, faceIndex);
                if (!faceNode || faceNode->type != "face") {
                    ++shell.faceChainUnclassifiedLinkCount;
                    if (shell.firstUnclassifiedFaceLinkSourceNodeIndex < 0)
                        shell.firstUnclassifiedFaceLinkSourceNodeIndex =
                            faceIndex;
                    shell.faceNextNodeIndices.push_back(-1);
                    break;
                }
                if (faceNode->refs.size() <= 1u) {
                    ++shell.faceChainUnclassifiedLinkCount;
                    if (shell.firstUnclassifiedFaceLinkSourceNodeIndex < 0)
                        shell.firstUnclassifiedFaceLinkSourceNodeIndex =
                            faceIndex;
                    shell.faceNextNodeIndices.push_back(-1);
                    break;
                }

                const int nextFaceTarget = faceNode->refs[1u];
                shell.faceNextNodeIndices.push_back(nextFaceTarget);
                if (nextFaceTarget < 0) {
                    shell.faceChainNullTerminated = true;
                    break;
                }
                const DRW_AcisNode* nextFace =
                    nodeAt(model, nextFaceTarget);
                if (!nextFace || nextFace->type != "face") {
                    ++shell.faceChainUnclassifiedLinkCount;
                    if (shell.firstUnclassifiedFaceLinkSourceNodeIndex < 0)
                        shell.firstUnclassifiedFaceLinkSourceNodeIndex =
                            faceIndex;
                    break;
                }
                faceIndex = nextFaceTarget;
            }

            shell.faceChainMatchesUseIndex =
                shellFaceChainMatchesUseIndex(
                    shell.faceNodeIndices, shell.faceNextNodeIndices,
                    shell.faceUseNodeIndices,
                    shell.faceChainNullTerminated,
                    shell.faceChainCycleDetected,
                    shell.faceChainUnclassifiedLinkCount,
                    shell.faceUseIndexCoversParsedFaces, budget);
            out.shells.push_back(std::move(shell));
        }
    }

    const auto appendDiagnostics = [&](std::vector<std::string>& diagnostics) {
        for (std::string& diagnostic : diagnostics) {
            budget.accountExtractionWork();
            // The diagnostic has already been counted in its category-local
            // staging vector; this separately retained slot belongs to the
            // public result vector.
            budget.accountOutputItems();
            out.diagnostics.push_back(std::move(diagnostic));
        }
    };
    appendDiagnostics(vertexDiagnostics);
    appendDiagnostics(edgeDiagnostics);
    appendDiagnostics(faceDiagnostics);

    if (grown) {
        out.hasBBox = true;
        out.bboxMin = DRW_Coord(minX, minY, minZ);
        out.bboxMax = DRW_Coord(maxX, maxY, maxZ);
    }
    return true;
}

} // namespace drw_detail

bool drw_extractAcisWireframe(const DRW_AcisModel& model, DRW_AcisBrep& out) {
    const DRW_SabParseLimits limits;
    SabParseBudget budget(limits);
    try {
        DRW_AcisBrep extracted;
        if (!extractAcisWireframeImpl(model, extracted, budget)
            || !isFiniteProjection(extracted, budget)) {
            out = DRW_AcisBrep();
            return false;
        }
        out = std::move(extracted);
        return true;
    } catch (...) {
        out = DRW_AcisBrep();
        return false;
    }
}
