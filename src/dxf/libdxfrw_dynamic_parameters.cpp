// SPDX-License-Identifier: GPL-2.0-or-later
#include "dynamic_block_decode.h"
#include "libdxfrw_detail.h"
#include "intern/dxfreader.h"

namespace drw_detail { namespace dynamic_block {

bool decodePurge(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader*) {
    bool inPurgeSubclass = false;
    bool sawPurgeSubclass = false;
    bool sawPurgeFlag = false;
    bool completeBody = true;
    for (const DRW_Variant& group : raw.groups) {
        if (group.code() == 100
            && group.type() == DRW_Variant::STRING) {
            const char* marker = group.c_str();
            if (marker != nullptr
                && std::string_view(marker)
                    == "AcDbDynamicBlockPurgePreventer") {
                if (sawPurgeSubclass)
                    completeBody = false;
                sawPurgeSubclass = true;
                inPurgeSubclass = true;
            } else if (inPurgeSubclass) {
                completeBody = false;
            }
            continue;
        }
        if (!inPurgeSubclass)
            continue;
        if (group.code() != 70 || sawPurgeFlag
            || group.type() != DRW_Variant::INTEGER
            || group.i_val() < 0
            || group.i_val()
                > std::numeric_limits<std::int16_t>::max()) {
            completeBody = false;
            continue;
        }
        data.m_purgeFlag = static_cast<std::uint16_t>(
            group.i_val());
        sawPurgeFlag = true;
    }
    data.m_bodyFullyDecoded = completeBody
        && sawPurgeSubclass && sawPurgeFlag;
    return true;
}

bool decodeEval(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader*) {
    // The AC1024 proxy-node witness has only the EvalExpr DXF
    // subclass.  Keep the typed projection closed to this exact
    // four-group body; future class revisions remain raw-only.
    std::array<const DRW_Variant*, 4> body{};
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
    std::int32_t nodeId = 0;
    std::int32_t major = 0;
    std::int32_t minor = 0;
    completeBody = completeBody && inBody
        && bodyCount == body.size()
        && body[0] != nullptr && body[0]->code() == 100
        && body[0]->type() == DRW_Variant::STRING
        && body[0]->c_str() != nullptr
        && std::string_view(body[0]->c_str())
            == "AcDbEvalExpr"
        && integerGroup(body[1], 90, nodeId)
        && integerGroup(body[2], 98, major)
        && integerGroup(body[3], 99, minor)
        && nodeId >= 0 && major == 33 && minor == 29;
    if (completeBody) {
        data.m_nodeId = static_cast<std::uint32_t>(nodeId);
        data.m_major = static_cast<std::uint32_t>(major);
        data.m_minor = static_cast<std::uint32_t>(minor);
        data.m_parentId =
            std::numeric_limits<std::uint32_t>::max();
        data.m_valueCode = -9999;
        data.m_evalExprParsed = true;
    }
    data.m_bodyFullyDecoded = completeBody;
    return true;
}

bool decodeDependency(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader*) {
    // AC1024's fixed dependency-body projection is bounded to the
    // exact subclass/group sequence used by the physical witness.
    // Retain any other body shape as raw-only until its fields are
    // established independently.
    static constexpr std::array<int, 7> expectedCodes{{
        100, 90, 100, 90, 1, 100, 90}};
    static constexpr std::array<std::string_view, 3>
        expectedSubclasses{{
            "AcDbAssocDependencyBody",
            "AcDbImpAssocDimDependencyBodyBase",
            "AcDbBlockParameterDependencyBody"}};
    std::array<const DRW_Variant*, expectedCodes.size()> body{};
    std::size_t bodyCount = 0u;
    bool inBody = false;
    bool completeBody = true;
    for (const DRW_Variant& group : raw.groups) {
        if (!inBody) {
            if (group.code() != 100
                || group.type() != DRW_Variant::STRING
                || group.c_str() == nullptr
                || std::string_view(group.c_str())
                    != expectedSubclasses.front())
                continue;
            inBody = true;
        }
        if (bodyCount >= body.size()) {
            completeBody = false;
            break;
        }
        body[bodyCount++] = &group;
    }
    const auto bodyVersion = [](const DRW_Variant* group,
                               int expectedCode,
                               std::int32_t& value) {
        if (group == nullptr || group->code() != expectedCode
            || group->type() != DRW_Variant::INTEGER
            || group->i_val()
                < std::numeric_limits<std::int32_t>::min()
            || group->i_val()
                > std::numeric_limits<std::int32_t>::max())
            return false;
        value = static_cast<std::int32_t>(group->i_val());
        return value >= 0
            && value <= std::numeric_limits<std::uint16_t>::max();
    };
    std::array<std::int32_t, 3> versions{};
    completeBody = completeBody && inBody
        && bodyCount == body.size();
    for (std::size_t index = 0u;
         index < body.size() && completeBody; ++index) {
        const DRW_Variant* group = body[index];
        if (group == nullptr
            || group->code() != expectedCodes[index]) {
            completeBody = false;
            break;
        }
        if (index == 0u || index == 2u || index == 5u) {
            const std::size_t subclassIndex = index == 0u ? 0u
                : index == 2u ? 1u : 2u;
            completeBody = group->type() == DRW_Variant::STRING
                && group->c_str() != nullptr
                && std::string_view(group->c_str())
                    == expectedSubclasses[subclassIndex];
        } else if (index == 4u) {
            completeBody = group->type() == DRW_Variant::STRING
                && group->c_str() != nullptr;
        } else {
            const std::size_t versionIndex = index == 1u ? 0u
                : index == 3u ? 1u : 2u;
            completeBody = bodyVersion(
                group, expectedCodes[index],
                versions[versionIndex]);
        }
    }
    if (completeBody) {
        data.m_adbVersion = versions[0];
        data.m_dimensionBaseVersion = versions[1];
        data.m_dependencyName = body[4]->c_str();
        data.m_classVersion = versions[2];
    }
    data.m_bodyFullyDecoded = completeBody;
    return true;
}

bool decodeBasePoint(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* reader, std::shared_ptr<DxfReadRetainedLease>& lease) {
    // AC1024's exact base-point subclass chain is retained raw and
    // projected only when every field and scalar domain matches.
    static constexpr std::array<int, 26> expectedCodes{{
        100, 90, 98, 99, 100, 300, 98, 99, 1071, 100, 280, 281,
        100, 1010, 1020, 1030, 93, 170, 171, 100, 1011, 1021,
        1031, 1012, 1022, 1032}};
    static constexpr std::array<std::string_view, 4>
        expectedSubclasses{{
            "AcDbEvalExpr", "AcDbBlockElement",
            "AcDbBlockParameter", "AcDbBlock1PtParameter"}};
    std::array<const DRW_Variant*, expectedCodes.size()> body{};
    std::size_t bodyCount = 0u;
    bool inBody = false;
    bool completeBody = raw.groups.size()
            == expectedCodes.size() + 2u
        && raw.groups.size() >= 2u
        && raw.groups[0].code() == 5
        && raw.groups[1].code() == 330;
    for (const DRW_Variant& group : raw.groups) {
        if (!inBody) {
            if (group.code() != 100
                || group.type() != DRW_Variant::STRING
                || group.c_str() == nullptr
                || std::string_view(group.c_str())
                    != expectedSubclasses[0])
                continue;
            inBody = true;
        }
        if (bodyCount >= body.size()) {
            completeBody = false;
            continue;
        }
        body[bodyCount++] = &group;
    }
    const auto subclassGroup = [&body](std::size_t index,
                                       std::string_view value) {
        const DRW_Variant* group = body[index];
        return group != nullptr && group->code() == 100
            && group->type() == DRW_Variant::STRING
            && group->c_str() != nullptr
            && std::string_view(group->c_str()) == value;
    };
    std::int32_t nodeId = 0;
    std::int32_t evalMajor = 0;
    std::int32_t evalMinor = 0;
    std::int32_t elementMajor = 0;
    std::int32_t elementMinor = 0;
    std::int32_t eed1071 = 0;
    std::int32_t showProperties = 0;
    std::int32_t chainActions = 0;
    std::int32_t value93 = 0;
    std::int32_t value170 = 0;
    std::int32_t value171 = 0;
    std::array<double, 9> coordinates{};
    const DRW_Variant* elementName = body[5];
    completeBody = completeBody && inBody
        && bodyCount == body.size()
        && subclassGroup(0u, expectedSubclasses[0])
        && integerGroup(body[1], 90, nodeId)
        && integerGroup(body[2], 98, evalMajor)
        && integerGroup(body[3], 99, evalMinor)
        && subclassGroup(4u, expectedSubclasses[1])
        && elementName != nullptr && elementName->code() == 300
        && elementName->type() == DRW_Variant::STRING
        && elementName->c_str() != nullptr
        && std::string_view(elementName->c_str()) == "Base Point"
        && integerGroup(body[6], 98, elementMajor)
        && integerGroup(body[7], 99, elementMinor)
        && integerGroup(body[8], 1071, eed1071)
        && subclassGroup(9u, expectedSubclasses[2])
        && integerGroup(body[10], 280, showProperties)
        && integerGroup(body[11], 281, chainActions)
        && subclassGroup(12u, expectedSubclasses[3])
        && integerGroup(body[16], 93, value93)
        && integerGroup(body[17], 170, value170)
        && integerGroup(body[18], 171, value171)
        && subclassGroup(19u,
            "AcDbBlockBasepointParameter")
        && nodeId >= 0 && evalMajor == 33 && evalMinor == 29
        && elementMajor == 33 && elementMinor == 29
        && showProperties >= 0 && showProperties <= 1
        && chainActions >= 0 && chainActions <= 1
        && value170 >= std::numeric_limits<std::int16_t>::min()
        && value170 <= std::numeric_limits<std::int16_t>::max()
        && value171 >= std::numeric_limits<std::int16_t>::min()
        && value171 <= std::numeric_limits<std::int16_t>::max();
    static constexpr std::array<int, 9> coordinateCodes{{
        1010, 1020, 1030, 1011, 1021, 1031, 1012, 1022, 1032}};
    static constexpr std::array<std::size_t, 9>
        coordinateIndexes{{13u, 14u, 15u, 20u, 21u, 22u,
                           23u, 24u, 25u}};
    for (std::size_t index = 0u;
         index < coordinateCodes.size() && completeBody; ++index) {
        completeBody = doubleGroup(
            body[coordinateIndexes[index]], coordinateCodes[index],
            coordinates[index]);
    }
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
            data.m_parentId =
                std::numeric_limits<std::uint32_t>::max();
            data.m_valueCode = -9999;
            data.m_evalExprParsed = true;
            data.m_elementParsed = true;
            data.m_elementName = name;
            data.m_elementMajor =
                static_cast<std::uint32_t>(elementMajor);
            data.m_elementMinor =
                static_cast<std::uint32_t>(elementMinor);
            data.m_eed1071 = eed1071;
            data.m_showProperties = showProperties != 0;
            data.m_chainActions = chainActions != 0;
            data.m_defPoint = DRW_Coord(
                coordinates[0], coordinates[1], coordinates[2]);
            data.m_parameterValue93 = value93;
            data.m_parameterValue170 =
                static_cast<std::int16_t>(value170);
            data.m_parameterValue171 =
                static_cast<std::int16_t>(value171);
            data.m_point = DRW_Coord(
                coordinates[3], coordinates[4], coordinates[5]);
            data.m_basePoint = DRW_Coord(
                coordinates[6], coordinates[7], coordinates[8]);
        } catch (...) {
            return false;
        }
        nameCheckpoint.commit();
    }
    data.m_bodyFullyDecoded = completeBody;
    return true;
}

