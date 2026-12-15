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

bool decodeVisibilityGrip(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* reader, std::shared_ptr<DxfReadRetainedLease>& lease) {
    // The AC1024 visibility-grip body has a fixed DXF field
    // order. Keep its version/subclass framing exact while
    // preserving the source's signed fields and finite point.
    std::array<const DRW_Variant*, 18> body{};
    std::size_t bodyCount = 0u;
    bool inBody = false;
    bool completeBody = true;
    for (const DRW_Variant& group : raw.groups) {
        if (!inBody) {
            if (group.code() != 100
                || group.type() != DRW_Variant::STRING)
                continue;
            const char* marker = group.c_str();
            if (marker != nullptr
                && std::string_view(marker) == "AcDbEvalExpr") {
                inBody = true;
                body[bodyCount++] = &group;
            }
            continue;
        }
        if (bodyCount >= body.size()) {
            completeBody = false;
            break;
        }
        body[bodyCount++] = &group;
    }
    const auto markerGroup = [](const DRW_Variant* group,
                                std::string_view value) {
        if (group == nullptr || group->code() != 100
            || group->type() != DRW_Variant::STRING)
            return false;
        const char* marker = group->c_str();
        return marker != nullptr && std::string_view(marker) == value;
    };
    std::int32_t nodeId = 0;
    std::int32_t evalMajor = 0;
    std::int32_t evalMinor = 0;
    std::int32_t elementMajor = 0;
    std::int32_t elementMinor = 0;
    std::int32_t eed1071 = 0;
    std::int32_t grip91 = 0;
    std::int32_t grip92 = 0;
    std::int32_t cycling = 0;
    std::int32_t weight = 0;
    const DRW_Variant* elementName = body[5];
    const DRW_Variant* x = body[12];
    const DRW_Variant* y = body[13];
    const DRW_Variant* z = body[14];
    const char* elementNameText = elementName != nullptr
        ? elementName->c_str() : nullptr;
    const std::string_view elementNameValue =
        elementNameText != nullptr
            ? std::string_view(elementNameText)
            : std::string_view();
    completeBody = completeBody && inBody
        && bodyCount == body.size()
        && markerGroup(body[0], "AcDbEvalExpr")
        && integerGroup(body[1], 90, nodeId)
        && integerGroup(body[2], 98, evalMajor)
        && integerGroup(body[3], 99, evalMinor)
        && markerGroup(body[4], "AcDbBlockElement")
        && elementName != nullptr && elementName->code() == 300
        && elementName->type() == DRW_Variant::STRING
        && elementNameText != nullptr
        && !elementNameValue.empty()
        && elementNameValue.size()
            <= DRW::kMaxDxfBinaryPayloadBytes
        && integerGroup(body[6], 98, elementMajor)
        && integerGroup(body[7], 99, elementMinor)
        && integerGroup(body[8], 1071, eed1071)
        && markerGroup(body[9], "AcDbBlockGrip")
        && integerGroup(body[10], 91, grip91)
        && integerGroup(body[11], 92, grip92)
        && x != nullptr && x->code() == 1010
        && x->type() == DRW_Variant::DOUBLE
        && std::isfinite(x->d_val())
        && y != nullptr && y->code() == 1020
        && y->type() == DRW_Variant::DOUBLE
        && std::isfinite(y->d_val())
        && z != nullptr && z->code() == 1030
        && z->type() == DRW_Variant::DOUBLE
        && std::isfinite(z->d_val())
        && integerGroup(body[15], 280, cycling)
        && integerGroup(body[16], 93, weight)
        && markerGroup(body[17], "AcDbBlockVisibilityGrip")
        && nodeId >= 0 && evalMajor == 33 && evalMinor == 29
        && elementMajor == 33 && elementMinor == 29
        && (cycling == 0 || cycling == 1);
    if (completeBody) {
        DxfReadRetainedLeaseCheckpoint nameCheckpoint(
            lease);
        if (!retainDxfReadBytes(
                lease,
                reader->retainedByteBudget(),
                elementNameValue.size()))
            return false;
        try {
            data.m_nodeId = static_cast<std::uint32_t>(nodeId);
            data.m_major = static_cast<std::uint32_t>(evalMajor);
            data.m_minor = static_cast<std::uint32_t>(evalMinor);
            data.m_parentId =
                std::numeric_limits<std::uint32_t>::max();
            data.m_valueCode = -9999;
            data.m_evalExprParsed = true;
            data.m_elementName.assign(
                elementNameValue.data(), elementNameValue.size());
            data.m_elementMajor =
                static_cast<std::uint32_t>(elementMajor);
            data.m_elementMinor =
                static_cast<std::uint32_t>(elementMinor);
            data.m_eed1071 = eed1071;
            data.m_gripValue91 = grip91;
            data.m_gripValue92 = grip92;
            data.m_gripLocation = DRW_Coord(
                x->d_val(), y->d_val(), z->d_val());
            data.m_gripValue280 = cycling != 0;
            data.m_gripValue93 = weight;
            data.m_elementParsed = true;
        } catch (...) {
            return false;
        }
        nameCheckpoint.commit();
    }
    data.m_bodyFullyDecoded = completeBody;
    return true;
}

