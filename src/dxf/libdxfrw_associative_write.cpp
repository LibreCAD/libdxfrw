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


#include "libdxfrw_preamble.h"
#line 82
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
        default:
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
            default:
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

namespace {
// The caller has validated the record shape and reserved the output identity.
template <typename Remap, typename Hex>
bool emitValidatedDynamicBlockBody(dxfWriter* writer, DRW_DynamicBlockObject* ent,
                                   const Remap& remapObjectHandle, const Hex& toHexStr) {
    using Kind = DRW_DynamicBlockObject::Kind;
    const Kind kind = ent->m_kind;
    static constexpr char purgeSubclassName[] = "AcDbDynamicBlockPurgePreventer";
    static constexpr char gripSubclassName[] = "AcDbBlockGripExpr";
    bool written = true;
    const auto writeCoord = [&](int code, const DRW_Coord& point) {
        return writer->writeDouble(code, point.x)
            && writer->writeDouble(code + 10, point.y)
            && writer->writeDouble(code + 20, point.z);
    };
    // All block element subclasses share this ordered DXF prefix. The
    // schema identifiers are 33/29 even when the source DWG stores 29/2.
    const auto writeBlockElementPrefix = [&]() {
        return writer->writeString(100, "AcDbEvalExpr")
            && writer->writeInt32(90,
                static_cast<std::int32_t>(ent->m_nodeId))
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeString(100, "AcDbBlockElement")
            && writer->writeUtf8String(300, ent->m_elementName)
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29)
            && writer->writeInt32(1071, ent->m_eed1071);
    };
    const auto writeGripPrefix = [&]() {
        return writeBlockElementPrefix()
            && writer->writeString(100, "AcDbBlockGrip")
            && writer->writeInt32(91, ent->m_gripValue91)
            && writer->writeInt32(92, ent->m_gripValue92)
            && writeCoord(1010, ent->m_gripLocation)
            && writer->writeInt16(280,
                static_cast<std::int16_t>(ent->m_gripValue280 ? 1 : 0))
            && writer->writeInt32(93, ent->m_gripValue93);
    };
    const auto writeBlockParameterPrefix = [&]() {
        return writeBlockElementPrefix()
            && writer->writeString(100, "AcDbBlockParameter")
            && writer->writeInt16(280,
                static_cast<std::int16_t>(ent->m_showProperties ? 1 : 0))
            && writer->writeInt16(281,
                static_cast<std::int16_t>(ent->m_chainActions ? 1 : 0));
    };
    const auto writeOnePointParameterPrefix = [&]() {
        return writeBlockParameterPrefix()
            && writer->writeString(100, "AcDbBlock1PtParameter")
            && writeCoord(1010, ent->m_defPoint);
    };
    const auto writeTwoPointParameterPrefix = [&]() {
        bool result = writeBlockParameterPrefix()
            && writer->writeString(100, "AcDbBlock2PtParameter")
            && writeCoord(1010, ent->m_firstPoint)
            && writeCoord(1011, ent->m_secondPoint)
            && writer->writeInt16(170, 4);
        for (const std::int32_t stateValue : ent->m_propertyStates)
            result = result && writer->writeInt32(91, stateValue);
        for (std::size_t property = 0u;
             property < ent->m_twoPointPropertyCodes.size() && result;
             ++property) {
            const auto& codes = ent->m_twoPointPropertyCodes[property];
            const auto& names = ent->m_twoPointPropertyNames[property];
            const int countCode = 171 + static_cast<int>(property);
            const int connectionCode = 92 + static_cast<int>(property);
            const int connectionNameCode = 301 + static_cast<int>(property);
            result = writer->writeInt16(countCode,
                static_cast<std::int16_t>(codes.size()));
            for (std::size_t index = 0u;
                 index < codes.size() && result; ++index) {
                result = writer->writeInt32(connectionCode, codes[index])
                    && writer->writeUtf8String(
                        connectionNameCode, names[index]);
            }
        }
        return result;
    };
    const auto writeActionPrefix = [&]() {
        bool prefixWritten = writeBlockElementPrefix()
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
            && writeCoord(1010, ent->m_displayLocation);
    };
    if (written && (kind == Kind::PurgePreventer)) {
        written = writer->writeString(100, purgeSubclassName)
            && writer->writeInt16(70,
                static_cast<std::int16_t>(ent->m_purgeFlag));
    } else if (written && (kind == Kind::ParameterDependencyBody)) {
        written = writer->writeString(100, "AcDbAssocDependencyBody")
            && writer->writeInt32(90, ent->m_adbVersion)
            && writer->writeString(100,
                "AcDbImpAssocDimDependencyBodyBase")
            && writer->writeInt32(90, ent->m_dimensionBaseVersion)
            && writer->writeUtf8String(1, ent->m_dependencyName)
            && writer->writeString(100,
                "AcDbBlockParameterDependencyBody")
            && writer->writeInt32(90, ent->m_classVersion);
    } else if (written && (kind == Kind::EvalExprOnly)) {
        written = writer->writeString(100, "AcDbEvalExpr")
            && writer->writeInt32(90,
                static_cast<std::int32_t>(ent->m_nodeId))
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29);
    } else if (written && (kind == Kind::BasePointParameter)) {
        written = writeOnePointParameterPrefix()
            && writer->writeInt32(93, ent->m_parameterValue93)
            && writer->writeInt16(170, ent->m_parameterValue170)
            && writer->writeInt16(171, ent->m_parameterValue171)
            && writer->writeString(100,
                "AcDbBlockBasepointParameter")
            && writeCoord(1011, ent->m_point)
            && writeCoord(1012, ent->m_basePoint);
    } else if (written && (kind == Kind::AlignmentParameter)) {
        written = writeTwoPointParameterPrefix();
        written = written
            && writer->writeInt16(177, ent->m_parameterBaseLocation)
            && writer->writeString(100,
                "AcDbBlockAlignmentParameter")
            && writer->writeInt16(280,
                static_cast<std::int16_t>(
                    ent->m_alignPerpendicular ? 1 : 0));
    } else if (written && (kind == Kind::FlipAction)) {
        written = writeActionPrefix()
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
    } else if (written && (kind == Kind::MoveAction)) {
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
    } else if (written && (kind == Kind::ScaleAction)) {
        written = writeActionPrefix()
            && writer->writeString(100, "AcDbBlockActionWithBasePt")
            && writer->writeInt32(92, ent->m_baseConnectionCodes[0])
            && writer->writeInt32(93, ent->m_baseConnectionCodes[1])
            && writer->writeUtf8String(301,
                ent->m_baseConnectionNames[0])
            && writer->writeUtf8String(302,
                ent->m_baseConnectionNames[1])
            && writeCoord(1011, ent->m_scaleOffset)
            && writer->writeInt16(280,
                static_cast<std::int16_t>(ent->m_scaleDependent ? 1 : 0))
            && writeCoord(1012, ent->m_scaleBasePoint)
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
    } else if (written && (kind == Kind::StretchAction)) {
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
    } else if (written && (kind == Kind::LookupAction)) {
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
    } else if (written && (kind == Kind::FlipParameter
                || kind == Kind::LinearParameter
                || kind == Kind::HorizontalConstraintParameter
                || kind == Kind::VerticalConstraintParameter)) {
        written = writeTwoPointParameterPrefix();
        written = written
            && writer->writeInt16(177, ent->m_parameterBaseLocation);
        if (written && (kind == Kind::FlipParameter)) {
            written = writer->writeString(100, "AcDbBlockFlipParameter")
                && writer->writeUtf8String(305, ent->m_flipCaption)
                && writer->writeUtf8String(306, ent->m_flipDescription)
                && writer->writeUtf8String(307, ent->m_flipBaseStateName)
                && writer->writeUtf8String(308,
                    ent->m_flipFlippedStateName)
                && writeCoord(1012, ent->m_flipCaptionLocation)
                && writer->writeInt32(96, ent->m_flipValue96)
                && writer->writeUtf8String(309, ent->m_flipTooltip);
        } else if (written && (kind == Kind::LinearParameter)) {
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
        } else if (written && (kind == Kind::HorizontalConstraintParameter || kind == Kind::VerticalConstraintParameter)) {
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
                (kind == Kind::HorizontalConstraintParameter)
                    ? "AcDbBlockHorizontalConstraintParameter"
                    : "AcDbBlockVerticalConstraintParameter");
        }
    } else if (written && (kind == Kind::GripLocationComponent)) {
        written = writer->writeString(100, "AcDbEvalExpr")
            && writer->writeInt32(90,
                static_cast<std::int32_t>(ent->m_nodeId))
            // AC1024 DWG stores EvalExpr version 29/2, while the DXF
            // representation uses the schema identifiers 33/29.
            && writer->writeInt32(98, 33)
            && writer->writeInt32(99, 29);
        if (written && (ent->m_valueCode == 40)) {
            written = writer->writeUtf8String(1, "")
                && writer->writeInt16(70, ent->m_valueCode)
                && writer->writeDouble(40, ent->m_valueDouble);
        }
        if (written) {
            written = writer->writeString(100, gripSubclassName)
                && writer->writeInt32(91, ent->m_gripType)
                && writer->writeUtf8String(300, ent->m_gripExpr);
        }
    } else if (written && (kind == Kind::Grip && ent->m_recordName == "BLOCKVISIBILITYGRIP")) {
        written = writeGripPrefix()
            && writer->writeString(100, "AcDbBlockVisibilityGrip");
    } else if (written && (kind == Kind::Grip && ent->m_recordName != "BLOCKVISIBILITYGRIP")) {
        const char* gripSubclass = (ent->m_recordName == "BLOCKALIGNMENTGRIP")
            ? "AcDbBlockAlignmentGrip"
            : (ent->m_recordName == "BLOCKFLIPGRIP") ? "AcDbBlockFlipGrip" : "AcDbBlockLinearGrip";
        written = writeGripPrefix()
            && writer->writeString(100, gripSubclass)
            && writer->writeDouble(140, ent->m_gripOrientation.x)
            && writer->writeDouble(141, ent->m_gripOrientation.y)
            && writer->writeDouble(142, ent->m_gripOrientation.z);
        if (written && (ent->m_recordName == "BLOCKFLIPGRIP"))
            written = writer->writeInt32(93, ent->m_gripCombinedState);
    } else if (written && (kind == Kind::VisibilityParameter)) {
        written = writeOnePointParameterPrefix()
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
    return written;
}
}

