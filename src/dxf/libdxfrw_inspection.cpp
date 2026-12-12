/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2021 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/


#include "libdxfrw.h"
#include "drw_dxf_capabilities.h"
#include <cerrno>
#include <cctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <limits>
#include <new>
#include <set>
#include <sstream>
#include <cassert>
#include <chrono>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <unordered_set>
#include "handle_allocator.h"
#include "intern/drw_textcodec.h"
#include "intern/sabheader.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfreader.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfnumber.h"
#include "intern/dxf_hex.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/dxfmaterial.h"
#include "intern/dxf_staged_output.h"
#include "intern/dxf_raster_output.h"
#include "intern/dxf_symbol_output.h"
#include "intern/dxftransparency.h"
#include "intern/dxf_ac1027_bound_layer.h"
#include "intern/dxftablecapacity.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxfattdef.h"
#include "intern/dxfcompound.h"
#include "intern/dxftable.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfblock.h"
#include "intern/dxfblockchildren.h"
#include "intern/dxfentitiessource.h"
#include "intern/dxfwholesource.h"
#include "intern/dxfentitiesauth.h"
#include "intern/dxfmleadercolor.h"
#include "intern/dxfidentitysource.h"
#include "intern/dxfobjectphysicalsource.h"
#include "intern/dxfentitiesdelivery.h"
#include "intern/dxfblockdelivery.h"
#include "intern/drw_dbg.h"
#include "intern/drw_reserve.h"
#include "intern/dwg_dxf_output_transaction.h"
#include "intern/dwgsafety.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"

#define FIRSTHANDLE 48

#include "libdxfrw_detail.h"



static dxfRW::DxfCompatibilityProfile activeDxfSectionProfile(
        const dxfWriter& activeWriter) noexcept;
namespace {
bool inspectUnderlayLinks(const dxfRW::DxfObjectsWriteView& view,
                         const std::vector<dxfRW::DxfUnderlayOutputLink>& expected,
                         bool definitions);
}
namespace {
bool validLayoutOutputLinks(const std::vector<dxfRW::DxfLayoutOutputLinks>& links);
}

static dxfRW::DxfCompatibilityProfile activeDxfSectionProfile(
        const dxfWriter& activeWriter) noexcept{
    return activeWriter.classifierProfile() == DxfClassifierProfile::StandaloneSafe
        ? dxfRW::DxfCompatibilityProfile::StandaloneSafe
        : dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy;
}

bool dxfRW::inspectDxfHeaderMaterialReference(
        const DxfHeaderWriteView& view, bool present,
        std::uint32_t sourceHandle) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer
        || m_writeError || writer->hasWriteError() || view.version != version
        || view.version < DRW::AC1021 || view.binary != binFile
        || view.compatibilityProfile != activeDxfSectionProfile(*writer)
        || (!present && sourceHandle != 0u))
        return false;
    try {
        const auto target = sourceHandle ? remapHandle(sourceHandle) : 0u;
        if (sourceHandle && !target) return false;
        return dx_standard_output::inspectHeaderMaterial(view, present, target);
    } catch (...) {
        return false;
    }
}

bool dxfRW::setDxfEntitySectionsWriteInspector(DxfEntitySectionsWriteInspector inspector) {
    if (!preflightDxfSetup() || m_wholeOperationActive || writer != nullptr)
        return failDxfWrite();
    m_dxfEntitySectionsWriteInspector = std::move(inspector);
    return true;
}

bool dxfRW::inspectDxfEntityMaterialReferences(
        const DxfObjectsWriteView& view,
        const std::vector<DxfEntityMaterialReference>& expected) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer
        || m_writeError || writer->hasWriteError() || view.version != version
        || view.version < DRW::AC1021 || view.binary != binFile
        || view.compatibilityProfile != activeDxfSectionProfile(*writer)
        || expected.size() > 4096u) return false;
    try {
        const auto profile = view.compatibilityProfile == DxfCompatibilityProfile::StandaloneSafe
            ? dx_raster_output::Profile::StandaloneSafe
            : view.compatibilityProfile == DxfCompatibilityProfile::LibreCadMasterLegacy
                ? dx_raster_output::Profile::LibreCadMasterLegacy
                : dx_raster_output::Profile::Invalid;
        if (!dx_raster_output::valid(profile)) return false;
        std::map<std::uint32_t, std::uint32_t> references;
        for (const auto& item : expected)
            if (!item.entity || !item.material || item.entity == DRW::NoHandle
                || item.material == DRW::NoHandle
                || !references.emplace(item.entity, item.material).second) return false;
        std::set<std::uint32_t> seen;
        const bool valid = dx_raster_output::inspect(view.bytes, view.binary,
            [&](std::string_view recordName, std::uint32_t handle, std::string_view body) {
                const auto found = references.find(handle);
                dx_raster_output::Cursor cursor(body, view.binary, profile);
                cursor.setRecordContext(recordName);
                dx_raster_output::Token token;
                dx_standard_output::CommonEntityScope scope(view.binary);
                unsigned materialCount = 0u;
                std::uint32_t target = 0u;
                while (!cursor.done()) {
                    if (!cursor.next(token) || !scope.observe(token.code, token.text)) return false;
                    if (scope.inCommon() && token.code == 347
                        && (++materialCount != 1u || !dx_raster_output::integer(token.text, target, 16)))
                        return false;
                }
                if (!scope.complete()) return false;
                if (found == references.end()) return target == 0u;
                return materialCount == 1u && target == found->second
                    && seen.insert(handle).second;
            }, profile);
        return valid && seen.size() == references.size();
    } catch (...) { return false; }
}

bool dxfRW::inspectDxfHatchOutputLinks(
        const DxfObjectsWriteView& view,
        const std::vector<DxfHatchOutputLinks>& expected) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer
        || m_writeError || writer->hasWriteError() || view.version != version
        || view.version < DRW::AC1015 || view.binary != binFile
        || view.compatibilityProfile != (writer->classifierProfile() == DxfClassifierProfile::StandaloneSafe
            ? DxfCompatibilityProfile::StandaloneSafe : DxfCompatibilityProfile::LibreCadMasterLegacy)
        || expected.size() > 4096u)
        return false;
    try {
        const auto profile = view.compatibilityProfile == DxfCompatibilityProfile::StandaloneSafe
            ? dx_raster_output::Profile::StandaloneSafe
            : view.compatibilityProfile == DxfCompatibilityProfile::LibreCadMasterLegacy
                ? dx_raster_output::Profile::LibreCadMasterLegacy
                : dx_raster_output::Profile::Invalid;
        if (!dx_raster_output::valid(profile)) return false;
        std::map<std::uint32_t, DxfHatchOutputLinks> hatches, boundaries;
        for (const auto& item : expected) {
            if (!item.hatch || !item.boundary || !item.owner
                || item.hatch == DRW::NoHandle || item.boundary == DRW::NoHandle
                || item.owner == DRW::NoHandle || item.hatch == item.boundary
                || !hatches.emplace(item.hatch, item).second
                || !boundaries.emplace(item.boundary, item).second)
                return false;
        }
        for (const auto& item : hatches)
            if (boundaries.count(item.first) || hatches.count(item.second.owner)
                || boundaries.count(item.second.owner)) return false;
        using Point = std::pair<double, double>;
        using Edge = std::array<double, 4>;
        const auto edge = [](Point a, Point b) {
            if (b < a) std::swap(a, b);
            return Edge{{a.first, a.second, b.first, b.second}};
        };
        std::map<std::uint32_t, std::vector<Edge>> hatchEdges;
        std::map<std::uint32_t, std::vector<Point>> boundaryPoints;
        std::size_t totalEdges = 0u, totalVertices = 0u;
        std::set<std::uint32_t> seenHatches, seenBoundaries;
        const bool valid = dx_raster_output::inspect(view.bytes, view.binary,
            [&](std::string_view name, std::uint32_t handle, std::string_view body) {
                const auto hatch = hatches.find(handle);
                const auto boundary = boundaries.find(handle);
                if (hatch == hatches.end() && boundary == boundaries.end()) return true;
                const bool isHatch = hatch != hatches.end();
                const auto& links = isHatch ? hatch->second : boundary->second;
                auto& seen = isHatch ? seenHatches : seenBoundaries;
                if (name != (isHatch ? "HATCH" : "LWPOLYLINE") || !seen.insert(handle).second)
                    return false;
                dx_raster_output::Cursor cursor(body, view.binary, profile);
                cursor.setRecordContext(name);
                dx_raster_output::Token token;
                unsigned self = 0u, owner = 0u, common = 0u, subclass = 0u;
                unsigned solid = 0u, associative = 0u, loopCount = 0u, path = 0u;
                unsigned hatchStyle = 0u, patternType = 0u, patternLines = 0u, seeds = 0u;
                unsigned originMask = 0u, normalMask = 0u, hatchName = 0u;
                unsigned reactorBlocks = 0u, reactors = 0u, vertexCount = 0u, polyFlags = 0u, width = 0u;
                std::size_t declaredVertices = 0u;
                std::vector<Edge> edges;
                std::vector<Point> points;
                bool insideReactors = false, bodySubclass = false;
                const auto next = [&](int code, dx_raster_output::Kind kind) {
                    return cursor.next(token) && token.code == code && token.type == kind;
                };
                while (!cursor.done()) {
                    if (!cursor.next(token)) return false;
                    if (token.code == 102) {
                        if (isHatch || common || bodySubclass) return false;
                        if (!insideReactors && token.text == "{ACAD_REACTORS" && reactorBlocks == 0u) {
                            insideReactors = true; ++reactorBlocks;
                        } else if (insideReactors && token.text == "}") insideReactors = false;
                        else return false;
                    } else if (insideReactors) {
                        std::uint32_t value = 0u;
                        if (token.code != 330 || ++reactors != 1u
                            || !dx_raster_output::integer(token.text, value, 16)
                            || value != links.hatch) return false;
                    } else if (token.code == 5) {
                        std::uint32_t value = 0u;
                        if (common || ++self != 1u
                            || !dx_raster_output::integer(token.text, value, 16)
                            || value != handle) return false;
                    } else if (token.code == 330) {
                        std::uint32_t value = 0u;
                        if (common || ++owner != 1u
                            || !dx_raster_output::integer(token.text, value, 16)
                            || value != links.owner) return false;
                    } else if (token.code == 100) {
                        if (token.text == "AcDbEntity") {
                            if (++common != 1u || subclass) return false;
                        } else if (token.text == (isHatch ? "AcDbHatch" : "AcDbPolyline")) {
                            if (common != 1u || ++subclass != 1u) return false;
                            bodySubclass = true;
                        } else return false;
                    } else if (token.code >= 1000 || (token.code >= 320 && token.code <= 369)
                               || token.code == 390 || token.code == 480 || token.code == 481) {
                        return false;
                    } else if (isHatch && bodySubclass) {
                        if (token.code == 70) {
                            if (++solid != 1u || token.number != 1) return false;
                        } else if (token.code == 71) {
                            if (++associative != 1u || token.number != 1) return false;
                        } else if (token.code == 91) {
                            if (++loopCount != 1u || token.number != 1) return false;
                        } else if (token.code == 92) {
                            if (++path != 1u || solid != 1u || associative != 1u || loopCount != 1u
                                || token.number < 0 || token.number > 17 || (token.number & ~17) != 0)
                                return false;
                            if (!next(93, dx_raster_output::Kind::Integer)
                                || token.number < 3 || token.number > 4096
                                || static_cast<std::size_t>(token.number) > 65536u - totalEdges) return false;
                            const auto count = static_cast<std::size_t>(token.number);
                            totalEdges += count;
                            edges.reserve(count);
                            Point firstStart, previousEnd;
                            for (std::size_t i = 0; i < count; ++i) {
                                if (!next(72, dx_raster_output::Kind::Integer) || token.number != 1
                                    || !next(10, dx_raster_output::Kind::Double)) return false;
                                const double x1 = token.real;
                                if (!next(20, dx_raster_output::Kind::Double)) return false;
                                const double y1 = token.real;
                                if (!next(11, dx_raster_output::Kind::Double)) return false;
                                const double x2 = token.real;
                                if (!next(21, dx_raster_output::Kind::Double)) return false;
                                const double y2 = token.real;
                                const Point start{x1, y1}, end{x2, y2};
                                if (start == end || (i != 0u && start != previousEnd)) return false;
                                if (i == 0u) firstStart = start;
                                previousEnd = end;
                                edges.push_back(edge(start, end));
                            }
                            if (previousEnd != firstStart) return false;
                            std::uint32_t target = 0u;
                            if (!next(97, dx_raster_output::Kind::Integer) || token.number != 1
                                || !next(330, dx_raster_output::Kind::Text)
                                || !dx_raster_output::integer(token.text, target, 16)
                                || target != links.boundary) return false;
                        } else if (path) {
                            if (token.code == 75) {
                                if (++hatchStyle != 1u || token.number < 0 || token.number > 2) return false;
                            } else if (token.code == 76) {
                                if (++patternType != 1u || token.number < 0 || token.number > 2) return false;
                            } else if (token.code == 78) {
                                if (++patternLines != 1u || token.number != 0) return false;
                            } else if (token.code == 98) {
                                if (++seeds != 1u || token.number != 0) return false;
                            } else return false;
                        } else if (token.code == 2) {
                            if (++hatchName != 1u || token.text != "SOLID") return false;
                        } else if (token.code == 10 || token.code == 20 || token.code == 30) {
                            const unsigned bit = token.code == 10 ? 1u : token.code == 20 ? 2u : 4u;
                            if ((originMask & bit) || token.real != 0.0) return false;
                            originMask |= bit;
                        } else if (token.code == 210 || token.code == 220 || token.code == 230) {
                            const unsigned bit = token.code == 210 ? 1u : token.code == 220 ? 2u : 4u;
                            if ((normalMask & bit) || token.real != (token.code == 230 ? 1.0 : 0.0)) return false;
                            normalMask |= bit;
                        } else return false;
                    } else if (!isHatch && bodySubclass) {
                        if (token.code == 90) {
                            if (++vertexCount != 1u || token.number < 3 || token.number > 4096
                                || static_cast<std::size_t>(token.number) > 65536u - totalVertices) return false;
                            declaredVertices = static_cast<std::size_t>(token.number);
                            totalVertices += declaredVertices;
                            points.reserve(declaredVertices);
                        } else if (token.code == 70) {
                            if (++polyFlags != 1u || token.number != 1) return false;
                        } else if (token.code == 43) {
                            if (++width != 1u || token.real != 0.0) return false;
                        } else if (token.code == 10) {
                            if (vertexCount != 1u || points.size() >= declaredVertices) return false;
                            const double x = token.real;
                            if (!next(20, dx_raster_output::Kind::Double)) return false;
                            points.emplace_back(x, token.real);
                        } else return false;
                    }
                }
                if (insideReactors || self != 1u || owner != 1u || common != 1u || subclass != 1u)
                    return false;
                if (isHatch) {
                    if (solid != 1u || associative != 1u || loopCount != 1u || path != 1u
                        || hatchStyle != 1u || patternType != 1u || patternLines != 1u || seeds != 1u
                        || originMask != 7u || normalMask != 7u || hatchName != 1u) return false;
                    return hatchEdges.emplace(handle, std::move(edges)).second;
                }
                if (reactorBlocks != 1u || reactors != 1u || vertexCount != 1u || polyFlags != 1u
                    || width != 1u || points.size() != declaredVertices
                    || std::set<Point>(points.begin(), points.end()).size() != points.size()) return false;
                return boundaryPoints.emplace(handle, std::move(points)).second;
            }, profile);
        if (!valid || seenHatches.size() != hatches.size() || seenBoundaries.size() != boundaries.size())
            return false;
        for (const auto& item : hatches) {
            auto foundEdges = hatchEdges.find(item.first);
            const auto foundPoints = boundaryPoints.find(item.second.boundary);
            if (foundEdges == hatchEdges.end() || foundPoints == boundaryPoints.end()
                || foundEdges->second.size() != foundPoints->second.size()) return false;
            std::vector<Edge> polyEdges;
            polyEdges.reserve(foundPoints->second.size());
            for (std::size_t i = 0; i < foundPoints->second.size(); ++i) {
                const auto& a = foundPoints->second[i];
                const auto& b = foundPoints->second[(i + 1u) % foundPoints->second.size()];
                if (a == b) return false;
                polyEdges.push_back(edge(a, b));
            }
            std::sort(foundEdges->second.begin(), foundEdges->second.end());
            std::sort(polyEdges.begin(), polyEdges.end());
            if (foundEdges->second != polyEdges) return false;
        }
        return true;
    } catch (...) { return false; }
}