bool decodeTwoPoint(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* reader, std::shared_ptr<DxfReadRetainedLease>& lease) {
    // These four AC1024 classes share the exact two-point
    // parameter prefix. Their distinct subclass tails are kept
    // separate so an unknown suffix cannot publish a partial
    // typed body.
    const bool flipParameter = data.m_kind
        == DRW_DynamicBlockObject::Kind::FlipParameter;
    const bool linearParameter = data.m_kind
        == DRW_DynamicBlockObject::Kind::LinearParameter;
    const bool horizontalConstraint = data.m_kind
        == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter;
    const bool verticalConstraint = data.m_kind
        == DRW_DynamicBlockObject::Kind::VerticalConstraintParameter;
    const bool constraintParameter = horizontalConstraint
        || verticalConstraint;
    std::size_t cursor = 0u;
    DynamicBlockGroups groups{raw, cursor};
    bool headerValid = !raw.groups.empty()
        && raw.groups.front().code() == 5
        && raw.groups.front().type() == DRW_Variant::STRING;
    bool sawOwner = false;
    int headerApplicationDepth = 0;
    while (cursor < raw.groups.size() && headerValid) {
        const DRW_Variant& group = raw.groups[cursor];
        if (group.code() == 100 && group.type() == DRW_Variant::STRING
            && group.c_str() != nullptr
            && std::string_view(group.c_str()) == "AcDbEvalExpr")
            break;
        if (group.code() == 102) {
            headerValid = updateRawDxfApplicationDepth(
                group, headerApplicationDepth);
        } else if (group.code() == 330) {
            if (headerApplicationDepth == 0) {
                headerValid = !sawOwner;
                sawOwner = true;
            }
        } else if (group.code() == 5) {
            headerValid = cursor == 0u;
        } else {
            headerValid = false;
        }
        ++cursor;
    }
    std::int32_t nodeId = 0;
    std::int32_t evalMajor = 0;
    std::int32_t evalMinor = 0;
    std::int32_t elementMajor = 0;
    std::int32_t elementMinor = 0;
    std::int32_t eed1071 = 0;
    std::int32_t showProperties = 0;
    std::int32_t chainActions = 0;
    std::int32_t stateCount = 0;
    std::int32_t baseLocation = 0;
    std::array<double, 6> points{};
    std::array<std::int32_t, 4> propertyStates{};
    std::array<std::vector<std::int32_t>, 4> propertyCodes;
    std::array<std::vector<std::string_view>, 4> propertyNames;
    std::string_view elementName;
    bool completeBody = headerValid && sawOwner
        && headerApplicationDepth == 0
        && groups.marker("AcDbEvalExpr")
        && groups.integer(90, nodeId)
        && groups.integer(98, evalMajor)
        && groups.integer(99, evalMinor)
        && groups.marker("AcDbBlockElement")
        && groups.text(300, elementName)
        && groups.integer(98, elementMajor)
        && groups.integer(99, elementMinor)
        && groups.integer(1071, eed1071)
        && groups.marker("AcDbBlockParameter")
        && groups.integer(280, showProperties)
        && groups.integer(281, chainActions)
        && groups.marker("AcDbBlock2PtParameter")
        && groups.number(1010, points[0])
        && groups.number(1020, points[1])
        && groups.number(1030, points[2])
        && groups.number(1011, points[3])
        && groups.number(1021, points[4])
        && groups.number(1031, points[5])
        && groups.integer(170, stateCount)
        && stateCount == 4;
    for (std::size_t index = 0u;
         index < propertyStates.size() && completeBody; ++index)
        completeBody = groups.integer(91, propertyStates[index]);
    for (std::size_t property = 0u;
         property < propertyCodes.size() && completeBody;
         ++property) {
        std::int32_t count = 0;
        completeBody = groups.integer(
            171 + static_cast<int>(property), count)
            && count >= 0
            && count <= std::numeric_limits<std::int16_t>::max();
        const std::size_t reserved =
            propertyCodes.size() - property - 1u + 1u;
        if (!completeBody || cursor > raw.groups.size()
            || raw.groups.size() - cursor < reserved
            || static_cast<std::size_t>(count)
                > (raw.groups.size() - cursor - reserved) / 2u) {
            completeBody = false;
            break;
        }
        try {
            propertyCodes[property].reserve(
                static_cast<std::size_t>(count));
            propertyNames[property].reserve(
                static_cast<std::size_t>(count));
        } catch (...) {
            return false;
        }
        for (std::int32_t index = 0;
             index < count && completeBody; ++index) {
            std::int32_t connection = 0;
            std::string_view name;
            completeBody = groups.integer(
                    92 + static_cast<int>(property), connection)
                && groups.text(
                    301 + static_cast<int>(property), name);
            if (completeBody) {
                propertyCodes[property].push_back(connection);
                propertyNames[property].push_back(name);
            }
        }
    }
    completeBody = completeBody && groups.integer(177, baseLocation)
        && baseLocation
            >= std::numeric_limits<std::int16_t>::min()
        && baseLocation
            <= std::numeric_limits<std::int16_t>::max();
    std::string_view flipCaption;
    std::string_view flipDescription;
    std::string_view flipBaseState;
    std::string_view flipFlippedState;
    std::string_view flipTooltip;
    std::string_view linearName;
    std::string_view linearDescription;
    std::string_view valueDescription;
    std::string_view constraintName;
    std::string_view constraintDescription;
    std::string_view constraintValueDescription;
    std::array<double, 3> flipCaptionLocation{};
    std::array<double, 3> linearSetValues{};
    std::array<double, 3> constraintSetValues{};
    std::vector<double> linearValues;
    std::vector<double> constraintValues;
    std::int32_t flipValue96 = 0;
    std::int32_t linearFlags = 0;
    std::int32_t linearCount = 0;
    std::int32_t constraintFlags = 0;
    std::int32_t constraintCount = 0;
    double linearDistance = 0.0;
    double constraintValue = 0.0;
    std::uint32_t constraintDependency = 0u;
    if (completeBody && flipParameter) {
        completeBody = groups.marker("AcDbBlockFlipParameter")
            && groups.text(305, flipCaption)
            && groups.text(306, flipDescription)
            && groups.text(307, flipBaseState)
            && groups.text(308, flipFlippedState)
            && groups.number(1012, flipCaptionLocation[0])
            && groups.number(1022, flipCaptionLocation[1])
            && groups.number(1032, flipCaptionLocation[2])
            && groups.integer(96, flipValue96)
            && groups.text(309, flipTooltip);
    } else if (completeBody && linearParameter) {
        completeBody = groups.marker("AcDbBlockLinearParameter")
            && groups.text(305, linearName)
            && groups.text(306, linearDescription)
            && groups.number(140, linearDistance)
            && groups.text(307, valueDescription)
            && groups.integer(96, linearFlags)
            && groups.number(141, linearSetValues[0])
            && groups.number(142, linearSetValues[1])
            && groups.number(143, linearSetValues[2])
            && groups.integer(175, linearCount)
            && linearCount >= 0
            && linearCount
                <= std::numeric_limits<std::int16_t>::max();
        if (completeBody) {
            const std::size_t remaining = raw.groups.size() - cursor;
            if (static_cast<std::size_t>(linearCount) > remaining)
                completeBody = false;
        }
        if (completeBody) {
            try {
                linearValues.reserve(
                    static_cast<std::size_t>(linearCount));
            } catch (...) {
                return false;
            }
            for (std::int32_t index = 0;
                 index < linearCount && completeBody; ++index) {
                double value = 0.0;
                completeBody = groups.number(144, value);
                if (completeBody)
                    linearValues.push_back(value);
            }
        }
    } else if (completeBody && constraintParameter) {
        completeBody = groups.marker("AcDbBlockConstraintParameter");
        const DRW_Variant* dependency = completeBody
            ? groups.take(330) : nullptr;
        std::uint64_t parsedDependency = 0u;
        completeBody = completeBody
            && stringGroup(dependency, 330)
            && parseRawDxfHandleLexeme(
                dependency->c_str(), parsedDependency)
            && parsedDependency != 0u
            && parsedDependency <= std::numeric_limits<std::uint32_t>::max()
            && parsedDependency != DRW::NoHandle;
        if (completeBody)
            constraintDependency = static_cast<std::uint32_t>(
                parsedDependency);
        completeBody = completeBody
            && groups.marker("AcDbBlockLinearConstraintParameter")
            && groups.text(305, constraintName)
            && groups.text(306, constraintDescription)
            && groups.number(140, constraintValue)
            && groups.text(307, constraintValueDescription)
            && groups.integer(96, constraintFlags)
            && groups.number(128, constraintSetValues[0])
            && groups.number(129, constraintSetValues[1])
            && groups.number(130, constraintSetValues[2])
            && groups.integer(175, constraintCount)
            && constraintCount >= 0
            && constraintCount
                <= std::numeric_limits<std::int16_t>::max();
        if (completeBody) {
            const std::size_t remaining = raw.groups.size() - cursor;
            completeBody = remaining
                    >= static_cast<std::size_t>(constraintCount) + 1u;
        }
        if (completeBody) {
            try {
                constraintValues.reserve(
                    static_cast<std::size_t>(constraintCount));
            } catch (...) {
                return false;
            }
            for (std::int32_t index = 0;
                 index < constraintCount && completeBody; ++index) {
                double value = 0.0;
                completeBody = groups.number(131, value);
                if (completeBody)
                    constraintValues.push_back(value);
            }
        }
        completeBody = completeBody
            && groups.marker(horizontalConstraint
                ? "AcDbBlockHorizontalConstraintParameter"
                : "AcDbBlockVerticalConstraintParameter");
    }
    // Any remaining groups must be a supported XDATA suffix.
    // Unlike most object readers, this shell only captures raw
    // groups in its loop, so build the typed EED payload here.
    // DXF point components are three physical groups but one
    // DRW coordinate variant.
    std::vector<std::unique_ptr<DRW_Variant>> parsedExtData;
    const auto appendXdataValue = [&](const DRW_Variant& value) {
        if (!reader->chargeTypedVariantNode())
            return false;
        if (value.type() == DRW_Variant::STRING) {
            if (value.c_str() == nullptr
                || !retainDxfReadBytes(
                    lease,
                    reader->retainedByteBudget(),
                    std::strlen(value.c_str())))
                return false;
        } else if (value.type() == DRW_Variant::BINARY) {
            const std::vector<std::uint8_t>* bytes =
                value.binary();
            if (bytes == nullptr
                || bytes->size()
                    > DRW::kMaxDxfBinaryPayloadBytes
                || !retainDxfReadBytes(
                    lease,
                    reader->retainedByteBudget(), bytes->size()))
                return false;
        }
        try {
            parsedExtData.emplace_back(
                std::make_unique<DRW_Variant>(value));
        } catch (...) {
            return false;
        }
        return parsedExtData.size()
            <= DRW_TableEntry::kMaxExtendedDataItems;
    };
    const auto parseXdataSuffix = [&]() {
        std::size_t rawIndex = cursor;
        while (rawIndex < raw.groups.size()) {
            const DRW_Variant& value = raw.groups[rawIndex];
            const int code = value.code();
            if (code < 1000 || code > 1071)
                return false;
            if (code >= 1010 && code <= 1013) {
                if (raw.groups.size() - rawIndex < 3u)
                    return false;
                const DRW_Variant& y =
                    raw.groups[rawIndex + 1u];
                const DRW_Variant& z =
                    raw.groups[rawIndex + 2u];
                if (value.type() != DRW_Variant::DOUBLE
                    || y.code() != code + 10
                    || y.type() != DRW_Variant::DOUBLE
                    || z.code() != code + 20
                    || z.type() != DRW_Variant::DOUBLE
                    || !std::isfinite(value.d_val())
                    || !std::isfinite(y.d_val())
                    || !std::isfinite(z.d_val()))
                    return false;
                if (!reader->chargeTypedVariantNode())
                    return false;
                try {
                    parsedExtData.emplace_back(
                        std::make_unique<DRW_Variant>(code,
                            DRW_Coord(value.d_val(), y.d_val(),
                                      z.d_val())));
                } catch (...) {
                    return false;
                }
                rawIndex += 3u;
                continue;
            }
            bool valid = false;
            switch (code) {
            case 1000:
            case 1001:
            case 1002:
            case 1003:
            case 1005:
                valid = value.type() == DRW_Variant::STRING;
                break;
            case 1004:
                valid = value.type() == DRW_Variant::BINARY
                    || value.type() == DRW_Variant::STRING;
                break;
            case 1040:
            case 1041:
            case 1042:
                valid = value.type() == DRW_Variant::DOUBLE
                    && std::isfinite(value.d_val());
                break;
            case 1070:
                valid = value.type() == DRW_Variant::INTEGER;
                break;
            case 1071:
                valid = value.type() == DRW_Variant::INTEGER
                    || value.type() == DRW_Variant::INTEGER64;
                break;
            default:
                break;
            }
            if (!valid || !appendXdataValue(value))
                return false;
            ++rawIndex;
        }
        return true;
    };
    std::size_t eedGroupCount = 0u;
    if (completeBody && cursor < raw.groups.size()) {
        eedGroupCount = raw.groups.size() - cursor;
        completeBody = parseXdataSuffix();
    } else if (completeBody && !data.extData.empty()) {
        completeBody = false;
    }
    completeBody = completeBody && cursor + eedGroupCount
        == raw.groups.size()
        && nodeId >= 0 && evalMajor == 33 && evalMinor == 29
        && elementMajor == 33 && elementMinor == 29
        && (showProperties == 0 || showProperties == 1)
        && (chainActions == 0 || chainActions == 1);
    if (completeBody) {
        std::size_t stringBytes = elementName.size();
        const auto addStringBytes = [&stringBytes](
                std::string_view value) {
            if (value.size()
                > DRW::kMaxDxfBinaryPayloadBytes - stringBytes)
                return false;
            stringBytes += value.size();
            return true;
        };
        bool stringsValid = stringBytes
            <= DRW::kMaxDxfBinaryPayloadBytes;
        if (stringsValid) {
            stringsValid = addStringBytes(flipCaption)
                && addStringBytes(flipDescription)
                && addStringBytes(flipBaseState)
                && addStringBytes(flipFlippedState)
                && addStringBytes(flipTooltip)
                && addStringBytes(linearName)
                && addStringBytes(linearDescription)
                && addStringBytes(valueDescription)
                && addStringBytes(constraintName)
                && addStringBytes(constraintDescription)
                && addStringBytes(constraintValueDescription);
        }
        DxfReadRetainedLeaseCheckpoint fieldCheckpoint(
            lease);
        if (stringBytes > DRW::kMaxDxfBinaryPayloadBytes
            || !stringsValid
            || !retainDxfReadBytes(lease,
                reader->retainedByteBudget(), stringBytes))
            return false;
        try {
            for (auto& value : parsedExtData) {
                if (!data.addExtData(std::move(value)))
                    return false;
            }
            data.m_nodeId = static_cast<std::uint32_t>(nodeId);
            data.m_major = static_cast<std::uint32_t>(evalMajor);
            data.m_minor = static_cast<std::uint32_t>(evalMinor);
            data.m_parentId =
                std::numeric_limits<std::uint32_t>::max();
            data.m_valueCode = -9999;
            data.m_evalExprParsed = true;
            data.m_elementParsed = true;
            data.m_elementName.assign(
                elementName.data(), elementName.size());
            data.m_elementMajor =
                static_cast<std::uint32_t>(elementMajor);
            data.m_elementMinor =
                static_cast<std::uint32_t>(elementMinor);
            data.m_eed1071 = eed1071;
            data.m_showProperties = showProperties != 0;
            data.m_chainActions = chainActions != 0;
            data.m_firstPoint = DRW_Coord(
                points[0], points[1], points[2]);
            data.m_secondPoint = DRW_Coord(
                points[3], points[4], points[5]);
            data.m_twoPointPropertyCodes = std::move(propertyCodes);
            for (std::size_t property = 0u;
                 property < propertyNames.size(); ++property) {
                auto& names = data.m_twoPointPropertyNames[property];
                names.reserve(propertyNames[property].size());
                for (const std::string_view value :
                     propertyNames[property])
                    names.emplace_back(value.data(), value.size());
            }
            data.m_propertyStates = propertyStates;
            data.m_parameterBaseLocation =
                static_cast<std::int16_t>(baseLocation);
            if (flipParameter) {
                data.m_flipCaption.assign(
                    flipCaption.data(), flipCaption.size());
                data.m_flipDescription.assign(
                    flipDescription.data(), flipDescription.size());
                data.m_flipBaseStateName.assign(
                    flipBaseState.data(), flipBaseState.size());
                data.m_flipFlippedStateName.assign(
                    flipFlippedState.data(), flipFlippedState.size());
                data.m_flipCaptionLocation = DRW_Coord(
                    flipCaptionLocation[0], flipCaptionLocation[1],
                    flipCaptionLocation[2]);
                data.m_flipTooltip.assign(
                    flipTooltip.data(), flipTooltip.size());
                data.m_flipValue96 = flipValue96;
            } else if (linearParameter) {
                data.m_linearDistanceName.assign(
                    linearName.data(), linearName.size());
                data.m_linearDistanceDescription.assign(
                    linearDescription.data(),
                    linearDescription.size());
                data.m_parameterValueDescription.assign(
                    valueDescription.data(),
                    valueDescription.size());
                data.m_linearDistance = linearDistance;
                data.m_linearValue96 = linearFlags;
                data.m_linearValue141 = linearSetValues[0];
                data.m_linearValue142 = linearSetValues[1];
                data.m_linearValue143 = linearSetValues[2];
                data.m_linearDeclaredValueCount =
                    static_cast<std::uint16_t>(linearCount);
                data.m_linearValues = std::move(linearValues);
            } else {
                data.m_constraintDependencyHandle =
                    constraintDependency;
                data.m_constraintExpressionName.assign(
                    constraintName.data(), constraintName.size());
                data.m_constraintExpressionDescription.assign(
                    constraintDescription.data(),
                    constraintDescription.size());
                data.m_parameterValueDescription.assign(
                    constraintValueDescription.data(),
                    constraintValueDescription.size());
                data.m_constraintValue = constraintValue;
                data.m_constraintValueSetFlags = constraintFlags;
                data.m_constraintMinimum = constraintSetValues[0];
                data.m_constraintMaximum = constraintSetValues[1];
                data.m_constraintIncrement = constraintSetValues[2];
                data.m_constraintDeclaredValueCount =
                    static_cast<std::uint16_t>(constraintCount);
                data.m_constraintValues =
                    std::move(constraintValues);
            }
        } catch (...) {
            return false;
        }
        fieldCheckpoint.commit();
    }
    data.m_bodyFullyDecoded = completeBody;
    return true;
}