namespace {

struct DynamicBlockBudget {
    std::size_t groups;
    std::size_t bytes;

    bool addGroups(std::size_t count) {
        if (groups > DRW::kMaxDxfRawRecordGroups || count > DRW::kMaxDxfRawRecordGroups - groups)
            return false;
        groups += count;
        return true;
    }

    bool addString(const UTF8STRING& text) {
        if (bytes > DRW::kMaxDxfBinaryPayloadBytes || text.size() > DRW::kMaxDxfBinaryPayloadBytes - bytes)
            return false;
        bytes += text.size();
        return true;
    }

    bool addStrings(const std::vector<UTF8STRING>& names) {
        return std::all_of(names.begin(), names.end(), [this](const auto& name) { return addString(name); });
    }
};

template<class Remap>
struct DynamicBlockProfile {
    using Kind = DRW_DynamicBlockObject::Kind;
    static constexpr auto maxShort = std::numeric_limits<std::int16_t>::max();
    static constexpr auto noParent = std::numeric_limits<std::uint32_t>::max();
    const DRW_DynamicBlockObject& block;
    DRW::Version version;
    const Remap& remap;

    static bool finitePoint(const DRW_Coord& p) {
        return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
    }

    static bool shortCount(std::int32_t declared, std::size_t count) {
        return declared >= 0 && declared <= maxShort && static_cast<std::size_t>(declared) == count;
    }

