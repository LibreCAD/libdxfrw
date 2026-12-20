// SPDX-License-Identifier: GPL-2.0-or-later
#include "dynamic_block_decode.h"
#include "libdxfrw_detail.h"
#include "intern/dxfreader.h"

namespace drw_detail { namespace dynamic_block {

bool decodeGripLocation(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* reader, std::shared_ptr<DxfReadRetainedLease>& lease) {
    // AC1024 sources contain both the absent EvalExpr value
    // sentinel and the code-40 double variant. Preserve their
    // distinct DXF field spans; other value codes stay raw-only.
    std::array<const DRW_Variant*, 10> body{};
    std::size_t bodyCount = 0u;
    bool inBody = false;
    bool completeBody = true;
    for (const DRW_Variant& group : raw.groups) {
        if (group.code() == 100
            && group.type() == DRW_Variant::STRING) {
            const char* marker = group.c_str();
            const std::string_view name = marker != nullptr
                ? std::string_view(marker) : std::string_view();
            if (!inBody) {
                if (name == "AcDbEvalExpr") {
                    inBody = true;
                    body[bodyCount++] = &group;
                }
                continue;
            }
            if ((bodyCount == 4u || bodyCount == 7u)
                && name == "AcDbBlockGripExpr") {
                body[bodyCount++] = &group;
                continue;
            }
            completeBody = false;
            continue;
        }
        if (!inBody)
            continue;
        if (bodyCount >= body.size()) {
            completeBody = false;
            continue;
        }
        body[bodyCount++] = &group;
    }
    std::int32_t nodeId = 0;
    std::int32_t major = 0;
    std::int32_t minor = 0;
    std::int32_t valueCode = 0;
    std::int32_t gripType = 0;
    const bool hasValueDouble = bodyCount == body.size();
    const bool hasNoValue = bodyCount == 7u;
    const std::size_t gripSubclassIndex = hasValueDouble ? 7u : 4u;
    const std::size_t gripTypeIndex = gripSubclassIndex + 1u;
    const std::size_t gripExpressionIndex = gripSubclassIndex + 2u;
    const DRW_Variant* evaluatedText =
        hasValueDouble ? body[4] : nullptr;
    const DRW_Variant* evaluatedDouble =
        hasValueDouble ? body[6] : nullptr;
    const DRW_Variant* gripExpression =
        (hasValueDouble || hasNoValue)
            ? body[gripExpressionIndex] : nullptr;
    if (hasNoValue)
        valueCode = -9999;
    completeBody = completeBody && inBody
        && (hasValueDouble || hasNoValue)
        && body[0] != nullptr && body[0]->code() == 100
        && body[1] != nullptr && body[1]->code() == 90
        && body[2] != nullptr && body[2]->code() == 98
        && body[3] != nullptr && body[3]->code() == 99
        && (!hasValueDouble
            || (evaluatedText != nullptr
                && evaluatedText->code() == 1
                && evaluatedText->type() == DRW_Variant::STRING
                && evaluatedText->c_str() != nullptr
                && evaluatedText->c_str()[0] == '\0'
                && integerGroup(body[5], 70, valueCode)
                && valueCode == 40
                && evaluatedDouble != nullptr
                && evaluatedDouble->code() == 40
                && evaluatedDouble->type() == DRW_Variant::DOUBLE
                && std::isfinite(evaluatedDouble->d_val())))
        && body[gripSubclassIndex] != nullptr
        && body[gripSubclassIndex]->code() == 100
        && integerGroup(body[gripTypeIndex], 91, gripType)
        && gripExpression != nullptr
        && gripExpression->code() == 300
        && gripExpression->type() == DRW_Variant::STRING
        && gripExpression->c_str() != nullptr
        && integerGroup(body[1], 90, nodeId)
        && integerGroup(body[2], 98, major)
        && integerGroup(body[3], 99, minor)
        && nodeId >= 0 && major == 33 && minor == 29;
    if (completeBody) {
        const char* expression = gripExpression->c_str();
        DxfReadRetainedLeaseCheckpoint expressionCheckpoint(
            lease);
        if (!retainDxfReadBytes(
                lease,
                reader->retainedByteBudget(),
                std::strlen(expression)))
            return false;
        try {
            data.m_nodeId = static_cast<std::uint32_t>(nodeId);
            data.m_major = static_cast<std::uint32_t>(major);
            data.m_minor = static_cast<std::uint32_t>(minor);
            data.m_parentId =
                std::numeric_limits<std::uint32_t>::max();
            data.m_valueCode = static_cast<std::int16_t>(valueCode);
            data.m_valueDouble = hasValueDouble
                ? evaluatedDouble->d_val() : 0.0;
            data.m_hasValueDouble = hasValueDouble;
            data.m_gripType = gripType;
            data.m_gripExpr = expression;
        } catch (...) {
            return false;
        }
        expressionCheckpoint.commit();
        data.m_evalExprParsed = true;
    }
    data.m_bodyFullyDecoded = completeBody;
    return true;
}

namespace {

enum class GripTail { Visibility, Orientation, Flip };

// The fixed BlockGrip prefix is followed by a visibility marker alone,
// an orientation, or an orientation plus the flip grip's combined state.
bool decodeBlockGrip(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw,
                     dxfReader* reader, std::shared_ptr<DxfReadRetainedLease>& lease,
                     std::string_view subclass, GripTail tail) {
    const bool oriented = tail != GripTail::Visibility;
    std::size_t cursor = evalExprStart(raw);
    DynamicBlockGroups groups{raw, cursor};
    std::int32_t nodeId, evalMajor, evalMinor, elementMajor, elementMinor, eed1071;
    std::int32_t grip91, grip92, cycling, weight, combinedState = 0;
    DRW_Coord location, orientation;
    std::string_view name;
    const bool complete = groups.marker("AcDbEvalExpr")
        && groups.integer(90, nodeId)
        && groups.integer(98, evalMajor)
        && groups.integer(99, evalMinor)
        && groups.marker("AcDbBlockElement")
        && groups.text(300, name)
        && (oriented || (!name.empty() && name.size() <= DRW::kMaxDxfBinaryPayloadBytes))
        && groups.integer(98, elementMajor)
        && groups.integer(99, elementMinor)
        && groups.integer(1071, eed1071)
        && groups.marker("AcDbBlockGrip")
        && groups.integer(91, grip91)
        && groups.integer(92, grip92)
        && groups.number(1010, location.x)
        && groups.number(1020, location.y)
        && groups.number(1030, location.z)
        && groups.integer(280, cycling)
        && (cycling == 0 || cycling == 1)
        && groups.integer(93, weight)
        && groups.marker(subclass)
        && (!oriented || (groups.number(140, orientation.x)
                          && groups.number(141, orientation.y)
                          && groups.number(142, orientation.z)))
        && (tail != GripTail::Flip || groups.integer(93, combinedState))
        && cursor == raw.groups.size()
        && nodeId >= 0 && evalMajor == 33 && evalMinor == 29
        && elementMajor == 33 && elementMinor == 29;
    if (complete) {
        DxfReadRetainedLeaseCheckpoint checkpoint(lease);
        if (!retainDxfReadBytes(lease, reader->retainedByteBudget(), name.size()))
            return false;
        try {
            publishDynamicEval(data, nodeId, evalMajor, evalMinor);
            data.m_elementName.assign(name.data(), name.size());
            publishDynamicElementFields(data, elementMajor, elementMinor, eed1071);
            data.m_elementParsed = true;
            data.m_gripValue91 = grip91;
            data.m_gripValue92 = grip92;
            data.m_gripLocation = location;
            data.m_gripValue280 = cycling != 0;
            data.m_gripValue93 = weight;
            if (oriented) {
                data.m_gripHasOrientation = true;
                data.m_gripOrientation = orientation;
                data.m_gripCombinedState = combinedState;
            }
        } catch (...) {
            return false;
        }
        checkpoint.commit();
    }
    data.m_bodyFullyDecoded = complete;
    return true;
}

bool readVisibilityText(DynamicBlockGroups& groups, int code, std::string& value) {
    std::string_view text;
    if (!groups.text(code, text) || text.size() > DRW::kMaxDxfBinaryPayloadBytes)
        return false;
    try {
        value.assign(text.data(), text.size());
    } catch (...) {
        return false;
    }
    return true;
}

bool readVisibilityHandle(DynamicBlockGroups& groups, int code, std::uint32_t& handle) {
    std::string_view text;
    std::uint64_t parsed = 0;
    if (!groups.text(code, text) || !parseRawDxfHandleLexeme(text, parsed)
        || parsed == 0 || parsed > std::numeric_limits<std::uint32_t>::max()
        || parsed == DRW::NoHandle)
        return false;
    handle = static_cast<std::uint32_t>(parsed);
    return true;
}

using Handles = std::vector<std::uint32_t>;

// Block handles must occur in the flat list. Parameter handles must not.
// Both lists are individually unique, in source order.
bool readStateHandles(DynamicBlockGroups& groups, const Handles& flat,
                      bool blocks, Handles& handles) {
    std::int32_t count = 0;
    if (!groups.integer(blocks ? 94 : 95, count) || count < 0
        || !groups.hasRoom(static_cast<std::size_t>(count), 0))
        return false;
    try {
        if (!DRW::reserve(handles, count))
            return false;
        std::unordered_set<std::uint32_t> seen;
        seen.reserve(static_cast<std::size_t>(count));
        for (std::int32_t i = 0; i < count; ++i) {
            std::uint32_t handle = 0;
            if (!readVisibilityHandle(groups, blocks ? 332 : 333, handle))
                return false;
            const bool inFlatList = std::find(flat.begin(), flat.end(), handle) != flat.end();
            if (inFlatList != blocks || !seen.insert(handle).second)
                return false;
            handles.push_back(handle);
        }
    } catch (...) {
        return false;
    }
    return true;
}

struct VisibilityStates {
    Handles flat;
    std::vector<Handles> blocks, parameters;
    std::vector<std::string> names;
    std::int32_t count = 0;