bool dxfRW::inspectDxfHatchOutputIsolation(
        const DxfObjectsWriteView& view,
        const std::vector<DxfHatchOutputLinks>& expected,
        bool selectedPresent) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer
        || m_writeError || writer->hasWriteError() || view.version != version
        || view.version < DRW::AC1015 || view.binary != binFile
        || view.compatibilityProfile != (writer->classifierProfile() == DxfClassifierProfile::StandaloneSafe
            ? DxfCompatibilityProfile::StandaloneSafe : DxfCompatibilityProfile::LibreCadMasterLegacy)
        || expected.empty() || expected.size() > 4096u)
        return false;
    try {
        const auto profile = view.compatibilityProfile == DxfCompatibilityProfile::StandaloneSafe
            ? dx_raster_output::Profile::StandaloneSafe
            : view.compatibilityProfile == DxfCompatibilityProfile::LibreCadMasterLegacy
                ? dx_raster_output::Profile::LibreCadMasterLegacy
                : dx_raster_output::Profile::Invalid;
        if (!dx_raster_output::valid(profile)) return false;
        std::set<std::uint32_t> targets;
        for (const auto& link : expected) {
            if (!link.hatch || !link.boundary || !link.owner || link.hatch == DRW::NoHandle
                || link.boundary == DRW::NoHandle || link.owner == DRW::NoHandle
                || !targets.insert(link.hatch).second || !targets.insert(link.boundary).second)
                return false;
        }
        for (const auto& link : expected) if (targets.count(link.owner)) return false;
        if (selectedPresent && !inspectDxfHatchOutputLinks(view, expected)) return false;
        return dx_raster_output::inspect(view.bytes, view.binary,
            [&](std::string_view name, std::uint32_t handle, std::string_view body) {
                if (targets.count(handle)) return selectedPresent;
                if (name != "BLOCK" && name != "ENDBLK" && name != "LINE") return false;
                dx_raster_output::Cursor cursor(body, view.binary, profile);
                cursor.setRecordContext(name);
                dx_raster_output::Token token;
                bool reactors = false;
                unsigned reactorGroups = 0u;
                while (!cursor.done()) {
                    if (!cursor.next(token)) return false;
                    const int code = token.code;
                    const bool common = code == 5 || code == 330 || code == 100 || code == 8;
                    const bool allowed = common || (name == "BLOCK" &&
                        (code == 1 || code == 2 || code == 3 || code == 70 || code == 10 || code == 20 || code == 30))
                        || (name == "LINE" && (code == 6 || code == 62 || code == 370 || code == 102
                            || code == 10 || code == 20 || code == 30 || code == 11 || code == 21 || code == 31
                            || code == 39 || code == 210 || code == 220 || code == 230));
                    if (!allowed) return false;
                    if (code == 102) {
                        if (!reactors && token.text == "{ACAD_REACTORS" && ++reactorGroups == 1u) reactors = true;
                        else if (reactors && token.text == "}") reactors = false;
                        else return false;
                    } else if (reactors && code != 330) return false;
                    else if (code == 5 || code == 330) {
                        std::uint32_t value = 0u;
                        if (!dx_raster_output::integer(token.text, value, 16) || targets.count(value)) return false;
                    }
                }
                return !reactors;
            }, profile);
    } catch (...) { return false; }
}

bool dxfRW::inspectDxfOutputHandleIsolation(
        const DxfObjectsWriteView& view, DxfIsolationSection section,
        const std::vector<std::uint32_t>& targets) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer
        || m_writeError || writer->hasWriteError() || view.version != version
        || view.version < DRW::AC1015 || view.binary != binFile
        || view.compatibilityProfile != (writer->classifierProfile() == DxfClassifierProfile::StandaloneSafe
            ? DxfCompatibilityProfile::StandaloneSafe : DxfCompatibilityProfile::LibreCadMasterLegacy)
        || view.bytes.size() > 256u * 1024u * 1024u
        || targets.empty() || targets.size() > 8192u) return false;
    try {
        const auto profile = view.compatibilityProfile == DxfCompatibilityProfile::StandaloneSafe
            ? dx_raster_output::Profile::StandaloneSafe
            : view.compatibilityProfile == DxfCompatibilityProfile::LibreCadMasterLegacy
                ? dx_raster_output::Profile::LibreCadMasterLegacy
                : dx_raster_output::Profile::Invalid;
        if (!dx_raster_output::valid(profile)) return false;
        std::set<std::uint32_t> selected;
        for (const auto target : targets)
            if (!target || target == DRW::NoHandle || !selected.insert(target).second) return false;
        const auto isTarget = [&](const dx_raster_output::Token& token, bool& target) {
            std::uint32_t value = 0u;
            if (token.type != dx_raster_output::Kind::Text
                || !dx_raster_output::integer(token.text, value, 16)) return false;
            target = selected.count(value) != 0u;
            return true;
        };
        if (section == DxfIsolationSection::Header) {
            dx_raster_output::Cursor cursor(view.bytes, view.binary, profile);
            dx_raster_output::Token token;
            if (!cursor.next(token) || token.code != 2 || token.text != "HEADER") return false;
            std::string variable;
            std::set<std::string> variables;
            std::set<int> codes;
            while (!cursor.done()) {
                if (!cursor.next(token)) return false;
                if (token.code == 9) {
                    if (!variable.empty() && codes.empty()) return false;
                    if (token.text.empty() || token.text.size() > 128u || variables.size() >= 1024u)
                        return false;
                    variable.assign(token.text.data(), token.text.size());
                    if (variable.empty() || variable.front() != '$'
                        || (variable != "$SNAPISOPAIR" && !DRW_Header::isDxfCanonicalVariableName(variable))
                        || variable == "$CUSTOMPROPERTY" || variable == "$CUSTOMPROPERTYTAG"
                        || !variables.insert(variable).second) return false;
                    codes.clear();
                    continue;
                }
                if (variable.empty() || !codes.insert(token.code).second) return false;
                // A documented legacy VPORT HEADER value retained through the
                // unknown-variable path, not part of the writer-owned inventory.
                if (variable == "$SNAPISOPAIR" &&
                    (token.code != 70 || token.type != dx_raster_output::Kind::Integer ||
                     token.number < 0 || token.number > 2)) return false;
                const int referenceCode = variable == "$INTERFEREOBJVS" ? 345
                    : variable == "$INTERFEREVPVS" ? 346 : variable == "$CMATERIAL" ? 347
                    : variable == "$DRAGVS" ? 349 : variable == "$CEPSNID" ? 390
                    : variable == "$HANDSEED" ? 5 : 0;
                if (referenceCode && token.code != referenceCode) return false;
                const bool reference = (token.code == 345 && variable == "$INTERFEREOBJVS")
                    || (token.code == 346 && variable == "$INTERFEREVPVS")
                    || (token.code == 347 && variable == "$CMATERIAL")
                    || (token.code == 349 && variable == "$DRAGVS")
                    || (token.code == 390 && variable == "$CEPSNID");
                if (reference || (token.code == 5 && variable == "$HANDSEED")) {
                    bool target = false;
                    if (!isTarget(token, target) || (reference && target)) return false;
                } else if (token.code != 1 && token.code != 2 && token.code != 3 && token.code != 6
                           && token.code != 7 && token.code != 8 && token.code != 10 && token.code != 20
                           && token.code != 30 && token.code != 40 && token.code != 50 && token.code != 62
                           && token.code != 70 && token.code != 280 && token.code != 290 && token.code != 370
                           && token.code != 380) return false;
            }
            return !variables.empty() && !codes.empty();
        }
        if (section != DxfIsolationSection::Tables && section != DxfIsolationSection::Objects) return false;
        static const std::map<std::string_view, std::set<int>> tables{
            {"TABLE", {2,5,70,71,100,330,340}}, {"ENDTAB", {}},
            {"BLOCK_RECORD", {2,5,70,100,280,281,330}}, {"APPID", {2,5,70,100,330}},
            {"DIMSTYLE", {2,3,4,40,41,42,43,44,45,46,47,48,49,69,70,71,72,73,74,75,76,77,78,79,
                90,100,105,140,141,142,143,144,145,146,147,148,170,171,172,173,174,175,176,
                177,178,179,271,272,273,274,275,276,277,278,279,280,281,282,283,284,285,286,
                288,289,290,295,330,340,371,372}},
            {"LAYER", {2,5,6,62,70,100,290,330,370,390}}, {"LTYPE", {2,3,5,40,49,70,72,73,74,100,330}},
            {"STYLE", {2,3,4,5,40,41,42,50,70,71,100,330}},
            {"VPORT", {2,5,10,11,12,13,14,15,16,17,20,21,22,23,24,25,26,27,36,37,40,41,42,43,44,
                50,51,60,61,63,65,70,71,72,73,74,75,76,77,78,79,100,110,111,112,120,121,122,
                130,131,132,141,142,146,281,282,292,330}}};
        static const std::map<std::string_view, std::set<int>> objects{
            {"DICTIONARY", {3,5,100,280,281,330,350}},
            {"ACDBDICTIONARYWDFLT", {3,5,100,280,281,330,340,350}},
            {"ACDBPLACEHOLDER", {5,100,330}},
            {"PLOTSETTINGS", {1,2,4,5,6,7,40,41,42,43,44,45,46,47,48,49,70,72,73,74,75,76,77,78,
                              100,140,141,142,143,147,148,149,330}}};
        const auto& allowed = section == DxfIsolationSection::Tables ? tables : objects;
        static const std::map<std::string_view, std::set<std::string_view>> subclasses{
            {"TABLE", {"AcDbSymbolTable", "AcDbDimStyleTable"}},
            {"BLOCK_RECORD", {"AcDbSymbolTableRecord", "AcDbBlockTableRecord"}},
            {"APPID", {"AcDbSymbolTableRecord", "AcDbRegAppTableRecord"}},
            {"DIMSTYLE", {"AcDbSymbolTableRecord", "AcDbDimStyleTableRecord"}},
            {"LAYER", {"AcDbSymbolTableRecord", "AcDbLayerTableRecord"}},
            {"LTYPE", {"AcDbSymbolTableRecord", "AcDbLinetypeTableRecord"}},
            {"STYLE", {"AcDbSymbolTableRecord", "AcDbTextStyleTableRecord"}},
            {"VPORT", {"AcDbSymbolTableRecord", "AcDbViewportTableRecord"}},
            {"DICTIONARY", {"AcDbDictionary"}},
            {"ACDBDICTIONARYWDFLT", {"AcDbDictionary", "AcDbDictionaryWithDefault"}},
            {"ACDBPLACEHOLDER", {"AcDbPlaceHolder"}}, {"PLOTSETTINGS", {"AcDbPlotSettings"}}};
        return dx_raster_output::inspect(view.bytes, view.binary,
            [&](std::string_view name, std::uint32_t, std::string_view body) {
                const auto fields = allowed.find(name);
                if (fields == allowed.end()) return false;
                dx_raster_output::Cursor cursor(body, view.binary, profile);
                cursor.setRecordContext(name);
                dx_raster_output::Token token;
                while (!cursor.done()) {
                    if (!cursor.next(token)) return false;
                    if (name == "DIMSTYLE" && token.code == 1001) {
                        // LibreCAD's modeled DIMTALN trailer is exactly two
                        // 16-bit values and cannot contain a handle.
                        if (token.text != "ACAD_DSTYLE_DIMTALN" || !cursor.next(token) ||
                            token.code != 1070 || token.number != 392 || !cursor.next(token) ||
                            token.code != 1070 || !cursor.done()) return false;
                        break;
                    }
                    if (!fields->second.count(token.code)) return false;
                    if (name == "LTYPE" && token.code == 74 && token.number != 0) return false;
                    if (token.code == 100) {
                        const auto classes = subclasses.find(name);
                        if (classes == subclasses.end() || !classes->second.count(token.text)) return false;
                    } else if (token.code == 5 || token.code == 105 || token.code == 330
                               || token.code == 340 || token.code == 350 || token.code == 390) {
                        bool target = false;
                        if (!isTarget(token, target) || target) return false;
                    }
                }
                return true;
            }, profile);
    } catch (...) { return false; }
}