    static bool nonzeroHandles(const std::vector<std::uint32_t>& handles) {
        return std::all_of(handles.begin(), handles.end(), [](auto h) { return h && h != DRW::NoHandle; });
    }

    bool sourceVersion() const {
        return block.m_major == 29 && block.m_minor == 2;
    }

    bool standardVersion() const {
        return sourceVersion() || (block.m_major == 33 && block.m_minor == 29);
    }

    bool noValue() const {
        return block.m_valueCode == -9999 && !block.m_hasValueDouble;
    }

    bool noPropertyPairs() const {
        // The one-point projection has no slots for the code/name pairs.
        return !block.m_propertyInfo1Count && block.m_propertyInfo1Codes.empty()
            && block.m_propertyInfo1Names.empty() && !block.m_propertyInfo2Count
            && block.m_propertyInfo2Codes.empty() && block.m_propertyInfo2Names.empty();
    }

    bool boundedName() const {
        return !block.m_elementName.empty() && block.m_elementName.size() <= DRW::kMaxDxfBinaryPayloadBytes;
    }

    bool grip() const {
        if (block.m_elementName.empty() || !finitePoint(block.m_gripLocation))
            return false;
        const auto& name = block.m_recordName;
        const auto& orientation = block.m_gripOrientation;
        if (name == "BLOCKVISIBILITYGRIP")
            return sourceVersion() && block.m_valueDouble == 0.0 && boundedName()
                && !block.m_gripCombinedState && !block.m_gripHasOrientation
                && orientation.x == 0.0 && orientation.y == 0.0 && orientation.z == 0.0;
        const bool flip = name == "BLOCKFLIPGRIP";
        return (flip || name == "BLOCKALIGNMENTGRIP" || name == "BLOCKLINEARGRIP")
            && block.m_gripHasOrientation && finitePoint(orientation)
            && (flip || !block.m_gripCombinedState);
    }

