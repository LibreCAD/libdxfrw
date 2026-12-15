// SPDX-License-Identifier: GPL-2.0-or-later
#include "drw_objects_detail.h"
#include "drw_objects_constraint_detail.h"


namespace drw_detail {
namespace {
void commitConstraintNode(ConstraintNodesContext& context,
    DRW_AssociativeConstraintNode&& node, const dwgBuffer& body,
    const dwgBuffer& strings, const dwgBuffer* handles = nullptr,
    std::size_t handleCount = 0u) {
    context.constraintNodes.push_back(std::move(node));
    context.bodyProbe = body;
    context.groupStringProbe = strings;
    if (handles) context.handleProbe = *handles;
    context.decodedHandleCount += handleCount;
}

void rejectConstraintNode(ConstraintNodesContext& context,
                          DRW_AssociativeConstraintNode&& node) {
    context.constraintNodes.push_back(std::move(node));
    context.complete = false;
}

void setGeometryDependency(DRW_AssociativeConstraintNode& node,
                           const dwgHandle& dependency) {
    node.m_hasGeometryDependency = true;
    node.m_geometryDependencyCode = dependency.code;
    node.m_geometryDependencyHandle = dependency.ref64;
}

void setConstraintOwner(DRW_AssociativeConstraintNode& node, std::int32_t owner,
                        bool implied, bool active, std::int32_t version) {
    node.m_ownerId = owner;
    node.m_isImplied = implied;
    node.m_hasActiveFlag = version == 2;
    node.m_isActive = active;
}

bool readGeometryDependency(dwgBuffer& buffer, dwgHandle& dependency,
                            std::uint64_t end, bool allowNull = false) {
    return readBoundedObjectHandle(buffer, 0u, false, dependency, end)
        && dependency.code == DRW::DwgSoftPointer
        && (allowNull || dependency.ref64 != 0u);
}
} // namespace

void decodeConstraintNodes(ConstraintNodesContext context) {
    const auto version = context.version;
    const auto objectDataEnd = context.objectDataEnd;
    const auto stringDataEnd = context.stringDataEnd;
    const auto handleEndBit = context.handleEndBit;
    const auto groupVersion = context.groupVersion;
    const auto nodeCount = context.nodeCount;
    auto& bodyProbe = context.bodyProbe;
    auto& groupStringProbe = context.groupStringProbe;
    auto& handleProbe = context.handleProbe;
    auto& constraintNodes = context.constraintNodes;
    auto& boundedCountOverflow = context.boundedCountOverflow;
    auto& allocationFailure = context.allocationFailure;
    auto& constraintNodesParsed = context.constraintNodesParsed;
    auto& complete = context.complete;

    if (!DRW::reserve(constraintNodes, nodeCount)) {
        complete = false;
        allocationFailure = true;
    }
    for (std::int32_t i = 0; complete && i < nodeCount; ++i) {
        dwgBuffer nodeBodyProbe = bodyProbe.forkIndependent();
        dwgBuffer nodeStringProbe = groupStringProbe.forkIndependent();
        DRW_AssociativeConstraintNode node;
        std::int32_t connectionCount = 0;
        UTF8STRING className;
        if (!readAssocConstraintClassNameWithinBounds(
                &nodeBodyProbe, &nodeStringProbe, version,
                objectDataEnd, stringDataEnd, className)
            || !readBitLongWithinBody(&nodeBodyProbe, version,
                                      objectDataEnd, node.m_nodeId)) {
            complete = false;
            break;
        }
        if (groupVersion == 2) {
            node.m_hasStatus = readRawCharWithinBody(
                &nodeBodyProbe, version, objectDataEnd,
                node.m_status);
            complete = node.m_hasStatus;
        }
        if (complete)
            complete = readBitLongWithinBody(
                &nodeBodyProbe, version, objectDataEnd,
                connectionCount);
        if (!complete)
            break;
        if (!isValidAssocCount(connectionCount)) {
            boundedCountOverflow = true;
            complete = false;
            break;
        }
        if (!countFitsObjectBody(&nodeBodyProbe, version,
                                 objectDataEnd, connectionCount,
                                 8u)) {
            complete = false;
            break;
        }
        if (!DRW::reserve(node.m_connections, connectionCount)) {
            complete = false;
            allocationFailure = true;
            break;
        }
        bool connectionsRead = true;
        for (std::int32_t connectionIndex = 0;
             connectionsRead && connectionIndex < connectionCount;
             ++connectionIndex) {
            std::int32_t connection = 0;
            connectionsRead = readBitLongWithinBody(
                &nodeBodyProbe, version, objectDataEnd, connection);
            if (connectionsRead)
                node.m_connections.push_back(connection);
        }
        if (!connectionsRead) {
            complete = false;
            break;
        }
        node.m_className = std::move(className);
        if (!isPlainAssociativeGeometricalConstraint(
                node.m_className)) {
            if (isAssociativeConstrainedImplicitPoint(
                    node.m_className)) {
                dwgBuffer nodeHandleProbe =
                    handleProbe.forkIndependent();
                dwgHandle geometryDependency;
                std::int32_t geometryNodeId = 0;
                DRW_Coord point;
                std::uint8_t pointType = 0;
                std::int32_t pointIndex = 0;
                std::int32_t curveNodeId = 0;
                const bool handleRead = readGeometryDependency(nodeHandleProbe, geometryDependency, handleEndBit, true);
                const bool pointPresent = handleRead
                    && geometryDependency.ref64 != 0u;
                bool implicitPointParsed = handleRead
                    && readBitLongWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        geometryNodeId)
                    && (!pointPresent
                        || read3BitDoubleWithinBody(
                            &nodeBodyProbe, version, objectDataEnd,
                            point))
                    && readRawCharWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        pointType)
                    && readBitLongWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        pointIndex)
                    && readBitLongWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        curveNodeId);
                if (!implicitPointParsed) {
                    rejectConstraintNode(context, std::move(node));
                    break;
                }
                node.m_dataKind =
                    DRW_AssociativeConstraintNode::DataKind::ImplicitPoint;
                setGeometryDependency(node, geometryDependency);
                node.m_geometryNodeId = geometryNodeId;
                node.m_hasPoint = pointPresent;
                if (pointPresent)
                    node.m_point = point;
                node.m_pointType = pointType;
                node.m_pointIndex = pointIndex;
                node.m_curveNodeId = curveNodeId;
                node.m_classDataParsed = true;
                commitConstraintNode(context, std::move(node), nodeBodyProbe, nodeStringProbe, &nodeHandleProbe, 1u);
                continue;
            }
            if (isAssociativeConstrainedBoundedLine(
                    node.m_className)) {
                dwgBuffer nodeHandleProbe =
                    handleProbe.forkIndependent();
                dwgHandle geometryDependency;
                std::int32_t geometryNodeId = 0;
                DRW_Coord point;
                DRW_Coord direction;
                bool isRay = false;
                DRW_Coord startPoint;
                DRW_Coord endPoint;
                const bool handleRead = readGeometryDependency(nodeHandleProbe, geometryDependency, handleEndBit);
                const bool boundedLineParsed = handleRead
                    && readBitLongWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        geometryNodeId)
                    && read3BitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd, point)
                    && read3BitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        direction)
                    && readBitWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        isRay)
                    && read3BitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        startPoint)
                    && read3BitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        endPoint);
                if (!boundedLineParsed) {
                    rejectConstraintNode(context, std::move(node));
                    break;
                }
                node.m_dataKind =
                    DRW_AssociativeConstraintNode::DataKind::BoundedLine;
                setGeometryDependency(node, geometryDependency);
                node.m_geometryNodeId = geometryNodeId;
                node.m_hasPoint = true;
                node.m_point = point;
                node.m_direction = direction;
                node.m_isRay = isRay;
                node.m_startPoint = startPoint;
                node.m_endPoint = endPoint;
                node.m_classDataParsed = true;
                commitConstraintNode(context, std::move(node), nodeBodyProbe, nodeStringProbe, &nodeHandleProbe, 1u);
                continue;
            }
            if (isAssociativeConstrainedCircle(node.m_className)) {
                dwgBuffer nodeHandleProbe =
                    handleProbe.forkIndependent();
                dwgHandle geometryDependency;
                std::int32_t geometryNodeId = 0;
                DRW_Coord center;
                DRW_Coord normal;
                DRW_Coord direction;
                double radius = 0.0;
                double startParameter = 0.0;
                double endParameter = 0.0;
                const bool handleRead = readGeometryDependency(nodeHandleProbe, geometryDependency, handleEndBit);
                const bool circleParsed = handleRead
                    && readBitLongWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        geometryNodeId)
                    && read3BitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd, center)
                    && read3BitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd, normal)
                    && read3BitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        direction)
                    && readBitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        radius)
                    && readBitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        startParameter)
                    && readBitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        endParameter);
                if (!circleParsed) {
                    rejectConstraintNode(context, std::move(node));
                    break;
                }
                node.m_dataKind =
                    DRW_AssociativeConstraintNode::DataKind::Circle;
                setGeometryDependency(node, geometryDependency);
                node.m_geometryNodeId = geometryNodeId;
                node.m_center = center;
                node.m_normal = normal;
                node.m_direction = direction;
                node.m_radius = radius;
                node.m_startParameter = startParameter;
                node.m_endParameter = endParameter;
                node.m_hasReserved = false;
                node.m_reserved = 0.0;
                node.m_classDataParsed = true;
                DRW_DBG("AC1024 constrained circle decoded id=");
                DRW_DBG(node.m_nodeId); DRW_DBG(" dependency=");
                DRW_DBG(node.m_geometryDependencyHandle);
                DRW_DBG(" center="); DRW_DBG(center.x); DRW_DBG(",");
                DRW_DBG(center.y); DRW_DBG(","); DRW_DBG(center.z);
                DRW_DBG(" normal="); DRW_DBG(normal.x);
                DRW_DBG(","); DRW_DBG(normal.y); DRW_DBG(",");
                DRW_DBG(normal.z); DRW_DBG(" direction=");
                DRW_DBG(direction.x); DRW_DBG(",");
                DRW_DBG(direction.y); DRW_DBG(",");
                DRW_DBG(direction.z); DRW_DBG(" radius=");
                DRW_DBG(radius); DRW_DBG(" params=");
                DRW_DBG(startParameter); DRW_DBG(",");
                DRW_DBG(endParameter); DRW_DBG(" bodyBit=");
                DRW_DBG(currentObjectDwgBit(&nodeBodyProbe));
                DRW_DBG(" handleBit=");
                DRW_DBG(currentObjectDwgBit(&nodeHandleProbe));
                DRW_DBG("\n");
                commitConstraintNode(context, std::move(node), nodeBodyProbe, nodeStringProbe, &nodeHandleProbe, 1u);
                continue;
            }
            if (isAssociativeConstrainedArc(node.m_className)) {
                dwgBuffer nodeHandleProbe =
                    handleProbe.forkIndependent();
                dwgHandle geometryDependency;
                std::int32_t geometryNodeId = 0;
                DRW_Coord center;
                DRW_Coord normal;
                DRW_Coord direction;
                double radius = 0.0;
                double startParameter = 0.0;
                double endParameter = 0.0;
                DRW_Coord startPoint;
                DRW_Coord endPoint;
                const bool handleRead = readGeometryDependency(nodeHandleProbe, geometryDependency, handleEndBit);
                const bool arcParsed = handleRead
                    && readBitLongWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        geometryNodeId)
                    && read3BitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd, center)
                    && read3BitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd, normal)
                    && read3BitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        direction)
                    && readBitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        radius)
                    && readBitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        startParameter)
                    && readBitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        endParameter)
                    // The AC1024 version-0 inline profile omits the
                    // reserved double used by the later registry form.
                    && read3BitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        startPoint)
                    && read3BitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        endPoint);
                if (!arcParsed) {
                    rejectConstraintNode(context, std::move(node));
                    break;
                }
                node.m_dataKind =
                    DRW_AssociativeConstraintNode::DataKind::Arc;
                setGeometryDependency(node, geometryDependency);
                node.m_geometryNodeId = geometryNodeId;
                node.m_center = center;
                node.m_normal = normal;
                node.m_direction = direction;
                node.m_radius = radius;
                node.m_startParameter = startParameter;
                node.m_endParameter = endParameter;
                node.m_hasReserved = false;
                node.m_reserved = 0.0;
                node.m_startPoint = startPoint;
                node.m_endPoint = endPoint;
                node.m_classDataParsed = true;
                DRW_DBG("AC1024 constrained arc decoded id=");
                DRW_DBG(node.m_nodeId); DRW_DBG(" dependency=");
                DRW_DBG(node.m_geometryDependencyHandle);
                DRW_DBG(" center="); DRW_DBG(center.x); DRW_DBG(",");
                DRW_DBG(center.y); DRW_DBG(","); DRW_DBG(center.z);
                DRW_DBG(" normal="); DRW_DBG(normal.x); DRW_DBG(",");
                DRW_DBG(normal.y); DRW_DBG(","); DRW_DBG(normal.z);
                DRW_DBG(" direction="); DRW_DBG(direction.x);
                DRW_DBG(","); DRW_DBG(direction.y); DRW_DBG(",");
                DRW_DBG(direction.z); DRW_DBG(" radius=");
                DRW_DBG(radius); DRW_DBG(" params=");
                DRW_DBG(startParameter); DRW_DBG(",");
                DRW_DBG(endParameter); DRW_DBG(" start=");
                DRW_DBG(startPoint.x); DRW_DBG(",");
                DRW_DBG(startPoint.y); DRW_DBG(",");
                DRW_DBG(startPoint.z); DRW_DBG(" end=");
                DRW_DBG(endPoint.x); DRW_DBG(",");
                DRW_DBG(endPoint.y); DRW_DBG(",");
                DRW_DBG(endPoint.z); DRW_DBG("\n");
                commitConstraintNode(context, std::move(node), nodeBodyProbe, nodeStringProbe, &nodeHandleProbe, 1u);
                continue;
            }
            if (isAssociativeDistanceConstraint(node.m_className)) {
                dwgBuffer nodeHandleProbe =
                    handleProbe.forkIndependent();
                dwgHandle valueDependency;
                dwgHandle dimensionDependency;
                std::int32_t ownerId = 0;
                bool implied = false;
                bool active = false;
                std::uint8_t directionType = 0u;
                DRW_Coord distance;
                const bool handlesRead =
                    readBoundedObjectHandle(
                        nodeHandleProbe, 0u, false, valueDependency,
                        handleEndBit)
                    && valueDependency.code == DRW::DwgHardPointer
                    && valueDependency.ref64 != 0u
                    && readBoundedObjectHandle(
                        nodeHandleProbe, 0u, false,
                        dimensionDependency, handleEndBit)
                    && dimensionDependency.code
                           == DRW::DwgHardPointer
                    && dimensionDependency.ref64 != 0u;
                const bool distanceParsed = handlesRead
                    && readBitLongWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        ownerId)
                    && readBitWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        implied)
                    && (groupVersion != 2
                        || readBitWithinBody(
                            &nodeBodyProbe, version, objectDataEnd,
                            active))
                    && readRawCharWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        directionType)
                    && (directionType == 0u
                        || read3BitDoubleWithinBody(
                            &nodeBodyProbe, version, objectDataEnd,
                            distance));
                if (!distanceParsed) {
                    rejectConstraintNode(context, std::move(node));
                    break;
                }
                node.m_dataKind =
                    DRW_AssociativeConstraintNode::DataKind::Distance;
                setConstraintOwner(node, ownerId, implied, active, groupVersion);
                node.m_hasValueDependencyHandle = true;
                node.m_valueDependencyCode =
                    valueDependency.code;
                node.m_valueDependencyHandle =
                    valueDependency.ref64;
                node.m_hasDimensionDependencyHandle = true;
                node.m_dimensionDependencyCode =
                    dimensionDependency.code;
                node.m_dimensionDependencyHandle =
                    dimensionDependency.ref64;
                node.m_directionType = directionType;
                node.m_hasDistance = directionType != 0u;
                if (node.m_hasDistance)
                    node.m_distance = distance;
                node.m_classDataParsed = true;
                DRW_DBG("AC1024 distance constraint decoded id=");
                DRW_DBG(node.m_nodeId); DRW_DBG(" owner=");
                DRW_DBG(ownerId); DRW_DBG(" implied=");
                DRW_DBG(implied); DRW_DBG(" dependencies=");
                DRW_DBG(static_cast<unsigned>(
                    valueDependency.code));
                DRW_DBG("/"); DRW_DBG(valueDependency.ref64);
                DRW_DBG(",");
                DRW_DBG(static_cast<unsigned>(
                    dimensionDependency.code));
                DRW_DBG("/"); DRW_DBG(dimensionDependency.ref64);
                DRW_DBG(" directionType=");
                DRW_DBG(static_cast<unsigned>(directionType));
                DRW_DBG(" hasDistance=");
                DRW_DBG(node.m_hasDistance);
                if (node.m_hasDistance) {
                    DRW_DBG(" distance=");
                    DRW_DBG(distance.x); DRW_DBG(",");
                    DRW_DBG(distance.y); DRW_DBG(",");
                    DRW_DBG(distance.z);
                }
                DRW_DBG(" bodyBit=");
                DRW_DBG(currentObjectDwgBit(&nodeBodyProbe));
                DRW_DBG(" handleBit=");
                DRW_DBG(currentObjectDwgBit(&nodeHandleProbe));
                DRW_DBG("\n");
                commitConstraintNode(context, std::move(node), nodeBodyProbe, nodeStringProbe, &nodeHandleProbe, 2u);
                continue;
            }
            const bool vertical = isAssociativeVerticalConstraint(node.m_className);
            if (vertical || isAssociativeHorizontalConstraint(node.m_className)) {
                std::int32_t ownerId = 0;
                bool implied = false;
                bool active = false;
                std::int32_t datumLineIndex = 0;
                const std::uint64_t bodyStartBit =
                    currentObjectDwgBit(&nodeBodyProbe);
                const bool datumConstraintParsed =
                    readBitLongWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        ownerId)
                    && readBitWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        implied)
                    && (groupVersion != 2
                        || readBitWithinBody(
                            &nodeBodyProbe, version, objectDataEnd,
                            active))
                    && readBitLongWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        datumLineIndex);
                if (!datumConstraintParsed) {
                    rejectConstraintNode(context, std::move(node));
                    break;
                }
                node.m_dataKind = vertical
                    ? DRW_AssociativeConstraintNode::DataKind::Vertical
                    : DRW_AssociativeConstraintNode::DataKind::Horizontal;
                setConstraintOwner(node, ownerId, implied, active, groupVersion);
                node.m_hasDatumLineIndex = true;
                node.m_datumLineIndex = datumLineIndex;
                node.m_classDataParsed = true;
                DRW_DBG(vertical ? "AC1024 vertical constraint decoded id="
                                  : "AC1024 horizontal constraint decoded id=");
                DRW_DBG(node.m_nodeId); DRW_DBG(" owner=");
                DRW_DBG(ownerId); DRW_DBG(" implied=");
                DRW_DBG(implied); DRW_DBG(" datumLineIndex=");
                DRW_DBG(datumLineIndex);
                if (vertical) {
                    DRW_DBG(" bodyStartBit="); DRW_DBG(bodyStartBit);
                    DRW_DBG(" bodyEndBit=");
                } else {
                    DRW_DBG(" bodyBit=");
                }
                DRW_DBG(currentObjectDwgBit(&nodeBodyProbe));
                DRW_DBG(" handleBit=");
                DRW_DBG(currentObjectDwgBit(&handleProbe));
                DRW_DBG("\n");
                commitConstraintNode(context, std::move(node), nodeBodyProbe, nodeStringProbe);
                continue;
            }
            if (isAssociativeRadiusDiameterConstraint(
                    node.m_className)) {
                dwgBuffer radiusHandleProbe =
                    handleProbe.forkIndependent();
                std::int32_t ownerId = 0;
                bool implied = false;
                bool active = false;
                std::uint8_t mode = 0u;
                dwgHandle valueDependency;
                dwgHandle dimensionDependency;
                const bool radiusDiameterParsed =
                    readBitLongWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        ownerId)
                    && readBitWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        implied)
                    && (groupVersion != 2
                        || readBitWithinBody(
                            &nodeBodyProbe, version, objectDataEnd,
                            active))
                    && readBoundedObjectHandle(
                        radiusHandleProbe, 0u, false,
                        valueDependency, handleEndBit)
                    && valueDependency.code == DRW::DwgHardPointer
                    && valueDependency.ref64 != 0u
                    && readBoundedObjectHandle(
                        radiusHandleProbe, 0u, false,
                        dimensionDependency, handleEndBit)
                    && dimensionDependency.code
                           == DRW::DwgHardPointer
                    && dimensionDependency.ref64 != 0u
                    && readRawCharWithinBody(
                        &nodeBodyProbe, version, objectDataEnd, mode)
                    && mode <= 3u;
                if (!radiusDiameterParsed) {
                    rejectConstraintNode(context, std::move(node));
                    break;
                }
                node.m_dataKind =
                    DRW_AssociativeConstraintNode::DataKind::RadiusDiameter;
                setConstraintOwner(node, ownerId, implied, active, groupVersion);
                node.m_hasValueDependencyHandle = true;
                node.m_valueDependencyCode = valueDependency.code;
                node.m_valueDependencyHandle = valueDependency.ref64;
                node.m_hasDimensionDependencyHandle = true;
                node.m_dimensionDependencyCode =
                    dimensionDependency.code;
                node.m_dimensionDependencyHandle =
                    dimensionDependency.ref64;
                node.m_radiusDiameterMode = mode;
                node.m_classDataParsed = true;
                DRW_DBG("AC1024 radius/diameter constraint decoded id=");
                DRW_DBG(node.m_nodeId); DRW_DBG(" owner=");
                DRW_DBG(ownerId); DRW_DBG(" implied=");
                DRW_DBG(implied); DRW_DBG(" mode=");
                DRW_DBG(static_cast<unsigned>(mode));
                DRW_DBG(" valueDependency=");
                DRW_DBG(static_cast<unsigned>(valueDependency.code));
                DRW_DBG("/"); DRW_DBG(valueDependency.ref64);
                DRW_DBG(" dimensionDependency=");
                DRW_DBG(static_cast<unsigned>(
                    dimensionDependency.code));
                DRW_DBG("/"); DRW_DBG(dimensionDependency.ref64);
                DRW_DBG(" bodyBit=");
                DRW_DBG(currentObjectDwgBit(&nodeBodyProbe));
                DRW_DBG(" handleBit=");
                DRW_DBG(currentObjectDwgBit(&radiusHandleProbe));
                DRW_DBG("\n");
                commitConstraintNode(context, std::move(node), nodeBodyProbe, nodeStringProbe, &radiusHandleProbe, 2u);
                continue;
            }
            if (isAssociativeConstrainedDatumLine(
                    node.m_className)) {
                dwgBuffer datumLineHandleProbe =
                    handleProbe.forkIndependent();
                dwgHandle geometryDependency;
                std::int32_t geometryNodeId = 0;
                DRW_Coord point;
                DRW_Coord direction;
                const bool lineParsed =
                    readBoundedObjectHandle(
                        datumLineHandleProbe, 0u, false,
                        geometryDependency, handleEndBit)
                    && geometryDependency.code == DRW::DwgSoftPointer
                    && geometryDependency.ref64 == 0u
                    && readBitLongWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        geometryNodeId)
                    && read3BitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        point)
                    && read3BitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        direction)
                    && std::isfinite(point.x)
                    && std::isfinite(point.y)
                    && std::isfinite(point.z)
                    && std::isfinite(direction.x)
                    && std::isfinite(direction.y)
                    && std::isfinite(direction.z)
                    && (direction.x != 0.0 || direction.y != 0.0
                        || direction.z != 0.0);
                if (!lineParsed) {
                    rejectConstraintNode(context, std::move(node));
                    break;
                }
                node.m_dataKind =
                    DRW_AssociativeConstraintNode::DataKind::Line;
                setGeometryDependency(node, geometryDependency);
                node.m_geometryNodeId = geometryNodeId;
                node.m_hasPoint = true;
                node.m_point = point;
                node.m_direction = direction;
                node.m_isRay = false;
                node.m_classDataParsed = true;
                DRW_DBG("AC1024 constrained datum line decoded id=");
                DRW_DBG(node.m_nodeId); DRW_DBG(" dependency=");
                DRW_DBG(static_cast<unsigned>(
                    geometryDependency.code));
                DRW_DBG("/"); DRW_DBG(geometryDependency.ref64);
                DRW_DBG(" geometryNodeId=");
                DRW_DBG(geometryNodeId); DRW_DBG(" point=");
                DRW_DBG(point.x); DRW_DBG(","); DRW_DBG(point.y);
                DRW_DBG(","); DRW_DBG(point.z);
                DRW_DBG(" direction="); DRW_DBG(direction.x);
                DRW_DBG(","); DRW_DBG(direction.y); DRW_DBG(",");
                DRW_DBG(direction.z); DRW_DBG(" bodyBit=");
                DRW_DBG(currentObjectDwgBit(&nodeBodyProbe));
                DRW_DBG(" handleBit=");
                DRW_DBG(currentObjectDwgBit(&datumLineHandleProbe));
                DRW_DBG("\n");
                commitConstraintNode(context, std::move(node), nodeBodyProbe, nodeStringProbe, &datumLineHandleProbe, 1u);
                continue;
            }
            if (isAssociativeConstrainedRigidSet(
                    node.m_className)) {
                dwgBuffer rigidHandleProbe =
                    handleProbe.forkIndependent();
                dwgHandle geometryDependency;
                std::int32_t geometryNodeId = 0;
                bool reserved = false;
                std::array<double, 16> transform{};
                std::int32_t geometryCount = -1;
                std::vector<std::int32_t> geometryIds;
                const std::uint64_t bodyStartBit =
                    currentObjectDwgBit(&nodeBodyProbe);
                const std::uint64_t handleStartBit =
                    currentObjectDwgBit(&rigidHandleProbe);
                bool rigidSetParsed = readBoundedObjectHandle(
                        rigidHandleProbe, 0u, false,
                        geometryDependency, handleEndBit)
                    && geometryDependency.code
                           == DRW::DwgSoftPointer
                    && geometryDependency.ref64 == 0u
                    && readBitLongWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        geometryNodeId)
                    && readBitWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        reserved);
                for (double& value : transform) {
                    if (!rigidSetParsed)
                        break;
                    rigidSetParsed = readBitDoubleWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        value);
                }
                if (rigidSetParsed) {
                    rigidSetParsed = readBitLongWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        geometryCount);
                    if (rigidSetParsed
                        && !isValidAssocCount(geometryCount)) {
                        boundedCountOverflow = true;
                        rigidSetParsed = false;
                    }
                }
                if (rigidSetParsed) {
                    rigidSetParsed = countFitsObjectBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        geometryCount, 8u);
                }
                if (rigidSetParsed
                    && !DRW::reserve(geometryIds, geometryCount)) {
                    allocationFailure = true;
                    rigidSetParsed = false;
                }
                for (std::int32_t index = 0;
                     rigidSetParsed && index < geometryCount; ++index) {
                    std::int32_t geometryId = 0;
                    rigidSetParsed = readBitLongWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        geometryId);
                    if (rigidSetParsed)
                        geometryIds.push_back(geometryId);
                }
                if (!rigidSetParsed) {
                    rejectConstraintNode(context, std::move(node));
                    break;
                }
                node.m_dataKind =
                    DRW_AssociativeConstraintNode::DataKind::RigidSet;
                setGeometryDependency(node, geometryDependency);
                node.m_geometryNodeId = geometryNodeId;
                node.m_hasRigidSetReservedFlag = true;
                node.m_rigidSetReservedFlag = reserved;
                node.m_hasRigidSetTransform = true;
                node.m_rigidSetTransform = transform;
                node.m_rigidSetGeometryIds =
                    std::move(geometryIds);
                node.m_classDataParsed = true;
                DRW_DBG("AC1024 constrained rigid set decoded id=");
                DRW_DBG(node.m_nodeId); DRW_DBG(" dependency=");
                DRW_DBG(static_cast<unsigned>(geometryDependency.code));
                DRW_DBG("/"); DRW_DBG(geometryDependency.ref64);
                DRW_DBG(" geometryNodeId=");
                DRW_DBG(geometryNodeId); DRW_DBG(" reserved=");
                DRW_DBG(reserved); DRW_DBG(" transform=");
                for (std::size_t index = 0;
                     index < transform.size(); ++index) {
                    if (index != 0u)
                        DRW_DBG(",");
                    DRW_DBG(transform[index]);
                }
                DRW_DBG(" geometryIds=");
                for (std::size_t index = 0;
                     index < node.m_rigidSetGeometryIds.size();
                     ++index) {
                    if (index != 0u)
                        DRW_DBG(",");
                    DRW_DBG(node.m_rigidSetGeometryIds[index]);
                }
                DRW_DBG(" bodyStartBit="); DRW_DBG(bodyStartBit);
                DRW_DBG(" bodyEndBit=");
                DRW_DBG(currentObjectDwgBit(&nodeBodyProbe));
                DRW_DBG(" handleStartBit=");
                DRW_DBG(handleStartBit); DRW_DBG(" handleEndBit=");
                DRW_DBG(currentObjectDwgBit(&rigidHandleProbe));
                DRW_DBG("\n");
                commitConstraintNode(context, std::move(node), nodeBodyProbe, nodeStringProbe, &rigidHandleProbe, 1u);
                continue;
            }
            // The common node envelope is known, but the following
            // class body is not. Keep this node prefix and preserve
            // the remaining group bytes without guessing its span.
            DRW_DBG("AC1024 unsupported constraint node class=");
            DRW_DBG(node.m_className.c_str()); DRW_DBG(" id=");
            DRW_DBG(node.m_nodeId); DRW_DBG("\n");
            commitConstraintNode(context, std::move(node), nodeBodyProbe, nodeStringProbe);
            complete = false;
            break;
        }

        bool implied = false;
        bool active = false;
        if (!readBitLongWithinBody(&nodeBodyProbe, version,
                                   objectDataEnd, node.m_ownerId)
            || !readBitWithinBody(&nodeBodyProbe, version,
                                  objectDataEnd, implied)
            || (groupVersion == 2
                && !readBitWithinBody(&nodeBodyProbe, version,
                                      objectDataEnd, active))) {
            node.m_classDataParsed = false;
            rejectConstraintNode(context, std::move(node));
            break;
        }
        node.m_dataKind =
            DRW_AssociativeConstraintNode::DataKind::Geometrical;
        node.m_isImplied = implied;
        // The legacy inline layout has no active bit. Preserve its
        // absence instead of synthesizing a value.
        node.m_hasActiveFlag = groupVersion == 2;
        node.m_isActive = active;
        node.m_classDataParsed = true;
        if (equalsAsciiCaseInsensitive(
                node.m_className, "AcParallelConstraint")) {
            DRW_DBG("AC1024 parallel constraint decoded id=");
            DRW_DBG(node.m_nodeId); DRW_DBG(" owner=");
            DRW_DBG(node.m_ownerId); DRW_DBG(" implied=");
            DRW_DBG(node.m_isImplied); DRW_DBG(" activePresent=");
            DRW_DBG(node.m_hasActiveFlag); DRW_DBG(" bodyBit=");
            DRW_DBG(currentObjectDwgBit(&nodeBodyProbe));
            DRW_DBG(" handleBit=");
            DRW_DBG(currentObjectDwgBit(&handleProbe));
            DRW_DBG("\n");
        }
        commitConstraintNode(context, std::move(node), nodeBodyProbe, nodeStringProbe);
    }
    if (complete) {
        const bool allNodesDecoded = constraintNodes.size()
            == static_cast<std::size_t>(nodeCount);
        const bool bodyAtEnd =
            currentObjectDwgBit(&bodyProbe) == objectDataEnd;
        const bool stringPaddingConsumed =
            consumeZeroPaddingWithinBounds(&groupStringProbe,
                                           stringDataEnd, 7u);
        constraintNodesParsed = allNodesDecoded && bodyAtEnd
            && stringPaddingConsumed;
        complete = constraintNodesParsed;
    }
}
} // namespace drw_detail