bool decodeGrip(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* reader, std::shared_ptr<DxfReadRetainedLease>& lease) {
    // These three AC1024 subclasses share the same BlockGrip
    // prefix.  The class-specific DXF tail is orientation for
    // alignment/linear grips and orientation followed by the
    // combined-state value for flip grips.
    const bool flipGrip =
        data.m_recordName == "BLOCKFLIPGRIP";
    const std::string_view gripSubclass =
        data.m_recordName == "BLOCKALIGNMENTGRIP"
            ? "AcDbBlockAlignmentGrip"
            : flipGrip ? "AcDbBlockFlipGrip"
                       : "AcDbBlockLinearGrip";
    const std::size_t expectedCount = flipGrip ? 22u : 21u;
    std::array<const DRW_Variant*, 22> body{};
    std::size_t bodyCount = 0u;
    bool inBody = false;
    bool completeBody = true;
    for (const DRW_Variant& group : raw.groups) {
        if (!inBody) {
            if (group.code() != 100
                || group.type() != DRW_Variant::STRING
                || group.c_str() == nullptr
                || std::string_view(group.c_str())
                    != "AcDbEvalExpr")
                continue;
            inBody = true;
        }
        if (bodyCount >= expectedCount) {
            completeBody = false;
            continue;
        }
        body[bodyCount++] = &group;
    }
    const auto markerGroup = [](const DRW_Variant* group,
                                std::string_view value) {
        if (group == nullptr || group->code() != 100
            || group->type() != DRW_Variant::STRING
            || group->c_str() == nullptr)
            return false;
        return std::string_view(group->c_str()) == value;
    };
    std::int32_t nodeId = 0;
    std::int32_t evalMajor = 0;
    std::int32_t evalMinor = 0;
    std::int32_t elementMajor = 0;
    std::int32_t elementMinor = 0;
    std::int32_t eed1071 = 0;
    std::int32_t grip91 = 0;
    std::int32_t grip92 = 0;
    std::int32_t cycling = 0;
    std::int32_t weight = 0;
    std::int32_t combinedState = 0;
    double locationX = 0.0;
    double locationY = 0.0;
    double locationZ = 0.0;
    double orientationX = 0.0;
    double orientationY = 0.0;
    double orientationZ = 0.0;
    const DRW_Variant* elementName = body[5];
    completeBody = completeBody && inBody
        && bodyCount == expectedCount
        && markerGroup(body[0], "AcDbEvalExpr")
        && integerGroup(body[1], 90, nodeId)
        && integerGroup(body[2], 98, evalMajor)
        && integerGroup(body[3], 99, evalMinor)
        && markerGroup(body[4], "AcDbBlockElement")
        && elementName != nullptr && elementName->code() == 300
        && elementName->type() == DRW_Variant::STRING
        && elementName->c_str() != nullptr
        && integerGroup(body[6], 98, elementMajor)
        && integerGroup(body[7], 99, elementMinor)
        && integerGroup(body[8], 1071, eed1071)
        && markerGroup(body[9], "AcDbBlockGrip")
        && integerGroup(body[10], 91, grip91)
        && integerGroup(body[11], 92, grip92)
        && doubleGroup(body[12], 1010, locationX)
        && doubleGroup(body[13], 1020, locationY)
        && doubleGroup(body[14], 1030, locationZ)
        && integerGroup(body[15], 280, cycling)
        && (cycling == 0 || cycling == 1)
        && integerGroup(body[16], 93, weight)
        && markerGroup(body[17], gripSubclass)
        && doubleGroup(body[18], 140, orientationX)
        && doubleGroup(body[19], 141, orientationY)
        && doubleGroup(body[20], 142, orientationZ)
        && nodeId >= 0 && evalMajor == 33 && evalMinor == 29
        && elementMajor == 33 && elementMinor == 29;
    if (flipGrip)
        completeBody = completeBody
            && integerGroup(body[21], 93, combinedState);
    if (completeBody) {
        const char* name = elementName->c_str();
        DxfReadRetainedLeaseCheckpoint nameCheckpoint(
            lease);
        if (!retainDxfReadBytes(lease,
                reader->retainedByteBudget(), std::strlen(name)))
            return false;
        try {
            data.m_nodeId = static_cast<std::uint32_t>(nodeId);
            data.m_major = static_cast<std::uint32_t>(evalMajor);
            data.m_minor = static_cast<std::uint32_t>(evalMinor);
            // EvalExpr.parentId has no DXF group in this admitted
            // profile. Match LibreDWG's DXF-import default (-1)
            // instead of the unrelated null-handle value (0).
            data.m_parentId =
                std::numeric_limits<std::uint32_t>::max();
            data.m_valueCode = -9999;
            data.m_evalExprParsed = true;
            data.m_elementName = name;
            data.m_elementMajor =
                static_cast<std::uint32_t>(elementMajor);
            data.m_elementMinor =
                static_cast<std::uint32_t>(elementMinor);
            data.m_eed1071 = eed1071;
            data.m_elementParsed = true;
            data.m_gripValue91 = grip91;
            data.m_gripValue92 = grip92;
            data.m_gripLocation = DRW_Coord(
                locationX, locationY, locationZ);
            data.m_gripValue280 = cycling != 0;
            data.m_gripValue93 = weight;
            data.m_gripHasOrientation = true;
            data.m_gripOrientation = DRW_Coord(
                orientationX, orientationY, orientationZ);
            data.m_gripCombinedState = combinedState;
        } catch (...) {
            return false;
        }
        nameCheckpoint.commit();
    }
    data.m_bodyFullyDecoded = completeBody;
    return true;
}