bool dxfRW::inspectDxfImageOutputReferences(
        const DxfObjectsWriteView& view,
        const std::vector<DxfImageOutputReferences>& expected) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer
        || m_writeError || writer->hasWriteError() || view.version != version
        || view.version < DRW::AC1014 || view.binary != binFile
        || expected.size() > 4096u)
        return false;
    try {
        const auto profile = view.compatibilityProfile == DxfCompatibilityProfile::StandaloneSafe
            ? dx_raster_output::Profile::StandaloneSafe
            : view.compatibilityProfile == DxfCompatibilityProfile::LibreCadMasterLegacy
                ? dx_raster_output::Profile::LibreCadMasterLegacy
                : dx_raster_output::Profile::Invalid;
        if (!dx_raster_output::valid(profile)) return false;
        std::map<std::uint32_t, DxfImageOutputReferences> records;
        for (const auto& item : expected)
            if (!item.image || !item.definition || !item.reactor
                || (item.canonicalCommon && !item.scalarFields)
                || (item.scalarFields &&
                    ((item.scalarFields->m_clipBoundaryType == 1 && item.scalarFields->clipPath.size() != 2u) ||
                     (item.scalarFields->m_clipBoundaryType == 2 &&
                      (item.scalarFields->clipPath.size() < 3u || item.scalarFields->clipPath.size() > LIBDXFRW_DXF_STAGED_IMAGE_MAX_CLIP_VERTICES)) ||
                     (item.scalarFields->m_clipBoundaryType != 1 && item.scalarFields->m_clipBoundaryType != 2)))
                || !records.emplace(item.image, item).second) return false;
        std::set<std::uint32_t> seen;
        return dx_raster_output::inspect(view.bytes, view.binary,
            [&](std::string_view name, std::uint32_t handle, std::string_view body) {
                if (name != "IMAGE") return true;
                const auto found = records.find(handle);
                if (found == records.end() || !seen.insert(handle).second) return false;
                dx_raster_output::Cursor cursor(body, view.binary, profile);
                cursor.setRecordContext(name);
                dx_raster_output::Token token;
                unsigned depth = 0, owners = 0, subclasses = 0, definitions = 0, reactors = 0;
                unsigned scalarMask = 0, clipValues = 0, commonMask = 0, commonSubclass = 0, self = 0;
                bool raster = false, common = false;
                while (!cursor.done()) {
                    if (!cursor.next(token)) return false;
                    if (token.code == 102) {
                        if (found->second.canonicalCommon) return false;
                        if (!token.text.empty() && token.text.front() == '{') {
                            if (++depth > 64u) return false;
                        } else if (token.text == "}" && depth) --depth;
                        else return false;
                    } else if (!depth && token.code == 100) {
                        if (found->second.canonicalCommon && token.text != "AcDbEntity" &&
                            token.text != "AcDbRasterImage") return false;
                        if (found->second.canonicalCommon && token.text == "AcDbEntity" &&
                            (++commonSubclass != 1u || raster || !self || owners != 1u)) return false;
                        if (found->second.canonicalCommon && token.text == "AcDbRasterImage" &&
                            (!common || commonMask != 15u)) return false;
                        common = token.text == "AcDbEntity";
                        raster = token.text == "AcDbRasterImage";
                        if (raster && ++subclasses != 1u) return false;
                    } else if (!depth && (token.code == 330 || token.code == 340 || token.code == 360)) {
                        std::uint32_t target = 0;
                        if (!dx_raster_output::integer(token.text, target, 16)) return false;
                        if (token.code == 330) {
                            if (found->second.canonicalCommon && (common || raster)) return false;
                            if (!found->second.owner || ++owners != 1u || target != found->second.owner) return false;
                        } else if (!raster) return false;
                        else if (token.code == 340) {
                            if (++definitions != 1u || target != found->second.definition) return false;
                        } else if (++reactors != 1u || target != found->second.reactor) return false;
                    } else if (!depth && !common && !raster && found->second.canonicalCommon) {
                        std::uint32_t parsed = 0;
                        if (token.code != 5 || ++self != 1u ||
                            !dx_raster_output::integer(token.text, parsed, 16) || parsed != handle) return false;
                    } else if (!depth && common && found->second.canonicalCommon) {
                        unsigned bit = 0;
                        bool matches = false;
                        switch (token.code) {
                        case 8: bit = 1u; matches = token.text == "0"; break;
                        case 6: bit = 2u; matches = token.text == "ByLayer" || token.text == "BYLAYER"; break;
                        case 62: bit = 4u; matches = token.type == dx_raster_output::Kind::Integer && token.number == 256; break;
                        case 370: bit = 8u; matches = token.type == dx_raster_output::Kind::Integer && token.number == -1; break;
                        default: return false;
                        }
                        if (!matches || (commonMask & bit)) return false;
                        commonMask |= bit;
                    } else if (!depth && raster && found->second.scalarFields) {
                        const auto& expected = *found->second.scalarFields;
                        unsigned bit = 0;
                        bool matched = true;
                        double real = 0;
                        switch (token.code) {
                        case 90: bit = 1u << 0; matched = token.type == dx_raster_output::Kind::Integer && token.number == expected.m_classVersion; break;
                        case 10: bit = 1u << 1; real = expected.basePoint.x; break;
                        case 20: bit = 1u << 2; real = expected.basePoint.y; break;
                        case 30: bit = 1u << 3; real = expected.basePoint.z; break;
                        case 11: bit = 1u << 4; real = expected.secPoint.x; break;
                        case 21: bit = 1u << 5; real = expected.secPoint.y; break;
                        case 31: bit = 1u << 6; real = expected.secPoint.z; break;
                        case 12: bit = 1u << 7; real = expected.vVector.x; break;
                        case 22: bit = 1u << 8; real = expected.vVector.y; break;
                        case 32: bit = 1u << 9; real = expected.vVector.z; break;
                        case 13: bit = 1u << 10; real = expected.sizeu; break;
                        case 23: bit = 1u << 11; real = expected.sizev; break;
                        case 70: bit = 1u << 12; matched = token.type == dx_raster_output::Kind::Integer && token.number == expected.m_displayProps; break;
                        case 280: bit = 1u << 13; matched = token.type == dx_raster_output::Kind::Integer && token.number == expected.clip; break;
                        case 281: bit = 1u << 14; matched = token.type == dx_raster_output::Kind::Integer && token.number == expected.brightness; break;
                        case 282: bit = 1u << 15; matched = token.type == dx_raster_output::Kind::Integer && token.number == expected.contrast; break;
                        case 283: bit = 1u << 16; matched = token.type == dx_raster_output::Kind::Integer && token.number == expected.fade; break;
                        case 71: bit = 1u << 17; matched = token.type == dx_raster_output::Kind::Integer && token.number == expected.m_clipBoundaryType; break;
                        case 91: bit = 1u << 18; matched = token.type == dx_raster_output::Kind::Integer && token.number == static_cast<std::int64_t>(expected.clipPath.size()); break;
                        case 290:
                            if (view.version < DRW::AC1024) return false;
                            bit = 1u << 19; matched = token.type == dx_raster_output::Kind::Integer && token.number == (expected.clipMode ? 1 : 0); break;
                        case 14: case 24:
                            if (clipValues >= expected.clipPath.size() * 2u || token.code != (clipValues % 2u ? 24 : 14)) return false;
                            real = token.code == 14 ? expected.clipPath[clipValues / 2u].x : expected.clipPath[clipValues / 2u].y;
                            if (token.type != dx_raster_output::Kind::Double ||
                                std::memcmp(&token.real, &real, sizeof(real)) != 0) return false;
                            ++clipValues;
                            break;
                        default: if (found->second.canonicalCommon) return false; break;
                        }
                        if (bit && bit >= (1u << 1) && bit <= (1u << 11))
                            matched = token.type == dx_raster_output::Kind::Double &&
                                std::memcmp(&token.real, &real, sizeof(real)) == 0;
                        if (bit && (!matched || (scalarMask & bit))) return false;
                        scalarMask |= bit;
                    }
                }
                const unsigned required = ((1u << 19) - 1u) | (view.version >= DRW::AC1024 ? 1u << 19 : 0u);
                return depth == 0u && owners == (found->second.owner ? 1u : 0u) && subclasses == 1u
                    && definitions == 1u && reactors == 1u &&
                    (!found->second.canonicalCommon || (commonMask == 15u && commonSubclass == 1u && self == 1u)) &&
                    (!found->second.scalarFields || (scalarMask == required &&
                        clipValues == found->second.scalarFields->clipPath.size() * 2u));
            }, profile) && seen.size() == records.size();
    } catch (...) {
        return false;
    }
}

bool dxfRW::inspectDxfImageOutputObjects(
        const DxfObjectsWriteView& view,
        const std::vector<DxfImageDefinitionOutputLinks>& definitions,
        const std::vector<DxfImageReactorOutputLinks>& reactors) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer
        || m_writeError || writer->hasWriteError() || view.version != version
        || view.version < DRW::AC1014 || view.binary != binFile
        || definitions.size() > 4096u || reactors.size() > 4096u)
        return false;
    try {
        const auto profile = view.compatibilityProfile == DxfCompatibilityProfile::StandaloneSafe
            ? dx_raster_output::Profile::StandaloneSafe
            : view.compatibilityProfile == DxfCompatibilityProfile::LibreCadMasterLegacy
                ? dx_raster_output::Profile::LibreCadMasterLegacy
                : dx_raster_output::Profile::Invalid;
        if (!dx_raster_output::valid(profile)) return false;
        std::map<std::uint32_t, const DxfImageDefinitionOutputLinks*> defs;
        std::map<std::uint32_t, const DxfImageReactorOutputLinks*> recs;
        std::set<std::uint32_t> linked;
        for (const auto& reactor : reactors)
            if (!reactor.reactor || !reactor.image ||
                !recs.emplace(reactor.reactor, &reactor).second) return false;
        for (const auto& definition : definitions) {
            if (!definition.definition || definition.reactors.size() > 4096u ||
                recs.count(definition.definition) ||
                !defs.emplace(definition.definition, &definition).second) return false;
            if (definition.scalarFields) {
                const auto& path = definition.scalarFields->name;
                if (path.empty() || path.size() > 4096u ||
                    !std::all_of(path.begin(), path.end(), [](unsigned char c) {
                        return c >= 32u && c < 127u && c != '\\' && c != '^';
                    })) return false;
            }
            for (const auto reactor : definition.reactors)
                if (!recs.count(reactor) || !linked.insert(reactor).second) return false;
        }
        if (linked.size() != recs.size()) return false;
        std::set<std::uint32_t> seenDefs, seenRecs;
        return dx_raster_output::inspect(view.bytes, view.binary,
            [&](std::string_view name, std::uint32_t handle, std::string_view body) {
                const bool definition = name == "IMAGEDEF";
                if (!definition && name != "IMAGEDEF_REACTOR") return true;
                const auto def = defs.find(handle);
                const auto rec = recs.find(handle);
                if (definition ? (def == defs.end() || !seenDefs.insert(handle).second)
                               : (rec == recs.end() || !seenRecs.insert(handle).second)) return false;
                dx_raster_output::Cursor cursor(body, view.binary, profile);
                cursor.setRecordContext(name);
                dx_raster_output::Token token;
                unsigned depth = 0, groups = 0, owners = 0, subclasses = 0, versions = 0;
                unsigned scalarMask = 0;
                bool reactorGroup = false, raster = false;
                std::set<std::uint32_t> actualLinks;
                while (!cursor.done()) {
                    if (!cursor.next(token)) return false;
                    if (token.code == 102) {
                        if (!token.text.empty() && token.text.front() == '{') {
                            if (definition && depth == 0u && token.text == "{ACAD_REACTORS") {
                                if (++groups != 1u) return false;
                                reactorGroup = true;
                            }
                            if (++depth > 64u) return false;
                        } else if (token.text == "}" && depth) {
                            if (depth == 1u) reactorGroup = false;
                            --depth;
                        } else return false;
                    } else if (!depth && token.code == 100) {
                        raster = token.text == (definition ? "AcDbRasterImageDef" : "AcDbRasterImageDefReactor");
                        if (raster && ++subclasses != 1u) return false;
                    } else if (token.code == 330 && (!depth || (definition && depth == 1u && reactorGroup))) {
                        std::uint32_t target = 0;
                        if (!dx_raster_output::integer(token.text, target, 16) || !target) return false;
                        if (depth) {
                            if (!actualLinks.insert(target).second) return false;
                        } else if (definition) {
                            if (!def->second->owner || ++owners != 1u || target != def->second->owner) return false;
                        } else {
                            if (++owners != (raster ? 2u : 1u) || target != rec->second->image) return false;
                        }
                    } else if (definition && !depth && raster && def->second->scalarFields) {
                        const auto& expected = *def->second->scalarFields;
                        unsigned bit = 0;
                        bool matched = true;
                        switch (token.code) {
                        case 90: bit = 1u; matched = token.type == dx_raster_output::Kind::Integer && token.number == expected.imgVersion; break;
                        case 1: bit = 2u; matched = token.type == dx_raster_output::Kind::Text && token.text == expected.name; break;
                        case 10: case 20: case 11: case 21: {
                            bit = token.code == 10 ? 4u : token.code == 20 ? 8u : token.code == 11 ? 16u : 32u;
                            const double value = token.code == 10 ? expected.u : token.code == 20 ? expected.v
                                : token.code == 11 ? expected.up : expected.vp;
                            matched = token.type == dx_raster_output::Kind::Double &&
                                std::memcmp(&token.real, &value, sizeof(value)) == 0;
                            break;
                        }
                        case 280: bit = 64u; matched = token.type == dx_raster_output::Kind::Integer && token.number == expected.loaded; break;
                        case 281: bit = 128u; matched = token.type == dx_raster_output::Kind::Integer && token.number == expected.resolution; break;
                        default: break;
                        }
                        if (bit && (!matched || (scalarMask & bit))) return false;
                        scalarMask |= bit;
                    } else if (!definition && !depth && raster && token.code == 90) {
                        if (++versions != 1u || token.number != 2) return false;
                    }
                }
                if (depth || subclasses != 1u) return false;
                if (!definition) return owners == 2u && versions == 1u;
                const std::set<std::uint32_t> expected(def->second->reactors.begin(), def->second->reactors.end());
                return owners == (def->second->owner ? 1u : 0u) && groups == 1u && actualLinks == expected
                    && (!def->second->scalarFields || scalarMask == 255u);
            }, profile) && seenDefs.size() == defs.size() && seenRecs.size() == recs.size();
    } catch (...) {
        return false;
    }
}

