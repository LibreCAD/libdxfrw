// SPDX-License-Identifier: GPL-2.0-or-later
#include "drw_objects_detail.h"
#include "drw_objects_constraint_detail.h"

namespace drw_detail {
namespace {

using Node = DRW_AssociativeConstraintNode;
using Kind = Node::DataKind;

Kind constraintKind(const UTF8STRING& name) {
    if (isPlainAssociativeGeometricalConstraint(name)) return Kind::Geometrical;
    if (isAssociativeConstrainedImplicitPoint(name)) return Kind::ImplicitPoint;
    if (isAssociativeConstrainedBoundedLine(name)) return Kind::BoundedLine;
    if (isAssociativeConstrainedCircle(name)) return Kind::Circle;
    if (isAssociativeConstrainedArc(name)) return Kind::Arc;
    if (isAssociativeDistanceConstraint(name)) return Kind::Distance;
    if (isAssociativeVerticalConstraint(name)) return Kind::Vertical;
    if (isAssociativeHorizontalConstraint(name)) return Kind::Horizontal;
    if (isAssociativeRadiusDiameterConstraint(name)) return Kind::RadiusDiameter;
    if (isAssociativeConstrainedDatumLine(name)) return Kind::Line;
    if (isAssociativeConstrainedRigidSet(name)) return Kind::RigidSet;
    return Kind::Unsupported;
}

void tracePoint(const DRW_Coord& point) {
    DRW_DBG(point.x); DRW_DBG(","); DRW_DBG(point.y); DRW_DBG(","); DRW_DBG(point.z);
}

void traceHandle(const dwgHandle& handle) {
    DRW_DBG(static_cast<unsigned>(handle.code));
    DRW_DBG("/"); DRW_DBG(handle.ref64);
}

template<class Values>
void traceList(const Values& values) {
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i)
            DRW_DBG(",");
        DRW_DBG(values[i]);
    }
}

struct ConstraintNodeReader {
    ConstraintNodesContext& context;
    dwgBuffer& body;
    Node& node;

    bool readLong(std::int32_t& value) {
        return readBitLongWithinBody(&body, context.version, context.objectDataEnd, value);
    }

    bool readFlag(bool& value) {
        return readBitWithinBody(&body, context.version, context.objectDataEnd, value);
    }

    bool readByte(std::uint8_t& value) {
        return readRawCharWithinBody(&body, context.version, context.objectDataEnd, value);
    }

    bool readDouble(double& value) {
        return readBitDoubleWithinBody(&body, context.version, context.objectDataEnd, value);
    }

    bool readPoint(DRW_Coord& point) {
        return read3BitDoubleWithinBody(&body, context.version, context.objectDataEnd, point);
    }

    bool readIds(std::vector<std::int32_t>& ids) {
        std::int32_t count = 0;
        if (!readLong(count))
            return false;
        if (!isValidAssocCount(count)) {
            context.boundedCountOverflow = true;
            return false;
        }
        if (!countFitsObjectBody(&body, context.version, context.objectDataEnd, count, 8u))
            return false;
        if (!DRW::reserve(ids, count)) {
            context.allocationFailure = true;
            return false;
        }
        for (std::int32_t i = 0; i < count; ++i) {
            std::int32_t id = 0;
            if (!readLong(id))
                return false;
            ids.push_back(id);
        }
        return true;
    }

    bool readEnvelope(dwgBuffer& strings) {
        if (!readAssocConstraintClassNameWithinBounds(&body, &strings, context.version,
                context.objectDataEnd, context.stringDataEnd, node.m_className)
            || !readLong(node.m_nodeId))
            return false;
        node.m_hasStatus = context.groupVersion == 2;
        return (!node.m_hasStatus || readByte(node.m_status)) && readIds(node.m_connections);
    }

    bool readOwner(std::int32_t& id, bool& implied, bool& active) {
        return readLong(id) && readFlag(implied) && (context.groupVersion != 2 || readFlag(active));
    }

    void setOwner(std::int32_t id, bool implied, bool active) {
        node.m_ownerId = id;
        node.m_isImplied = implied;
        // The older inline spelling has no active bit.
        node.m_hasActiveFlag = context.groupVersion == 2;
        node.m_isActive = active;
    }

    void tracePositions(dwgBuffer& handles) {
        DRW_DBG(" bodyBit="); DRW_DBG(currentObjectDwgBit(&body));
        DRW_DBG(" handleBit="); DRW_DBG(currentObjectDwgBit(&handles)); DRW_DBG("\n");
    }

