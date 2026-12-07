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



namespace {
bool canWriteDxfEvaluationGraph(
    DRW::Version version, const DRW_EvaluationGraph& graph);
}

namespace {
bool canWriteDxfEvaluationGraph(
    DRW::Version version, const DRW_EvaluationGraph& graph){
    return version >= DRW::AC1021
        && graph.m_nodes.size() <= DRW_EvaluationGraph::kMaxEntries
        && graph.m_edges.size() <= DRW_EvaluationGraph::kMaxEntries;
}
}

bool dxfRW::writeAssociativeConstraintGroup(DRW_AssociativeObject *ent) {
    constexpr std::size_t kMaxAssociativeItems = 100000u;
    const auto finitePoint = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    const auto finiteValues = [](std::initializer_list<double> values) {
        return std::all_of(values.begin(), values.end(),
                           [](double value) {
                               return std::isfinite(value);
                           });
    };
    static constexpr std::array<const char*, 17> kGeometricalClasses{{
        "AcCenterPointConstraint", "AcColinearConstraint",
        "AcConcentricConstraint", "AcEqualCurvatureConstraint",
        "AcEqualDistanceConstraint", "AcEqualHelpParameterConstraint",
        "AcEqualLengthConstraint", "AcEqualRadiusConstraint",
        "AcParallelConstraint", "AcFixedConstraint", "AcMidpointConstraint",
        "AcNormalConstraint", "AcPerpendicularConstraint",
        "AcPointCoincidenceConstraint", "AcPointCurveConstraint",
        "AcSymmetricConstraint", "AcTangentConstraint"}};

    if (!preflightTableEntry(ent) || ent == nullptr || writer == nullptr
        || version != DRW::AC1024
        || !dxfKeywordEquals(ent->m_recordName,
                             "ACDBASSOC2DCONSTRAINTGROUP")
        || !ent->m_constraintGroupBodyParsed
        || ent->m_constraintGroupVersion != 0
        || !ent->m_constraintActionsParsed
        || !ent->m_constraintNextNodeIdRead
        || !ent->m_constraintNodesParsed
        || ent->m_constraintActionCount < 0
        || ent->m_constraintNodeCount < 0
        || ent->m_constraintActionCount
            != static_cast<std::int32_t>(ent->m_constraintActions.size())
        || ent->m_constraintNodeCount
            != static_cast<std::int32_t>(ent->m_constraintNodes.size())
        || ent->m_constraintActions.size() > kMaxAssociativeItems
        || ent->m_constraintNodes.size() > kMaxAssociativeItems
        || ent->reactorHandles.size() > kMaxAssociativeItems
        || ent->m_classVersion != 1u
        || ent->m_actionBodyHandle != 0u
        || ent->m_maxDependencyIndex < 0
        || static_cast<std::size_t>(ent->m_maxDependencyIndex)
            > kMaxAssociativeItems
        || !ent->m_dependencies.empty() || !ent->m_ownedParams.empty()
        || !ent->m_ownedActions.empty() || ent->m_valueParamCount != 0u
        || ent->m_valueParamsParsed || ent->m_actionParamPrefixParsed
        || ent->m_singleDependencyActionParamParsed
        || ent->m_compoundActionParamParsed || !ent->appData.empty()
        || ent->xDictHandle != 0u || ent->m_prefixStatuses.size() != 2u
        || !finitePoint(ent->m_constraintWorkplane[0])
        || !finitePoint(ent->m_constraintWorkplane[1])
        || !finitePoint(ent->m_constraintWorkplane[2])
        || ent->m_constraintNextNodeId < 0
        || ent->m_owningNetworkHandle == 0u
        || ent->handle == 0u || ent->handle == DRW::NoHandle
        || static_cast<std::uint32_t>(ent->parentHandle) == DRW::NoHandle)
        return failDxfWrite();

    const DRW_AssociativePrefixStatus& actionStatus =
        ent->m_prefixStatuses[0];
    const DRW_AssociativePrefixStatus& groupStatus =
        ent->m_prefixStatuses[1];
    if (actionStatus.m_kind
            != DRW_AssociativePrefixStatus::Kind::AcDbAssocAction
        || actionStatus.m_status
            != DRW_AssociativePrefixStatus::ParseStatus::Complete
        || actionStatus.m_classVersion != 1u
        || actionStatus.m_decodedHandleCount != 2u
        || actionStatus.m_decodedValueCount != 0u
        || actionStatus.m_decodedCountValue != 0
        || groupStatus.m_kind
            != DRW_AssociativePrefixStatus::Kind::AcDbAssoc2dConstraintGroup
        || groupStatus.m_status
            != DRW_AssociativePrefixStatus::ParseStatus::Complete
        || groupStatus.m_classVersion != 1u
        || groupStatus.m_decodedValueCount != ent->m_constraintNodes.size()
        || groupStatus.m_decodedCountValue != ent->m_constraintNodeCount)
        return failDxfWrite();

    std::size_t expectedHandleCount = ent->m_constraintActions.size()
        + (ent->m_constraintGroupReference != 0u ? 1u : 0u);
    for (const DRW_AssociativeConstraintNode& node :
         ent->m_constraintNodes) {
        const auto hasOnlyProfileFlags = [&](bool geometry, bool value,
                                             bool dimension, bool datumLine,
                                             bool point, bool distance,
                                             bool reserved, bool rigidFlag,
                                             bool rigidTransform) {
            return node.m_hasGeometryDependency == geometry
                && node.m_hasValueDependencyHandle == value
                && node.m_hasDimensionDependencyHandle == dimension
                && node.m_hasDatumLineIndex == datumLine
                && node.m_hasPoint == point
                && node.m_hasDistance == distance
                && node.m_hasReserved == reserved
                && node.m_hasRigidSetReservedFlag == rigidFlag
                && node.m_hasRigidSetTransform == rigidTransform;
        };
        if (node.m_nodeId < 0 || !node.m_classDataParsed
            || node.m_connections.size() > kMaxAssociativeItems
            || node.m_hasActiveFlag)
            return failDxfWrite();
        switch (node.m_dataKind) {
        case DRW_AssociativeConstraintNode::DataKind::Geometrical:
            if (std::none_of(kGeometricalClasses.begin(),
                             kGeometricalClasses.end(),
                    [&node](const char* name) {
                        return dxfKeywordEquals(node.m_className, name);
                    }) || node.m_hasGeometryDependency
                || node.m_hasValueDependencyHandle
                || node.m_hasDimensionDependencyHandle
                || !hasOnlyProfileFlags(false, false, false, false, false,
                                        false, false, false, false))
                return failDxfWrite();
            break;
        case DRW_AssociativeConstraintNode::DataKind::Horizontal:
        case DRW_AssociativeConstraintNode::DataKind::Vertical:
            if (!dxfKeywordEquals(node.m_className,
                    node.m_dataKind
                            == DRW_AssociativeConstraintNode::DataKind::Horizontal
                        ? "AcHorizontalConstraint"
                        : "AcVerticalConstraint")
                || !node.m_hasDatumLineIndex
                || node.m_hasGeometryDependency
                || node.m_hasValueDependencyHandle
                || node.m_hasDimensionDependencyHandle
                || !hasOnlyProfileFlags(false, false, false, true, false,
                                        false, false, false, false))
                return failDxfWrite();
            break;
        case DRW_AssociativeConstraintNode::DataKind::RadiusDiameter:
            if (!dxfKeywordEquals(node.m_className,
                                  "AcRadiusDiameterConstraint")
                || !node.m_hasValueDependencyHandle
                || !node.m_hasDimensionDependencyHandle
                || node.m_valueDependencyCode != DRW::DwgHardPointer
                || node.m_dimensionDependencyCode != DRW::DwgHardPointer
                || node.m_valueDependencyHandle == 0u
                || node.m_dimensionDependencyHandle == 0u
                || node.m_radiusDiameterMode > 3u
                || node.m_hasGeometryDependency
                || node.m_hasDatumLineIndex
                || !hasOnlyProfileFlags(false, true, true, false, false,
                                        false, false, false, false))
                return failDxfWrite();
            expectedHandleCount += 2u;
            break;
        case DRW_AssociativeConstraintNode::DataKind::Line:
            if (!dxfKeywordEquals(node.m_className,
                                  "AcConstrainedDatumLine")
                || !node.m_hasGeometryDependency
                || node.m_geometryDependencyCode != DRW::DwgSoftPointer
                || node.m_geometryDependencyHandle != 0u
                || !node.m_hasPoint || !finitePoint(node.m_point)
                || !finitePoint(node.m_direction)
                || node.m_isRay
                || (node.m_direction.x == 0.0
                    && node.m_direction.y == 0.0
                    && node.m_direction.z == 0.0)
                || node.m_hasValueDependencyHandle
                || node.m_hasDimensionDependencyHandle
                || !hasOnlyProfileFlags(true, false, false, false, true,
                                        false, false, false, false))
                return failDxfWrite();
            ++expectedHandleCount;
            break;
        case DRW_AssociativeConstraintNode::DataKind::ImplicitPoint:
            if (!dxfKeywordEquals(node.m_className,
                                  "AcConstrainedImplicitPoint")
                || !node.m_hasGeometryDependency
                || node.m_geometryDependencyCode != DRW::DwgSoftPointer
                || node.m_geometryDependencyHandle
                    > std::numeric_limits<std::uint32_t>::max()
                || (node.m_geometryDependencyHandle == 0u
                    && node.m_hasPoint)
                || (node.m_hasPoint && !finitePoint(node.m_point))
                || !hasOnlyProfileFlags(true, false, false, false,
                                        node.m_hasPoint, false, false, false,
                                        false))
                return failDxfWrite();
            ++expectedHandleCount;
            break;
        case DRW_AssociativeConstraintNode::DataKind::BoundedLine:
            if (!dxfKeywordEquals(node.m_className,
                                  "AcConstrainedBoundedLine")
                || !node.m_hasGeometryDependency
                || node.m_geometryDependencyCode != DRW::DwgSoftPointer
                || node.m_geometryDependencyHandle == 0u
                || !node.m_hasPoint || !finitePoint(node.m_point)
                || !finitePoint(node.m_direction)
                || !finitePoint(node.m_startPoint)
                || !finitePoint(node.m_endPoint)
                || !hasOnlyProfileFlags(true, false, false, false, true,
                                        false, false, false, false))
                return failDxfWrite();
            ++expectedHandleCount;
            break;
        case DRW_AssociativeConstraintNode::DataKind::Circle:
        case DRW_AssociativeConstraintNode::DataKind::Arc:
            if (!dxfKeywordEquals(node.m_className,
                    node.m_dataKind
                            == DRW_AssociativeConstraintNode::DataKind::Circle
                        ? "AcConstrainedCircle" : "AcConstrainedArc")
                || !node.m_hasGeometryDependency
                || node.m_geometryDependencyCode != DRW::DwgSoftPointer
                || node.m_geometryDependencyHandle == 0u
                || !finitePoint(node.m_center) || !finitePoint(node.m_normal)
                || !finitePoint(node.m_direction)
                || !finiteValues({node.m_radius, node.m_startParameter,
                                  node.m_endParameter})
                || node.m_hasReserved || node.m_reserved != 0.0
                || (node.m_dataKind
                        == DRW_AssociativeConstraintNode::DataKind::Arc
                    && (!finitePoint(node.m_startPoint)
                        || !finitePoint(node.m_endPoint)))
                || !hasOnlyProfileFlags(true, false, false, false, false,
                                        false, false, false, false))
                return failDxfWrite();
            ++expectedHandleCount;
            break;
        case DRW_AssociativeConstraintNode::DataKind::Distance:
            if (!dxfKeywordEquals(node.m_className,
                                  "AcDistanceConstraint")
                || !node.m_hasValueDependencyHandle
                || !node.m_hasDimensionDependencyHandle
                || node.m_valueDependencyCode != DRW::DwgHardPointer
                || node.m_dimensionDependencyCode != DRW::DwgHardPointer
                || node.m_valueDependencyHandle == 0u
                || node.m_dimensionDependencyHandle == 0u
                || node.m_hasDistance != (node.m_directionType != 0u)
                || (node.m_hasDistance && !finitePoint(node.m_distance))
                || !hasOnlyProfileFlags(false, true, true, false, false,
                                        node.m_hasDistance, false, false,
                                        false))
                return failDxfWrite();
            expectedHandleCount += 2u;
            break;
        case DRW_AssociativeConstraintNode::DataKind::RigidSet:
            if (!dxfKeywordEquals(node.m_className,
                                  "AcConstrainedRigidSet")
                || !node.m_hasGeometryDependency
                || node.m_geometryDependencyCode != DRW::DwgSoftPointer
                || node.m_geometryDependencyHandle != 0u
                || !node.m_hasRigidSetReservedFlag
                || !node.m_hasRigidSetTransform
                || !std::all_of(node.m_rigidSetTransform.begin(),
                                node.m_rigidSetTransform.end(),
                                [](double value) {
                                    return std::isfinite(value);
                                })
                || node.m_rigidSetGeometryIds.size() > kMaxAssociativeItems
                || !hasOnlyProfileFlags(true, false, false, false, false,
                                        false, false, true, true))
                return failDxfWrite();
            ++expectedHandleCount;
            break;
        case DRW_AssociativeConstraintNode::DataKind::Unsupported:
            return failDxfWrite();
        }
    }
    if (groupStatus.m_decodedHandleCount != expectedHandleCount)
        return failDxfWrite();

    const std::uint32_t sourceHandle = ent->handle;
    const std::uint32_t sourceOwner =
        static_cast<std::uint32_t>(ent->parentHandle);
    if (sourceOwner == DRW::NoHandle)
        return failDxfWrite();

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    try {
        const std::uint32_t emittedHandle = remapObjectHandle(sourceHandle);
        const std::uint32_t emittedOwner = sourceOwner == 0u
            ? 0u : remapObjectHandle(sourceOwner);
        if (emittedHandle == 0u || emittedHandle == DRW::NoHandle
            || isDxfFixedOutputHandle(emittedHandle)
            || (sourceOwner != 0u
                && (emittedOwner == 0u || emittedOwner == DRW::NoHandle))
            || !reserveHandle(emittedHandle)
            || !bindDxfWriteSourceObjectHandle(sourceHandle, emittedHandle))
            return failDxfWrite();

        const auto remapReference = [this](std::uint64_t source,
                                           std::uint32_t& emitted) {
            if (source > std::numeric_limits<std::uint32_t>::max())
                return false;
            const std::uint32_t source32 = static_cast<std::uint32_t>(source);
            emitted = source32 == 0u
                ? 0u : (m_referenceResolver
                    ? resolveReference(source32) : remapObjectHandle(source32));
            return source32 == 0u
                || (emitted != 0u && emitted != DRW::NoHandle);
        };
        std::uint32_t emittedNetwork = 0u;
        std::uint32_t emittedGroupReference = 0u;
        if (!remapReference(ent->m_owningNetworkHandle, emittedNetwork)
            || emittedNetwork == 0u
            || !remapReference(ent->m_constraintGroupReference,
                               emittedGroupReference))
            return failDxfWrite();

        std::vector<std::uint32_t> emittedReactors;
        emittedReactors.reserve(ent->reactorHandles.size());
        for (const std::uint32_t source : ent->reactorHandles) {
            std::uint32_t emitted = 0u;
            if (!remapReference(source, emitted) || emitted == 0u)
                return failDxfWrite();
            emittedReactors.push_back(emitted);
        }
        std::vector<std::uint32_t> emittedActions;
        emittedActions.reserve(ent->m_constraintActions.size());
        for (const std::uint32_t source : ent->m_constraintActions) {
            std::uint32_t emitted = 0u;
            if (!remapReference(source, emitted) || emitted == 0u)
                return failDxfWrite();
            emittedActions.push_back(emitted);
        }
        struct EmittedNodeRefs {
            std::uint32_t geometry = 0u;
            std::uint32_t value = 0u;
            std::uint32_t dimension = 0u;
        };
        std::vector<EmittedNodeRefs> emittedNodeRefs;
        emittedNodeRefs.reserve(ent->m_constraintNodes.size());
        for (const DRW_AssociativeConstraintNode& node :
             ent->m_constraintNodes) {
            EmittedNodeRefs refs;
            if (node.m_hasGeometryDependency
                && !remapReference(node.m_geometryDependencyHandle,
                                   refs.geometry))
                return failDxfWrite();
            if (node.m_hasValueDependencyHandle
                && !remapReference(node.m_valueDependencyHandle, refs.value))
                return failDxfWrite();
            if (node.m_hasDimensionDependencyHandle
                && !remapReference(node.m_dimensionDependencyHandle,
                                   refs.dimension))
                return failDxfWrite();
            emittedNodeRefs.push_back(refs);
        }

        const auto writePoint = [this](int code, const DRW_Coord& point) {
            return writer->writeDouble(code, point.x)
                && writer->writeDouble(code + 10, point.y)
                && writer->writeDouble(code + 20, point.z);
        };
        if (!writer->writeString(0, "ACDBASSOC2DCONSTRAINTGROUP")
            || !writer->writeString(5, toHexStr(emittedHandle)))
            return failDxfWrite();
        if (!emittedReactors.empty()) {
            if (!writer->writeString(102, "{ACAD_REACTORS"))
                return failDxfWrite();
            for (const std::uint32_t reactor : emittedReactors) {
                if (!writer->writeString(330, toHexStr(reactor)))
                    return failDxfWrite();
            }
            if (!writer->writeString(102, "}"))
                return failDxfWrite();
        }
        if (!writer->writeString(330, sourceOwner == 0u
                    ? "C" : toHexStr(emittedOwner))
            || !writer->writeString(100, "AcDbAssocAction")
            || !writer->writeInt32(90,
                                   static_cast<int>(ent->m_classVersion))
            || !writer->writeInt32(90, ent->m_geometryStatus)
            || !writer->writeString(330, toHexStr(emittedNetwork))
            || !writer->writeString(360, "0")
            || !writer->writeInt32(90, ent->m_actionIndex)
            || !writer->writeInt32(90, ent->m_maxDependencyIndex)
            || !writer->writeInt32(90, 0)
            || !writer->writeInt32(90, 2)
            || !writer->writeInt16(70,
                                   ent->m_constraintGroupFlag ? 1 : 0)
            || !writePoint(10, ent->m_constraintWorkplane[0])
            || !writePoint(10, ent->m_constraintWorkplane[1])
            || !writePoint(10, ent->m_constraintWorkplane[2])
            || !writer->writeString(360, toHexStr(emittedGroupReference))
            || !writer->writeInt32(90,
                                   static_cast<int>(emittedActions.size())))
            return failDxfWrite();
        for (const std::uint32_t action : emittedActions) {
            if (!writer->writeString(360, toHexStr(action)))
                return failDxfWrite();
        }
        if (!writer->writeInt32(90, ent->m_constraintNextNodeId)
            || !writer->writeInt32(90,
                                   static_cast<int>(ent->m_constraintNodes.size())))
            return failDxfWrite();

        for (std::size_t index = 0;
             index < ent->m_constraintNodes.size(); ++index) {
            const DRW_AssociativeConstraintNode& node =
                ent->m_constraintNodes[index];
            const EmittedNodeRefs& refs = emittedNodeRefs[index];
            if (!writer->writeString(1, node.m_className)
                || !writer->writeString(330, toHexStr(emittedHandle))
                || !writer->writeInt32(90, node.m_nodeId)
                || !writer->writeInt32(90,
                                       static_cast<int>(node.m_connections.size())))
                return failDxfWrite();
            for (const std::int32_t connection : node.m_connections) {
                if (!writer->writeInt32(90, connection))
                    return failDxfWrite();
            }
            switch (node.m_dataKind) {
            case DRW_AssociativeConstraintNode::DataKind::Geometrical:
                if (!writer->writeInt32(90, node.m_ownerId)
                    || !writer->writeBool(290, node.m_isImplied)
                    || !writer->writeBool(290, false))
                    return failDxfWrite();
                break;
            case DRW_AssociativeConstraintNode::DataKind::Horizontal:
            case DRW_AssociativeConstraintNode::DataKind::Vertical:
                if (!writer->writeInt32(90, node.m_ownerId)
                    || !writer->writeBool(290, node.m_isImplied)
                    || !writer->writeBool(290, false)
                    || !writer->writeInt32(90, node.m_datumLineIndex))
                    return failDxfWrite();
                break;
            case DRW_AssociativeConstraintNode::DataKind::RadiusDiameter:
                if (!writer->writeInt32(90, node.m_ownerId)
                    || !writer->writeBool(290, node.m_isImplied)
                    || !writer->writeBool(290, false)
                    || !writer->writeString(340, toHexStr(refs.value))
                    || !writer->writeString(340, toHexStr(refs.dimension))
                    || !writer->writeInt16(280,
                                           node.m_radiusDiameterMode))
                    return failDxfWrite();
                break;
            case DRW_AssociativeConstraintNode::DataKind::Line:
                if (!writer->writeString(330, toHexStr(refs.geometry))
                    || !writer->writeInt32(90, node.m_geometryNodeId)
                    || !writePoint(10, node.m_point)
                    || !writePoint(10, node.m_direction))
                    return failDxfWrite();
                break;
            case DRW_AssociativeConstraintNode::DataKind::ImplicitPoint:
                if (!writer->writeString(330, toHexStr(refs.geometry))
                    || !writer->writeInt32(90, node.m_geometryNodeId)
                    || (node.m_hasPoint && !writePoint(10, node.m_point))
                    || !writer->writeInt16(280, node.m_pointType)
                    || !writer->writeInt32(90, node.m_pointIndex)
                    || !writer->writeInt32(90, node.m_curveNodeId))
                    return failDxfWrite();
                break;
            case DRW_AssociativeConstraintNode::DataKind::BoundedLine:
                if (!writer->writeString(330, toHexStr(refs.geometry))
                    || !writer->writeInt32(90, node.m_geometryNodeId)
                    || !writePoint(10, node.m_point)
                    || !writePoint(10, node.m_direction)
                    || !writer->writeBool(290, node.m_isRay)
                    || !writePoint(10, node.m_startPoint)
                    || !writePoint(11, node.m_endPoint))
                    return failDxfWrite();
                break;
            case DRW_AssociativeConstraintNode::DataKind::Circle:
            case DRW_AssociativeConstraintNode::DataKind::Arc:
                if (!writer->writeString(330, toHexStr(refs.geometry))
                    || !writer->writeInt32(90, node.m_geometryNodeId)
                    || !writePoint(10, node.m_center)
                    || !writePoint(10, node.m_normal)
                    || !writePoint(10, node.m_direction)
                    || !writer->writeDouble(40, node.m_radius)
                    || !writer->writeDouble(40, node.m_startParameter)
                    || !writer->writeDouble(40, node.m_endParameter)
                    || (node.m_dataKind
                            == DRW_AssociativeConstraintNode::DataKind::Arc
                        && (!writePoint(10, node.m_startPoint)
                            || !writePoint(11, node.m_endPoint))))
                    return failDxfWrite();
                break;
            case DRW_AssociativeConstraintNode::DataKind::Distance:
                if (!writer->writeInt32(90, node.m_ownerId)
                    || !writer->writeBool(290, node.m_isImplied)
                    || !writer->writeBool(290, false)
                    || !writer->writeString(340, toHexStr(refs.value))
                    || !writer->writeString(340, toHexStr(refs.dimension))
                    || !writer->writeInt16(280, node.m_directionType)
                    || (node.m_hasDistance
                        && !writePoint(10, node.m_distance)))
                    return failDxfWrite();
                break;
            case DRW_AssociativeConstraintNode::DataKind::RigidSet:
                if (!writer->writeString(330, toHexStr(refs.geometry))
                    || !writer->writeInt32(90, node.m_geometryNodeId)
                    || !writer->writeBool(290, node.m_rigidSetReservedFlag))
                    return failDxfWrite();
                for (const double value : node.m_rigidSetTransform) {
                    if (!writer->writeDouble(40, value))
                        return failDxfWrite();
                }
                if (!writer->writeInt32(90, static_cast<int>(
                        node.m_rigidSetGeometryIds.size())))
                    return failDxfWrite();
                for (const std::int32_t geometryId :
                     node.m_rigidSetGeometryIds) {
                    if (!writer->writeInt32(90, geometryId))
                        return failDxfWrite();
                }
                break;
            case DRW_AssociativeConstraintNode::DataKind::Unsupported:
                return failDxfWrite();
            }
        }
        if ((!ent->extData.empty() && !writeExtData(ent->extData))
            || !preflightDxfWrite() || !record.commit())
            return failDxfWrite();
    } catch (...) {
        return failDxfWrite();
    }

    state.commit();
    return true;
}