bool decodeVisibilityParameter(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* reader, std::shared_ptr<DxfReadRetainedLease>& lease) {
    // Decode the represented visibility-state fields while
    // preserving the source ordering. Counts are bounded by the
    // already-captured record before any vector allocation; an
    // unrepresented property-info payload or body tail remains
    // raw-only.
    std::size_t bodyStart = raw.groups.size();
    for (std::size_t index = 0u; index < raw.groups.size();
         ++index) {
        const DRW_Variant& group = raw.groups[index];
        if (group.code() == 100
            && group.type() == DRW_Variant::STRING) {
            const char* marker = group.c_str();
            if (marker != nullptr
                && std::string_view(marker) == "AcDbEvalExpr") {
                bodyStart = index;
                break;
            }
        }
    }
    std::size_t cursor = bodyStart;
    const auto takeGroup = [&]() -> const DRW_Variant* {
        if (cursor >= raw.groups.size())
            return nullptr;
        return &raw.groups[cursor++];
    };
    const auto readMarker = [&](std::string_view value) {
        const DRW_Variant* group = takeGroup();
        if (group == nullptr || group->code() != 100
            || group->type() != DRW_Variant::STRING)
            return false;
        const char* marker = group->c_str();
        return marker != nullptr
            && std::string_view(marker) == value;
    };
    const auto readText = [&](int code, std::string& value) {
        const DRW_Variant* group = takeGroup();
        if (group == nullptr || group->code() != code
            || group->type() != DRW_Variant::STRING
            || group->c_str() == nullptr)
            return false;
        const std::string_view source(group->c_str());
        if (source.size() > DRW::kMaxDxfBinaryPayloadBytes)
            return false;
        try {
            value.assign(source.data(), source.size());
        } catch (...) {
            return false;
        }
        return true;
    };
    const auto readInteger = [&](int code,
                                 std::int32_t& value) {
        const DRW_Variant* group = takeGroup();
        if (group == nullptr || group->code() != code
            || group->type() != DRW_Variant::INTEGER
            || group->i_val()
                < std::numeric_limits<std::int32_t>::min()
            || group->i_val()
                > std::numeric_limits<std::int32_t>::max())
            return false;
        value = static_cast<std::int32_t>(group->i_val());
        return true;
    };
    const auto readDouble = [&](int code, double& value) {
        const DRW_Variant* group = takeGroup();
        if (group == nullptr || group->code() != code
            || group->type() != DRW_Variant::DOUBLE
            || !std::isfinite(group->d_val()))
            return false;
        value = group->d_val();
        return true;
    };
    const auto readHandle = [&](int code,
                                std::uint32_t& handle) {
        const DRW_Variant* group = takeGroup();
        if (group == nullptr || group->code() != code
            || group->type() != DRW_Variant::STRING
            || group->c_str() == nullptr)
            return false;
        std::uint64_t parsed = 0u;
        if (!parseRawDxfHandleLexeme(group->c_str(), parsed)
            || parsed == 0u
            || parsed > std::numeric_limits<std::uint32_t>::max()
            || parsed == DRW::NoHandle)
            return false;
        handle = static_cast<std::uint32_t>(parsed);
        return true;
    };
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
    std::int32_t stateCount = 0;
    std::string elementName;
    std::string visibilityName;
    std::string visibilityDescription;
    double defPointX = 0.0;
    double defPointY = 0.0;
    double defPointZ = 0.0;
    bool completeBody = bodyStart < raw.groups.size()
        && readMarker("AcDbEvalExpr")
        && readInteger(90, nodeId)
        && readInteger(98, evalMajor)
        && readInteger(99, evalMinor)
        && readMarker("AcDbBlockElement")
        && readText(300, elementName)
        && readInteger(98, elementMajor)
        && readInteger(99, elementMinor)
        && readInteger(1071, eed1071)
        && readMarker("AcDbBlockParameter")
        && readInteger(280, showProperties)
        && readInteger(281, chainActions)
        && readMarker("AcDbBlock1PtParameter")
        && readDouble(1010, defPointX)
        && readDouble(1020, defPointY)
        && readDouble(1030, defPointZ)
        && readInteger(93, propertyInfoCount)
        && readInteger(170, propertyInfo1Count)
        && readInteger(171, propertyInfo2Count)
        && readMarker("AcDbBlockVisibilityParameter")
        && readInteger(281, initialized)
        && readText(301, visibilityName)
        && readText(302, visibilityDescription)
        && readInteger(91, unknownBool)
        && readInteger(93, flatBlockCount)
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
    std::vector<std::uint32_t> flatHandles;
    std::vector<std::vector<std::uint32_t>> stateBlocks;
    std::vector<std::vector<std::uint32_t>> stateParameters;
    if (completeBody) {
        try {
            if (!DRW::reserve(flatHandles, flatBlockCount))
                completeBody = false;
        } catch (...) {
            completeBody = false;
        }
    }
    if (completeBody) {
        for (std::int32_t index = 0;
             index < flatBlockCount; ++index) {
            std::uint32_t handle = 0u;
            if (!readHandle(331, handle)
                || std::find(flatHandles.begin(),
                             flatHandles.end(), handle)
                    != flatHandles.end()) {
                completeBody = false;
                break;
            }
            flatHandles.push_back(handle);
        }
    }
    if (completeBody)
        completeBody = readInteger(92, stateCount)
            && stateCount > 0
            && static_cast<std::size_t>(stateCount)
                <= raw.groups.size() - cursor;
    if (completeBody) {
        try {
            if (!DRW::reserve(stateBlocks, stateCount)
                || !DRW::reserve(stateParameters, stateCount)
                || !DRW::reserve(data.m_stateNames, stateCount))
                completeBody = false;
        } catch (...) {
            completeBody = false;
        }
    }
    std::vector<std::string> stateNames;
    if (completeBody) {
        try {
            if (!DRW::reserve(stateNames, stateCount))
                completeBody = false;
        } catch (...) {
            completeBody = false;
        }
    }
    if (completeBody) {
        for (std::int32_t state = 0;
             state < stateCount && completeBody; ++state) {
            std::string stateName;
            std::int32_t stateBlockCount = 0;
            std::int32_t stateParameterCount = 0;
            std::vector<std::uint32_t> blockHandles;
            std::vector<std::uint32_t> parameterHandles;
            try {
                if (!DRW::reserve(blockHandles, 1)
                    || !DRW::reserve(parameterHandles, 1))
                    completeBody = false;
            } catch (...) {
                completeBody = false;
            }
            if (!completeBody || !readText(303, stateName)
                || stateName.empty()
                || !readInteger(94, stateBlockCount)
                || stateBlockCount < 0
                || static_cast<std::size_t>(stateBlockCount)
                    > raw.groups.size() - cursor) {
                completeBody = false;
                break;
            }
            try {
                if (!DRW::reserve(blockHandles, stateBlockCount))
                    completeBody = false;
            } catch (...) {
                completeBody = false;
            }
            std::unordered_set<std::uint32_t> stateBlockSet;
            if (completeBody) {
                try {
                    stateBlockSet.reserve(
                        static_cast<std::size_t>(stateBlockCount));
                } catch (...) {
                    completeBody = false;
                }
            }
            for (std::int32_t item = 0;
                 item < stateBlockCount && completeBody; ++item) {
                std::uint32_t handle = 0u;
                bool inserted = false;
                if (!readHandle(332, handle)
                    || std::find(flatHandles.begin(),
                                 flatHandles.end(), handle)
                        == flatHandles.end()) {
                    completeBody = false;
                    break;
                }
                try {
                    inserted = stateBlockSet.insert(handle).second;
                } catch (...) {
                    completeBody = false;
                    break;
                }
                if (!inserted) {
                    completeBody = false;
                    break;
                }
                blockHandles.push_back(handle);
            }
            if (!completeBody
                || !readInteger(95, stateParameterCount)
                || stateParameterCount < 0
                || static_cast<std::size_t>(stateParameterCount)
                    > raw.groups.size() - cursor) {
                completeBody = false;
                break;
            }
            try {
                if (!DRW::reserve(parameterHandles,
                                  stateParameterCount))
                    completeBody = false;
            } catch (...) {
                completeBody = false;
            }
            std::unordered_set<std::uint32_t> stateParameterSet;
            if (completeBody) {
                try {
                    stateParameterSet.reserve(
                        static_cast<std::size_t>(
                            stateParameterCount));
                } catch (...) {
                    completeBody = false;
                }
            }
            for (std::int32_t item = 0;
                 item < stateParameterCount && completeBody;
                 ++item) {
                std::uint32_t handle = 0u;
                bool inserted = false;
                if (!readHandle(333, handle)
                    || std::find(flatHandles.begin(),
                                 flatHandles.end(), handle)
                        != flatHandles.end()) {
                    completeBody = false;
                    break;
                }
                try {
                    inserted = stateParameterSet.insert(handle).second;
                } catch (...) {
                    completeBody = false;
                    break;
                }
                if (!inserted) {
                    completeBody = false;
                    break;
                }
                parameterHandles.push_back(handle);
            }
            if (completeBody) {
                stateNames.push_back(std::move(stateName));
                stateBlocks.push_back(std::move(blockHandles));
                stateParameters.push_back(
                    std::move(parameterHandles));
            }
        }
    }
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
        for (const std::string& stateName : stateNames) {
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
            data.m_nodeId = static_cast<std::uint32_t>(nodeId);
            data.m_major = static_cast<std::uint32_t>(evalMajor);
            data.m_minor = static_cast<std::uint32_t>(evalMinor);
            // EvalExpr.parentId has no DXF group in this admitted
            // profile. Match LibreDWG's DXF-import default (-1)
            // instead of the unrelated null-handle value (0).
            data.m_parentId =
                std::numeric_limits<std::uint32_t>::max();
            data.m_valueCode = -9999;
            data.m_evalExprParsed = true;
            data.m_elementName = std::move(elementName);
            data.m_elementMajor =
                static_cast<std::uint32_t>(elementMajor);
            data.m_elementMinor =
                static_cast<std::uint32_t>(elementMinor);
            data.m_eed1071 = eed1071;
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
            data.m_stateCount = stateCount;
            data.m_stateNames = std::move(stateNames);
            data.m_blockHandles = std::move(flatHandles);
            data.m_stateBlockHandles = std::move(stateBlocks);
            data.m_stateParameterHandles =
                std::move(stateParameters);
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