    bool connections(DynamicBlockBudget& budget, bool alignment) const {
        for (std::size_t i = 0; i < block.m_twoPointPropertyCodes.size(); ++i) {
            const auto& codes = block.m_twoPointPropertyCodes[i];
            const auto& names = block.m_twoPointPropertyNames[i];
            // Alignment's fixed prefix already includes the property counts.
            if (codes.size() != names.size() || codes.size() > maxShort
                || !budget.addGroups((alignment ? 0u : 1u) + 2u * codes.size())
                || !budget.addStrings(names))
                return false;
        }
        return true;
    }

    static bool parameterValues(DynamicBlockBudget& budget, std::size_t fixed,
                                std::uint16_t declared, const std::vector<double>& values) {
        return shortCount(declared, values.size()) && budget.addGroups(fixed + values.size())
            && std::all_of(values.begin(), values.end(), [](double value) { return std::isfinite(value); });
    }

    bool twoPoint() const {
        const auto& b = block;
        const bool alignment = b.m_kind == Kind::AlignmentParameter;
        DynamicBlockBudget budget{alignment ? 33u : 31u, 0};
        if (!finitePoint(b.m_firstPoint) || !finitePoint(b.m_secondPoint)
            || !budget.addString(b.m_elementName) || !connections(budget, alignment))
            return false;
        if (alignment)
            return b.m_recordName == "BLOCKALIGNMENTPARAMETER";
        for (const auto& application : b.appData)
            if (!budget.addGroups(application.size()))
                return false;
        if (!budget.addGroups(b.extData.size()))
            return false;
        if (b.m_kind == Kind::FlipParameter)
            return b.m_recordName == "BLOCKFLIPPARAMETER" && budget.addGroups(10)
                && budget.addString(b.m_flipCaption) && budget.addString(b.m_flipDescription)
                && budget.addString(b.m_flipBaseStateName) && budget.addString(b.m_flipFlippedStateName)
                && budget.addString(b.m_flipTooltip) && finitePoint(b.m_flipCaptionLocation);
        if (b.m_kind == Kind::LinearParameter)
            return b.m_recordName == "BLOCKLINEARPARAMETER"
                && parameterValues(budget, 10, b.m_linearDeclaredValueCount, b.m_linearValues)
                && budget.addString(b.m_linearDistanceName) && budget.addString(b.m_linearDistanceDescription)
                && budget.addString(b.m_parameterValueDescription) && std::isfinite(b.m_linearDistance)
                && std::isfinite(b.m_linearValue141) && std::isfinite(b.m_linearValue142)
                && std::isfinite(b.m_linearValue143);
        const auto* expected = b.m_kind == Kind::HorizontalConstraintParameter
            ? "BLOCKHORIZONTALCONSTRAINTPARAMETER" : "BLOCKVERTICALCONSTRAINTPARAMETER";
        const auto target = remap(b.m_constraintDependencyHandle);
        return b.m_recordName == expected && b.m_constraintDependencyHandle
            && b.m_constraintDependencyHandle != DRW::NoHandle && target && target != DRW::NoHandle
            && parameterValues(budget, 13, b.m_constraintDeclaredValueCount, b.m_constraintValues)
            && budget.addString(b.m_constraintExpressionName) && budget.addString(b.m_constraintExpressionDescription)
            && budget.addString(b.m_parameterValueDescription) && std::isfinite(b.m_constraintValue)
            && std::isfinite(b.m_constraintMinimum) && std::isfinite(b.m_constraintMaximum)
            && std::isfinite(b.m_constraintIncrement);
    }