bool dxfRW::writeEvaluationGraph(DRW_EvaluationGraph *ent,
                                 const char *recordName) {
    if (!preflightTableEntry(ent)
        || ent == nullptr || writer == nullptr || recordName == nullptr
        || *recordName == '\0'
        || !canWriteDxfEvaluationGraph(version, *ent)) {
        m_writeError = true;
        return false;
    }

    const std::uint32_t emittedHandle = remapObjectHandle(ent->handle);
    if (emittedHandle == 0u || emittedHandle == DRW::NoHandle
        || isDxfFixedOutputHandle(emittedHandle)
        || !reserveHandle(emittedHandle))
        return failDxfWrite();

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);

    auto writeString = [this](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    bool written = writeString(0, recordName)
        && writeString(5, toHexStr(emittedHandle));
    if (version > DRW::AC1014) {
        written = written && writeString(
            330, ent->parentHandle != 0
                ? toHexStr(remapObjectHandle(
                      static_cast<std::uint32_t>(ent->parentHandle)))
                : "C");
    }
    if (!written || !writeTableEntryAppData(*ent))
        return failDxfWrite();
    written = written && writeString(100, "AcDbEvalGraph")
        && writer->writeInt32(96, ent->m_value96)
        && writer->writeInt32(97, ent->m_value97);
    for (const DRW_EvaluationGraphNode &node : ent->m_nodes) {
        written = written
            && writer->writeInt32(91, node.m_index)
            && writer->writeInt32(93, node.m_flags)
            && writer->writeInt32(95, node.m_nextNodeIndex);
        written = written
            && writeString(360, toHexStr(
                   remapObjectHandle(node.m_expressionHandle)));
        written = written
            && writer->writeInt32(92, node.m_data1)
            && writer->writeInt32(92, node.m_data2)
            && writer->writeInt32(92, node.m_data3)
            && writer->writeInt32(92, node.m_data4);
    }
    for (const DRW_EvaluationGraphEdge &edge : ent->m_edges) {
        written = written
            && writer->writeInt32(92, edge.m_value92)
            && writer->writeInt32(93, edge.m_value93)
            && writer->writeInt32(94, edge.m_value94)
            && writer->writeInt32(91, edge.m_value91a)
            && writer->writeInt32(91, edge.m_value91b)
            && writer->writeInt32(92, edge.m_value92a)
            && writer->writeInt32(92, edge.m_value92b)
            && writer->writeInt32(92, edge.m_value92c)
            && writer->writeInt32(92, edge.m_value92d)
            && writer->writeInt32(92, edge.m_value92e);
    }
    if (!written || (!ent->extData.empty() && !writeExtData(ent->extData))) {
        m_writeError = true;
        return failDxfWrite();
    }

    if (writer->hasWriteError() || !preflightDxfWrite()
        || !bindDxfWriteSourceObjectHandle(ent->handle, emittedHandle)
        || !record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}

bool dxfRW::writeDynamicBlockObject(DRW_DynamicBlockObject *ent) {
    static constexpr char purgeRecordName[] =
        "ACDB_DYNAMICBLOCKPURGEPREVENTER_VERSION";
    static constexpr char purgeSubclassName[] =
        "AcDbDynamicBlockPurgePreventer";
    static constexpr char proxyNodeRecordName[] =
        "ACDB_DYNAMICBLOCKPROXYNODE";
    static constexpr char gripRecordName[] =
        "BLOCKGRIPLOCATIONCOMPONENT";
    static constexpr char gripSubclassName[] = "AcDbBlockGripExpr";
    static constexpr char visibilityGripRecordName[] =
        "BLOCKVISIBILITYGRIP";
    static constexpr char parameterDependencyBodyRecordName[] =
        "BLOCKPARAMDEPENDENCYBODY";
    const bool twoPointParameterRecord = ent != nullptr
        && version == DRW::AC1024
        && (ent->m_kind == DRW_DynamicBlockObject::Kind::FlipParameter
            || ent->m_kind == DRW_DynamicBlockObject::Kind::LinearParameter
            || ent->m_kind
                == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
            || ent->m_kind
                == DRW_DynamicBlockObject::Kind::VerticalConstraintParameter);
    if (!preflightTableEntry(ent) || ent == nullptr || writer == nullptr
        || version < DRW::AC1024
        || ent->handle == 0 || ent->handle == DRW::NoHandle
        || ent->parentHandle == 0 || ent->parentHandle == DRW::NoHandle
        || ent->xDictHandle != 0
        || (!twoPointParameterRecord
            && (!ent->appData.empty() || !ent->extData.empty())))
        return failDxfWrite();

    const bool purgePreventer = ent->m_kind
            == DRW_DynamicBlockObject::Kind::PurgePreventer
        && ent->m_recordName == purgeRecordName && ent->m_bodyFullyDecoded
        && ent->m_purgeFlag <= static_cast<std::uint16_t>(
               std::numeric_limits<std::int16_t>::max())
        && ent->m_purgeBlockHandle != 0
        && ent->m_purgeBlockHandle != DRW::NoHandle
        && ent->reactorHandles.size() == 1u
        && ent->reactorHandles.front() == ent->parentHandle;
    const bool parameterDependencyBody = ent->m_kind
            == DRW_DynamicBlockObject::Kind::ParameterDependencyBody
        && ent->m_recordName == parameterDependencyBodyRecordName
        && version == DRW::AC1024 && ent->m_bodyFullyDecoded
        && !ent->m_evalExprParsed && !ent->m_elementParsed
        && ent->m_adbVersion == 1
        && ent->m_dimensionBaseVersion == 1
        && ent->m_classVersion == 0
        && !ent->m_dependencyName.empty();
    const bool proxyEvalExprVersion =
        (ent->m_major == 29u && ent->m_minor == 2u)
        || (ent->m_major == 33u && ent->m_minor == 29u);
    const bool proxyNode = ent->m_kind
            == DRW_DynamicBlockObject::Kind::EvalExprOnly
        && ent->m_recordName == proxyNodeRecordName
        && version == DRW::AC1024 && ent->m_bodyFullyDecoded
        && ent->m_evalExprParsed
        && ent->m_nodeId <= static_cast<std::uint32_t>(
               std::numeric_limits<std::int32_t>::max())
        && ent->m_parentId == std::numeric_limits<std::uint32_t>::max()
        && proxyEvalExprVersion
        && ent->m_valueCode == -9999 && !ent->m_hasValueDouble
        && ent->m_valueHandle == 0u && !ent->m_elementParsed
        && ent->m_elementName.empty() && ent->m_elementMajor == 0u
        && ent->m_elementMinor == 0u && ent->m_eed1071 == 0
        && ent->reactorHandles.empty();
    const bool basePointParameterVersions =
        (ent->m_major == 29u && ent->m_minor == 2u
            && ent->m_elementMajor == 29u && ent->m_elementMinor == 2u)
        || (ent->m_major == 33u && ent->m_minor == 29u
            && ent->m_elementMajor == 33u && ent->m_elementMinor == 29u);
    const bool basePointParameter = ent->m_kind
            == DRW_DynamicBlockObject::Kind::BasePointParameter
        && ent->m_recordName == "BLOCKBASEPOINTPARAMETER"
        && version == DRW::AC1024 && ent->m_bodyFullyDecoded
        && ent->m_evalExprParsed && ent->m_elementParsed
        && ent->m_nodeId <= static_cast<std::uint32_t>(
               std::numeric_limits<std::int32_t>::max())
        && ent->m_parentId == std::numeric_limits<std::uint32_t>::max()
        && basePointParameterVersions && ent->m_valueCode == -9999
        && !ent->m_hasValueDouble && ent->m_valueHandle == 0u
        && ent->m_elementName == "Base Point" && ent->m_eed1071 == 0
        && ent->m_propertyInfo1Count == 0
        && ent->m_propertyInfo1Codes.empty()
        && ent->m_propertyInfo1Names.empty()
        && ent->m_propertyInfo2Count == 0
        && ent->m_propertyInfo2Codes.empty()
        && ent->m_propertyInfo2Names.empty()
        && ent->m_propertyInfoCount == 0
        && std::isfinite(ent->m_defPoint.x)
        && std::isfinite(ent->m_defPoint.y)
        && std::isfinite(ent->m_defPoint.z)
        && std::isfinite(ent->m_point.x)
        && std::isfinite(ent->m_point.y)
        && std::isfinite(ent->m_point.z)
        && std::isfinite(ent->m_basePoint.x)
        && std::isfinite(ent->m_basePoint.y)
        && std::isfinite(ent->m_basePoint.z)
        && ent->reactorHandles.empty();
    const bool alignmentParameterVersions =
        (ent->m_major == 29u && ent->m_minor == 2u
            && ent->m_elementMajor == 29u && ent->m_elementMinor == 2u)
        || (ent->m_major == 33u && ent->m_minor == 29u
            && ent->m_elementMajor == 33u && ent->m_elementMinor == 29u);
    bool alignmentParameterConnections = true;
    std::size_t alignmentParameterGroupCount = 33u;
    std::size_t alignmentParameterStringBytes = ent->m_elementName.size();
    alignmentParameterConnections = alignmentParameterStringBytes
        <= DRW::kMaxDxfBinaryPayloadBytes;
    for (std::size_t property = 0u;
         property < ent->m_twoPointPropertyCodes.size()
             && alignmentParameterConnections;
         ++property) {
        const auto& codes = ent->m_twoPointPropertyCodes[property];
        const auto& names = ent->m_twoPointPropertyNames[property];
        if (codes.size() != names.size()
            || codes.size() > static_cast<std::size_t>(
                   std::numeric_limits<std::int16_t>::max())
            || codes.size()
                > (DRW::kMaxDxfRawRecordGroups
                    - alignmentParameterGroupCount) / 2u) {
            alignmentParameterConnections = false;
            break;
        }
        alignmentParameterGroupCount += codes.size() * 2u;
        for (const UTF8STRING& name : names) {
            if (name.size() > DRW::kMaxDxfBinaryPayloadBytes
                    - alignmentParameterStringBytes) {
                alignmentParameterConnections = false;
                break;
            }
            alignmentParameterStringBytes += name.size();
        }
    }
    const bool alignmentParameter = ent->m_kind
            == DRW_DynamicBlockObject::Kind::AlignmentParameter
        && ent->m_recordName == "BLOCKALIGNMENTPARAMETER"
        && version == DRW::AC1024 && ent->m_bodyFullyDecoded
        && ent->m_evalExprParsed && ent->m_elementParsed
        && ent->m_nodeId <= static_cast<std::uint32_t>(
               std::numeric_limits<std::int32_t>::max())
        && (ent->m_parentId == DRW::NoHandle
            || ent->m_parentId
                == std::numeric_limits<std::uint32_t>::max())
        && alignmentParameterVersions && ent->m_valueCode == -9999
        && !ent->m_hasValueDouble && ent->m_valueHandle == 0u
        && alignmentParameterConnections
        && std::isfinite(ent->m_firstPoint.x)
        && std::isfinite(ent->m_firstPoint.y)
        && std::isfinite(ent->m_firstPoint.z)
        && std::isfinite(ent->m_secondPoint.x)
        && std::isfinite(ent->m_secondPoint.y)
        && std::isfinite(ent->m_secondPoint.z)
        && ent->reactorHandles.empty();
    const bool flipActionVersions =
        (ent->m_major == 29u && ent->m_minor == 2u
            && ent->m_elementMajor == 29u && ent->m_elementMinor == 2u)
        || (ent->m_major == 33u && ent->m_minor == 29u
            && ent->m_elementMajor == 33u && ent->m_elementMinor == 29u);
    bool flipActionShape = ent->m_elementName.size()
        <= DRW::kMaxDxfBinaryPayloadBytes;
    std::size_t flipActionGroupCount = 26u;
    std::size_t flipActionStringBytes = ent->m_elementName.size();
    if (ent->m_actionCount < 0 || ent->m_dependencyCount < 0
        || ent->m_actionCount > std::numeric_limits<std::int16_t>::max()
        || ent->m_dependencyCount
            > std::numeric_limits<std::int16_t>::max()
        || ent->m_actionIndexes.size()
            != static_cast<std::size_t>(ent->m_actionCount)
        || ent->m_dependencyHandles.size()
            != static_cast<std::size_t>(ent->m_dependencyCount)
        || ent->m_connectionCodes.size() != 4u
        || ent->m_connectionNames.size() != 4u
        || static_cast<std::size_t>(ent->m_actionCount)
            > DRW::kMaxDxfRawRecordGroups - flipActionGroupCount) {
        flipActionShape = false;
    } else {
        flipActionGroupCount +=
            static_cast<std::size_t>(ent->m_actionCount);
    }
    if (flipActionShape
        && static_cast<std::size_t>(ent->m_dependencyCount)
            > DRW::kMaxDxfRawRecordGroups - flipActionGroupCount) {
        flipActionShape = false;
    } else if (flipActionShape) {
        flipActionGroupCount +=
            static_cast<std::size_t>(ent->m_dependencyCount);
    }
    for (const std::uint32_t handle : ent->m_dependencyHandles) {
        if (handle == 0u || handle == DRW::NoHandle)
            flipActionShape = false;
    }
    for (const UTF8STRING& name : ent->m_connectionNames) {
        if (!flipActionShape)
            break;
        if (name.size() > DRW::kMaxDxfBinaryPayloadBytes
                - flipActionStringBytes) {
            flipActionShape = false;
            break;
        }
        flipActionStringBytes += name.size();
    }
    const bool flipAction = ent->m_kind
            == DRW_DynamicBlockObject::Kind::FlipAction
        && ent->m_recordName == "BLOCKFLIPACTION"
        && version == DRW::AC1024 && ent->m_bodyFullyDecoded
        && ent->m_evalExprParsed && ent->m_elementParsed
        && ent->m_nodeId <= static_cast<std::uint32_t>(
               std::numeric_limits<std::int32_t>::max())
        && (ent->m_parentId == DRW::NoHandle
            || ent->m_parentId
                == std::numeric_limits<std::uint32_t>::max())
        && flipActionVersions && ent->m_valueCode == -9999
        && !ent->m_hasValueDouble && ent->m_valueHandle == 0u
        && flipActionShape
        && std::isfinite(ent->m_displayLocation.x)
        && std::isfinite(ent->m_displayLocation.y)
        && std::isfinite(ent->m_displayLocation.z)
        && ent->reactorHandles.empty();
    const bool actionVersions =
        (ent->m_major == 29u && ent->m_minor == 2u
            && ent->m_elementMajor == 29u && ent->m_elementMinor == 2u)
        || (ent->m_major == 33u && ent->m_minor == 29u
            && ent->m_elementMajor == 33u && ent->m_elementMinor == 29u);
    const auto actionPrefixValid = [&](bool allowLookupSourceVersion) {
        const bool lookupSourceVersion = allowLookupSourceVersion
            && ent->m_major == 29u && ent->m_minor == 37u
            && ent->m_elementMajor == 29u
            && ent->m_elementMinor == 37u;
        if (!ent->m_bodyFullyDecoded || !ent->m_evalExprParsed
            || !ent->m_elementParsed
            || ent->m_nodeId > static_cast<std::uint32_t>(
                   std::numeric_limits<std::int32_t>::max())
            || (ent->m_parentId != DRW::NoHandle
                && ent->m_parentId
                    != std::numeric_limits<std::uint32_t>::max())
            || (!actionVersions && !lookupSourceVersion)
            || ent->m_valueCode != -9999
            || ent->m_hasValueDouble || ent->m_valueHandle != 0u
            || ent->m_actionCount < 0 || ent->m_dependencyCount < 0
            || ent->m_actionCount
                > std::numeric_limits<std::int16_t>::max()
            || ent->m_dependencyCount
                > std::numeric_limits<std::int16_t>::max()
            || ent->m_actionIndexes.size()
                != static_cast<std::size_t>(ent->m_actionCount)
            || ent->m_dependencyHandles.size()
                != static_cast<std::size_t>(ent->m_dependencyCount)
            || !std::isfinite(ent->m_displayLocation.x)
            || !std::isfinite(ent->m_displayLocation.y)
            || !std::isfinite(ent->m_displayLocation.z)
            || ent->reactorHandles.size() != 0u)
            return false;
        for (const std::uint32_t handle : ent->m_dependencyHandles) {
            if (handle == 0u || handle == DRW::NoHandle)
                return false;
        }
        return true;
    };
    const auto actionAddGroups = [](std::size_t& groupCount,
                                   std::size_t count) {
        if (groupCount > DRW::kMaxDxfRawRecordGroups
            || count > DRW::kMaxDxfRawRecordGroups - groupCount)
            return false;
        groupCount += count;
        return true;
    };
    const auto actionAddString = [](std::size_t& stringBytes,
                                    std::size_t count) {
        if (stringBytes > DRW::kMaxDxfBinaryPayloadBytes
            || count > DRW::kMaxDxfBinaryPayloadBytes - stringBytes)
            return false;
        stringBytes += count;
        return true;
    };
    bool moveActionShape = ent->m_kind
            == DRW_DynamicBlockObject::Kind::MoveAction
        && ent->m_recordName == "BLOCKMOVEACTION"
        && actionPrefixValid(false);
    bool scaleActionShape = ent->m_kind
            == DRW_DynamicBlockObject::Kind::ScaleAction
        && ent->m_recordName == "BLOCKSCALEACTION"
        && actionPrefixValid(false);
    bool stretchActionShape = ent->m_kind
            == DRW_DynamicBlockObject::Kind::StretchAction
        && ent->m_recordName == "BLOCKSTRETCHACTION"
        && actionPrefixValid(false);
    std::size_t moveActionGroupCount = 17u;
    std::size_t scaleActionGroupCount = 17u;
    std::size_t stretchActionGroupCount = 17u;
    for (const std::size_t actionCount : {
             static_cast<std::size_t>(ent->m_actionCount),
             static_cast<std::size_t>(ent->m_dependencyCount)}) {
        moveActionShape = moveActionShape
            && actionAddGroups(moveActionGroupCount, actionCount);
        scaleActionShape = scaleActionShape
            && actionAddGroups(scaleActionGroupCount, actionCount);
        stretchActionShape = stretchActionShape
            && actionAddGroups(stretchActionGroupCount, actionCount);
    }
    std::size_t moveActionStringBytes = ent->m_elementName.size();
    std::size_t scaleActionStringBytes = ent->m_elementName.size();
    std::size_t stretchActionStringBytes = ent->m_elementName.size();
    for (const UTF8STRING& name : ent->m_connectionNames) {
        moveActionShape = moveActionShape
            && actionAddString(moveActionStringBytes, name.size());
        stretchActionShape = stretchActionShape
            && actionAddString(stretchActionStringBytes, name.size());
    }
    for (const UTF8STRING& name : ent->m_baseConnectionNames)
        scaleActionShape = scaleActionShape
            && actionAddString(scaleActionStringBytes, name.size());
    for (const UTF8STRING& name : ent->m_scaleConnectionNames)
        scaleActionShape = scaleActionShape
            && actionAddString(scaleActionStringBytes, name.size());
    moveActionShape = moveActionShape
        && ent->m_connectionCodes.size() == 2u
        && ent->m_connectionNames.size() == 2u
        && actionAddGroups(moveActionGroupCount, 8u)
        && std::isfinite(ent->m_actionOffsetX)
        && std::isfinite(ent->m_actionOffsetY)
        && ent->m_angleOffset == 0.0
        && moveActionGroupCount <= DRW::kMaxDxfRawRecordGroups;
    scaleActionShape = scaleActionShape
        && ent->m_baseConnectionCodes.size() == 2u
        && ent->m_baseConnectionNames.size() == 2u
        && ent->m_scaleConnectionCodes.size() == 3u
        && ent->m_scaleConnectionNames.size() == 3u
        && actionAddGroups(scaleActionGroupCount, 19u)
        && std::isfinite(ent->m_scaleOffset.x)
        && std::isfinite(ent->m_scaleOffset.y)
        && std::isfinite(ent->m_scaleOffset.z)
        && std::isfinite(ent->m_scaleBasePoint.x)
        && std::isfinite(ent->m_scaleBasePoint.y)
        && std::isfinite(ent->m_scaleBasePoint.z)
        && ent->m_angleOffset == 0.0
        && scaleActionGroupCount <= DRW::kMaxDxfRawRecordGroups;
    stretchActionShape = stretchActionShape
        && ent->m_connectionCodes.size() == 2u
        && ent->m_connectionNames.size() == 2u
        && ent->m_stretchPointCount >= 0
        && ent->m_stretchPointCount
            <= std::numeric_limits<std::int16_t>::max()
        && ent->m_stretchPoints.size()
            == static_cast<std::size_t>(ent->m_stretchPointCount)
        && ent->m_handleReferenceCount >= 0
        && ent->m_handleReferenceCount
            <= std::numeric_limits<std::int16_t>::max()
        && ent->m_handleReferenceHandles.size()
            == static_cast<std::size_t>(ent->m_handleReferenceCount)
        && ent->m_handleReferenceIndexCounts.size()
            == static_cast<std::size_t>(ent->m_handleReferenceCount)
        && ent->m_handleReferenceIndexes.size()
            == static_cast<std::size_t>(ent->m_handleReferenceCount)
        && ent->m_codeReferenceCount >= 0
        && ent->m_codeReferenceCount
            <= std::numeric_limits<std::int16_t>::max()
        && ent->m_codeReferenceCodes.size()
            == static_cast<std::size_t>(ent->m_codeReferenceCount)
        && ent->m_codeReferenceIndexCounts.size()
            == static_cast<std::size_t>(ent->m_codeReferenceCount)
        && ent->m_codeReferenceIndexes.size()
            == static_cast<std::size_t>(ent->m_codeReferenceCount)
        && actionAddGroups(stretchActionGroupCount, 11u)
        && std::isfinite(ent->m_actionOffsetX)
        && std::isfinite(ent->m_actionOffsetY)
        && ent->m_angleOffset == 0.0;
    for (const std::uint32_t handle : ent->m_handleReferenceHandles)
        if (handle == 0u || handle == DRW::NoHandle)
            stretchActionShape = false;
    for (const DRW_Coord& point : ent->m_stretchPoints) {
        if (!std::isfinite(point.x) || !std::isfinite(point.y)
            || point.z != 0.0)
            stretchActionShape = false;
        stretchActionShape = stretchActionShape
            && actionAddGroups(stretchActionGroupCount, 2u);
    }
    for (std::size_t index = 0u;
         index < ent->m_handleReferenceIndexes.size(); ++index) {
        const std::int32_t count = ent->m_handleReferenceIndexCounts[index];
        const auto& indexes = ent->m_handleReferenceIndexes[index];
        if (count < 0 || count > std::numeric_limits<std::int16_t>::max()
            || indexes.size() != static_cast<std::size_t>(count)) {
            stretchActionShape = false;
            continue;
        }
        stretchActionShape = stretchActionShape
            && actionAddGroups(stretchActionGroupCount, 2u)
            && actionAddGroups(stretchActionGroupCount, indexes.size());
    }
    for (std::size_t index = 0u;
         index < ent->m_codeReferenceIndexes.size(); ++index) {
        const std::int32_t count = ent->m_codeReferenceIndexCounts[index];
        const auto& indexes = ent->m_codeReferenceIndexes[index];
        if (count < 0 || count > std::numeric_limits<std::int16_t>::max()
            || indexes.size() != static_cast<std::size_t>(count)) {
            stretchActionShape = false;
            continue;
        }
        stretchActionShape = stretchActionShape
            && actionAddGroups(stretchActionGroupCount, 2u)
            && actionAddGroups(stretchActionGroupCount, indexes.size());
    }
    const bool moveAction = moveActionShape;
    const bool scaleAction = scaleActionShape;
    const bool stretchAction = stretchActionShape;
    bool lookupAction = ent->m_kind
            == DRW_DynamicBlockObject::Kind::LookupAction
        && ent->m_recordName == "BLOCKLOOKUPACTION"
        && version == DRW::AC1024 && actionPrefixValid(true)
        && ent->m_valueDouble == 0.0;
    std::size_t lookupActionGroupCount = 22u;
    std::size_t lookupActionStringBytes = ent->m_elementName.size();
    std::size_t lookupEntryCount = 0u;
    if (lookupAction) {
        if (ent->m_lookupRowCount < 0 || ent->m_lookupColumnCount < 0) {
            lookupAction = false;
        } else {
            const std::size_t rowCount = static_cast<std::size_t>(
                ent->m_lookupRowCount);
            const std::size_t columnCount = static_cast<std::size_t>(
                ent->m_lookupColumnCount);
            if (rowCount > DRW::kMaxDxfRawRecordGroups
                || columnCount > DRW::kMaxDxfRawRecordGroups
                || (rowCount != 0u
                    && columnCount > std::numeric_limits<std::size_t>::max()
                        / rowCount)) {
                lookupAction = false;
            } else {
                lookupEntryCount = rowCount * columnCount;
                lookupAction = lookupAction
                    && lookupEntryCount <= DRW::kMaxDxfRawRecordGroups
                    && ent->m_lookupExpressions.size() == lookupEntryCount
                    && ent->m_lookupConnectionCodes.size() == columnCount
                    && ent->m_lookupConnectionNames.size() == columnCount
                    && ent->m_lookupEntryFlags282.size() == columnCount
                    && ent->m_lookupEntryFlags281.size() == columnCount
                    && actionAddGroups(lookupActionGroupCount,
                        static_cast<std::size_t>(ent->m_actionCount))
                    && actionAddGroups(lookupActionGroupCount,
                        static_cast<std::size_t>(ent->m_dependencyCount))
                    && actionAddGroups(lookupActionGroupCount,
                        lookupEntryCount)
                    && columnCount <= DRW::kMaxDxfRawRecordGroups / 8u
                    && actionAddGroups(lookupActionGroupCount,
                        columnCount * 8u);
                for (const UTF8STRING& expression : ent->m_lookupExpressions)
                    lookupAction = lookupAction
                        && actionAddString(lookupActionStringBytes,
                                          expression.size());
                for (std::size_t column = 0u;
                     column < columnCount && lookupAction; ++column) {
                    const auto& codes = ent->m_lookupConnectionCodes[column];
                    const auto& names = ent->m_lookupConnectionNames[column];
                    lookupAction = codes.size() == 3u && names.size() == 2u;
                    for (const UTF8STRING& name : names)
                        lookupAction = lookupAction
                            && actionAddString(lookupActionStringBytes,
                                              name.size());
                }
            }
        }
    }
    const bool twoPointParameterVersions =
        (ent->m_major == 29u && ent->m_minor == 2u
            && ent->m_elementMajor == 29u && ent->m_elementMinor == 2u)
        || (ent->m_major == 33u && ent->m_minor == 29u
            && ent->m_elementMajor == 33u && ent->m_elementMinor == 29u);
    const bool flipParameter = ent->m_kind
            == DRW_DynamicBlockObject::Kind::FlipParameter
        && ent->m_recordName == "BLOCKFLIPPARAMETER";
    const bool linearParameter = ent->m_kind
            == DRW_DynamicBlockObject::Kind::LinearParameter
        && ent->m_recordName == "BLOCKLINEARPARAMETER";
    const bool horizontalConstraintParameter = ent->m_kind
            == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
        && ent->m_recordName == "BLOCKHORIZONTALCONSTRAINTPARAMETER";
    const bool verticalConstraintParameter = ent->m_kind
            == DRW_DynamicBlockObject::Kind::VerticalConstraintParameter
        && ent->m_recordName == "BLOCKVERTICALCONSTRAINTPARAMETER";
    const bool constraintParameter = horizontalConstraintParameter
        || verticalConstraintParameter;
    std::size_t twoPointGroupCount = 31u;
    std::size_t twoPointStringBytes = ent->m_elementName.size();
    bool twoPointParameterShape =
        (flipParameter || linearParameter || constraintParameter)
        && ent->m_twoPointPropertyCodes.size()
            == ent->m_twoPointPropertyNames.size();
    const auto addTwoPointStringBytes = [&](std::size_t bytes) {
        if (bytes > DRW::kMaxDxfBinaryPayloadBytes - twoPointStringBytes)
            return false;
        twoPointStringBytes += bytes;
        return true;
    };
    twoPointParameterShape = twoPointParameterShape
        && twoPointStringBytes <= DRW::kMaxDxfBinaryPayloadBytes;
    for (std::size_t property = 0u;
         property < ent->m_twoPointPropertyCodes.size()
             && twoPointParameterShape;
         ++property) {
        const auto& codes = ent->m_twoPointPropertyCodes[property];
        const auto& names = ent->m_twoPointPropertyNames[property];
        if (codes.size() != names.size()
            || codes.size() > static_cast<std::size_t>(
                   std::numeric_limits<std::int16_t>::max())
            || twoPointGroupCount >= DRW::kMaxDxfRawRecordGroups
            || codes.size() > (DRW::kMaxDxfRawRecordGroups
                - twoPointGroupCount - 1u) / 2u) {
            twoPointParameterShape = false;
            break;
        }
        twoPointGroupCount += 1u + codes.size() * 2u;
        for (const UTF8STRING& name : names) {
            if (!addTwoPointStringBytes(name.size())) {
                twoPointParameterShape = false;
                break;
            }
        }
    }
    const auto addTwoPointGroups = [&](std::size_t count) {
        if (twoPointGroupCount > DRW::kMaxDxfRawRecordGroups
            || count > DRW::kMaxDxfRawRecordGroups - twoPointGroupCount)
            return false;
        twoPointGroupCount += count;
        return true;
    };
    for (const auto& application : ent->appData) {
        if (!addTwoPointGroups(application.size()))
            twoPointParameterShape = false;
    }
    if (!addTwoPointGroups(ent->extData.size()))
        twoPointParameterShape = false;
    if (flipParameter) {
        twoPointParameterShape = twoPointParameterShape
            && addTwoPointGroups(10u)
            && addTwoPointStringBytes(ent->m_flipCaption.size())
            && addTwoPointStringBytes(ent->m_flipDescription.size())
            && addTwoPointStringBytes(ent->m_flipBaseStateName.size())
            && addTwoPointStringBytes(ent->m_flipFlippedStateName.size())
            && addTwoPointStringBytes(ent->m_flipTooltip.size())
            && std::isfinite(ent->m_flipCaptionLocation.x)
            && std::isfinite(ent->m_flipCaptionLocation.y)
            && std::isfinite(ent->m_flipCaptionLocation.z);
    } else if (linearParameter) {
        twoPointParameterShape = twoPointParameterShape
            && ent->m_linearDeclaredValueCount
                == ent->m_linearValues.size()
            && ent->m_linearValues.size()
                <= static_cast<std::size_t>(
                       std::numeric_limits<std::int16_t>::max())
            && addTwoPointGroups(10u + ent->m_linearValues.size())
            && addTwoPointStringBytes(ent->m_linearDistanceName.size())
            && addTwoPointStringBytes(
                ent->m_linearDistanceDescription.size())
            && addTwoPointStringBytes(
                ent->m_parameterValueDescription.size())
            && std::isfinite(ent->m_linearDistance)
            && std::isfinite(ent->m_linearValue141)
            && std::isfinite(ent->m_linearValue142)
            && std::isfinite(ent->m_linearValue143)
            && std::all_of(ent->m_linearValues.begin(),
                ent->m_linearValues.end(),
                [](double value) { return std::isfinite(value); });
    } else if (constraintParameter) {
        const std::uint32_t dependencyOutput = remapObjectHandle(
            ent->m_constraintDependencyHandle);
        twoPointParameterShape = twoPointParameterShape
            && ent->m_constraintDependencyHandle != 0u
            && ent->m_constraintDependencyHandle != DRW::NoHandle
            && dependencyOutput != 0u && dependencyOutput != DRW::NoHandle
            && ent->m_constraintDeclaredValueCount
                == ent->m_constraintValues.size()
            && ent->m_constraintValues.size()
                <= static_cast<std::size_t>(
                       std::numeric_limits<std::int16_t>::max())
            && addTwoPointGroups(13u + ent->m_constraintValues.size())
            && addTwoPointStringBytes(ent->m_constraintExpressionName.size())
            && addTwoPointStringBytes(
                ent->m_constraintExpressionDescription.size())
            && addTwoPointStringBytes(
                ent->m_parameterValueDescription.size())
            && std::isfinite(ent->m_constraintValue)
            && std::isfinite(ent->m_constraintMinimum)
            && std::isfinite(ent->m_constraintMaximum)
            && std::isfinite(ent->m_constraintIncrement)
            && std::all_of(ent->m_constraintValues.begin(),
                ent->m_constraintValues.end(),
                [](double value) { return std::isfinite(value); });
    }
    const bool twoPointParameter = twoPointParameterRecord
        && ent->m_bodyFullyDecoded && ent->m_evalExprParsed
        && ent->m_elementParsed && ent->m_nodeId <= static_cast<std::uint32_t>(
               std::numeric_limits<std::int32_t>::max())
        && (ent->m_parentId == DRW::NoHandle
            || ent->m_parentId
                == std::numeric_limits<std::uint32_t>::max())
        && twoPointParameterVersions && ent->m_valueCode == -9999
        && !ent->m_hasValueDouble && ent->m_valueHandle == 0u
        && twoPointParameterShape
        && std::isfinite(ent->m_firstPoint.x)
        && std::isfinite(ent->m_firstPoint.y)
        && std::isfinite(ent->m_firstPoint.z)
        && std::isfinite(ent->m_secondPoint.x)
        && std::isfinite(ent->m_secondPoint.y)
        && std::isfinite(ent->m_secondPoint.z);
    const bool gripLocationNoValue = ent->m_valueCode == -9999
        && !ent->m_hasValueDouble && ent->m_valueDouble == 0.0;
    const bool gripLocationDoubleValue = ent->m_valueCode == 40
        && ent->m_hasValueDouble && std::isfinite(ent->m_valueDouble);
    const bool gripLocation = ent->m_kind
            == DRW_DynamicBlockObject::Kind::GripLocationComponent
        && ent->m_recordName == gripRecordName
        && version == DRW::AC1024 && ent->m_bodyFullyDecoded
        && ent->m_evalExprParsed && ent->m_nodeId <= static_cast<std::uint32_t>(
               std::numeric_limits<std::int32_t>::max())
        && ent->m_major == 29u && ent->m_minor == 2u
        && (gripLocationNoValue || gripLocationDoubleValue)
        && ent->m_valueHandle == 0
        && (ent->m_parentId == 0u
            || ent->m_parentId == std::numeric_limits<std::uint32_t>::max())
        && !ent->m_gripExpr.empty()
        && ent->m_gripExpr.size() <= DRW::kMaxDxfBinaryPayloadBytes
        && ent->reactorHandles.empty();
    const bool visibilityGripNoValue = ent->m_valueCode == -9999
        && !ent->m_hasValueDouble && ent->m_valueDouble == 0.0;
    const bool visibilityGrip = ent->m_kind
            == DRW_DynamicBlockObject::Kind::Grip
        && ent->m_recordName == visibilityGripRecordName
        && version == DRW::AC1024 && ent->m_bodyFullyDecoded
        && ent->m_evalExprParsed && ent->m_nodeId <= static_cast<std::uint32_t>(
               std::numeric_limits<std::int32_t>::max())
        && (ent->m_parentId == DRW::NoHandle
            || ent->m_parentId
                == std::numeric_limits<std::uint32_t>::max())
        && ent->m_major == 29u && ent->m_minor == 2u
        && visibilityGripNoValue
        && ent->m_valueHandle == 0
        && ent->m_elementParsed && !ent->m_elementName.empty()
        && ent->m_elementName.size() <= DRW::kMaxDxfBinaryPayloadBytes
        && ent->m_elementMajor == 29u && ent->m_elementMinor == 2u
        && std::isfinite(ent->m_gripLocation.x)
        && std::isfinite(ent->m_gripLocation.y)
        && std::isfinite(ent->m_gripLocation.z)
        && ent->m_gripCombinedState == 0
        && !ent->m_gripHasOrientation
        && ent->m_gripOrientation.x == 0.0
        && ent->m_gripOrientation.y == 0.0
        && ent->m_gripOrientation.z == 0.0
        && ent->reactorHandles.empty();
    const bool isAlignmentGrip =
        ent->m_recordName == "BLOCKALIGNMENTGRIP";
    const bool isFlipGrip = ent->m_recordName == "BLOCKFLIPGRIP";
    const bool isLinearGrip = ent->m_recordName == "BLOCKLINEARGRIP";
    const bool orientedGripVersions =
        (ent->m_major == 29u && ent->m_minor == 2u
            && ent->m_elementMajor == 29u && ent->m_elementMinor == 2u)
        || (ent->m_major == 33u && ent->m_minor == 29u
            && ent->m_elementMajor == 33u && ent->m_elementMinor == 29u);
    const bool orientedGrip = ent->m_kind
            == DRW_DynamicBlockObject::Kind::Grip
        && (isAlignmentGrip || isFlipGrip || isLinearGrip)
        && version == DRW::AC1024 && ent->m_bodyFullyDecoded
        && ent->m_evalExprParsed && ent->m_nodeId <= static_cast<std::uint32_t>(
               std::numeric_limits<std::int32_t>::max())
        && (ent->m_parentId == DRW::NoHandle
            || ent->m_parentId
                == std::numeric_limits<std::uint32_t>::max())
        && orientedGripVersions && ent->m_valueCode == -9999
        && !ent->m_hasValueDouble && ent->m_valueHandle == 0u
        && ent->m_elementParsed && !ent->m_elementName.empty()
        && ent->m_gripHasOrientation
        && std::isfinite(ent->m_gripLocation.x)
        && std::isfinite(ent->m_gripLocation.y)
        && std::isfinite(ent->m_gripLocation.z)
        && std::isfinite(ent->m_gripOrientation.x)
        && std::isfinite(ent->m_gripOrientation.y)
        && std::isfinite(ent->m_gripOrientation.z)
        && (isFlipGrip || ent->m_gripCombinedState == 0)
        && ent->reactorHandles.empty();
    const std::size_t maxVisibilityGroups =
        DRW::kMaxDxfRawRecordGroups;
    bool visibilityParameter = ent->m_kind
            == DRW_DynamicBlockObject::Kind::VisibilityParameter
        && ent->m_recordName == "BLOCKVISIBILITYPARAMETER"
        && version == DRW::AC1024 && ent->m_bodyFullyDecoded
        && ent->m_evalExprParsed
        && ent->m_nodeId <= static_cast<std::uint32_t>(
               std::numeric_limits<std::int32_t>::max())
        // Accept both the legacy direct-model sentinel and DWG's unsigned -1.
        && (ent->m_parentId == DRW::NoHandle
            || ent->m_parentId
                == std::numeric_limits<std::uint32_t>::max())
        && ent->m_major == 29u && ent->m_minor == 2u
        && ent->m_valueCode == -9999 && !ent->m_hasValueDouble
        && ent->m_valueDouble == 0.0 && ent->m_valueHandle == 0
        && ent->m_elementParsed && !ent->m_elementName.empty()
        && ent->m_elementName.size() <= DRW::kMaxDxfBinaryPayloadBytes
        && ent->m_elementMajor == 29u && ent->m_elementMinor == 2u
        && ent->m_propertyInfoCount >= 0
        && static_cast<std::size_t>(ent->m_propertyInfoCount)
            <= maxVisibilityGroups
        // The DXF projection carries only the property-info counts. Keep
        // records with unrepresented code/name pairs raw-only.
        && ent->m_propertyInfo1Count == 0
        && ent->m_propertyInfo1Codes.empty()
        && ent->m_propertyInfo1Names.empty()
        && ent->m_propertyInfo2Count == 0
        && ent->m_propertyInfo2Codes.empty()
        && ent->m_propertyInfo2Names.empty()
        && std::isfinite(ent->m_defPoint.x)
        && std::isfinite(ent->m_defPoint.y)
        && std::isfinite(ent->m_defPoint.z)
        && !ent->m_visibilityName.empty()
        && ent->m_visibilityName.size() <= DRW::kMaxDxfBinaryPayloadBytes
        && ent->m_visibilityDescription.size()
            <= DRW::kMaxDxfBinaryPayloadBytes
        && ent->m_blockCount > 0
        && static_cast<std::size_t>(ent->m_blockCount)
            == ent->m_blockHandles.size()
        && ent->m_blockHandles.size() <= maxVisibilityGroups
        && ent->m_stateCount > 0
        && static_cast<std::size_t>(ent->m_stateCount)
            == ent->m_stateNames.size()
        && ent->m_stateNames.size() == ent->m_stateBlockHandles.size()
        && ent->m_stateNames.size() == ent->m_stateParameterHandles.size()
        && ent->m_stateNames.size() <= maxVisibilityGroups
        && ent->reactorHandles.empty();
    if (visibilityParameter) {
        std::size_t visibilityGroupCount = 25u;
        std::unordered_set<std::uint32_t> flatBlockHandles;
        flatBlockHandles.reserve(ent->m_blockHandles.size());
        std::unordered_map<std::uint32_t, std::uint32_t> outputTargets;
        outputTargets.reserve(ent->m_blockHandles.size());
        const auto addOutputTarget = [&outputTargets](
                std::uint32_t source, std::uint32_t target) {
            const auto inserted = outputTargets.emplace(target, source);
            return inserted.second || inserted.first->second == source;
        };
        for (std::size_t index = 0u;
             index < ent->m_blockHandles.size() && visibilityParameter;
             ++index) {
            const std::uint32_t source = ent->m_blockHandles[index];
            const std::uint32_t target = remapObjectHandle(source);
            if (source == 0u || source == DRW::NoHandle || target == 0u
                || target == DRW::NoHandle
                || !flatBlockHandles.insert(source).second
                || !addOutputTarget(source, target)
                || visibilityGroupCount >= maxVisibilityGroups) {
                visibilityParameter = false;
                break;
            }
            ++visibilityGroupCount;
        }
        if (visibilityParameter) {
            if (visibilityGroupCount >= maxVisibilityGroups)
                visibilityParameter = false;
            else
                ++visibilityGroupCount; // DXF 92: state count
        }
        std::unordered_set<std::string> stateNames;
        stateNames.reserve(ent->m_stateNames.size());
        for (std::size_t stateIndex = 0u;
             stateIndex < ent->m_stateNames.size() && visibilityParameter;
             ++stateIndex) {
            const std::string& stateName = ent->m_stateNames[stateIndex];
            const auto& blockHandles = ent->m_stateBlockHandles[stateIndex];
            const auto& parameterHandles =
                ent->m_stateParameterHandles[stateIndex];
            if (stateName.empty()
                || stateName.size() > DRW::kMaxDxfBinaryPayloadBytes
                || !stateNames.insert(stateName).second
                || visibilityGroupCount > maxVisibilityGroups - 3u
                || blockHandles.size()
                    > maxVisibilityGroups - visibilityGroupCount - 3u
                || parameterHandles.size()
                    > maxVisibilityGroups - visibilityGroupCount - 3u
                        - blockHandles.size()) {
                visibilityParameter = false;
                break;
            }
            visibilityGroupCount += 3u;
            visibilityGroupCount += blockHandles.size();
            visibilityGroupCount += parameterHandles.size();
            std::unordered_set<std::uint32_t> stateBlockHandles;
            stateBlockHandles.reserve(blockHandles.size());
            for (const std::uint32_t source : blockHandles) {
                const std::uint32_t target = remapObjectHandle(source);
                if (source == 0u || source == DRW::NoHandle || target == 0u
                    || target == DRW::NoHandle
                    || std::find(ent->m_blockHandles.begin(),
                                 ent->m_blockHandles.end(), source)
                        == ent->m_blockHandles.end()) {
                    visibilityParameter = false;
                    break;
                }
                if (!stateBlockHandles.insert(source).second) {
                    visibilityParameter = false;
                    break;
                }
            }
            std::unordered_set<std::uint32_t> stateParameterHandles;
            stateParameterHandles.reserve(parameterHandles.size());
            for (const std::uint32_t source : parameterHandles) {
                const std::uint32_t target = remapObjectHandle(source);
                if (source == 0u || source == DRW::NoHandle || target == 0u
                    || target == DRW::NoHandle
                    || flatBlockHandles.count(source) != 0u
                    || !addOutputTarget(source, target)
                    || !stateParameterHandles.insert(source).second) {
                    visibilityParameter = false;
                    break;
                }
            }
        }
    }
    if (!purgePreventer && !parameterDependencyBody && !proxyNode
        && !basePointParameter && !alignmentParameter && !flipAction
        && !moveAction && !scaleAction && !stretchAction
        && !lookupAction
        && !twoPointParameter
        && !gripLocation
        && !visibilityGrip
        && !orientedGrip && !visibilityParameter)
        return failDxfWrite();

    RecordStateScope state(*this, ent);
    const std::uint32_t emittedHandle = remapObjectHandle(ent->handle);
    const std::uint32_t emittedOwner =
        remapObjectHandle(static_cast<std::uint32_t>(ent->parentHandle));
    if (emittedHandle == 0 || emittedOwner == 0
        || isDxfFixedOutputHandle(emittedHandle)
        || !reserveHandle(emittedHandle)) {
        return failDxfWrite();
    }

    DxfWriterRecordScope record(*writer);
    bool written = writer->writeString(0, ent->m_recordName)
        && writer->writeString(5, toHexStr(emittedHandle))
        && writeTableEntryAppData(*ent)
        && writer->writeString(330, toHexStr(emittedOwner));
    const auto writeActionPrefix = [&]() {
        bool prefixWritten = writer->writeString(100, "AcDbEvalExpr")
            && writer->writeInt32(90,
                static_cast<std::int32_t>(ent->m_nodeId))
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeString(100, "AcDbBlockElement")
            && writer->writeUtf8String(300, ent->m_elementName)
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeInt32(1071, ent->m_eed1071)
            && writer->writeString(100, "AcDbBlockAction")
            && writer->writeInt16(70,
                static_cast<std::int16_t>(ent->m_actionCount));
        for (const std::int32_t actionIndex : ent->m_actionIndexes)
            prefixWritten = prefixWritten
                && writer->writeInt32(91, actionIndex);
        prefixWritten = prefixWritten
            && writer->writeInt16(71,
                static_cast<std::int16_t>(ent->m_dependencyCount));
        for (const std::uint32_t handle : ent->m_dependencyHandles) {
            prefixWritten = prefixWritten
                && writer->writeString(330, toHexStr(
                    remapObjectHandle(handle)));
        }
        return prefixWritten
            && writer->writeDouble(1010, ent->m_displayLocation.x)
            && writer->writeDouble(1020, ent->m_displayLocation.y)
            && writer->writeDouble(1030, ent->m_displayLocation.z);
    };
    if (written && purgePreventer) {
        written = writer->writeString(100, purgeSubclassName)
            && writer->writeInt16(70,
                static_cast<std::int16_t>(ent->m_purgeFlag));
    } else if (written && parameterDependencyBody) {
        written = writer->writeString(100, "AcDbAssocDependencyBody")
            && writer->writeInt32(90, ent->m_adbVersion)
            && writer->writeString(100,
                "AcDbImpAssocDimDependencyBodyBase")
            && writer->writeInt32(90, ent->m_dimensionBaseVersion)
            && writer->writeUtf8String(1, ent->m_dependencyName)
            && writer->writeString(100,
                "AcDbBlockParameterDependencyBody")
            && writer->writeInt32(90, ent->m_classVersion);
    } else if (written && proxyNode) {
        written = writer->writeString(100, "AcDbEvalExpr")
            && writer->writeInt32(90,
                static_cast<std::int32_t>(ent->m_nodeId))
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29);
    } else if (written && basePointParameter) {
        written = writer->writeString(100, "AcDbEvalExpr")
            && writer->writeInt32(90,
                static_cast<std::int32_t>(ent->m_nodeId))
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeString(100, "AcDbBlockElement")
            && writer->writeUtf8String(300, ent->m_elementName)
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeInt32(1071, ent->m_eed1071)
            && writer->writeString(100, "AcDbBlockParameter")
            && writer->writeInt16(280,
                static_cast<std::int16_t>(ent->m_showProperties ? 1 : 0))
            && writer->writeInt16(281,
                static_cast<std::int16_t>(ent->m_chainActions ? 1 : 0))
            && writer->writeString(100, "AcDbBlock1PtParameter")
            && writer->writeDouble(1010, ent->m_defPoint.x)
            && writer->writeDouble(1020, ent->m_defPoint.y)
            && writer->writeDouble(1030, ent->m_defPoint.z)
            && writer->writeInt32(93, ent->m_parameterValue93)
            && writer->writeInt16(170, ent->m_parameterValue170)
            && writer->writeInt16(171, ent->m_parameterValue171)
            && writer->writeString(100,
                "AcDbBlockBasepointParameter")
            && writer->writeDouble(1011, ent->m_point.x)
            && writer->writeDouble(1021, ent->m_point.y)
            && writer->writeDouble(1031, ent->m_point.z)
            && writer->writeDouble(1012, ent->m_basePoint.x)
            && writer->writeDouble(1022, ent->m_basePoint.y)
            && writer->writeDouble(1032, ent->m_basePoint.z);
    } else if (written && alignmentParameter) {
        written = writer->writeString(100, "AcDbEvalExpr")
            && writer->writeInt32(90,
                static_cast<std::int32_t>(ent->m_nodeId))
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeString(100, "AcDbBlockElement")
            && writer->writeUtf8String(300, ent->m_elementName)
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeInt32(1071, ent->m_eed1071)
            && writer->writeString(100, "AcDbBlockParameter")
            && writer->writeInt16(280,
                static_cast<std::int16_t>(ent->m_showProperties ? 1 : 0))
            && writer->writeInt16(281,
                static_cast<std::int16_t>(ent->m_chainActions ? 1 : 0))
            && writer->writeString(100, "AcDbBlock2PtParameter")
            && writer->writeDouble(1010, ent->m_firstPoint.x)
            && writer->writeDouble(1020, ent->m_firstPoint.y)
            && writer->writeDouble(1030, ent->m_firstPoint.z)
            && writer->writeDouble(1011, ent->m_secondPoint.x)
            && writer->writeDouble(1021, ent->m_secondPoint.y)
            && writer->writeDouble(1031, ent->m_secondPoint.z)
            && writer->writeInt16(170, 4);
        for (const std::int32_t stateValue : ent->m_propertyStates)
            written = written && writer->writeInt32(91, stateValue);
        for (std::size_t property = 0u;
             property < ent->m_twoPointPropertyCodes.size() && written;
             ++property) {
            const auto& codes = ent->m_twoPointPropertyCodes[property];
            const auto& names = ent->m_twoPointPropertyNames[property];
            const int countCode = 171 + static_cast<int>(property);
            const int connectionCode = 92 + static_cast<int>(property);
            const int connectionNameCode = 301 + static_cast<int>(property);
            written = writer->writeInt16(countCode,
                static_cast<std::int16_t>(codes.size()));
            for (std::size_t index = 0u;
                 index < codes.size() && written; ++index) {
                written = writer->writeInt32(connectionCode, codes[index])
                    && writer->writeUtf8String(
                        connectionNameCode, names[index]);
            }
        }
        written = written
            && writer->writeInt16(177, ent->m_parameterBaseLocation)
            && writer->writeString(100,
                "AcDbBlockAlignmentParameter")
            && writer->writeInt16(280,
                static_cast<std::int16_t>(
                    ent->m_alignPerpendicular ? 1 : 0));
    } else if (written && flipAction) {
        written = writer->writeString(100, "AcDbEvalExpr")
            && writer->writeInt32(90,
                static_cast<std::int32_t>(ent->m_nodeId))
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeString(100, "AcDbBlockElement")
            && writer->writeUtf8String(300, ent->m_elementName)
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeInt32(1071, ent->m_eed1071)
            && writer->writeString(100, "AcDbBlockAction")
            && writer->writeInt16(70,
                static_cast<std::int16_t>(ent->m_actionCount));
        for (const std::int32_t actionIndex : ent->m_actionIndexes)
            written = written && writer->writeInt32(91, actionIndex);
        written = written && writer->writeInt16(71,
            static_cast<std::int16_t>(ent->m_dependencyCount));
        for (const std::uint32_t handle : ent->m_dependencyHandles) {
            written = written
                && writer->writeString(330, toHexStr(
                    remapObjectHandle(handle)));
        }
        written = written
            && writer->writeDouble(1010, ent->m_displayLocation.x)
            && writer->writeDouble(1020, ent->m_displayLocation.y)
            && writer->writeDouble(1030, ent->m_displayLocation.z)
            && writer->writeString(100, "AcDbBlockFlipAction");
        for (std::size_t index = 0u;
             index < ent->m_connectionCodes.size() && written; ++index) {
            written = writer->writeInt32(
                92 + static_cast<int>(index), ent->m_connectionCodes[index]);
        }
        for (std::size_t index = 0u;
             index < ent->m_connectionNames.size() && written; ++index) {
            written = writer->writeUtf8String(
                301 + static_cast<int>(index), ent->m_connectionNames[index]);
        }
    } else if (written && moveAction) {
        written = writeActionPrefix()
            && writer->writeString(100, "AcDbBlockMoveAction")
            && writer->writeInt32(92, ent->m_connectionCodes[0])
            && writer->writeUtf8String(301, ent->m_connectionNames[0])
            && writer->writeInt32(93, ent->m_connectionCodes[1])
            && writer->writeUtf8String(302, ent->m_connectionNames[1])
            && writer->writeDouble(140, ent->m_actionOffsetX)
            && writer->writeDouble(141, ent->m_actionOffsetY)
            // LibreDWG's DXF schema emits the fixed Action XY type here.
            && writer->writeInt16(280, 1);
    } else if (written && scaleAction) {
        written = writeActionPrefix()
            && writer->writeString(100, "AcDbBlockActionWithBasePt")
            && writer->writeInt32(92, ent->m_baseConnectionCodes[0])
            && writer->writeInt32(93, ent->m_baseConnectionCodes[1])
            && writer->writeUtf8String(301,
                ent->m_baseConnectionNames[0])
            && writer->writeUtf8String(302,
                ent->m_baseConnectionNames[1])
            && writer->writeDouble(1011, ent->m_scaleOffset.x)
            && writer->writeDouble(1021, ent->m_scaleOffset.y)
            && writer->writeDouble(1031, ent->m_scaleOffset.z)
            && writer->writeInt16(280,
                static_cast<std::int16_t>(ent->m_scaleDependent ? 1 : 0))
            && writer->writeDouble(1012, ent->m_scaleBasePoint.x)
            && writer->writeDouble(1022, ent->m_scaleBasePoint.y)
            && writer->writeDouble(1032, ent->m_scaleBasePoint.z)
            && writer->writeString(100, "AcDbBlockScaleAction")
            && writer->writeInt32(94, ent->m_scaleConnectionCodes[0])
            && writer->writeInt32(95, ent->m_scaleConnectionCodes[1])
            && writer->writeInt32(96, ent->m_scaleConnectionCodes[2])
            && writer->writeUtf8String(303,
                ent->m_scaleConnectionNames[0])
            && writer->writeUtf8String(304,
                ent->m_scaleConnectionNames[1])
            && writer->writeUtf8String(305,
                ent->m_scaleConnectionNames[2]);
    } else if (written && stretchAction) {
        written = writeActionPrefix()
            && writer->writeString(100, "AcDbBlockStretchAction")
            && writer->writeInt32(92, ent->m_connectionCodes[0])
            && writer->writeUtf8String(301, ent->m_connectionNames[0])
            && writer->writeInt32(93, ent->m_connectionCodes[1])
            && writer->writeUtf8String(302, ent->m_connectionNames[1])
            && writer->writeInt16(72,
                static_cast<std::int16_t>(ent->m_stretchPointCount));
        for (const DRW_Coord& point : ent->m_stretchPoints) {
            written = written && writer->writeDouble(1011, point.x)
                && writer->writeDouble(1021, point.y);
        }
        written = written && writer->writeInt16(73,
            static_cast<std::int16_t>(ent->m_handleReferenceCount));
        for (std::size_t index = 0u;
             index < ent->m_handleReferenceHandles.size() && written;
             ++index) {
            written = writer->writeString(331, toHexStr(
                    remapObjectHandle(
                        ent->m_handleReferenceHandles[index])))
                && writer->writeInt16(74,
                    static_cast<std::int16_t>(
                        ent->m_handleReferenceIndexCounts[index]));
            for (const std::int32_t value :
                 ent->m_handleReferenceIndexes[index]) {
                written = written && writer->writeInt32(94, value);
            }
        }
        written = written && writer->writeInt16(75,
            static_cast<std::int16_t>(ent->m_codeReferenceCount));
        for (std::size_t index = 0u;
             index < ent->m_codeReferenceCodes.size() && written; ++index) {
            written = writer->writeInt32(95,
                    ent->m_codeReferenceCodes[index])
                && writer->writeInt16(76,
                    static_cast<std::int16_t>(
                        ent->m_codeReferenceIndexCounts[index]));
            for (const std::int32_t value :
                 ent->m_codeReferenceIndexes[index]) {
                written = written && writer->writeInt32(94, value);
            }
        }
        written = written
            && writer->writeDouble(140, ent->m_actionOffsetX)
            && writer->writeDouble(141, ent->m_actionOffsetY)
            && writer->writeInt16(280, 1);
    } else if (written && lookupAction) {
        written = writeActionPrefix()
            && writer->writeString(100, "AcDbBlockLookupAction")
            && writer->writeInt32(92, ent->m_lookupRowCount)
            && writer->writeInt32(93, ent->m_lookupColumnCount)
            && writer->writeUtf8String(301, "");
        for (const UTF8STRING& expression : ent->m_lookupExpressions)
            written = written && writer->writeUtf8String(302, expression);
        for (std::size_t column = 0u;
             column < ent->m_lookupConnectionCodes.size() && written;
             ++column) {
            const auto& codes = ent->m_lookupConnectionCodes[column];
            const auto& names = ent->m_lookupConnectionNames[column];
            written = writer->writeUtf8String(303, "")
                && writer->writeInt32(94, codes[0])
                && writer->writeInt32(95, codes[1])
                && writer->writeInt32(96, codes[2])
                && writer->writeInt16(282,
                    static_cast<std::int16_t>(
                        ent->m_lookupEntryFlags282[column] ? 1 : 0))
                && writer->writeUtf8String(305, names[0])
                && writer->writeInt16(281,
                    static_cast<std::int16_t>(
                        ent->m_lookupEntryFlags281[column] ? 1 : 0))
                && writer->writeUtf8String(304, names[1]);
        }
        written = written
            && writer->writeInt16(280,
                static_cast<std::int16_t>(ent->m_lookupFlag280 ? 1 : 0));
    } else if (written && twoPointParameter) {
        written = writer->writeString(100, "AcDbEvalExpr")
            && writer->writeInt32(90,
                static_cast<std::int32_t>(ent->m_nodeId))
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeString(100, "AcDbBlockElement")
            && writer->writeUtf8String(300, ent->m_elementName)
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeInt32(1071, ent->m_eed1071)
            && writer->writeString(100, "AcDbBlockParameter")
            && writer->writeInt16(280,
                static_cast<std::int16_t>(ent->m_showProperties ? 1 : 0))
            && writer->writeInt16(281,
                static_cast<std::int16_t>(ent->m_chainActions ? 1 : 0))
            && writer->writeString(100, "AcDbBlock2PtParameter")
            && writer->writeDouble(1010, ent->m_firstPoint.x)
            && writer->writeDouble(1020, ent->m_firstPoint.y)
            && writer->writeDouble(1030, ent->m_firstPoint.z)
            && writer->writeDouble(1011, ent->m_secondPoint.x)
            && writer->writeDouble(1021, ent->m_secondPoint.y)
            && writer->writeDouble(1031, ent->m_secondPoint.z)
            && writer->writeInt16(170, 4);
        for (const std::int32_t stateValue : ent->m_propertyStates)
            written = written && writer->writeInt32(91, stateValue);
        for (std::size_t property = 0u;
             property < ent->m_twoPointPropertyCodes.size() && written;
             ++property) {
            const auto& codes = ent->m_twoPointPropertyCodes[property];
            const auto& names = ent->m_twoPointPropertyNames[property];
            written = writer->writeInt16(
                171 + static_cast<int>(property),
                static_cast<std::int16_t>(codes.size()));
            for (std::size_t index = 0u;
                 index < codes.size() && written; ++index) {
                written = writer->writeInt32(
                        92 + static_cast<int>(property), codes[index])
                    && writer->writeUtf8String(
                        301 + static_cast<int>(property), names[index]);
            }
        }
        written = written
            && writer->writeInt16(177, ent->m_parameterBaseLocation);
        if (written && flipParameter) {
            written = writer->writeString(100, "AcDbBlockFlipParameter")
                && writer->writeUtf8String(305, ent->m_flipCaption)
                && writer->writeUtf8String(306, ent->m_flipDescription)
                && writer->writeUtf8String(307, ent->m_flipBaseStateName)
                && writer->writeUtf8String(308,
                    ent->m_flipFlippedStateName)
                && writer->writeDouble(1012,
                    ent->m_flipCaptionLocation.x)
                && writer->writeDouble(1022,
                    ent->m_flipCaptionLocation.y)
                && writer->writeDouble(1032,
                    ent->m_flipCaptionLocation.z)
                && writer->writeInt32(96, ent->m_flipValue96)
                && writer->writeUtf8String(309, ent->m_flipTooltip);
        } else if (written && linearParameter) {
            written = writer->writeString(100, "AcDbBlockLinearParameter")
                && writer->writeUtf8String(305, ent->m_linearDistanceName)
                && writer->writeUtf8String(
                    306, ent->m_linearDistanceDescription)
                && writer->writeDouble(140, ent->m_linearDistance)
                && writer->writeUtf8String(
                    307, ent->m_parameterValueDescription)
                && writer->writeInt32(96, ent->m_linearValue96)
                && writer->writeDouble(141, ent->m_linearValue141)
                && writer->writeDouble(142, ent->m_linearValue142)
                && writer->writeDouble(143, ent->m_linearValue143)
                && writer->writeInt16(175,
                    static_cast<std::int16_t>(
                        ent->m_linearDeclaredValueCount));
            for (const double value : ent->m_linearValues)
                written = written && writer->writeDouble(144, value);
        } else if (written && constraintParameter) {
            written = writer->writeString(100,
                    "AcDbBlockConstraintParameter")
                && writer->writeString(330, toHexStr(
                    remapObjectHandle(ent->m_constraintDependencyHandle)))
                && writer->writeString(100,
                    "AcDbBlockLinearConstraintParameter")
                && writer->writeUtf8String(
                    305, ent->m_constraintExpressionName)
                && writer->writeUtf8String(
                    306, ent->m_constraintExpressionDescription)
                && writer->writeDouble(140, ent->m_constraintValue)
                && writer->writeUtf8String(
                    307, ent->m_parameterValueDescription)
                && writer->writeInt32(96,
                    ent->m_constraintValueSetFlags)
                && writer->writeDouble(128, ent->m_constraintMinimum)
                && writer->writeDouble(129, ent->m_constraintMaximum)
                && writer->writeDouble(130, ent->m_constraintIncrement)
                && writer->writeInt16(175,
                    static_cast<std::int16_t>(
                        ent->m_constraintDeclaredValueCount));
            for (const double value : ent->m_constraintValues)
                written = written && writer->writeDouble(131, value);
            written = written && writer->writeString(100,
                horizontalConstraintParameter
                    ? "AcDbBlockHorizontalConstraintParameter"
                    : "AcDbBlockVerticalConstraintParameter");
        }
    } else if (written && gripLocation) {
        written = writer->writeString(100, "AcDbEvalExpr")
            && writer->writeInt32(90,
                static_cast<std::int32_t>(ent->m_nodeId))
            // AC1024 DWG stores EvalExpr version 29/2, while the DXF
            // representation uses the schema identifiers 33/29.
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29);
        if (written && gripLocationDoubleValue) {
            written = writer->writeUtf8String(1, "")
                && writer->writeInt16(70, ent->m_valueCode)
                && writer->writeDouble(40, ent->m_valueDouble);
        }
        if (written) {
            written = writer->writeString(100, gripSubclassName)
                && writer->writeInt32(91, ent->m_gripType)
                && writer->writeUtf8String(300, ent->m_gripExpr);
        }
    } else if (written && visibilityGrip) {
        written = writer->writeString(100, "AcDbEvalExpr")
            && writer->writeInt32(90,
                static_cast<std::int32_t>(ent->m_nodeId))
            // AC1024 stores both source class versions as 29/2. The DXF
            // schema writes the later-version identifiers 33/29.
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeString(100, "AcDbBlockElement")
            && writer->writeUtf8String(300, ent->m_elementName)
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeInt32(1071, ent->m_eed1071)
            && writer->writeString(100, "AcDbBlockGrip")
            && writer->writeInt32(91, ent->m_gripValue91)
            && writer->writeInt32(92, ent->m_gripValue92)
            && writer->writeDouble(1010, ent->m_gripLocation.x)
            && writer->writeDouble(1020, ent->m_gripLocation.y)
            && writer->writeDouble(1030, ent->m_gripLocation.z)
            && writer->writeInt16(280,
                static_cast<std::int16_t>(ent->m_gripValue280 ? 1 : 0))
            && writer->writeInt32(93, ent->m_gripValue93)
            && writer->writeString(100, "AcDbBlockVisibilityGrip");
    } else if (written && orientedGrip) {
        const char* gripSubclass = isAlignmentGrip
            ? "AcDbBlockAlignmentGrip"
            : isFlipGrip ? "AcDbBlockFlipGrip" : "AcDbBlockLinearGrip";
        written = writer->writeString(100, "AcDbEvalExpr")
            && writer->writeInt32(90,
                static_cast<std::int32_t>(ent->m_nodeId))
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeString(100, "AcDbBlockElement")
            && writer->writeUtf8String(300, ent->m_elementName)
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeInt32(1071, ent->m_eed1071)
            && writer->writeString(100, "AcDbBlockGrip")
            && writer->writeInt32(91, ent->m_gripValue91)
            && writer->writeInt32(92, ent->m_gripValue92)
            && writer->writeDouble(1010, ent->m_gripLocation.x)
            && writer->writeDouble(1020, ent->m_gripLocation.y)
            && writer->writeDouble(1030, ent->m_gripLocation.z)
            && writer->writeInt16(280,
                static_cast<std::int16_t>(ent->m_gripValue280 ? 1 : 0))
            && writer->writeInt32(93, ent->m_gripValue93)
            && writer->writeString(100, gripSubclass)
            && writer->writeDouble(140, ent->m_gripOrientation.x)
            && writer->writeDouble(141, ent->m_gripOrientation.y)
            && writer->writeDouble(142, ent->m_gripOrientation.z);
        if (written && isFlipGrip)
            written = writer->writeInt32(93, ent->m_gripCombinedState);
    } else if (written && visibilityParameter) {
        written = writer->writeString(100, "AcDbEvalExpr")
            && writer->writeInt32(90,
                static_cast<std::int32_t>(ent->m_nodeId))
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeString(100, "AcDbBlockElement")
            && writer->writeUtf8String(300, ent->m_elementName)
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeInt32(1071, ent->m_eed1071)
            && writer->writeString(100, "AcDbBlockParameter")
            && writer->writeInt16(280,
                static_cast<std::int16_t>(ent->m_showProperties ? 1 : 0))
            && writer->writeInt16(281,
                static_cast<std::int16_t>(ent->m_chainActions ? 1 : 0))
            && writer->writeString(100, "AcDbBlock1PtParameter")
            && writer->writeDouble(1010, ent->m_defPoint.x)
            && writer->writeDouble(1020, ent->m_defPoint.y)
            && writer->writeDouble(1030, ent->m_defPoint.z)
            && writer->writeInt32(93, ent->m_propertyInfoCount)
            && writer->writeInt16(170,
                static_cast<std::int16_t>(ent->m_propertyInfo1Count))
            && writer->writeInt16(171,
                static_cast<std::int16_t>(ent->m_propertyInfo2Count))
            && writer->writeString(100,
                "AcDbBlockVisibilityParameter")
            && writer->writeInt16(281,
                static_cast<std::int16_t>(ent->m_isInitialized ? 1 : 0))
            && writer->writeUtf8String(301, ent->m_visibilityName)
            && writer->writeUtf8String(302,
                ent->m_visibilityDescription)
            && writer->writeInt32(91,
                static_cast<std::int32_t>(ent->m_unknownBool ? 1 : 0))
            && writer->writeInt32(93, ent->m_blockCount);
        for (const std::uint32_t handle : ent->m_blockHandles) {
            written = written && writer->writeString(331, toHexStr(
                remapObjectHandle(handle)));
        }
        written = written && writer->writeInt32(92, ent->m_stateCount);
        for (std::size_t state = 0u;
             state < ent->m_stateNames.size() && written; ++state) {
            const auto& handles = ent->m_stateBlockHandles[state];
            written = writer->writeUtf8String(303, ent->m_stateNames[state])
                && writer->writeInt32(94,
                    static_cast<std::int32_t>(handles.size()));
            for (const std::uint32_t handle : handles) {
                written = written && writer->writeString(332, toHexStr(
                    remapObjectHandle(handle)));
            }
            written = written && writer->writeInt32(95,
                static_cast<std::int32_t>(
                    ent->m_stateParameterHandles[state].size()));
            for (const std::uint32_t handle :
                 ent->m_stateParameterHandles[state]) {
                written = written && writer->writeString(333, toHexStr(
                    remapObjectHandle(handle)));
            }
        }
    }
    if (written && !ent->extData.empty())
        written = writeExtData(ent->extData);
    if (!written || writer->hasWriteError() || !preflightDxfWrite()
        || !bindDxfWriteSourceObjectHandle(ent->handle, emittedHandle)
        || !record.commit()) {
        return failDxfWrite();
    }
    state.commit();
    return true;
}

