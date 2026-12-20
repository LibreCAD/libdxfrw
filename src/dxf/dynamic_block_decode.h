// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LIBDXFRW_DYNAMIC_BLOCK_DECODE_H
#define LIBDXFRW_DYNAMIC_BLOCK_DECODE_H

#include "drw_objects.h"
#include <cmath>
#include <limits>
#include <string_view>

class dxfReader;

namespace drw_detail { namespace dynamic_block {
// Validate before assigning so failed groups leave their destination unchanged.
inline bool integerGroup(const DRW_Variant* group, int code, std::int32_t& value) {
    if (group == nullptr || group->code() != code
        || group->type() != DRW_Variant::INTEGER
        || group->i_val() < std::numeric_limits<std::int32_t>::min()
        || group->i_val() > std::numeric_limits<std::int32_t>::max())
        return false;
    value = static_cast<std::int32_t>(group->i_val());
    return true;
}

inline bool doubleGroup(const DRW_Variant* group, int code, double& value) {
    if (group == nullptr || group->code() != code
        || group->type() != DRW_Variant::DOUBLE
        || !std::isfinite(group->d_val()))
        return false;
    value = group->d_val();
    return true;
}

inline bool stringGroup(const DRW_Variant* group, int code) {
    return group != nullptr && group->code() == code
        && group->type() == DRW_Variant::STRING && group->c_str() != nullptr;
}

inline bool stringGroup(const DRW_Variant* group, int code, std::string_view& value) {
    if (!stringGroup(group, code)) return false;
    value = group->c_str();
    return true;
}

inline bool markerGroup(const DRW_Variant* group, std::string_view marker) {
    return stringGroup(group, 100) && std::string_view(group->c_str()) == marker;
}

// These bodies accept an opaque object header before the first EvalExpr.
// Decoders that validate the header themselves start at their own cursor.
static inline std::size_t evalExprStart(const DRW_RawDxfObject& raw) {
    std::size_t cursor = 0;
    while (cursor < raw.groups.size()
           && !markerGroup(&raw.groups[cursor], "AcDbEvalExpr"))
        ++cursor;
    return cursor;
}

// Publish the common DXF evaluation expression and element fields only after
// the caller has validated the body and acquired any retained-byte lease.
inline void publishDynamicEval(DRW_DynamicBlockObject& data, std::int32_t node,
                               std::int32_t major, std::int32_t minor) {
    data.m_nodeId = static_cast<std::uint32_t>(node);
    data.m_major = static_cast<std::uint32_t>(major);
    data.m_minor = static_cast<std::uint32_t>(minor);
    data.m_parentId = std::numeric_limits<std::uint32_t>::max();
    data.m_valueCode = -9999;
    data.m_evalExprParsed = true;
}

inline void publishDynamicElementFields(DRW_DynamicBlockObject& data,
                                        std::int32_t major, std::int32_t minor,
                                        std::int32_t eed1071) {
    data.m_elementMajor = static_cast<std::uint32_t>(major);
    data.m_elementMinor = static_cast<std::uint32_t>(minor);
    data.m_eed1071 = eed1071;
}

// A failed read consumes the same group as the individual body parsers.
struct DynamicBlockGroups {
    const DRW_RawDxfObject& raw;
    std::size_t& cursor;

    const DRW_Variant* take(int code) {
        if (cursor >= raw.groups.size()) return nullptr;
        const DRW_Variant* group = &raw.groups[cursor++];
        return group->code() == code ? group : nullptr;
    }
    bool integer(int code, std::int32_t& value) {
        return integerGroup(take(code), code, value);
    }
    bool number(int code, double& value) {
        return doubleGroup(take(code), code, value);
    }
    bool text(int code, std::string_view& value) {
        return stringGroup(take(code), code, value);
    }
    bool marker(std::string_view value) { return markerGroup(take(100), value); }
    bool hasRoom(std::size_t count, std::size_t reserved) const {
        return cursor <= raw.groups.size() && reserved <= raw.groups.size() - cursor
            && count <= raw.groups.size() - cursor - reserved;
    }
};

bool decodePurge(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader*);
bool decodeEval(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader*);
bool decodeDependency(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader*);
bool decodeBasePoint(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* , std::shared_ptr<DxfReadRetainedLease>& lease);
bool decodeTwoPoint(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* , std::shared_ptr<DxfReadRetainedLease>& lease);
bool decodeAlignment(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* , std::shared_ptr<DxfReadRetainedLease>& lease);
bool decodeLinearAction(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* , std::shared_ptr<DxfReadRetainedLease>& lease);
bool decodeFlipAction(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* , std::shared_ptr<DxfReadRetainedLease>& lease);
bool decodeLookupAction(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* , std::shared_ptr<DxfReadRetainedLease>& lease);
bool decodeGripLocation(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* , std::shared_ptr<DxfReadRetainedLease>& lease);
bool decodeVisibilityGrip(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* , std::shared_ptr<DxfReadRetainedLease>& lease);
bool decodeGrip(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* , std::shared_ptr<DxfReadRetainedLease>& lease);
bool decodeVisibilityParameter(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* , std::shared_ptr<DxfReadRetainedLease>& lease);
}} // namespace drw_detail::dynamic_block

#endif