    static bool stretchReferences(DynamicBlockBudget& budget, std::int32_t count, std::size_t size,
                                  const std::vector<std::int32_t>& counts,
                                  const std::vector<std::vector<std::int32_t>>& indexes) {
        if (!shortCount(count, size) || counts.size() != size || indexes.size() != size)
            return false;
        for (std::size_t i = 0; i < size; ++i) {
            if (!shortCount(counts[i], indexes[i].size()) || !budget.addGroups(2u + indexes[i].size()))
                return false;
        }
        return true;
    }

    bool stretch(DynamicBlockBudget& budget) const {
        const auto& b = block;
        if (!shortCount(b.m_stretchPointCount, b.m_stretchPoints.size())
            || !budget.addGroups(11u + 2u * b.m_stretchPoints.size()))
            return false;
        for (const auto& point : b.m_stretchPoints)
            if (!std::isfinite(point.x) || !std::isfinite(point.y) || point.z != 0.0)
                return false;
        return stretchReferences(budget, b.m_handleReferenceCount, b.m_handleReferenceHandles.size(),
                                 b.m_handleReferenceIndexCounts, b.m_handleReferenceIndexes)
            && nonzeroHandles(b.m_handleReferenceHandles)
            && stretchReferences(budget, b.m_codeReferenceCount, b.m_codeReferenceCodes.size(),
                                 b.m_codeReferenceIndexCounts, b.m_codeReferenceIndexes);
    }

    bool lookup(DynamicBlockBudget& budget) const {
        const auto& b = block;
        if (b.m_lookupRowCount < 0 || b.m_lookupColumnCount < 0 || b.m_valueDouble != 0.0)
            return false;
        const auto rows = static_cast<std::size_t>(b.m_lookupRowCount);
        const auto columns = static_cast<std::size_t>(b.m_lookupColumnCount);
        // Each lookup column carries eight metadata groups, even with zero rows.
        if (rows > DRW::kMaxDxfRawRecordGroups || columns > DRW::kMaxDxfRawRecordGroups / 8u
            || (rows && columns > DRW::kMaxDxfRawRecordGroups / rows)
            || b.m_lookupExpressions.size() != rows * columns
            || b.m_lookupConnectionCodes.size() != columns || b.m_lookupConnectionNames.size() != columns
            || b.m_lookupEntryFlags282.size() != columns || b.m_lookupEntryFlags281.size() != columns
            || !budget.addGroups(5u + rows * columns + columns * 8u)
            || !budget.addStrings(b.m_lookupExpressions))
            return false;
        for (std::size_t i = 0; i < columns; ++i) {
            const auto& names = b.m_lookupConnectionNames[i];
            if (b.m_lookupConnectionCodes[i].size() != 3 || names.size() != 2 || !budget.addStrings(names))
                return false;
        }
        return true;
    }

    bool action() const {
        const auto& b = block;
        DynamicBlockBudget budget{17u, b.m_elementName.size()};
        if (!shortCount(b.m_actionCount, b.m_actionIndexes.size())
            || !shortCount(b.m_dependencyCount, b.m_dependencyHandles.size())
            || !budget.addGroups(b.m_actionIndexes.size() + b.m_dependencyHandles.size())
            || !nonzeroHandles(b.m_dependencyHandles) || !finitePoint(b.m_displayLocation))
            return false;
        if (b.m_kind == Kind::LookupAction)
            return b.m_recordName == "BLOCKLOOKUPACTION" && lookup(budget);
        if (b.m_kind == Kind::FlipAction)
            return b.m_recordName == "BLOCKFLIPACTION" && budget.addGroups(9)
                && b.m_connectionCodes.size() == 4 && b.m_connectionNames.size() == 4
                && budget.addStrings(b.m_connectionNames);
        if (b.m_angleOffset != 0.0)
            return false;
        if (b.m_kind == Kind::ScaleAction)
            return b.m_recordName == "BLOCKSCALEACTION" && budget.addGroups(19)
                && b.m_baseConnectionCodes.size() == 2 && b.m_baseConnectionNames.size() == 2
                && b.m_scaleConnectionCodes.size() == 3 && b.m_scaleConnectionNames.size() == 3
                && budget.addStrings(b.m_baseConnectionNames) && budget.addStrings(b.m_scaleConnectionNames)
                && finitePoint(b.m_scaleOffset) && finitePoint(b.m_scaleBasePoint);
        if (b.m_connectionCodes.size() != 2 || b.m_connectionNames.size() != 2
            || !budget.addStrings(b.m_connectionNames)
            || !std::isfinite(b.m_actionOffsetX) || !std::isfinite(b.m_actionOffsetY))
            return false;
        if (b.m_kind == Kind::MoveAction)
            return b.m_recordName == "BLOCKMOVEACTION" && budget.addGroups(8);
        return b.m_recordName == "BLOCKSTRETCHACTION" && stretch(budget);
    }