    bool read(DynamicBlockGroups& groups, std::int32_t flatCount,
              DRW_DynamicBlockObject& data) {
        try {
            if (!DRW::reserve(flat, flatCount))
                return false;
            for (std::int32_t i = 0; i < flatCount; ++i) {
                std::uint32_t handle = 0;
                if (!readVisibilityHandle(groups, 331, handle)
                    || std::find(flat.begin(), flat.end(), handle) != flat.end())
                    return false;
                flat.push_back(handle);
            }
            if (!groups.integer(92, count) || count <= 0
                || !groups.hasRoom(static_cast<std::size_t>(count), 0)
                || !DRW::reserve(blocks, count) || !DRW::reserve(parameters, count)
                || !DRW::reserve(data.m_stateNames, count) || !DRW::reserve(names, count))
                return false;
            for (std::int32_t i = 0; i < count; ++i) {
                std::string name;
                Handles blockHandles, parameterHandles;
                if (!DRW::reserve(blockHandles, 1) || !DRW::reserve(parameterHandles, 1)
                    || !readVisibilityText(groups, 303, name) || name.empty()
                    || !readStateHandles(groups, flat, true, blockHandles)
                    || !readStateHandles(groups, flat, false, parameterHandles))
                    return false;
                names.push_back(std::move(name));
                blocks.push_back(std::move(blockHandles));
                parameters.push_back(std::move(parameterHandles));
            }
        } catch (...) {
            return false;
        }
        return true;
    }
};

} // namespace

bool decodeVisibilityGrip(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw,
                          dxfReader* reader, std::shared_ptr<DxfReadRetainedLease>& lease) {
    return decodeBlockGrip(data, raw, reader, lease, "AcDbBlockVisibilityGrip",
                           GripTail::Visibility);
}

bool decodeGrip(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw,
                dxfReader* reader, std::shared_ptr<DxfReadRetainedLease>& lease) {
    const bool flip = data.m_recordName == "BLOCKFLIPGRIP";
    const char* subclass = data.m_recordName == "BLOCKALIGNMENTGRIP"
        ? "AcDbBlockAlignmentGrip"
        : flip ? "AcDbBlockFlipGrip" : "AcDbBlockLinearGrip";
    return decodeBlockGrip(data, raw, reader, lease, subclass,
                           flip ? GripTail::Flip : GripTail::Orientation);
}

bool decodeVisibilityParameter(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* reader, std::shared_ptr<DxfReadRetainedLease>& lease) {
    // Decode the represented visibility-state fields while
    // preserving the source ordering. Counts are bounded by the
    // already-captured record before any vector allocation; an
    // unrepresented property-info payload or body tail remains
    // raw-only.
    std::size_t cursor = evalExprStart(raw);
    DynamicBlockGroups groups{raw, cursor};
    std::int32_t nodeId = 0;
    std::int32_t evalMajor = 0;
    std::int32_t evalMinor = 0;
    std::int32_t elementMajor = 0;
    std::int32_t elementMinor = 0;
    std::int32_t eed1071 = 0;
    std::int32_t showProperties = 0;
    std::int32_t chainActions = 0;
    std::int32_t propertyInfoCount = 0;
    std::int32_t propertyInfo1Count = 0;
    std::int32_t propertyInfo2Count = 0;
    std::int32_t initialized = 0;
    std::int32_t unknownBool = 0;
    std::int32_t flatBlockCount = 0;
    std::string elementName;
    std::string visibilityName;
    std::string visibilityDescription;
    double defPointX = 0.0;
    double defPointY = 0.0;
    double defPointZ = 0.0;
    bool completeBody = groups.marker("AcDbEvalExpr")
        && groups.integer(90, nodeId)
        && groups.integer(98, evalMajor)
        && groups.integer(99, evalMinor)
        && groups.marker("AcDbBlockElement")
        && readVisibilityText(groups, 300, elementName)
        && groups.integer(98, elementMajor)
        && groups.integer(99, elementMinor)
        && groups.integer(1071, eed1071)
        && groups.marker("AcDbBlockParameter")
        && groups.integer(280, showProperties)
        && groups.integer(281, chainActions)
        && groups.marker("AcDbBlock1PtParameter")
        && groups.number(1010, defPointX)
        && groups.number(1020, defPointY)
        && groups.number(1030, defPointZ)
        && groups.integer(93, propertyInfoCount)
        && groups.integer(170, propertyInfo1Count)
        && groups.integer(171, propertyInfo2Count)
        && groups.marker("AcDbBlockVisibilityParameter")
        && groups.integer(281, initialized)
        && readVisibilityText(groups, 301, visibilityName)
        && readVisibilityText(groups, 302, visibilityDescription)
        && groups.integer(91, unknownBool)
        && groups.integer(93, flatBlockCount)
        && nodeId >= 0 && evalMajor == 33 && evalMinor == 29
        && elementMajor == 33 && elementMinor == 29
        && !elementName.empty() && showProperties >= 0
        && showProperties <= 1 && chainActions >= 0
        && chainActions <= 1 && propertyInfoCount >= 0
        && propertyInfo1Count == 0 && propertyInfo2Count == 0
        && initialized >= 0 && initialized <= 1
        && (unknownBool == 0 || unknownBool == 1)
        && !visibilityName.empty() && flatBlockCount > 0
        && static_cast<std::size_t>(flatBlockCount)
            <= raw.groups.size();
    VisibilityStates states;
    completeBody = completeBody && states.read(groups, flatBlockCount, data);
    std::size_t typedStringBytes = 0u;
    if (completeBody) {
        const auto accountTypedString =
            [&typedStringBytes](const std::string& value) {
                if (value.size()
                    > DRW::kMaxDxfBinaryPayloadBytes
                        - typedStringBytes)
                    return false;
                typedStringBytes += value.size();
                return true;
            };
        completeBody = cursor == raw.groups.size()
            && data.appData.empty() && data.extData.empty()
            && data.reactorHandles.empty()
            && data.xDictHandle == 0
            && accountTypedString(elementName)
            && accountTypedString(visibilityName)
            && accountTypedString(visibilityDescription);
        for (const std::string& stateName : states.names) {
            if (!accountTypedString(stateName)) {
                completeBody = false;
                break;
            }
        }
    }
    if (completeBody) {
        DxfReadRetainedLeaseCheckpoint typedCheckpoint(
            lease);
        if (!retainDxfReadBytes(lease,
                reader->retainedByteBudget(), typedStringBytes))
            return false;
        try {
            // EvalExpr.parentId has no DXF group in this admitted
            // profile. Match LibreDWG's DXF-import default (-1)
            // instead of the unrelated null-handle value (0).
            publishDynamicEval(data, nodeId, evalMajor, evalMinor);
            data.m_elementName = std::move(elementName);
            publishDynamicElementFields(data, elementMajor, elementMinor, eed1071);
            data.m_elementParsed = true;
            data.m_showProperties = showProperties != 0;
            data.m_chainActions = chainActions != 0;
            data.m_defPoint = DRW_Coord(
                defPointX, defPointY, defPointZ);
            data.m_propertyInfoCount = propertyInfoCount;
            data.m_propertyInfo1Count = propertyInfo1Count;
            data.m_propertyInfo2Count = propertyInfo2Count;
            data.m_isInitialized = initialized != 0;
            data.m_visibilityName = std::move(visibilityName);
            data.m_visibilityDescription =
                std::move(visibilityDescription);
            data.m_unknownBool = unknownBool != 0;
            data.m_blockCount = flatBlockCount;
            data.m_stateCount = states.count;
            data.m_stateNames = std::move(states.names);
            data.m_blockHandles = std::move(states.flat);
            data.m_stateBlockHandles = std::move(states.blocks);
            data.m_stateParameterHandles =
                std::move(states.parameters);
            data.m_bodyFullyDecoded = true;
        } catch (...) {
            return false;
        }
        typedCheckpoint.commit();
    }
    if (!completeBody)
        data.m_bodyFullyDecoded = false;
    return true;
}

}} // namespace drw_detail::dynamic_block