bool dxfRW::writeBlockRepresentationData(
        DRW_BlockRepresentationData *ent) {
    static constexpr char recordName[] = "ACDB_BLOCKREPRESENTATION_DATA";
    static constexpr char subclassName[] = "AcDbBlockRepresentationData";
    const auto hasSupportedCommonAppData = [](const DRW_TableEntry& entry) {
        if (entry.appData.empty())
            return true;
        if (entry.appData.size() != 1u
            || entry.reactorHandles.size() != 1u
            || entry.parentHandle <= 0
            || static_cast<std::uint64_t>(entry.parentHandle)
                > std::numeric_limits<std::uint32_t>::max())
            return false;
        const auto& group = entry.appData.front();
        if (group.size() != 3u)
            return false;
        auto value = group.cbegin();
        const DRW_Variant& opener = *value++;
        const DRW_Variant& reactor = *value++;
        const DRW_Variant& closer = *value;
        if (opener.code() != 102
            || opener.type() != DRW_Variant::STRING
            || opener.content.s == nullptr
            || (*opener.content.s != "ACAD_REACTORS"
                && *opener.content.s != "{ACAD_REACTORS")
            || reactor.code() != 330
            || reactor.type() != DRW_Variant::STRING
            || reactor.content.s == nullptr
            || closer.code() != 102
            || closer.type() != DRW_Variant::STRING
            || closer.content.s == nullptr || *closer.content.s != "}")
            return false;
        const std::string& token = *reactor.content.s;
        std::uint32_t handle = 0u;
        return DxfHex::parse(token.data(), token.data() + token.size(), handle)
            && handle == static_cast<std::uint32_t>(entry.parentHandle)
            && entry.reactorHandles.front() == handle;
    };
    if (!preflightTableEntry(ent) || ent == nullptr || writer == nullptr
        || version != DRW::AC1024 || ent->handle == 0u
        || ent->handle == DRW::NoHandle || ent->parentHandle <= 0
        || static_cast<std::uint64_t>(ent->parentHandle)
            > std::numeric_limits<std::uint32_t>::max()
        || ent->m_flag > static_cast<std::uint16_t>(
               std::numeric_limits<std::int16_t>::max())
        || ent->m_blockHandle == 0u
        || ent->m_blockHandle == DRW::NoHandle
        || !ent->bodyFullyDecoded() || ent->xDictHandle != 0u
        || !hasSupportedCommonAppData(*ent) || !ent->extData.empty()
        || ent->reactorHandles.size() != 1u
        || ent->reactorHandles.front()
            != static_cast<std::uint32_t>(ent->parentHandle))
        return failDxfWrite();

    RecordStateScope state(*this, ent);
    const std::uint32_t emittedHandle = remapObjectHandle(ent->handle);
    const std::uint32_t emittedOwner = remapObjectHandle(
        static_cast<std::uint32_t>(ent->parentHandle));
    const std::uint32_t emittedBlock = remapObjectHandle(ent->m_blockHandle);
    if (emittedHandle == 0u || emittedHandle == DRW::NoHandle
        || emittedOwner == 0u || emittedOwner == DRW::NoHandle
        || emittedBlock == 0u || emittedBlock == DRW::NoHandle
        || isDxfFixedOutputHandle(emittedHandle)
        || !reserveHandle(emittedHandle))
        return failDxfWrite();

    DxfWriterRecordScope record(*writer);
    const bool written = writer->writeString(0, recordName)
        && writer->writeString(5, toHexStr(emittedHandle))
        && writeTableEntryAppData(*ent)
        && writer->writeString(330, toHexStr(emittedOwner))
        && writer->writeString(100, subclassName)
        && writer->writeInt16(70, static_cast<std::int16_t>(ent->m_flag))
        && writer->writeString(340, toHexStr(emittedBlock));
    if (!written || writer->hasWriteError() || !preflightDxfWrite()
        || !bindDxfWriteSourceObjectHandle(ent->handle, emittedHandle)
        || !record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}