    bool readGeometrical(Kind kind) {
        bool implied = false, active = false;
        if (kind == Kind::Geometrical) {
            // This profile retains an already decoded owner on a short flag tail.
            if (!readOwner(node.m_ownerId, implied, active))
                return false;
            setOwner(node.m_ownerId, implied, active);
            if (equalsAsciiCaseInsensitive(node.m_className, "AcParallelConstraint")) {
                DRW_DBG("AC1024 parallel constraint decoded id="); DRW_DBG(node.m_nodeId);
                DRW_DBG(" owner="); DRW_DBG(node.m_ownerId); DRW_DBG(" implied="); DRW_DBG(implied);
                DRW_DBG(" activePresent="); DRW_DBG(node.m_hasActiveFlag);
                tracePositions(context.handleProbe);
            }
            return true;
        }

        std::int32_t owner = 0, datum = 0;
        const auto bodyStart = currentObjectDwgBit(&body);
        if (!readOwner(owner, implied, active) || !readLong(datum))
            return false;
        setOwner(owner, implied, active);
        node.m_hasDatumLineIndex = true;
        node.m_datumLineIndex = datum;
        const bool vertical = kind == Kind::Vertical;
        DRW_DBG(vertical ? "AC1024 vertical constraint decoded id="
                         : "AC1024 horizontal constraint decoded id=");
        DRW_DBG(node.m_nodeId); DRW_DBG(" owner="); DRW_DBG(owner);
        DRW_DBG(" implied="); DRW_DBG(implied); DRW_DBG(" datumLineIndex="); DRW_DBG(datum);
        if (vertical) {
            DRW_DBG(" bodyStartBit="); DRW_DBG(bodyStart); DRW_DBG(" bodyEndBit=");
            DRW_DBG(currentObjectDwgBit(&body)); DRW_DBG(" handleBit=");
            DRW_DBG(currentObjectDwgBit(&context.handleProbe)); DRW_DBG("\n");
        } else {
            tracePositions(context.handleProbe);
        }
        return true;
    }

    bool readHardPointer(dwgBuffer& handles, dwgHandle& dependency) {
        return readBoundedObjectHandle(handles, 0u, false, dependency, context.handleEndBit)
            && dependency.code == DRW::DwgHardPointer && dependency.ref64 != 0u;
    }

    bool readDimension(Kind kind, dwgBuffer& handles) {
        const bool distance = kind == Kind::Distance;
        dwgHandle value, dimension;
        std::int32_t owner = 0;
        bool implied = false, active = false;
        std::uint8_t mode = 0;
        DRW_Coord vector;
        // Distance checks the handles first. Radius/diameter reads the owner first.
        if ((!distance && !readOwner(owner, implied, active))
            || !readHardPointer(handles, value) || !readHardPointer(handles, dimension)
            || (distance && !readOwner(owner, implied, active)) || !readByte(mode)
            || (distance ? (mode && !readPoint(vector)) : mode > 3))
            return false;
        setOwner(owner, implied, active);
        node.m_hasValueDependencyHandle = true;
        node.m_valueDependencyCode = value.code;
        node.m_valueDependencyHandle = value.ref64;
        node.m_hasDimensionDependencyHandle = true;
        node.m_dimensionDependencyCode = dimension.code;
        node.m_dimensionDependencyHandle = dimension.ref64;

        DRW_DBG(distance ? "AC1024 distance constraint decoded id="
                         : "AC1024 radius/diameter constraint decoded id=");
        DRW_DBG(node.m_nodeId); DRW_DBG(" owner="); DRW_DBG(owner);
        DRW_DBG(" implied="); DRW_DBG(implied);
        if (distance) {
            node.m_directionType = mode;
            node.m_hasDistance = mode != 0;
            DRW_DBG(" dependencies="); traceHandle(value); DRW_DBG(","); traceHandle(dimension);
            DRW_DBG(" directionType="); DRW_DBG(static_cast<unsigned>(mode));
            DRW_DBG(" hasDistance="); DRW_DBG(node.m_hasDistance);
            if (node.m_hasDistance) {
                node.m_distance = vector;
                DRW_DBG(" distance="); tracePoint(vector);
            }
        } else {
            node.m_radiusDiameterMode = mode;
            DRW_DBG(" mode="); DRW_DBG(static_cast<unsigned>(mode));
            DRW_DBG(" valueDependency="); traceHandle(value);
            DRW_DBG(" dimensionDependency="); traceHandle(dimension);
        }
        tracePositions(handles);
        return true;
    }