namespace {
bool inspectUnderlayLinks(const dxfRW::DxfObjectsWriteView& view,
                         const std::vector<dxfRW::DxfUnderlayOutputLink>& expected,
                         bool definitions){
    const auto profile = view.compatibilityProfile == dxfRW::DxfCompatibilityProfile::StandaloneSafe
        ? dx_raster_output::Profile::StandaloneSafe
        : view.compatibilityProfile == dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy
            ? dx_raster_output::Profile::LibreCadMasterLegacy : dx_raster_output::Profile::Invalid;
    if (!dx_raster_output::valid(profile) || expected.size() > 4096u ||
        view.bytes.size() > 256u * 1024u * 1024u) return false;
    std::map<std::uint32_t, const dxfRW::DxfUnderlayOutputLink*> selected;
    const auto literal = [](const std::string& s) {
        return s.size() <= 4096u && std::all_of(s.begin(), s.end(), [](unsigned char c) {
            return c >= 32u && c < 127u && c != '\\' && c != '^';
        });
    };
    for (const auto& e : expected) {
        if (!e.handle || e.handle == DRW::NoHandle || !e.target || e.target == DRW::NoHandle ||
            e.kind < 0 || e.kind > 2 || (e.kind != 2 && view.version < DRW::AC1024) ||
            (!definitions && e.scalarFields) ||
            (e.scalarFields && (static_cast<int>(e.scalarFields->kind) != e.kind ||
              e.scalarFields->filename.empty() || !literal(e.scalarFields->filename) ||
              !literal(e.scalarFields->sheetName))) || !selected.emplace(e.handle, &e).second)
            return false;
    }
    std::set<std::uint32_t> seen;
    return dx_raster_output::inspect(view.bytes, view.binary,
        [&](std::string_view name, std::uint32_t handle, std::string_view body) {
            int kind = -1;
            if (name == (definitions ? "PDFDEFINITION" : "PDFUNDERLAY")) kind = 0;
            else if (name == (definitions ? "DGNDEFINITION" : "DGNUNDERLAY")) kind = 1;
            else if (name == (definitions ? "DWFDEFINITION" : "DWFUNDERLAY")) kind = 2;
            if (kind < 0) return true;
            const auto item = selected.find(handle);
            if (item == selected.end() || item->second->kind != kind ||
                !seen.insert(handle).second) return false;
            dx_raster_output::Cursor cursor(body, view.binary, profile);
            cursor.setRecordContext(name);
            dx_raster_output::Token token;
            unsigned depth = 0, self = 0, owner = 0, link = 0, subclass = 0, path = 0, sheet = 0;
            bool typed = false, xdata = false;
            while (!cursor.done()) {
                if (!cursor.next(token)) return false;
                if (!depth && token.code == 1001) xdata = true;
                if (xdata) continue;
                if (token.code == 102) {
                    if (!token.text.empty() && token.text.front() == '{') {
                        if (++depth > 64u) return false;
                    } else if (token.text == "}" && depth) --depth;
                    else return false;
                } else if (!depth && token.code == 100) {
                    typed = token.text == (definitions ? "AcDbUnderlayDefinition" : "AcDbUnderlayReference");
                    if (typed && ++subclass != 1u) return false;
                } else if (!depth && token.code == 5) {
                    std::uint32_t value = 0;
                    if (subclass || ++self != 1u || !dx_raster_output::integer(token.text, value, 16) ||
                        value != handle) return false;
                } else if (!depth && token.code == 330) {
                    std::uint32_t value = 0;
                    if (typed || ++owner != 1u || !dx_raster_output::integer(token.text, value, 16) ||
                        !value || (definitions && value != item->second->target)) return false;
                } else if (!depth && !definitions && token.code == 340) {
                    std::uint32_t value = 0;
                    if (!typed || ++link != 1u || !dx_raster_output::integer(token.text, value, 16) ||
                        value != item->second->target) return false;
                } else if (!depth && typed && definitions && item->second->scalarFields && token.code == 1) {
                    if (++path != 1u || token.text != item->second->scalarFields->filename) return false;
                } else if (!depth && typed && definitions && item->second->scalarFields && token.code == 2) {
                    if (++sheet != 1u || token.text != item->second->scalarFields->sheetName) return false;
                }
            }
            // For entities the target is group 340; their owner is not checked here.
            return depth == 0 && self == 1u && owner == 1u && subclass == 1u &&
                (definitions ? owner == 1u && (!item->second->scalarFields || (path == 1u && sheet == 1u))
                             : link == 1u);
        }, profile) && seen.size() == selected.size();
}
}

bool dxfRW::inspectDxfUnderlayOutputReferences(
        const DxfObjectsWriteView& view, const std::vector<DxfUnderlayOutputLink>& expected) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer || m_writeError ||
        writer->hasWriteError() || view.version != version || version < DRW::AC1021 ||
        view.binary != binFile || view.compatibilityProfile !=
            (writer->classifierProfile() == DxfClassifierProfile::StandaloneSafe
                ? DxfCompatibilityProfile::StandaloneSafe : DxfCompatibilityProfile::LibreCadMasterLegacy)) return false;
    try { return inspectUnderlayLinks(view, expected, false); } catch (...) { return false; }
}

bool dxfRW::inspectDxfUnderlayOutputDefinitions(
        const DxfObjectsWriteView& view, const std::vector<DxfUnderlayOutputLink>& expected) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer || m_writeError ||
        writer->hasWriteError() || view.version != version || version < DRW::AC1021 ||
        view.binary != binFile || view.compatibilityProfile !=
            (writer->classifierProfile() == DxfClassifierProfile::StandaloneSafe
                ? DxfCompatibilityProfile::StandaloneSafe : DxfCompatibilityProfile::LibreCadMasterLegacy)) return false;
    try { return inspectUnderlayLinks(view, expected, true); } catch (...) { return false; }
}

bool dxfRW::inspectDxfUnderlayOutputDefinitionReactors(
        const DxfObjectsWriteView& view,
        const std::vector<DxfUnderlayDefinitionOutputReactors>& expected) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer || m_writeError ||
        writer->hasWriteError() || view.version != version || version < DRW::AC1021 ||
        view.binary != binFile || view.compatibilityProfile !=
            (writer->classifierProfile() == DxfClassifierProfile::StandaloneSafe
                ? DxfCompatibilityProfile::StandaloneSafe : DxfCompatibilityProfile::LibreCadMasterLegacy)) return false;
    try {
        const auto profile = view.compatibilityProfile == DxfCompatibilityProfile::StandaloneSafe
            ? dx_raster_output::Profile::StandaloneSafe : dx_raster_output::Profile::LibreCadMasterLegacy;
        if (expected.size() > 4096u) return false;
        std::map<std::uint32_t, const DxfUnderlayDefinitionOutputReactors*> selected;
        std::size_t total = 0;
        for (const auto& item : expected) {
            if (!item.definition || item.definition == DRW::NoHandle ||
                !selected.emplace(item.definition, &item).second ||
                item.reactors.size() > 8192u - total) return false;
            total += item.reactors.size();
            std::set<std::uint32_t> unique;
            for (const auto target : item.reactors)
                if (!target || target == DRW::NoHandle || !unique.insert(target).second) return false;
        }
        std::set<std::uint32_t> seen;
        return dx_raster_output::inspect(view.bytes, view.binary,
            [&](std::string_view name, std::uint32_t handle, std::string_view body) {
                if (name != "PDFDEFINITION" && name != "DGNDEFINITION" && name != "DWFDEFINITION") return true;
                const auto item = selected.find(handle);
                if (item == selected.end() || !seen.insert(handle).second) return false;
                dx_raster_output::Cursor cursor(body, view.binary, profile);
                dx_raster_output::Token token;
                std::vector<std::uint32_t> reactors;
                unsigned depth = 0, groups = 0;
                bool active = false, xdata = false;
                while (!cursor.done()) {
                    if (!cursor.next(token)) return false;
                    if (!depth && token.code == 1001) xdata = true;
                    if (xdata) {
                        if (token.code < 1000 || token.code > 1071) return false;
                        continue;
                    }
                    if (token.code == 102) {
                        if (!token.text.empty() && token.text.front() == '{') {
                            if (active || ++depth > 64u) return false;
                            if (depth == 1u && token.text == "{ACAD_REACTORS") {
                                if (++groups != 1u) return false;
                                active = true;
                            }
                        } else if (token.text == "}" && depth) {
                            if (active) active = false;
                            --depth;
                        } else return false;
                    } else if (active) {
                        std::uint32_t target = 0;
                        if (token.code != 330 || !dx_raster_output::integer(token.text, target, 16) ||
                            !target || target == DRW::NoHandle || reactors.size() >= item->second->reactors.size()) return false;
                        reactors.push_back(target);
                    }
                }
                return depth == 0u && groups == (item->second->reactors.empty() ? 0u : 1u) &&
                       reactors == item->second->reactors;
            }, profile) && seen.size() == selected.size();
    } catch (...) { return false; }
}

bool dxfRW::setDxfStagedOutputAuthentication(bool enabled) {
    if (!preflightDxfSetup() || m_wholeOperationActive || writer != nullptr)
        return failDxfWrite();
    m_dxfStagedOutputAuthentication = enabled;
    return true;
}

bool dxfRW::verifyDxfStagedOutputRange(
        std::streamoff offset, std::string_view bytes) {
    return m_dxfWriteAttemptActive && m_dxfStagedRangeVerifier
        && m_dxfStagedRangeVerifier(offset, bytes);
}

bool dxfRW::inspectDxfWriteSection(const DxfObjectsWriteInspector& inspector,
                                  std::string_view bytes) {
    if (!inspector) return true;
    const std::string codePage = writer->getCodePage();
    const auto profile = activeDxfSectionProfile(*writer);
    struct InspectionScope {
        bool& active;
        explicit InspectionScope(bool& value) : active(value) { active = true; }
        ~InspectionScope() { active = false; }
    } inspection(m_dxfWriteInspecting);
    return inspector({bytes, version, binFile, codePage, profile})
        && !m_writeError && !writer->hasWriteError();
}

bool dxfRW::inspectDxfRawMaterialRecords(
        const DxfObjectsWriteView& view,
        const std::vector<const DRW_RawDxfObject*>& expected) const noexcept {
    if (!writer || view.compatibilityProfile != activeDxfSectionProfile(*writer))
        return false;
    for (const auto* raw : expected)
        if (!raw || raw->name != "MATERIAL") return false;
    return inspectDxfRawObjectRecords(view, expected);
}

bool dxfRW::inspectDxfDefaultMaterialRecords(
        const DxfObjectsWriteView& view,
        const std::vector<const DRW_Material*>& expected) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer ||
        m_writeError || writer->hasWriteError() || view.version != version ||
        view.binary != binFile || (version != DRW::AC1024 && version != DRW::AC1027) ||
        expected.size() != 3u) return false;
    try {
        std::map<std::uint32_t, const DRW_Material*> selected;
        std::set<std::string> names;
        std::uint32_t parent = 0u;
        for (const auto* material : expected) {
            if (!material || !material->hasCompleteDwgSemanticFields() ||
                !material->hasDwgRawData() || material->dwgRawDataVersion() != version ||
                (material->m_name != "Global" && material->m_name != "ByLayer" &&
                 material->m_name != "ByBlock") || !names.insert(material->m_name).second ||
                !material->m_description.empty() || !material->appData.empty() ||
                !material->extData.empty() || material->xDictHandle ||
                material->hasDataStorageBinaryData() || !material->handle ||
                !material->parentHandle || material->handle == DRW::NoHandle ||
                material->parentHandle == DRW::NoHandle || material->reactorHandles.size() != 1u ||
                material->reactorHandles.front() != material->parentHandle ||
                !material->m_diffuseMapFileName.empty() || !material->m_specularMapFileName.empty() ||
                !material->m_reflectionMapFileName.empty() || !material->m_opacityMapFileName.empty() ||
                !material->m_bumpMapFileName.empty() || !material->m_refractionMapFileName.empty() ||
                !material->m_normalMapFileName.empty()) return false;
            if (parent && parent != material->parentHandle) return false;
            parent = material->parentHandle;
            const auto handle = remapHandle(material->handle);
            if (!handle || handle == DRW::NoHandle || !selected.emplace(handle, material).second)
                return false;
        }
        std::set<std::uint32_t> seen;
        const auto map = [this](std::uint32_t source, std::uint32_t& target) {
            target = source == 0u ? 0u : remapHandle(source);
            return source == 0u || (target != 0u && target != DRW::NoHandle);
        };
        const auto hex = [](std::uint32_t value) {
            auto text = DxfNumeric::formatHex(value);
            for (auto& character : text)
                if (character >= 'A' && character <= 'F')
                    character = static_cast<char>(character + ('a' - 'A'));
            return text;
        };
        bool wrongName = false;
        const bool inspected = dx_standard_output::inspectSelected(view,
            [&](std::string_view name, std::uint32_t handle) {
                if (!selected.count(handle)) return false;
                if (name != "MATERIAL") wrongName = true;
                return true;
            }, [&](const auto& shape, std::string_view body) {
                const auto found = selected.find(shape.handle);
                if (wrongName || found == selected.end() || !seen.insert(shape.handle).second)
                    return false;
                const auto& material = *found->second;
                dxfMaterial::BodyCollector collector(view.binary, view.version, view.codePage);
                auto& groups = collector.groups;
                groups.emplace_back(5, hex(material.handle));
                groups.emplace_back(102, UTF8STRING("{ACAD_REACTORS"));
                groups.emplace_back(330, hex(material.parentHandle));
                groups.emplace_back(102, UTF8STRING("}"));
                groups.emplace_back(330, hex(material.parentHandle));
                groups.emplace_back(100, UTF8STRING("AcDbMaterial"));
                if (!dxfMaterial::writeBody(collector, material, true) || collector.hasWriteError())
                    return false;
                return dx_standard_output::rawScalarTransportEqual(groups, body, view, map, true);
            });
        return inspected && !wrongName && seen.size() == selected.size();
    } catch (...) { return false; }
}