    bool visibility() const {
        const auto& b = block;
        constexpr auto limit = DRW::kMaxDxfRawRecordGroups;
        if (b.m_recordName != "BLOCKVISIBILITYPARAMETER" || !sourceVersion()
            || b.m_valueDouble != 0.0 || !boundedName() || !noPropertyPairs()
            || b.m_propertyInfoCount < 0 || static_cast<std::size_t>(b.m_propertyInfoCount) > limit
            || !finitePoint(b.m_defPoint) || b.m_visibilityName.empty()
            || b.m_visibilityName.size() > DRW::kMaxDxfBinaryPayloadBytes
            || b.m_visibilityDescription.size() > DRW::kMaxDxfBinaryPayloadBytes
            || b.m_blockCount <= 0 || static_cast<std::size_t>(b.m_blockCount) != b.m_blockHandles.size()
            || b.m_blockHandles.size() > limit || b.m_stateCount <= 0
            || static_cast<std::size_t>(b.m_stateCount) != b.m_stateNames.size()
            || b.m_stateNames.size() > limit || b.m_stateNames.size() != b.m_stateBlockHandles.size()
            || b.m_stateNames.size() != b.m_stateParameterHandles.size())
            return false;

        DynamicBlockBudget budget{25u, 0};
        std::unordered_set<std::uint32_t> blocks;
        blocks.reserve(b.m_blockHandles.size());
        std::unordered_map<std::uint32_t, std::uint32_t> targets;
        targets.reserve(b.m_blockHandles.size());
        const auto bind = [&targets](std::uint32_t source, std::uint32_t target) {
            const auto inserted = targets.emplace(target, source);
            return inserted.second || inserted.first->second == source;
        };
        bool valid = true;
        for (auto source : b.m_blockHandles) {
            const auto target = remap(source);
            if (!source || !target || !blocks.insert(source).second
                || !bind(source, target) || !budget.addGroups(1)) {
                valid = false;
                break;
            }
        }
        valid = valid && budget.addGroups(1); // Group 92, state count.
        std::unordered_set<std::string> names;
        names.reserve(b.m_stateNames.size());
        for (std::size_t i = 0; i < b.m_stateNames.size() && valid; ++i) {
            const auto& name = b.m_stateNames[i];
            const auto& members = b.m_stateBlockHandles[i];
            const auto& parameters = b.m_stateParameterHandles[i];
            if (name.empty() || name.size() > DRW::kMaxDxfBinaryPayloadBytes
                || !names.insert(name).second || !budget.addGroups(3)
                || !budget.addGroups(members.size()) || !budget.addGroups(parameters.size()))
                return false;
            std::unordered_set<std::uint32_t> stateBlocks;
            stateBlocks.reserve(members.size());
            for (auto source : members) {
                if (!blocks.count(source) || !stateBlocks.insert(source).second) {
                    valid = false;
                    break;
                }
            }
            std::unordered_set<std::uint32_t> stateParameters;
            stateParameters.reserve(parameters.size());
            for (auto source : parameters) {
                const auto target = remap(source);
                if (!source || !target || blocks.count(source)
                    || !bind(source, target) || !stateParameters.insert(source).second)
                    return false;
            }
        }
        return valid;
    }