bool decodeAlignment(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* reader, std::shared_ptr<DxfReadRetainedLease>& lease) {
    // The AC1024 DXF layout comes from AcDbBlock2PtParameter:
    // four property-state values, then four independently
    // counted code/name connection lists, followed by the
    // alignment-specific flag. Unknown tails stay raw-only.
    std::size_t cursor = 2u;
    DynamicBlockGroups groups{raw, cursor};
    std::int32_t nodeId = 0;
    std::int32_t evalMajor = 0;
    std::int32_t evalMinor = 0;
    std::int32_t elementMajor = 0;
    std::int32_t elementMinor = 0;
    std::int32_t eed1071 = 0;
    std::int32_t showProperties = 0;
    std::int32_t chainActions = 0;
    std::int32_t propertyStateCount = 0;
    std::int32_t baseLocation = 0;
    std::int32_t alignPerpendicular = 0;
    std::array<double, 6> coordinates{};
    std::array<std::int32_t, 4> propertyStates{};
    std::array<std::vector<std::int32_t>, 4> propertyCodes;
    std::array<std::vector<std::string_view>, 4> propertyNames;
    const DRW_Variant* elementName = nullptr;
    bool completeBody = raw.groups.size() >= 33u
        && raw.groups[0].code() == 5
        && raw.groups[1].code() == 330
        && raw.groups[0].type() == DRW_Variant::STRING
        && raw.groups[1].type() == DRW_Variant::STRING
        && groups.marker("AcDbEvalExpr")
        && groups.integer(90, nodeId)
        && groups.integer(98, evalMajor)
        && groups.integer(99, evalMinor)
        && groups.marker("AcDbBlockElement");
    elementName = completeBody ? groups.take(300) : nullptr;
    completeBody = completeBody
        && stringGroup(elementName, 300)
        && groups.integer(98, elementMajor)
        && groups.integer(99, elementMinor)
        && groups.integer(1071, eed1071)
        && groups.marker("AcDbBlockParameter")
        && groups.integer(280, showProperties)
        && groups.integer(281, chainActions)
        && groups.marker("AcDbBlock2PtParameter")
        && groups.number(1010, coordinates[0])
        && groups.number(1020, coordinates[1])
        && groups.number(1030, coordinates[2])
        && groups.number(1011, coordinates[3])
        && groups.number(1021, coordinates[4])
        && groups.number(1031, coordinates[5])
        && groups.integer(170, propertyStateCount)
        && propertyStateCount == 4;
    for (std::size_t index = 0u;
         index < propertyStates.size() && completeBody; ++index) {
        completeBody = groups.integer(91, propertyStates[index]);
    }
    for (std::size_t property = 0u;
         property < propertyCodes.size() && completeBody;
         ++property) {
        std::int32_t connectionCount = 0;
        const int countCode = 171 + static_cast<int>(property);
        completeBody = groups.integer(countCode, connectionCount)
            && connectionCount >= 0
            && connectionCount
                <= std::numeric_limits<std::int16_t>::max();
        if (!completeBody)
            break;
        const std::size_t reservedGroups =
            propertyCodes.size() - property - 1u + 3u;
        if (cursor > raw.groups.size()
            || raw.groups.size() - cursor < reservedGroups
            || static_cast<std::size_t>(connectionCount)
                > (raw.groups.size() - cursor - reservedGroups)
                    / 2u) {
            completeBody = false;
            break;
        }
        try {
            propertyCodes[property].reserve(
                static_cast<std::size_t>(connectionCount));
            propertyNames[property].reserve(
                static_cast<std::size_t>(connectionCount));
        } catch (...) {
            return false;
        }
        const int connectionCode =
            92 + static_cast<int>(property);
        const int connectionNameCode =
            301 + static_cast<int>(property);
        for (std::int32_t connection = 0;
             connection < connectionCount && completeBody;
             ++connection) {
            std::int32_t codeValue = 0;
            const DRW_Variant* nameValue = nullptr;
            completeBody = groups.integer(connectionCode, codeValue);
            nameValue = completeBody
                ? groups.take(connectionNameCode) : nullptr;
            completeBody = completeBody
                && stringGroup(nameValue, connectionNameCode);
            if (completeBody) {
                propertyCodes[property].push_back(codeValue);
                propertyNames[property].emplace_back(
                    nameValue->c_str());
            }
        }
    }
    completeBody = completeBody
        && groups.integer(177, baseLocation)
        && baseLocation
            >= std::numeric_limits<std::int16_t>::min()
        && baseLocation
            <= std::numeric_limits<std::int16_t>::max()
        && groups.marker("AcDbBlockAlignmentParameter")
        && groups.integer(280, alignPerpendicular)
        && (alignPerpendicular == 0 || alignPerpendicular == 1)
        && cursor == raw.groups.size()
        && nodeId >= 0
        && nodeId <= std::numeric_limits<std::int32_t>::max()
        && evalMajor == 33 && evalMinor == 29
        && elementMajor == 33 && elementMinor == 29
        && (showProperties == 0 || showProperties == 1)
        && (chainActions == 0 || chainActions == 1);
    if (completeBody) {
        const char* name = elementName->c_str();
        DxfReadRetainedLeaseCheckpoint fieldCheckpoint(
            lease);
        if (!retainDxfReadBytes(lease,
                reader->retainedByteBudget(), std::strlen(name)))
            return false;
        for (const auto& property : propertyNames) {
            for (const std::string_view value : property) {
                if (!retainDxfReadBytes(
                        lease,
                        reader->retainedByteBudget(),
                        value.size()))
                    return false;
            }
        }
        try {
            data.m_nodeId = static_cast<std::uint32_t>(nodeId);
            data.m_major = static_cast<std::uint32_t>(evalMajor);
            data.m_minor = static_cast<std::uint32_t>(evalMinor);
            data.m_parentId =
                std::numeric_limits<std::uint32_t>::max();
            data.m_valueCode = -9999;
            data.m_evalExprParsed = true;
            data.m_elementParsed = true;
            data.m_elementName = name;
            data.m_elementMajor =
                static_cast<std::uint32_t>(elementMajor);
            data.m_elementMinor =
                static_cast<std::uint32_t>(elementMinor);
            data.m_eed1071 = eed1071;
            data.m_showProperties = showProperties != 0;
            data.m_chainActions = chainActions != 0;
            data.m_firstPoint = DRW_Coord(
                coordinates[0], coordinates[1], coordinates[2]);
            data.m_secondPoint = DRW_Coord(
                coordinates[3], coordinates[4], coordinates[5]);
            data.m_twoPointPropertyCodes =
                std::move(propertyCodes);
            for (std::size_t property = 0u;
                 property < propertyNames.size(); ++property) {
                auto& names = data.m_twoPointPropertyNames[property];
                names.reserve(propertyNames[property].size());
                for (const std::string_view value :
                     propertyNames[property])
                    names.emplace_back(value.data(), value.size());
            }
            data.m_propertyStates = propertyStates;
            data.m_parameterBaseLocation =
                static_cast<std::int16_t>(baseLocation);
            data.m_alignPerpendicular = alignPerpendicular != 0;
        } catch (...) {
            return false;
        }
        fieldCheckpoint.commit();
    }
    data.m_bodyFullyDecoded = completeBody;
    return true;
}

}} // namespace drw_detail::dynamic_block