bool dxfRW::inspectDxfRootDictionaryEntry(
        const DxfObjectsWriteView& view, const std::string& name,
        std::uint32_t sourceTarget, int role) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer
        || m_writeError || writer->hasWriteError() || view.version != version
        || view.version < DRW::AC1014 || view.binary != binFile
        || view.compatibilityProfile != activeDxfSectionProfile(*writer)
        || name.empty() || name.size() > 1024u || !sourceTarget
        || (role != 350 && role != 360))
        return false;
    try {
        std::string expectedKey;
        const auto target = remapHandle(sourceTarget);
        if (!target || !dx_symbol_output::nameKey(name, expectedKey)) return false;
        dx_standard_output::Decoder decoder(view);
        if (!decoder.good()) return false;
        bool seenRoot = false, seenEntry = false;
        const bool inspected = dx_standard_output::inspectSelected(view,
            [](std::string_view, std::uint32_t handle) { return handle == 0xCu; },
            [&](const auto& shape, std::string_view body) {
                if (seenRoot || shape.kind != dx_standard_output::Family::Dictionary
                    || !shape.valid || shape.self != 1u || shape.owner != 1u
                    || shape.subclass != 1u || shape.depth != 0u || shape.pointNext != 0
                    || shape.entryPending || shape.hardOwner > 1u
                    || (view.version > DRW::AC1014 && shape.cloning != 1u)
                    || shape.handle != 0xCu) return false;
                seenRoot = true;
                return decoder.decodeRecord<DRW_Dictionary>(body, [&](const auto& root) {
                    if (root.handle != 0xCu || root.parentHandle != 0
                        || !root.hasCompleteDxfEntries()) return false;
                    std::set<std::string> keys;
                    for (const auto& entry : root.m_entries) {
                        std::string key;
                        if (!dx_symbol_output::nameKey(entry.m_name, key)
                            || !keys.insert(key).second) return false;
                        if (key != expectedKey) continue;
                        if (seenEntry || entry.m_name != name || entry.m_handle != target
                            || static_cast<int>(entry.m_dxfHandleCode) != role) return false;
                        seenEntry = true;
                    }
                    return seenEntry;
                });
            });
        return inspected && seenRoot && seenEntry;
    } catch (...) {
        return false;
    }
}

bool dxfRW::inspectDxfDictionaryOutput(
        const DxfObjectsWriteView& view, std::uint32_t handle,
        std::uint32_t owner, int hardOwner, int cloning,
        const std::vector<DxfDictionaryOutputExpectation>& entries) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer
        || m_writeError || writer->hasWriteError() || view.version != version
        || view.binary != binFile || view.compatibilityProfile != activeDxfSectionProfile(*writer))
        return false;
    try {
        const dx_standard_output::DictionaryOutputView expected{handle, owner, hardOwner, cloning, entries};
        return dx_standard_output::inspectDictionaries(view, &expected, 1u);
    } catch (...) {
        return false;
    }
}

namespace {
bool validLayoutOutputLinks(const std::vector<dxfRW::DxfLayoutOutputLinks>& links){
    if (links.empty() || links.size() > 128u) return false;
    std::set<std::string> names, blockNames;
    std::set<std::uint32_t> layouts, blocks;
    std::set<int> orders;
    for (const auto& link : links) {
        if (link.name.empty() || link.name.size() > 255u ||
            link.blockName.empty() || link.blockName.size() > 255u ||
            !std::all_of(link.name.begin(), link.name.end(), [](unsigned char c) { return c >= 32u && c < 127u; }) ||
            !std::all_of(link.blockName.begin(), link.blockName.end(), [](unsigned char c) { return c >= 32u && c < 127u; }) ||
            !link.layout || !link.blockRecord || link.layout == link.blockRecord ||
            link.tabOrder < 0 || link.tabOrder > 32767 ||
            !names.insert(dxfSymbolNameKey(link.name)).second ||
            !blockNames.insert(dxfSymbolNameKey(link.blockName)).second ||
            !layouts.insert(link.layout).second || !blocks.insert(link.blockRecord).second ||
            !orders.insert(link.tabOrder).second) return false;
    }
    for (const auto handle : layouts) if (blocks.count(handle)) return false;
    return true;
}
}

bool dxfRW::inspectDxfLayoutBlockRecords(
        const DxfObjectsWriteView& view,
        const std::vector<DxfLayoutOutputLinks>& expected) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer ||
        m_writeError || writer->hasWriteError() || view.version != version ||
        view.version < DRW::AC1015 || view.binary != binFile) return false;
    try {
        if (!validLayoutOutputLinks(expected)) return false;
        const auto profile = view.compatibilityProfile == DxfCompatibilityProfile::StandaloneSafe
            ? dx_raster_output::Profile::StandaloneSafe
            : view.compatibilityProfile == DxfCompatibilityProfile::LibreCadMasterLegacy
                ? dx_raster_output::Profile::LibreCadMasterLegacy : dx_raster_output::Profile::Invalid;
        if (!dx_raster_output::valid(profile)) return false;
        dx_standard_output::Decoder decoder(view);
        if (!decoder.good()) return false;
        std::set<std::uint32_t> seen;
        const bool valid = dx_raster_output::inspect(view.bytes, view.binary,
            [&](std::string_view name, std::uint32_t handle, std::string_view body) {
                if (name != "BLOCK_RECORD") return true;
                const auto found = std::find_if(expected.begin(), expected.end(),
                    [handle](const auto& link) { return link.blockRecord == handle; });
                if (found == expected.end()) {
                    // The expected set describes the complete authored layout graph.
                    // A further layout-bearing block would leave an unchecked edge.
                    return decoder.decodeBlockRecord(body, [&](const auto& record) {
                        return record.layoutHandle == 0u &&
                            std::none_of(expected.begin(), expected.end(), [&](const auto& link) {
                                return dxfSymbolNameKey(link.blockName) == dxfSymbolNameKey(record.name);
                            });
                    });
                }
                if (!seen.insert(handle).second) return false;
                dx_raster_output::Cursor cursor(body, view.binary, profile);
                dx_raster_output::Token token;
                unsigned depth = 0u, links = 0u;
                bool blockSubclass = false;
                while (!cursor.done()) {
                    if (!cursor.next(token)) return false;
                    if (token.code == 102) {
                        if (!token.text.empty() && token.text.front() == '{') {
                            if (++depth > 64u) return false;
                        } else if (token.text == "}" && depth) --depth;
                        else return false;
                    } else if (!depth && token.code == 100) {
                        blockSubclass = token.text == "AcDbBlockTableRecord";
                    } else if (!depth && token.code == 340) {
                        std::uint32_t value = 0u;
                        if (!blockSubclass || ++links != 1u ||
                            !dx_raster_output::integer(token.text, value, 16) || value != found->layout) return false;
                    }
                }
                return !depth && links == 1u && decoder.decodeBlockRecord(body, [&](const auto& record) {
                    return record.handle == found->blockRecord && record.parentHandle == 1u &&
                           record.name == found->blockName && record.layoutHandle == found->layout;
                });
            }, profile);
        return valid && seen.size() == expected.size();
    } catch (...) { return false; }
}

bool dxfRW::inspectDxfLayoutObjects(
        const DxfObjectsWriteView& view, std::uint32_t dictionary,
        const std::vector<DxfLayoutOutputLinks>& expected) const noexcept {
    if (expected.empty() || expected.size() > 128u)
        return false;
    try {
        DxfLayoutObjectProfile profile;
        profile.dictionary = dictionary;
        profile.owner = 0xCu;
        profile.hardOwner = 1;
        profile.cloning = 1;
        for (const auto& link : expected)
            profile.entries.push_back({link.name, link.layout, 360});
        return inspectDxfSourceLayoutObjects(view, profile, expected);
    } catch (...) { return false; }
}

bool dxfRW::inspectDxfSourceLayoutObjects(
        const DxfObjectsWriteView& view, const DxfLayoutObjectProfile& source,
        const std::vector<DxfLayoutOutputLinks>& expected) const noexcept {
    const std::uint32_t dictionary = source.dictionary;
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer ||
        m_writeError || writer->hasWriteError() || view.version != version ||
        view.version < DRW::AC1015 || view.binary != binFile || !dictionary
        || source.owner != 0xCu) return false;
    try {
        if (!validLayoutOutputLinks(expected) || remapHandle(dictionary) != dictionary
            || source.entries.size() != expected.size()) return false;
        for (const auto& link : expected) {
            if (link.layout == dictionary || link.blockRecord == dictionary) return false;
            if (std::count_if(source.entries.begin(), source.entries.end(),
                    [&link](const DxfDictionaryOutputExpectation& entry) {
                        return entry.name == link.name && entry.target == link.layout;
                    }) != 1) return false;
        }
        if (!inspectDxfRootDictionaryEntry(view, "ACAD_LAYOUT", dictionary, source.rootRole) ||
            !inspectDxfDictionaryOutput(view, dictionary, source.owner,
                                        source.hardOwner, source.cloning, source.entries)) return false;
        const auto profile = view.compatibilityProfile == DxfCompatibilityProfile::StandaloneSafe
            ? dx_raster_output::Profile::StandaloneSafe
            : view.compatibilityProfile == DxfCompatibilityProfile::LibreCadMasterLegacy
                ? dx_raster_output::Profile::LibreCadMasterLegacy : dx_raster_output::Profile::Invalid;
        if (!dx_raster_output::valid(profile)) return false;
        dx_standard_output::Decoder decoder(view);
        if (!decoder.good()) return false;
        std::set<std::uint32_t> seen;
        const bool valid = dx_raster_output::inspect(view.bytes, view.binary,
            [&](std::string_view name, std::uint32_t handle, std::string_view body) {
                if (name != "LAYOUT") return true;
                const auto found = std::find_if(expected.begin(), expected.end(),
                    [handle](const auto& link) { return link.layout == handle; });
                if (found == expected.end() || !seen.insert(handle).second) return false;
                dx_raster_output::Cursor cursor(body, view.binary, profile);
                dx_raster_output::Token token;
                unsigned owner = 0u, block = 0u, names = 0u, orders = 0u, subclasses = 0u, depth = 0u;
                bool layoutSubclass = false, plotSubclass = false;
                while (!cursor.done()) {
                    if (!cursor.next(token)) return false;
                    if (token.code == 102) {
                        if (!source.allowApplicationGroups) return false;
                        if (!token.text.empty() && token.text.front() == '{') {
                            if (++depth > 64u) return false;
                        } else if (token.text == "}" && depth) --depth;
                        else return false;
                        continue;
                    }
                    if (depth) continue;
                    if (token.code == 100) {
                        if (token.text == "AcDbPlotSettings" && subclasses++ == 0u) plotSubclass = true;
                        else if (token.text == "AcDbLayout" && subclasses++ == 1u) layoutSubclass = true;
                        else return false;
                    } else if (token.code == 330) {
                        std::uint32_t value = 0u;
                        if (!dx_raster_output::integer(token.text, value, 16)) return false;
                        if (!plotSubclass) { if (++owner != 1u || value != dictionary) return false; }
                        else if (layoutSubclass) { if (++block != 1u || value != found->blockRecord) return false; }
                        else return false;
                    } else if (layoutSubclass && token.code == 1) {
                        if (++names != 1u || token.text != found->name) return false;
                    } else if (layoutSubclass && token.code == 71) {
                        if (++orders != 1u || token.type != dx_raster_output::Kind::Integer ||
                            token.number != found->tabOrder) return false;
                    }
                }
                return depth == 0u && owner == 1u && block == 1u && names == 1u && orders == 1u && subclasses == 2u &&
                    decoder.decodeRecord<DRW_Layout>(body, [&](const auto& layout) {
                        return layout.handle == found->layout && layout.parentHandle == dictionary &&
                               layout.name == found->name && layout.tabOrder == found->tabOrder &&
                               layout.paperSpaceBlockRecordHandle.ref == found->blockRecord;
                    });
            }, profile);
        return valid && seen.size() == expected.size();
    } catch (...) { return false; }
}

bool dxfRW::inspectDxfRawObjectRecords(
        const DxfObjectsWriteView& view,
        const std::vector<const DRW_RawDxfObject*>& expected) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer
        || m_writeError || writer->hasWriteError()
        || view.version != version || view.binary != binFile
        || expected.empty() || expected.size() > 4096u)
        return false;
    try {
        std::map<std::uint32_t, const DRW_RawDxfObject*> selected;
        std::size_t groups = 0u;
        constexpr std::size_t maxGroups = 1024u * 1024u;
        for (const auto* raw : expected) {
            if (!raw || (raw->name != "MATERIAL" && raw->name != "DICTIONARY"
                         && raw->name != "ACDBDICTIONARYWDFLT" && raw->name != "ACDBPLACEHOLDER"
                         && raw->name != "IDBUFFER")
                || raw->m_version != view.version
                || raw->handle == 0u || raw->handle == DRW::NoHandle
                || raw->groups.empty() || raw->groups.size() > maxGroups - groups
                || (raw->hasRawValues && raw->rawValues.size() != raw->groups.size()))
                return false;
            groups += raw->groups.size();
            const auto handle = raw->name == "IDBUFFER" ? remapObjectHandle(raw->handle)
                                                         : remapHandle(raw->handle);
            if (handle == 0u || handle == DRW::NoHandle || !selected.emplace(handle, raw).second)
                return false;
        }
        std::set<std::uint32_t> seen;
        bool wrongName = false;
        const bool inspected = dx_standard_output::inspectSelected(view,
            [&](std::string_view name, std::uint32_t handle) {
                const auto found = selected.find(handle);
                if (found == selected.end()) return false;
                if (name != std::string_view(found->second->name)) wrongName = true;
                return true;
            }, [&](const auto& shape, std::string_view body) {
                const auto found = selected.find(shape.handle);
                if (wrongName || found == selected.end() || !seen.insert(shape.handle).second)
                    return false;
                const bool idBuffer = found->second->name == "IDBUFFER";
                // IDBUFFER's common owner and member handles may resolve to
                // emitted BLOCK_RECORD or entity identities, respectively.
                const auto map = [this, idBuffer](std::uint32_t source, std::uint32_t& target) {
                    target = source == 0u ? 0u : idBuffer ? remapObjectHandle(source) : remapHandle(source);
                    return source == 0u || (target != 0u && target != DRW::NoHandle);
                };
                return dx_standard_output::rawScalarTransportEqual(found->second->groups, body, view, map,
                                                                    found->second->name == "MATERIAL");
            });
        return inspected && !wrongName && seen.size() == selected.size();
    } catch (...) {
        return false;
    }
}