    bool readImplicitPoint(bool present) {
        DRW_Coord point;
        std::uint8_t type = 0;
        std::int32_t index = 0, curveId = 0;
        if ((present && !readPoint(point)) || !readByte(type) || !readLong(index) || !readLong(curveId))
            return false;
        node.m_hasPoint = present;
        node.m_point = point;
        node.m_pointType = type;
        node.m_pointIndex = index;
        node.m_curveNodeId = curveId;
        return true;
    }

    bool readLine(bool bounded) {
        DRW_Coord point, direction, start, end;
        bool ray = false;
        if (!readPoint(point) || !readPoint(direction))
            return false;
        if (bounded) {
            if (!readFlag(ray) || !readPoint(start) || !readPoint(end))
                return false;
        } else if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z)
                   || !std::isfinite(direction.x) || !std::isfinite(direction.y) || !std::isfinite(direction.z)
                   || (direction.x == 0.0 && direction.y == 0.0 && direction.z == 0.0)) {
            return false;
        }
        node.m_hasPoint = true;
        node.m_point = point;
        node.m_direction = direction;
        node.m_isRay = ray;
        node.m_startPoint = start;
        node.m_endPoint = end;
        return true;
    }

    bool readCircle(bool arc) {
        DRW_Coord center, normal, direction, start, end;
        double radius = 0.0, first = 0.0, last = 0.0;
        // The inline AC1024 profile omits the registry form's reserved double.
        if (!readPoint(center) || !readPoint(normal) || !readPoint(direction)
            || !readDouble(radius) || !readDouble(first) || !readDouble(last)
            || (arc && (!readPoint(start) || !readPoint(end))))
            return false;
        node.m_center = center;
        node.m_normal = normal;
        node.m_direction = direction;
        node.m_radius = radius;
        node.m_startParameter = first;
        node.m_endParameter = last;
        node.m_startPoint = start;
        node.m_endPoint = end;
        return true;
    }

    bool readRigidSet() {
        bool reserved = false;
        std::array<double, 16> transform{};
        std::vector<std::int32_t> ids;
        if (!readFlag(reserved))
            return false;
        for (double& value : transform)
            if (!readDouble(value))
                return false;
        if (!readIds(ids))
            return false;
        node.m_hasRigidSetReservedFlag = true;
        node.m_rigidSetReservedFlag = reserved;
        node.m_hasRigidSetTransform = true;
        node.m_rigidSetTransform = transform;
        node.m_rigidSetGeometryIds = std::move(ids);
        return true;
    }

    bool readGeometry(Kind kind, dwgBuffer& handles) {
        const auto bodyStart = currentObjectDwgBit(&body);
        const auto handleStart = currentObjectDwgBit(&handles);
        dwgHandle dependency;
        std::int32_t id = 0;
        if (!readBoundedObjectHandle(handles, 0u, false, dependency, context.handleEndBit)
            || dependency.code != DRW::DwgSoftPointer)
            return false;
        const bool nullRequired = kind == Kind::Line || kind == Kind::RigidSet;
        if ((kind != Kind::ImplicitPoint && (dependency.ref64 == 0) != nullRequired) || !readLong(id))
            return false;
        switch (kind) {
        case Kind::ImplicitPoint:
            if (!readImplicitPoint(dependency.ref64 != 0))
                return false;
            break;
        case Kind::BoundedLine:
        case Kind::Line:
            if (!readLine(kind == Kind::BoundedLine))
                return false;
            if (kind == Kind::Line) {
                DRW_DBG("AC1024 constrained datum line decoded id="); DRW_DBG(node.m_nodeId);
                DRW_DBG(" dependency="); traceHandle(dependency);
                DRW_DBG(" geometryNodeId="); DRW_DBG(id); DRW_DBG(" point="); tracePoint(node.m_point);
                DRW_DBG(" direction="); tracePoint(node.m_direction);
                tracePositions(handles);
            }
            break;
        case Kind::Circle:
        case Kind::Arc:
            if (!readCircle(kind == Kind::Arc))
                return false;
            DRW_DBG(kind == Kind::Arc ? "AC1024 constrained arc decoded id="
                                     : "AC1024 constrained circle decoded id=");
            DRW_DBG(node.m_nodeId); DRW_DBG(" dependency="); DRW_DBG(dependency.ref64);
            DRW_DBG(" center="); tracePoint(node.m_center); DRW_DBG(" normal="); tracePoint(node.m_normal);
            DRW_DBG(" direction="); tracePoint(node.m_direction); DRW_DBG(" radius="); DRW_DBG(node.m_radius);
            DRW_DBG(" params="); DRW_DBG(node.m_startParameter); DRW_DBG(","); DRW_DBG(node.m_endParameter);
            if (kind == Kind::Arc) {
                DRW_DBG(" start="); tracePoint(node.m_startPoint); DRW_DBG(" end="); tracePoint(node.m_endPoint);
                DRW_DBG("\n");
            } else {
                tracePositions(handles);
            }
            break;
        case Kind::RigidSet:
            if (!readRigidSet())
                return false;
            DRW_DBG("AC1024 constrained rigid set decoded id="); DRW_DBG(node.m_nodeId);
            DRW_DBG(" dependency="); traceHandle(dependency); DRW_DBG(" geometryNodeId="); DRW_DBG(id);
            DRW_DBG(" reserved="); DRW_DBG(node.m_rigidSetReservedFlag);
            DRW_DBG(" transform="); traceList(node.m_rigidSetTransform);
            DRW_DBG(" geometryIds="); traceList(node.m_rigidSetGeometryIds);
            DRW_DBG(" bodyStartBit="); DRW_DBG(bodyStart); DRW_DBG(" bodyEndBit="); DRW_DBG(currentObjectDwgBit(&body));
            DRW_DBG(" handleStartBit="); DRW_DBG(handleStart); DRW_DBG(" handleEndBit=");
            DRW_DBG(currentObjectDwgBit(&handles)); DRW_DBG("\n");
            break;
        default:
            return false;
        }
        node.m_hasGeometryDependency = true;
        node.m_geometryDependencyCode = dependency.code;
        node.m_geometryDependencyHandle = dependency.ref64;
        node.m_geometryNodeId = id;
        return true;
    }

    void commit(Kind kind, dwgBuffer& strings, dwgBuffer* handles = nullptr, std::size_t count = 0) {
        node.m_dataKind = kind;
        node.m_classDataParsed = kind != Kind::Unsupported;
        context.constraintNodes.push_back(std::move(node));
        context.bodyProbe = body;
        context.groupStringProbe = strings;
        if (handles)
            context.handleProbe = *handles;
        context.decodedHandleCount += count;
    }

    bool decode(dwgBuffer& strings) {
        if (!readEnvelope(strings))
            return false;
        const auto kind = constraintKind(node.m_className);
        if (kind == Kind::Unsupported) {
            // Only the envelope has a known span. Leave the unknown body for raw retention.
            DRW_DBG("AC1024 unsupported constraint node class=");
            DRW_DBG(node.m_className.c_str()); DRW_DBG(" id="); DRW_DBG(node.m_nodeId); DRW_DBG("\n");
            commit(kind, strings);
            return false;
        }
        if (kind == Kind::Geometrical || kind == Kind::Vertical || kind == Kind::Horizontal) {
            if (readGeometrical(kind)) {
                commit(kind, strings);
                return true;
            }
        } else {
            dwgBuffer handles = context.handleProbe.forkIndependent();
            const bool dimensional = kind == Kind::Distance || kind == Kind::RadiusDiameter;
            if (dimensional ? readDimension(kind, handles) : readGeometry(kind, handles)) {
                commit(kind, strings, &handles, dimensional ? 2u : 1u);
                return true;
            }
        }
        // A recognized class with an incomplete tail retains the prefix
        // for diagnostics. None of its three stream positions are committed.
        context.constraintNodes.push_back(std::move(node));
        return false;
    }
};

} // namespace

void decodeConstraintNodes(ConstraintNodesContext context) {
    if (!DRW::reserve(context.constraintNodes, context.nodeCount)) {
        context.complete = false;
        context.allocationFailure = true;
    }
    for (std::int32_t i = 0; context.complete && i < context.nodeCount; ++i) {
        dwgBuffer body = context.bodyProbe.forkIndependent();
        dwgBuffer strings = context.groupStringProbe.forkIndependent();
        Node node;
        ConstraintNodeReader reader{context, body, node};
        context.complete = reader.decode(strings);
    }
    if (context.complete) {
        const bool allNodes = context.constraintNodes.size() == static_cast<std::size_t>(context.nodeCount);
        const bool bodyAtEnd = currentObjectDwgBit(&context.bodyProbe) == context.objectDataEnd;
        const bool stringsAtEnd = consumeZeroPaddingWithinBounds(&context.groupStringProbe, context.stringDataEnd, 7u);
        context.constraintNodesParsed = allNodes && bodyAtEnd && stringsAtEnd;
        context.complete = context.constraintNodesParsed;
    }
}
} // namespace drw_detail