    bool valid() const {
        const auto& b = block;
        const auto kind = b.m_kind;
        const auto& name = b.m_recordName;
        const bool twoPointParameter = kind == Kind::FlipParameter || kind == Kind::LinearParameter
            || kind == Kind::HorizontalConstraintParameter || kind == Kind::VerticalConstraintParameter;
        if (version < DRW::AC1024 || !b.handle || !b.parentHandle || b.xDictHandle || !b.m_bodyFullyDecoded
            || (!twoPointParameter && (!b.appData.empty() || !b.extData.empty())))
            return false;

        // Only the purge marker and the move, scale and stretch actions
        // share this projection with versions newer than R2010.
        if (kind == Kind::PurgePreventer)
            return name == "ACDB_DYNAMICBLOCKPURGEPREVENTER_VERSION"
                && b.m_purgeFlag <= maxShort && b.m_purgeBlockHandle
                && b.reactorHandles.size() == 1 && b.reactorHandles.front() == b.parentHandle;
        if (version != DRW::AC1024 && kind != Kind::MoveAction
            && kind != Kind::ScaleAction && kind != Kind::StretchAction)
            return false;
        if (kind == Kind::ParameterDependencyBody)
            return name == "BLOCKPARAMDEPENDENCYBODY" && !b.m_evalExprParsed && !b.m_elementParsed
                && b.m_adbVersion == 1 && b.m_dimensionBaseVersion == 1
                && !b.m_classVersion && !b.m_dependencyName.empty();

        // The direct model uses zero for an absent parent. The DWG
        // expression uses unsigned -1, required by proxy and base point.
        if (!b.m_evalExprParsed || b.m_nodeId > std::numeric_limits<std::int32_t>::max()
            || (b.m_parentId != DRW::NoHandle && b.m_parentId != noParent)
            || b.m_valueHandle || (!twoPointParameter && !b.reactorHandles.empty()))
            return false;
        if (kind == Kind::GripLocationComponent)
            return name == "BLOCKGRIPLOCATIONCOMPONENT" && sourceVersion()
                && ((noValue() && b.m_valueDouble == 0.0)
                    || (b.m_valueCode == 40 && b.m_hasValueDouble && std::isfinite(b.m_valueDouble)))
                && !b.m_gripExpr.empty() && b.m_gripExpr.size() <= DRW::kMaxDxfBinaryPayloadBytes;
        if (!noValue())
            return false;
        if (kind == Kind::EvalExprOnly)
            return name == "ACDB_DYNAMICBLOCKPROXYNODE" && b.m_parentId == noParent
                && standardVersion() && !b.m_elementParsed && b.m_elementName.empty()
                && !b.m_elementMajor && !b.m_elementMinor && !b.m_eed1071;

        const bool lookupVersion = kind == Kind::LookupAction && b.m_major == 29 && b.m_minor == 37;
        if (!b.m_elementParsed || b.m_elementMajor != b.m_major || b.m_elementMinor != b.m_minor
            || (!standardVersion() && !lookupVersion))
            return false;
        switch (kind) {
        case Kind::BasePointParameter:
            return name == "BLOCKBASEPOINTPARAMETER" && b.m_parentId == noParent
                && b.m_elementName == "Base Point" && !b.m_eed1071
                && noPropertyPairs() && !b.m_propertyInfoCount
                && finitePoint(b.m_defPoint) && finitePoint(b.m_point) && finitePoint(b.m_basePoint);
        case Kind::Grip:
            return grip();
        case Kind::VisibilityParameter:
            return visibility();
        case Kind::AlignmentParameter:
        case Kind::FlipParameter:
        case Kind::LinearParameter:
        case Kind::HorizontalConstraintParameter:
        case Kind::VerticalConstraintParameter:
            return twoPoint();
        case Kind::FlipAction:
        case Kind::MoveAction:
        case Kind::ScaleAction:
        case Kind::StretchAction:
        case Kind::LookupAction:
            return action();
        default:
            return false;
        }
    }
};

} // namespace

bool dxfRW::writeDynamicBlockObject(DRW_DynamicBlockObject *ent) {
    if (!preflightTableEntry(ent) || !ent || !writer)
        return failDxfWrite();
    const auto remap = [this](std::uint32_t handle) { return remapObjectHandle(handle); };
    if (!DynamicBlockProfile<decltype(remap)>{*ent, version, remap}.valid())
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
    written = written && emitValidatedDynamicBlockBody(
        writer.get(), ent, remap,
        [this](std::uint32_t h) { return toHexStr(h); });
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