bool dxfRW::inspectDxfLayerMaterialReferences(
        const DxfTablesWriteView& view,
        const std::vector<DxfLayerMaterialReference>& expected) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer
        || m_writeError || writer->hasWriteError() || view.version != version
        || view.version < DRW::AC1021 || view.binary != binFile
        || view.compatibilityProfile != activeDxfSectionProfile(*writer)
        || expected.size() > 4096u)
        return false;
    try {
        std::map<std::string, std::size_t> names;
        std::map<std::uint32_t, std::size_t> handles;
        std::vector<std::uint32_t> targets(expected.size(), 0u);
        std::vector<bool> inspected(expected.size(), false);
        std::size_t nameBytes = 0u;
        constexpr std::size_t maxNameBytes = 1024u * 1024u;
        for (std::size_t i = 0; i < expected.size(); ++i) {
            const auto& row = expected[i];
            std::string key;
            if (row.name.empty() || row.name.size() > maxNameBytes - nameBytes
                || !dx_symbol_output::nameKey(row.name, key)
                || !names.emplace(std::move(key), i).second
                || row.sourceLayerHandle == 0u || row.sourceLayerHandle == DRW::NoHandle
                || (!row.present && row.sourceMaterialHandle != 0u))
                return false;
            nameBytes += row.name.size();
            const auto emitted = dxfWriteEmittedSourceTableHandle(row.sourceLayerHandle);
            const auto target = row.sourceMaterialHandle == 0u ? 0u : remapHandle(row.sourceMaterialHandle);
            if (emitted == 0u || emitted == DRW::NoHandle || !handles.emplace(emitted, i).second
                || (row.sourceMaterialHandle != 0u && (target == 0u || target == DRW::NoHandle)))
                return false;
            targets[i] = target;
        }
        std::string key;
        if (!dx_symbol_output::inspect(view, [&](const auto& row) {
                if (row.type != dx_symbol_output::Kind::Layer) return true;
                const auto& references = row.layerReferences;
                if (names.empty()) return references.material == 0u;
                if (!dx_symbol_output::nameKey(row.name, key)) return false;
                const auto byName = names.find(key);
                const auto byHandle = handles.find(row.handle);
                if (byName == names.end() && byHandle == handles.end())
                    return references.material == 0u;
                // Both identities must select the same exact staged row.
                if (byName == names.end() || byHandle == handles.end()
                    || byName->second != byHandle->second) return false;
                const auto index = byName->second;
                if (inspected[index] || row.name != expected[index].name
                    || !row.qualified || row.tableHandle != 0x2u || row.owner != 0x2u
                    || references.hasMaterial != expected[index].present
                    || references.material != targets[index]) return false;
                inspected[index] = true;
                return true;
            }, {}, dx_symbol_output::LayerReferenceFields::Material)) return false;
        return std::find(inspected.begin(), inspected.end(), false) == inspected.end();
    } catch (...) {
        return false;
    }
}

bool dxfRW::inspectDxfLayerPlotStyleReferences(
        const DxfTablesWriteView& view, std::uint32_t target) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer ||
        m_writeError || writer->hasWriteError() || view.version != version ||
        view.version <= DRW::AC1014 || view.binary != binFile ||
        view.compatibilityProfile != activeDxfSectionProfile(*writer) ||
        target == 0u || target == DRW::NoHandle)
        return false;
    try {
        return dx_symbol_output::inspectLayerReferences(view, true,
            [target](const dx_symbol_output::LayerReferences& row) {
                return row.hasPlotStyle && row.plotStyle == target;
            });
    } catch (...) {
        return false;
    }
}

std::size_t dxfRW::dxfWriteRecordHandleCount(
        std::uint32_t handle) const noexcept {
    return writer == nullptr ? 0u : writer->recordHandleCount(handle);
}

bool dxfRW::dxfWriteRecordHasIdentity(
        std::uint32_t handle, const std::string& recordName,
        const std::string& sectionName) const {
    return writer != nullptr
        && writer->recordHandleHasIdentity(handle, recordName, sectionName);
}

bool dxfRW::dxfWriteRecordHasOwner(
        std::uint32_t handle, std::uint32_t ownerHandle) const noexcept {
    return writer != nullptr
        && writer->recordHandleHasOwner(handle, ownerHandle);
}

std::size_t dxfRW::dxfWriteRecordHandleCount64(
        std::uint64_t handle) const noexcept {
    return m_dxfWriteAttemptActive && writer != nullptr && !m_writeError &&
        !writer->hasWriteError() && writer->recordInventoryEnabled()
        ? writer->recordHandleCount(handle) : 0u;
}

bool dxfRW::dxfWriteRecordHasIdentity64(
        std::uint64_t handle, const std::string& recordName,
        const std::string& sectionName) const {
    return dxfWriteRecordHandleCount64(handle) == 1u &&
        writer->recordHandleHasIdentity(handle, recordName, sectionName);
}

bool dxfRW::dxfWriteRecordHasOwner64(
        std::uint64_t handle, std::uint64_t ownerHandle) const noexcept {
    return dxfWriteRecordHandleCount64(handle) == 1u &&
        writer->recordHandleHasOwner(handle, ownerHandle);
}

std::uint32_t dxfRW::dxfWriteEmittedSourceTableHandle(std::uint32_t sourceHandle) const noexcept {
    if (!m_dxfWriteAttemptActive || writer == nullptr || m_writeError || writer->hasWriteError()
        || sourceHandle == 0u || sourceHandle == DRW::NoHandle
        || m_writingContext.ambiguousSourceHandles.count(sourceHandle) != 0u
        || m_writingContext.writtenSourceEntityHandles.count(sourceHandle) != 0u
        || m_writingContext.sourceHandleToWrittenObjectMap.count(sourceHandle) != 0u) return 0u;
    const auto found = m_writtenDxfSourceTableHandles.find(sourceHandle);
    if (found == m_writtenDxfSourceTableHandles.end()) return 0u;
    const auto inverse = m_writtenDxfTableSourceHandles.find(found->second);
    if (inverse == m_writtenDxfTableSourceHandles.end() || inverse->second != sourceHandle) return 0u;
    bool bound = false;
    for (const auto* aliases : {&m_writingContext.sourceHandleToWrittenTableMap,
                               &m_writingContext.sourceHandleToMintedMap}) {
        const auto current = aliases->find(sourceHandle);
        if (current == aliases->end()) continue;
        if (current->second != found->second) return 0u;
        bound = true;
    }
    return bound ? found->second : 0u;
}

std::uint32_t dxfRW::dxfWriteSourceLinetypeTargetHandle(std::uint32_t sourceHandle) const noexcept {
    if (!m_dxfWriteAttemptActive || writer == nullptr || m_writeError || writer->hasWriteError()
        || sourceHandle == 0u || sourceHandle == DRW::NoHandle
        || m_writingContext.ambiguousSourceHandles.count(sourceHandle) != 0u
        || m_writingContext.writtenSourceEntityHandles.count(sourceHandle) != 0u
        || m_writingContext.sourceHandleToWrittenTableMap.count(sourceHandle) != 0u
        || m_writingContext.sourceHandleToWrittenObjectMap.count(sourceHandle) != 0u) return 0u;
    const auto found = m_sourceLinetypeTargetsByHandle.find(sourceHandle);
    if (found == m_sourceLinetypeTargetsByHandle.end() || found->second.name.empty()
        || found->second.emittedHandle == 0u) return 0u;
    const auto& target = found->second;
    const std::uint32_t canonical = target.name == "BYBLOCK" ? 0x14u
        : target.name == "BYLAYER" ? 0x15u : target.name == "CONTINUOUS" ? 0x16u : 0u;
    const auto minted = m_writingContext.sourceHandleToMintedMap.find(sourceHandle);
    if ((canonical != 0u && target.emittedHandle != canonical)
        || (canonical == 0u && (isDxfFixedOutputHandle(target.emittedHandle)
            || minted == m_writingContext.sourceHandleToMintedMap.end()))
        || (minted != m_writingContext.sourceHandleToMintedMap.end()
            && minted->second != target.emittedHandle)) return 0u;
    return target.emittedHandle;
}

bool dxfRW::dxfWriteSourceTableHasIdentity(std::uint32_t sourceHandle,
        std::uint32_t emittedHandle, const std::string& recordName,
        std::uint32_t expectedOwnerHandle) const {
    return m_dxfWriteFinalizing && emittedHandle != 0u && emittedHandle != DRW::NoHandle
        && dxfWriteEmittedSourceTableHandle(sourceHandle) == emittedHandle
        && writer->recordHandleCount(emittedHandle) == 1u
        && writer->recordHandleHasIdentity(emittedHandle, recordName, "TABLES")
        && (expectedOwnerHandle == DRW::NoHandle
            || writer->recordHandleHasOwner(emittedHandle, expectedOwnerHandle));
}

bool dxfRW::bindDxfWriteSourceTableHandle(std::uint32_t sourceHandle,
        std::uint32_t emittedHandle, bool allowLayerZeroEntityAlias) {
    if (!preflightDxfWrite() || sourceHandle == 0u || sourceHandle == DRW::NoHandle
        || emittedHandle == 0u || emittedHandle == DRW::NoHandle
        || m_writingContext.ambiguousSourceHandles.count(sourceHandle) != 0u
        || m_writingContext.writtenSourceEntityHandles.count(sourceHandle) != 0u
        || m_writingContext.sourceHandleToWrittenObjectMap.count(sourceHandle) != 0u
        || m_plannedDxfGroupSourceHandles.count(sourceHandle) != 0u
        || m_writtenDxfSourceTableHandles.count(sourceHandle) != 0u
        || m_writtenDxfTableSourceHandles.count(emittedHandle) != 0u) return failDxfWrite();
    const auto remap = m_handleRemap.find(sourceHandle);
    const auto table = m_writingContext.sourceHandleToWrittenTableMap.find(sourceHandle);
    const auto entity = m_writingContext.sourceHandleToMintedMap.find(sourceHandle);
    if ((remap != m_handleRemap.end() && remap->second != emittedHandle)
        || (table != m_writingContext.sourceHandleToWrittenTableMap.end() && table->second != emittedHandle)
        || (entity != m_writingContext.sourceHandleToMintedMap.end()
            && (!allowLayerZeroEntityAlias || emittedHandle != 0x10u || entity->second != emittedHandle)))
        return failDxfWrite();
    const bool addAlias = table == m_writingContext.sourceHandleToWrittenTableMap.end()
        && entity == m_writingContext.sourceHandleToMintedMap.end();
    const auto checkpoint = m_dxfWriteMutations.size();
    bool aliasAdded = false, forwardAdded = false, inverseAdded = false;
    const auto undo = [&]() {
        if (inverseAdded) m_writtenDxfTableSourceHandles.erase(emittedHandle);
        if (forwardAdded) m_writtenDxfSourceTableHandles.erase(sourceHandle);
        if (aliasAdded) m_writingContext.sourceHandleToWrittenTableMap.erase(sourceHandle);
        m_dxfWriteMutations.resize(checkpoint);
    };
    try {
        if (m_recordStateScopeDepth != 0u) {
            if (addAlias) m_dxfWriteMutations.push_back({
                DxfWriteMutationKind::SourceTableRecordInsert, {}, sourceHandle, 0u, false});
            m_dxfWriteMutations.push_back({DxfWriteMutationKind::SourceTableIdentityInsert,
                {}, sourceHandle, emittedHandle, false});
        }
        if (addAlias) aliasAdded = m_writingContext.sourceHandleToWrittenTableMap.emplace(sourceHandle, emittedHandle).second;
        forwardAdded = m_writtenDxfSourceTableHandles.emplace(sourceHandle, emittedHandle).second;
        inverseAdded = m_writtenDxfTableSourceHandles.emplace(emittedHandle, sourceHandle).second;
        if ((addAlias && !aliasAdded) || !forwardAdded || !inverseAdded) {
            undo(); return failDxfWrite();
        }
    } catch (...) { undo(); return failDxfWrite(); }
    return true;
}

bool dxfRW::dxfWriteSourceEntityHasIdentity(
        std::uint32_t sourceHandle, std::uint32_t emittedHandle,
        const std::string& recordName, const std::string& sectionName) const {
    return dxfWriteSourceEntityHasIdentity(
        sourceHandle, emittedHandle, recordName, sectionName, DRW::NoHandle);
}

bool dxfRW::dxfWriteSourceEntityHasIdentity(
        std::uint32_t sourceHandle, std::uint32_t emittedHandle,
        const std::string& recordName, const std::string& sectionName,
        std::uint32_t expectedOwnerHandle) const {
    if (!m_dxfWriteFinalizing || writer == nullptr
        || sourceHandle == 0 || emittedHandle == 0
        || m_writingContext.writtenSourceEntityHandles.count(sourceHandle) != 1
        || m_writingContext.ambiguousSourceHandles.count(sourceHandle) != 0)
        return false;
    const auto binding = m_writingContext.sourceHandleToMintedMap.find(
        sourceHandle);
    const bool hasIdentity = binding != m_writingContext.sourceHandleToMintedMap.end()
        && binding->second == emittedHandle
        && writer->recordHandleCount(emittedHandle) == 1u
        && writer->recordHandleHasIdentity(
            emittedHandle, recordName, sectionName);
    return hasIdentity
        && (expectedOwnerHandle == DRW::NoHandle
            || writer->recordHandleHasOwner(
                emittedHandle, expectedOwnerHandle));
}

bool dxfRW::dxfWriteSourceObjectHasIdentity(
        std::uint32_t sourceHandle, std::uint32_t emittedHandle,
        const std::string& recordName, const std::string& sectionName) const {
    return dxfWriteSourceObjectHasIdentity(
        sourceHandle, emittedHandle, recordName, sectionName, DRW::NoHandle);
}

bool dxfRW::dxfWriteSourceObjectHasIdentity(
        std::uint32_t sourceHandle, std::uint32_t emittedHandle,
        const std::string& recordName, const std::string& sectionName,
        std::uint32_t expectedOwnerHandle) const {
    if (!m_dxfWriteFinalizing || writer == nullptr
        || sourceHandle == 0 || sourceHandle == DRW::NoHandle
        || emittedHandle == 0 || emittedHandle == DRW::NoHandle
        || m_writingContext.ambiguousSourceHandles.count(sourceHandle) != 0
        || m_writingContext.writtenSourceEntityHandles.count(sourceHandle) != 0
        || m_writingContext.sourceHandleToMintedMap.count(sourceHandle) != 0)
        return false;
    const auto binding =
        m_writingContext.sourceHandleToWrittenObjectMap.find(sourceHandle);
    const bool hasIdentity =
        binding != m_writingContext.sourceHandleToWrittenObjectMap.end()
        && binding->second == emittedHandle
        && writer->recordHandleCount(emittedHandle) == 1u
        && writer->recordHandleHasIdentity(
            emittedHandle, recordName, sectionName);
    return hasIdentity
        && (expectedOwnerHandle == DRW::NoHandle
            || writer->recordHandleHasOwner(
                emittedHandle, expectedOwnerHandle));
}

