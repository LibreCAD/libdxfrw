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
    std::size_t cursor = evalExprStart(raw);
    DynamicBlockGroups groups{raw, cursor};
    std::int32_t nodeId = 0, major = 0, minor = 0;
    const bool completeBody = raw.groups.size() - cursor == 4u
        && groups.marker("AcDbEvalExpr")
        && groups.integer(90, nodeId)
        && groups.integer(98, major)
        && groups.integer(99, minor)
        && nodeId >= 0 && major == 33 && minor == 29;
    if (completeBody) {
        publishDynamicEval(data, nodeId, major, minor);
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
            publishDynamicEval(data, nodeId, evalMajor, evalMinor);
            data.m_elementParsed = true;
            data.m_elementName = name;
            publishDynamicElementFields(data, elementMajor, elementMinor, eed1071);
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

namespace {

struct TwoPointPrefix {
    std::int32_t nodeId = 0, evalMajor = 0, evalMinor = 0;
    std::int32_t elementMajor = 0, elementMinor = 0, eed1071 = 0;
    std::int32_t showProperties = 0, chainActions = 0, baseLocation = 0, stateCount = 0;
    std::string_view elementName;
    std::array<double, 6> points{};
    std::array<std::int32_t, 4> propertyStates{};
    std::array<std::vector<std::int32_t>, 4> propertyCodes;
    std::array<std::vector<std::string_view>, 4> propertyNames;
};

// Return false on allocation failure. A malformed body sets complete to false.
bool readTwoPointPrefix(DynamicBlockGroups& groups, TwoPointPrefix& p,
                        std::size_t tail, bool& complete) {
    complete = complete
        && groups.marker("AcDbEvalExpr")
        && groups.integer(90, p.nodeId)
        && groups.integer(98, p.evalMajor)
        && groups.integer(99, p.evalMinor)
        && groups.marker("AcDbBlockElement")
        && groups.text(300, p.elementName)
        && groups.integer(98, p.elementMajor)
        && groups.integer(99, p.elementMinor)
        && groups.integer(1071, p.eed1071)
        && groups.marker("AcDbBlockParameter")
        && groups.integer(280, p.showProperties)
        && groups.integer(281, p.chainActions)
        && groups.marker("AcDbBlock2PtParameter")
        && groups.number(1010, p.points[0])
        && groups.number(1020, p.points[1])
        && groups.number(1030, p.points[2])
        && groups.number(1011, p.points[3])
        && groups.number(1021, p.points[4])
        && groups.number(1031, p.points[5])
        && groups.integer(170, p.stateCount)
        && p.stateCount == 4;
    for (std::size_t i = 0; i < p.propertyStates.size() && complete; ++i)
        complete = groups.integer(91, p.propertyStates[i]);
    for (std::size_t i = 0; i < p.propertyCodes.size() && complete; ++i) {
        std::int32_t count = 0;
        complete = groups.integer(171 + static_cast<int>(i), count)
            && count >= 0 && count <= std::numeric_limits<std::int16_t>::max();
        const std::size_t reserved = p.propertyCodes.size() - i - 1u + tail;
        if (!complete || !groups.hasRoom(static_cast<std::size_t>(count) * 2u, reserved)) {
            complete = false;
            break;
        }
        try {
            p.propertyCodes[i].reserve(static_cast<std::size_t>(count));
            p.propertyNames[i].reserve(static_cast<std::size_t>(count));
        } catch (...) { return false; }
        for (std::int32_t j = 0; j < count && complete; ++j) {
            std::int32_t code = 0;
            std::string_view name;
            complete = groups.integer(92 + static_cast<int>(i), code)
                && groups.text(301 + static_cast<int>(i), name);
            if (complete) {
                p.propertyCodes[i].push_back(code);
                p.propertyNames[i].push_back(name);
            }
        }
    }
    complete = complete && groups.integer(177, p.baseLocation)
        && p.baseLocation >= std::numeric_limits<std::int16_t>::min()
        && p.baseLocation <= std::numeric_limits<std::int16_t>::max();
    return true;
}

bool validTwoPointPrefix(const TwoPointPrefix& p) {
    return p.nodeId >= 0 && p.evalMajor == 33 && p.evalMinor == 29
        && p.elementMajor == 33 && p.elementMinor == 29
        && (p.showProperties == 0 || p.showProperties == 1)
        && (p.chainActions == 0 || p.chainActions == 1);
}

// Both callers hold a retained-byte checkpoint and guard allocations here.
void publishTwoPointPrefix(DRW_DynamicBlockObject& data, const TwoPointPrefix& p) {
    publishDynamicEval(data, p.nodeId, p.evalMajor, p.evalMinor);
    data.m_elementParsed = true;
    data.m_elementName.assign(p.elementName.data(), p.elementName.size());
    publishDynamicElementFields(data, p.elementMajor, p.elementMinor, p.eed1071);
    data.m_showProperties = p.showProperties != 0;
    data.m_chainActions = p.chainActions != 0;
    data.m_firstPoint = DRW_Coord(p.points[0], p.points[1], p.points[2]);
    data.m_secondPoint = DRW_Coord(p.points[3], p.points[4], p.points[5]);
}

void publishTwoPointProperties(DRW_DynamicBlockObject& data, const TwoPointPrefix& p) {
    for (std::size_t i = 0; i < p.propertyNames.size(); ++i) {
        auto& names = data.m_twoPointPropertyNames[i];
        names.reserve(p.propertyNames[i].size());
        for (const auto value : p.propertyNames[i])
            names.emplace_back(value.data(), value.size());
    }
    data.m_propertyStates = p.propertyStates;
    data.m_parameterBaseLocation = static_cast<std::int16_t>(p.baseLocation);
}

bool readTwoPointHeader(const DRW_RawDxfObject& raw, std::size_t& cursor) {
    bool headerValid = !raw.groups.empty()
        && raw.groups.front().code() == 5
        && raw.groups.front().type() == DRW_Variant::STRING;
    bool sawOwner = false;
    int headerApplicationDepth = 0;
    while (cursor < raw.groups.size() && headerValid) {
        const DRW_Variant& group = raw.groups[cursor];
        if (markerGroup(&group, "AcDbEvalExpr"))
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
    return headerValid && sawOwner && headerApplicationDepth == 0;
}

struct TwoPointValueSet {
    std::string_view name, description, valueDescription;
    std::int32_t flags = 0;
    double value = 0.0;
    std::array<double, 3> limits{};
    std::vector<double> values;
};

// The linear and constraint value sets use different group numbers. Only
// constraints must leave room for an axis-specific subclass after the list.
bool readTwoPointValues(DynamicBlockGroups& groups, TwoPointValueSet& set,
                        bool constraint, bool& complete) {
    const int first = constraint ? 128 : 141;
    std::int32_t count = 0;
    complete = complete && groups.text(305, set.name)
        && groups.text(306, set.description)
        && groups.number(140, set.value)
        && groups.text(307, set.valueDescription)
        && groups.integer(96, set.flags)
        && groups.number(first, set.limits[0])
        && groups.number(first + 1, set.limits[1])
        && groups.number(first + 2, set.limits[2])
        && groups.integer(175, count)
        && count >= 0 && count <= std::numeric_limits<std::int16_t>::max()
        && groups.hasRoom(static_cast<std::size_t>(count), constraint ? 1u : 0u);
    if (!complete)
        return true;
    try {
        set.values.reserve(static_cast<std::size_t>(count));
    } catch (...) {
        return false;
    }
    for (std::int32_t i = 0; i < count && complete; ++i) {
        double value = 0;
        complete = groups.number(first + 3, value);
        if (complete)
            set.values.push_back(value);
    }
    return true;
}

// Only the raw groups were captured by the object reader. A DXF point has
// three physical groups but consumes one typed XDATA variant.
bool readTwoPointXdata(const DRW_RawDxfObject& raw, std::size_t rawIndex,
                       dxfReader* reader, std::shared_ptr<DxfReadRetainedLease>& lease,
                       std::vector<std::unique_ptr<DRW_Variant>>& parsedExtData) {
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
}

} // namespace

bool decodeTwoPoint(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw,
                    dxfReader* reader, std::shared_ptr<DxfReadRetainedLease>& lease) {
    using Kind = DRW_DynamicBlockObject::Kind;
    const bool flip = data.m_kind == Kind::FlipParameter;
    const bool linear = data.m_kind == Kind::LinearParameter;
    const bool horizontal = data.m_kind == Kind::HorizontalConstraintParameter;
    const bool constraint = horizontal || data.m_kind == Kind::VerticalConstraintParameter;
    std::size_t cursor = 0;
    DynamicBlockGroups groups{raw, cursor};
    TwoPointPrefix prefix;
    bool complete = readTwoPointHeader(raw, cursor);
    if (!readTwoPointPrefix(groups, prefix, 1u, complete))
        return false;

    std::string_view caption, description, baseState, flippedState, tooltip;
    DRW_Coord location;
    std::int32_t flipValue96 = 0;
    TwoPointValueSet set;
    std::uint32_t dependency = 0;
    if (complete && flip) {
        complete = groups.marker("AcDbBlockFlipParameter")
            && groups.text(305, caption)
            && groups.text(306, description)
            && groups.text(307, baseState)
            && groups.text(308, flippedState)
            && groups.number(1012, location.x)
            && groups.number(1022, location.y)
            && groups.number(1032, location.z)
            && groups.integer(96, flipValue96)
            && groups.text(309, tooltip);
    } else if (complete && (linear || constraint)) {
        if (constraint) {
            std::string_view text;
            std::uint64_t parsed = 0;
            complete = groups.marker("AcDbBlockConstraintParameter")
                && groups.text(330, text) && parseRawDxfHandleLexeme(text, parsed)
                && parsed != 0 && parsed <= std::numeric_limits<std::uint32_t>::max()
                && parsed != DRW::NoHandle
                && groups.marker("AcDbBlockLinearConstraintParameter");
            if (complete)
                dependency = static_cast<std::uint32_t>(parsed);
        } else {
            complete = groups.marker("AcDbBlockLinearParameter");
        }
        if (!readTwoPointValues(groups, set, constraint, complete))
            return false;
        if (complete && constraint)
            complete = groups.marker(horizontal
                ? "AcDbBlockHorizontalConstraintParameter"
                : "AcDbBlockVerticalConstraintParameter");
    }

    std::vector<std::unique_ptr<DRW_Variant>> parsedExtData;
    if (complete && cursor < raw.groups.size())
        complete = readTwoPointXdata(raw, cursor, reader, lease, parsedExtData);
    else if (complete)
        complete = data.extData.empty();
    complete = complete && validTwoPointPrefix(prefix);
    if (complete) {
        std::size_t bytes = 0;
        for (const auto text : {prefix.elementName, caption, description, baseState, flippedState,
                                tooltip, set.name, set.description, set.valueDescription}) {
            if (text.size() > DRW::kMaxDxfBinaryPayloadBytes - bytes)
                return false;
            bytes += text.size();
        }
        DxfReadRetainedLeaseCheckpoint checkpoint(lease);
        if (!retainDxfReadBytes(lease, reader->retainedByteBudget(), bytes))
            return false;
        try {
            for (auto& value : parsedExtData) {
                if (!data.addExtData(std::move(value)))
                    return false;
            }
            publishTwoPointPrefix(data, prefix);
            data.m_twoPointPropertyCodes = std::move(prefix.propertyCodes);
            publishTwoPointProperties(data, prefix);
            if (flip) {
                data.m_flipCaption = caption;
                data.m_flipDescription = description;
                data.m_flipBaseStateName = baseState;
                data.m_flipFlippedStateName = flippedState;
                data.m_flipCaptionLocation = location;
                data.m_flipTooltip = tooltip;
                data.m_flipValue96 = flipValue96;
            } else if (linear) {
                data.m_linearDistanceName = set.name;
                data.m_linearDistanceDescription = set.description;
                data.m_parameterValueDescription = set.valueDescription;
                data.m_linearDistance = set.value;
                data.m_linearValue96 = set.flags;
                data.m_linearValue141 = set.limits[0];
                data.m_linearValue142 = set.limits[1];
                data.m_linearValue143 = set.limits[2];
                data.m_linearDeclaredValueCount = static_cast<std::uint16_t>(set.values.size());
                data.m_linearValues = std::move(set.values);
            } else {
                data.m_constraintDependencyHandle = dependency;
                data.m_constraintExpressionName = set.name;
                data.m_constraintExpressionDescription = set.description;
                data.m_parameterValueDescription = set.valueDescription;
                data.m_constraintValue = set.value;
                data.m_constraintValueSetFlags = set.flags;
                data.m_constraintMinimum = set.limits[0];
                data.m_constraintMaximum = set.limits[1];
                data.m_constraintIncrement = set.limits[2];
                data.m_constraintDeclaredValueCount = static_cast<std::uint16_t>(set.values.size());
                data.m_constraintValues = std::move(set.values);
            }
        } catch (...) {
            return false;
        }
        checkpoint.commit();
    }
    data.m_bodyFullyDecoded = complete;
    return true;
}

bool decodeAlignment(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* reader, std::shared_ptr<DxfReadRetainedLease>& lease) {
    // The AC1024 DXF layout comes from AcDbBlock2PtParameter:
    // four property-state values, then four independently
    // counted code/name connection lists, followed by the
    // alignment-specific flag. Unknown tails stay raw-only.
    std::size_t cursor = 2u;
    DynamicBlockGroups groups{raw, cursor};
    TwoPointPrefix prefix;
    std::int32_t alignPerpendicular = 0;
    bool completeBody = raw.groups.size() >= 33u
        && raw.groups[0].code() == 5
        && raw.groups[1].code() == 330
        && raw.groups[0].type() == DRW_Variant::STRING
        && raw.groups[1].type() == DRW_Variant::STRING;
    if (!readTwoPointPrefix(groups, prefix, 3u, completeBody))
        return false;
    completeBody = completeBody
        && groups.marker("AcDbBlockAlignmentParameter")
        && groups.integer(280, alignPerpendicular)
        && (alignPerpendicular == 0 || alignPerpendicular == 1)
        && cursor == raw.groups.size()
        && validTwoPointPrefix(prefix);
    if (completeBody) {
        const char* name = prefix.elementName.data();
        DxfReadRetainedLeaseCheckpoint fieldCheckpoint(
            lease);
        if (!retainDxfReadBytes(lease,
                reader->retainedByteBudget(), std::strlen(name)))
            return false;
        for (const auto& property : prefix.propertyNames) {
            for (const std::string_view value : property) {
                if (!retainDxfReadBytes(
                        lease,
                        reader->retainedByteBudget(),
                        value.size()))
                    return false;
            }
        }
        try {
            publishTwoPointPrefix(data, prefix);
            data.m_twoPointPropertyCodes = std::move(prefix.propertyCodes);
            publishTwoPointProperties(data, prefix);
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