bool dxfRW::bindDxfWriteSourceObjectHandle(
        std::uint32_t sourceHandle, std::uint32_t emittedHandle) {
    if (!preflightDxfWrite() || sourceHandle == 0
        || sourceHandle == DRW::NoHandle || emittedHandle == 0
        || emittedHandle == DRW::NoHandle
        || m_writingContext.ambiguousSourceHandles.count(sourceHandle) != 0
        || m_writingContext.writtenSourceEntityHandles.count(sourceHandle) != 0
        || m_writingContext.sourceHandleToWrittenTableMap.count(sourceHandle) != 0
        || m_writingContext.sourceHandleToMintedMap.count(sourceHandle) != 0
        || m_writingContext.sourceHandleToWrittenObjectMap.count(sourceHandle) != 0)
        return failDxfWrite();

    const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
    try {
        if (m_recordStateScopeDepth != 0) {
            m_dxfWriteMutations.push_back({
                DxfWriteMutationKind::SourceObjectIdentityInsert, {},
                sourceHandle, 0, false});
        }
        const auto inserted =
            m_writingContext.sourceHandleToWrittenObjectMap.emplace(
                sourceHandle, emittedHandle);
        if (!inserted.second) {
            m_dxfWriteMutations.resize(mutationCheckpoint);
            return failDxfWrite();
        }
    } catch (...) {
        m_dxfWriteMutations.resize(mutationCheckpoint);
        return failDxfWrite();
    }
    return true;
}

bool dxfRW::promoteMintedDxfWriteObjectIdentity(
        std::uint32_t sourceHandle, std::uint32_t emittedHandle) {
    const auto minted =
        m_writingContext.sourceHandleToMintedMap.find(sourceHandle);
    if (minted == m_writingContext.sourceHandleToMintedMap.end())
        return true;
    if (sourceHandle == 0u || sourceHandle == DRW::NoHandle
        || emittedHandle == 0u || emittedHandle == DRW::NoHandle
        || minted->second != emittedHandle || m_recordStateScopeDepth == 0u)
        return failDxfWrite();

    try {
        m_dxfWriteMutations.push_back({
            DxfWriteMutationKind::SourceHandleErase, {}, sourceHandle,
            minted->second, true});
    } catch (...) {
        return failDxfWrite();
    }
    m_writingContext.sourceHandleToMintedMap.erase(minted);
    return true;
}

bool dxfRW::enableDxfEntitiesDeliveryLedger(std::size_t scopes,std::size_t records,std::size_t groups,
        std::size_t dispatches,std::size_t events,std::size_t bytes,std::size_t work) noexcept {
    if(m_wholeOperationActive)return false;
    auto& s=m_dxfEntitiesDelivery;
    s.maxScopes=scopes;s.maxRecords=records;s.maxGroups=groups;s.maxDispatches=dispatches;s.maxEvents=events;
    s.maxBytes=bytes;s.maxWork=work;s.state={};s.state.enabled=true;s.scopes.clear();
    s.sourcePublication=nullptr;s.manifestPublication=nullptr;s.activeTicket.reset();return true;
}

void dxfRW::beginDxfEntitiesDelivery() noexcept {
    auto& s=m_dxfEntitiesDelivery;const bool enabled=s.state.enabled;s.state={};s.state.enabled=enabled;s.scopes.clear();
    s.sourcePublication=nullptr;s.manifestPublication=nullptr;s.activeTicket.reset();if(!enabled)return;
    if(s.sequence==(std::numeric_limits<std::uint64_t>::max)()){s.state.failed=true;return;}s.state.generation=++s.sequence;
}

std::size_t dxfRW::captureDxfEntitiesSource(const DRW_DxfEntitiesSource& source) noexcept {
    auto& s=m_dxfEntitiesDelivery;auto& state=s.state;constexpr auto none=(std::numeric_limits<std::size_t>::max)();
    const auto fail=[&]() noexcept {state.failed=true;return none;};
    if(!state.enabled||state.failed||!state.generation||source.status!=DRW_DxfEntitiesSource::Status::Complete
        ||source.version!=DRW::AC1018||!source.scopeId||state.scopes>=s.maxScopes||state.records>s.maxRecords
        ||source.records.size()>s.maxRecords-state.records)return fail();
    std::size_t bytes=sizeof(DxfEntitiesDeliveryLedger::Scope)+sizeof(DxfEntitiesDeliveryTicket)+32u*sizeof(void*),work=0u,groups=0u;
    const auto add=[&](std::size_t& x,std::size_t n,std::size_t limit) noexcept {if(x>limit||n>limit-x)return false;x+=n;return true;};
    const auto slots=[&](std::size_t& x,std::size_t n,std::size_t size,std::size_t limit) noexcept {
        return (!size||n<=limit/size)&&add(x,n*size,limit);};
    if(state.bytes>s.maxBytes||bytes>s.maxBytes-state.bytes||state.work>s.maxWork
        ||!slots(work,source.records.size(),128u,s.maxWork-state.work)
        // Post-read source and manifest authentication each find the owner
        // without dereferencing a caller-supplied (possibly aliased) pointer.
        // Precharge the worst-case two scope scans before storing the scope.
        ||!slots(work,s.maxScopes,128u,s.maxWork-state.work)
        ||!slots(bytes,source.records.size(),sizeof(DRW_DxfPhysicalEntitySource)+8u*sizeof(void*),s.maxBytes-state.bytes))return fail();
    for(const auto& row:source.records){
        if(row.groups.size()!=row.rawValues.size()||row.groups.size()!=row.spans.size()
            ||state.groups>s.maxGroups||groups>s.maxGroups-state.groups||row.groups.size()>s.maxGroups-state.groups-groups
            ||!add(groups,row.groups.size(),s.maxGroups-state.groups)
            ||!slots(work,row.groups.size(),128u,s.maxWork-state.work)
            ||!slots(bytes,row.groups.size(),sizeof(DRW_Variant)+sizeof(UTF8STRING)+sizeof(DRW_DxfPhysicalRecordSpan)+8u*sizeof(void*),s.maxBytes-state.bytes)
            ||!add(bytes,row.name.size(),s.maxBytes-state.bytes)||!add(bytes,1u,s.maxBytes-state.bytes))return fail();
        for(std::size_t i=0u;i<row.groups.size();++i){std::size_t payload=0u;
            if(!dxfEntitiesAuth::VariantAccess::canonical(row.groups[i])
                ||!row.groups[i].estimateRetainedPayloadBytes(s.maxBytes,payload)
                ||!add(bytes,payload,s.maxBytes-state.bytes)||!add(bytes,row.rawValues[i].size(),s.maxBytes-state.bytes)
                ||!add(bytes,1u,s.maxBytes-state.bytes))return fail();
        }
    }
    if(groups!=source.groups||bytes>(s.maxWork-state.work-work)/2u)return fail();
    work+=2u*bytes;
    try {
        DxfEntitiesDeliveryLedger::Scope scope;scope.source=source;
        const auto index=s.scopes.size();scope.ticket=DxfEntitiesDeliveryTicketPtr(new DxfEntitiesDeliveryTicket(state.generation,index));
        s.scopes.push_back(std::move(scope));++state.scopes;state.records+=source.records.size();state.groups+=groups;
        state.bytes+=bytes;state.work+=work;return index;
    }catch(...){return fail();}
}

void dxfRW::captureDxfEntitiesManifest(std::size_t index,const DRW_DxfEntitiesDeliverySource& value) noexcept {
    auto& s=m_dxfEntitiesDelivery;auto& state=s.state;const auto fail=[&]() noexcept {state.failed=true;};
    if(!state.enabled||state.failed||index>=s.scopes.size()||s.scopes[index].delivered
        ||value.status!=DRW_DxfEntitiesDeliverySource::Status::Complete
        ||value.scopeId!=s.scopes[index].source.scopeId||value.version!=s.scopes[index].source.version
        ||value.binary!=s.scopes[index].source.binary||!dxfEntitiesAuth::span(value.beginMarker,s.scopes[index].source.beginMarker)
        ||!dxfEntitiesAuth::span(value.endMarker,s.scopes[index].source.endMarker)
        ||state.dispatches>s.maxDispatches||value.dispatches.size()>s.maxDispatches-state.dispatches
        ||state.events>s.maxEvents||value.events.size()>s.maxEvents-state.events) {fail();return;}
    std::size_t bytes=sizeof(value)+8u*sizeof(void*),work=0u;
    const auto add=[&](std::size_t& x,std::size_t n,std::size_t limit) noexcept {if(x>limit||n>limit-x)return false;x+=n;return true;};
    const auto slots=[&](std::size_t& x,std::size_t n,std::size_t size,std::size_t limit) noexcept {
        return (!size||n<=limit/size)&&add(x,n*size,limit);};
    if(state.bytes>s.maxBytes||bytes>s.maxBytes-state.bytes||state.work>s.maxWork
        ||!slots(bytes,value.dispatches.size(),sizeof(DRW_DxfEntitiesDispatch)+4u*sizeof(void*),s.maxBytes-state.bytes)
        ||!slots(bytes,value.events.size(),sizeof(DRW_DxfEntitiesDeliveryEvent)+4u*sizeof(void*),s.maxBytes-state.bytes)
        ||!slots(work,value.dispatches.size(),64u,s.maxWork-state.work)||!slots(work,value.events.size(),64u,s.maxWork-state.work)
        ||bytes>(s.maxWork-state.work-work)/2u) {fail();return;}work+=2u*bytes;
    try {DRW_DxfEntitiesDeliverySource copy=value;s.scopes[index].delivery=std::move(copy);s.scopes[index].delivered=true;
        ++state.deliveryScopes;state.dispatches+=value.dispatches.size();state.events+=value.events.size();state.bytes+=bytes;state.work+=work;
    }catch(...){fail();}
}

dxfRW::DxfEntitiesDeliveryState dxfRW::dxfEntitiesDeliveryState() const noexcept {
    if(m_wholeOperationActive){DxfEntitiesDeliveryState pending;pending.enabled=m_dxfEntitiesDelivery.state.enabled;return pending;}
    return m_dxfEntitiesDelivery.state;
}

dxfRW::DxfEntitiesDeliveryTicketPtr dxfRW::dxfEntitiesSourceTicket(const DRW_DxfEntitiesSource& source) const noexcept {
    const auto& s=m_dxfEntitiesDelivery;
    return m_wholeOperationActive&&m_readTextObservationsActive&&s.sourcePublication==&source&&!s.state.failed?s.activeTicket:DxfEntitiesDeliveryTicketPtr{};
}

dxfRW::DxfEntitiesDeliveryTicketPtr dxfRW::dxfEntitiesManifestTicket(const DRW_DxfEntitiesDeliverySource& source) const noexcept {
    const auto& s=m_dxfEntitiesDelivery;
    return m_wholeOperationActive&&m_readTextObservationsActive&&s.manifestPublication==&source&&!s.state.failed?s.activeTicket:DxfEntitiesDeliveryTicketPtr{};
}

bool dxfRW::dxfEntitiesSourceMatches(const DRW_DxfEntitiesSource& value,const DxfEntitiesDeliveryTicketPtr& ticket) const noexcept {
    const auto& s=m_dxfEntitiesDelivery;const auto& state=s.state;
    if(m_wholeOperationActive||!state.enabled||state.failed||!state.complete||!ticket)return false;
    for(std::size_t i=0u;i<s.scopes.size();++i) {
        const auto& scope=s.scopes[i];
        if(scope.ticket.get()!=ticket.get()||ticket.owner_before(scope.ticket)||scope.ticket.owner_before(ticket))continue;
        return ticket->m_generation==state.generation&&ticket->m_index==i&&dxfEntitiesAuth::physical(scope.source,value);
    }
    return false;
}

bool dxfRW::dxfEntitiesManifestMatches(const DRW_DxfEntitiesDeliverySource& value,const DxfEntitiesDeliveryTicketPtr& ticket) const noexcept {
    const auto& s=m_dxfEntitiesDelivery;const auto& state=s.state;
    if(m_wholeOperationActive||!state.enabled||state.failed||!state.complete||!ticket)return false;
    for(std::size_t i=0u;i<s.scopes.size();++i) {
        const auto& scope=s.scopes[i];
        if(scope.ticket.get()!=ticket.get()||ticket.owner_before(scope.ticket)||scope.ticket.owner_before(ticket))continue;
        return scope.delivered&&ticket->m_generation==state.generation&&ticket->m_index==i&&dxfEntitiesAuth::manifest(scope.delivery,value);
    }
    return false;
}

bool dxfRW::enableDxfIdentityDeliveryLedger(std::size_t sections,std::size_t records,
        std::size_t candidates,std::size_t bytes,std::size_t work) noexcept {
    if(m_wholeOperationActive)return false;
    auto& s=m_dxfIdentityDelivery;s.maxSections=sections;s.maxRecords=records;s.maxCandidates=candidates;
    s.maxBytes=bytes;s.maxWork=work;s.state={};s.state.enabled=true;s.source={};s.ticket.reset();return true;
}

void dxfRW::beginDxfIdentityDelivery() noexcept {
    auto& s=m_dxfIdentityDelivery;const bool enabled=s.state.enabled;s.state={};s.state.enabled=enabled;s.source={};s.ticket.reset();
    if(!enabled)return;
    if(s.sequence==(std::numeric_limits<std::uint64_t>::max)()){s.state.failed=true;return;}
    s.state.generation=++s.sequence;
}

void dxfRW::captureDxfIdentityDelivery(const DRW_DxfIdentitySource& value) noexcept {
    auto& s=m_dxfIdentityDelivery;auto& state=s.state;
    if(!state.enabled)return;
    const auto fail=[&]() noexcept {state.failed=true;state.captured=false;s.source={};s.ticket.reset();};
    if(state.failed||state.captured||!state.generation||value.status!=DRW_DxfIdentitySource::Status::Complete
        ||value.sections.size()>s.maxSections||value.records.size()>s.maxRecords||value.candidates.size()>s.maxCandidates) {fail();return;}
    std::size_t scan=0u;
    const auto scanAdd=[&](std::size_t n) noexcept {if(scan>s.maxWork||n>s.maxWork-scan)return false;scan+=n;return true;};
    if(!scanAdd(value.sections.size())||!scanAdd(value.records.size())||!scanAdd(value.candidates.size())){fail();return;}
    std::size_t bytes=sizeof(DRW_DxfIdentitySource)+sizeof(DxfIdentityDeliveryTicket)+24u*sizeof(void*);
    const auto charge=[&](std::size_t n) noexcept {if(bytes>s.maxBytes||n>s.maxBytes-bytes)return false;bytes+=n;return true;};
    const auto slots=[&](std::size_t n,std::size_t size) noexcept {
        if(size&&n>s.maxBytes/size)return false;
        return charge(n*size);
    };
    const auto text=[&](const std::string& v) noexcept {return charge(v.size())&&charge(1u);};
    if(!slots(value.sections.size(),sizeof(DRW_DxfIdentitySource::SectionSource)+4u*sizeof(void*))
        ||!slots(value.records.size(),sizeof(DRW_DxfIdentitySource::Record)+4u*sizeof(void*))
        ||!slots(value.candidates.size(),sizeof(DRW_DxfIdentitySource::Candidate)+4u*sizeof(void*))) {fail();return;}
    for(const auto& x:value.sections)if(!text(x.name)){fail();return;}
    for(const auto& x:value.records)if(!text(x.name)||!text(x.tableName)){fail();return;}
    for(const auto& x:value.candidates)if(!text(x.lexeme)||!text(x.rawValue)){fail();return;}
    // Sizing scan is precharged above; copy and a bounded exact comparison are
    // charged here before any producer-controlled allocation or full scan.
    if(bytes>(s.maxWork-scan)/2u){fail();return;}
    std::size_t work=scan+2u*bytes;
    if(value.sections.size()>s.maxWork-work){fail();return;}work+=value.sections.size();
    if(value.records.size()>s.maxWork-work){fail();return;}work+=value.records.size();
    if(value.candidates.size()>s.maxWork-work){fail();return;}work+=value.candidates.size();
    try {
        DRW_DxfIdentitySource frozen=value;
        DxfIdentityDeliveryTicketPtr ticket(new DxfIdentityDeliveryTicket(state.generation));
        s.source=std::move(frozen);s.ticket=std::move(ticket);
        state.sections=value.sections.size();state.records=value.records.size();state.candidates=value.candidates.size();
        state.bytes=bytes;state.work=work;state.captured=true;
    }catch(...){fail();}
}

dxfRW::DxfIdentityDeliveryState dxfRW::dxfIdentityDeliveryState() const noexcept {
    if(m_wholeOperationActive) {DxfIdentityDeliveryState pending;pending.enabled=m_dxfIdentityDelivery.state.enabled;return pending;}
    return m_dxfIdentityDelivery.state;
}

dxfRW::DxfIdentityDeliveryTicketPtr dxfRW::dxfIdentityDeliveryTicket(const DRW_DxfIdentitySource& value) const noexcept {
    const auto& ledger=m_dxfIdentityDelivery;
    if(!m_wholeOperationActive||!m_readTextObservationsActive||!reader||reader->m_identityPublication!=&value
        ||!ledger.state.enabled||ledger.state.failed||!ledger.state.captured)return {};
    return ledger.ticket;
}

bool dxfRW::dxfIdentityDeliveryMatches(const DRW_DxfIdentitySource& value,const DxfIdentityDeliveryTicketPtr& ticket) const noexcept {
    const auto& ledger=m_dxfIdentityDelivery;const auto& state=ledger.state;
    if(m_wholeOperationActive||!state.enabled||state.failed||!state.complete||!state.captured
        ||!ticket||!ledger.ticket||ticket.get()!=ledger.ticket.get()
        ||ticket.owner_before(ledger.ticket)||ledger.ticket.owner_before(ticket)||ticket->m_generation!=state.generation)return false;
    const auto& original=ledger.source;
    const auto span=[](const DRW_DxfPhysicalRecordSpan& a,const DRW_DxfPhysicalRecordSpan& b) noexcept {
        return std::tie(a.ordinal,a.beginOffset,a.endOffset,a.ignoredComment)
            ==std::tie(b.ordinal,b.beginOffset,b.endOffset,b.ignoredComment);
    };
    if(std::tie(original.status,original.version,original.binary,original.bytes,original.work,original.scalars,original.ignoredComments,original.unmatchedAdmissions)
        !=std::tie(value.status,value.version,value.binary,value.bytes,value.work,value.scalars,value.ignoredComments,value.unmatchedAdmissions)
        ||original.sections.size()!=value.sections.size()||original.records.size()!=value.records.size()
        ||original.candidates.size()!=value.candidates.size()||!span(original.eofMarker,value.eofMarker))return false;
    for(std::size_t i=0u;i<original.sections.size();++i){const auto& a=original.sections[i];const auto& b=value.sections[i];
        if(a.kind!=b.kind||a.name!=b.name||!span(a.marker,b.marker)||!span(a.endMarker,b.endMarker))return false;}
    for(std::size_t i=0u;i<original.records.size();++i){const auto& a=original.records[i];const auto& b=value.records[i];
        if(std::tie(a.kind,a.name,a.tableName,a.section,a.table,a.firstCandidate,a.candidates)
            !=std::tie(b.kind,b.name,b.tableName,b.section,b.table,b.firstCandidate,b.candidates)
            ||!span(a.marker,b.marker)||!span(a.endMarker,b.endMarker))return false;}
    for(std::size_t i=0u;i<original.candidates.size();++i){const auto& a=original.candidates[i];const auto& b=value.candidates[i];
        if(std::tie(a.record,a.section,a.code,a.scope,a.admission,a.repeatedAdmissions,a.lexeme,a.rawValue)
            !=std::tie(b.record,b.section,b.code,b.scope,b.admission,b.repeatedAdmissions,b.lexeme,b.rawValue)||!span(a.span,b.span))return false;}
    return true;
}

bool dxfRW::enableDxfAcdsSourceLedger(std::size_t records, std::size_t groups,
                                        std::size_t bytes, std::size_t work) noexcept {
    if (m_wholeOperationActive) return false;
    m_dxfAcdsSourceLedger.enabled = true;
    m_dxfAcdsSourceLedger.recordsLimit = records; m_dxfAcdsSourceLedger.groupsLimit = groups;
    m_dxfAcdsSourceLedger.bytesLimit = bytes; m_dxfAcdsSourceLedger.workLimit = work;
    resetDxfAcdsSourceLedger(); return true;
}

void dxfRW::resetDxfAcdsSourceLedger() noexcept {
    auto& s = m_dxfAcdsSourceLedger;
    s.failed = false; s.complete = false; s.groups = s.bytes = s.work = 0u;
    s.sections.clear(); m_dxfAcdsActiveSource = nullptr;
}

bool dxfRW::captureDxfAcdsSection(const DRW_RawDxfSection& section) noexcept {
    auto& s = m_dxfAcdsSourceLedger;
    if (!s.enabled) return true;
    if (s.failed || s.sections.size() >= s.recordsLimit || s.groups > s.groupsLimit
        || section.m_groups.size() > s.groupsLimit - s.groups) { s.failed = true; return false; }
    // Bound the sizing traversal itself before examining any payload. Copy and
    // later equality work are separately charged after the sizes are known.
    if (s.work > s.workLimit || section.m_groups.size() > s.workLimit - s.work
        || section.m_rawValues.size() > s.workLimit - s.work - section.m_groups.size()) {
        s.failed = true; return false;
    }
    const std::size_t scanWork = section.m_groups.size() + section.m_rawValues.size();
    std::size_t bytes = 2u * sizeof(DRW_RawDxfSection) + 8u * sizeof(void*);
    const auto charge = [&bytes,&s](std::size_t n) noexcept {
        if (bytes > s.bytesLimit || n > s.bytesLimit - bytes) return false;
        bytes += n; return true;
    };
    if (!charge(section.m_name.size())
        || section.m_groups.size() > s.bytesLimit / sizeof(DRW_Variant)
        || !charge(section.m_groups.size() * sizeof(DRW_Variant))
        || section.m_rawValues.size() > s.bytesLimit / sizeof(UTF8STRING)
        || !charge(section.m_rawValues.size() * sizeof(UTF8STRING))) { s.failed = true; return false; }
    for (const auto& group : section.m_groups) {
        std::size_t payload = 0u;
        if (!group.estimateRetainedPayloadBytes(s.bytesLimit,payload) || !charge(payload)) {
            s.failed = true; return false;
        }
    }
    for (const auto& value : section.m_rawValues)
        if (!charge(value.size())) { s.failed = true; return false; }
    const std::size_t availableWork = s.workLimit - s.work - scanWork;
    if (s.bytes > s.bytesLimit || bytes > s.bytesLimit - s.bytes
        || bytes > availableWork / 2u
        || section.m_groups.size() > availableWork - 2u * bytes) {
        s.failed = true; return false;
    }
    try {
        s.sections.push_back(section); s.groups += section.m_groups.size();
        s.bytes += bytes; s.work += scanWork + 2u * bytes + section.m_groups.size(); return true;
    } catch (...) { s.failed = true; return false; }
}

bool dxfRW::read(DRW_Interface *interface_, bool ext){
    WholeOperationScope operation(*this);
    if (!operation.admitted())
        return false;
    resetDxfAcdsSourceLedger();
    beginDxfIdentityDelivery();
    beginDxfEntitiesDelivery();
    beginOperationDiagnostic(DRW::OperationKind::Read);
    m_textReadObservations = {};
    m_textReadObservations.codePagePolicy = m_dxfCodePagePolicy;
    drw_assert(fileName.empty() == false);
    version = DRW::UNKNOWNV;
    m_sourceVersion = DRW::UNKNOWNV;
    error = DRW::BAD_NONE;
    nextentity.clear();
    m_hasPendingEntityBoundary = false;
    m_readingBlockEntities = false;
    m_readingContext.lineTypeNameMap.clear();
    m_readingContext.blockRecordMap.clear();
    m_readRawHandles.clear();
    applyExt = ext;
    std::ifstream filestr;
    if (nullptr == interface_) {
        return setError(DRW::BAD_UNKNOWN);
    }
    beginDxfReadRetainedBudget();
    // A dxfRW instance is reusable.  Do not carry header variables/comments
    // from a previous document into this read session.
    header = DRW_Header{};
    DRW_DBG("dxfRW::read 1def\n");
    // Public filenames are UTF-8, not the Windows process code page.
    filestr.open (std::filesystem::u8path(fileName), std::ios_base::in | std::ios::binary);
    if (!filestr.is_open()
        || !filestr.good()) {
        return setError(DRW::BAD_OPEN);
    }

    char line[24]{};
    char line2[22] = "AutoCAD Binary DXF\r\n";
    line2[20] = (char)26;
    line2[21] = '\0';
    // Read the 22-byte sentinel plus the first 2 bytes of the group stream so
    // the binary sub-format can be detected before any group is parsed.
    filestr.read (line, 24);
    filestr.close();
    iface = interface_;
    DRW_DBG("dxfRW::read 2\n");
    // `line` is filled by an unterminated read; compare the sentinel by exact
    // length to avoid strcmp reading past the buffer when the sentinel
    // bytes don't include an embedded NUL.
    if (std::memcmp(line, line2, 22) == 0) {
        filestr.open (std::filesystem::u8path(fileName), std::ios_base::in | std::ios::binary);
        if (!filestr.is_open() || !filestr.good())
            return setError(DRW::BAD_OPEN);
        binFile = true;
        //skip sentinel
        filestr.seekg (22, std::ios::beg);
        if (!filestr.good())
            return setError(DRW::BAD_OPEN);
        // R12/AC1009 binary uses 1-byte group codes; R13+ uses 2-byte LE. The
        // first group is always code 0 (SECTION): R12 => bytes 00 'S' (byte[1]
        // != 0); R13+ => bytes 00 00. So a non-zero second byte selects the
        // 1-byte reader.
        if (static_cast<unsigned char>(line[23]) != 0) {
            reader = std::make_unique<dxfReaderBinaryR12>(&filestr);
        } else {
            reader = std::make_unique<dxfReaderBinary>(&filestr);
        }
        reader->setRecordBudget(m_dxfReadRecordBudget);
        reader->setTokenByteBudget(m_dxfReadTokenByteBudget);
        reader->setInputByteBudget(m_dxfReadInputByteBudget, 22u);
        DRW_DBG("dxfRW::read binary file\n");
    } else {
        binFile = false;
        // Preserve physical CRLF bytes for the token ceiling on Windows too;
        // the ASCII reader performs its existing terminal-CR normalization.
        filestr.open (std::filesystem::u8path(fileName), std::ios_base::in | std::ios::binary);
        if (!filestr.is_open() || !filestr.good())
            return setError(DRW::BAD_OPEN);
        reader = std::make_unique<dxfReaderAscii>(&filestr);
        reader->setRecordBudget(m_dxfReadRecordBudget);
        reader->setTokenByteBudget(m_dxfReadTokenByteBudget);
        reader->setInputByteBudget(m_dxfReadInputByteBudget);
    }
    reader->setDecodeWorkBudget(m_dxfReadDecodeWorkBudget);
    m_readTextObservationsActive = true;
    reader->setTypedVariantNodeBudget(m_dxfReadTypedVariantNodeBudget);
    reader->setRetainedByteBudget(m_activeDxfReadRetainedBudget);
    reader->setDxfTextEncoding(m_dxfTextEncoding);
    reader->setDxfCodePagePolicy(m_textReadObservations.codePagePolicy);
    reader->setClassifierProfile(
        m_useTargetLegacyClassifier
            ? DxfClassifierProfile::LibreCadMasterLegacy
            : DxfClassifierProfile::StandaloneSafe);

    m_readTokenBudgetActive = true;
    m_readInputByteBudgetActive = true;
    m_readDecodeWorkBudgetActive = true;
    WholeSourceV2::Completion wholeCompletion(dynamic_cast<WholeSourceV2::Handler*>(iface),this);
    bool isOk {processDxf()};
    if (reader->retainedByteBudget() != nullptr
        && reader->retainedByteBudget()->exceeded()) {
        failDxfReadRetainedBudget();
        isOk = false;
    }
    if (reader->tokenByteBudgetExceeded() || reader->inputByteBudgetExceeded()
        || reader->decodeWorkBudgetExceeded()
        || reader->typedVariantNodeBudgetExceeded()) {
        failDxfReadBudget();
        isOk = false;
    }
    if(wholeCompletion.active) {
        const auto next=filestr.peek();
        wholeCompletion.finish(isOk&&next==std::char_traits<char>::eof()&&filestr.eof()&&!filestr.bad());
    }
    filestr.close();
    version = (DRW::Version) reader->getVersion();
    m_sourceVersion = reader->getSourceVersion();
    m_textReadObservations = reader->textReadObservations();
    m_readTextObservationsActive = false;
    if (m_dxfAcdsSourceLedger.enabled) m_dxfAcdsSourceLedger.complete = isOk;
    if (m_dxfIdentityDelivery.state.enabled)
        m_dxfIdentityDelivery.state.complete = isOk && m_dxfIdentityDelivery.state.captured && !m_dxfIdentityDelivery.state.failed;
    if (m_dxfEntitiesDelivery.state.enabled)
        m_dxfEntitiesDelivery.state.complete = isOk && !m_dxfEntitiesDelivery.state.failed;
    reader.reset();
    return isOk;
}
