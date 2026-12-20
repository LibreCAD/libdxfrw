// SPDX-License-Identifier: GPL-2.0-or-later
#include "dynamic_block_decode.h"
#include "libdxfrw_detail.h"
#include "intern/dxfreader.h"

namespace drw_detail { namespace dynamic_block {

namespace {

struct ActionPrefix {
    std::int32_t nodeId = 0, evalMajor = 0, evalMinor = 0;
    std::int32_t elementMajor = 0, elementMinor = 0, eed1071 = 0;
    std::int32_t actionCount = 0, dependencyCount = 0;
    std::string_view elementName;
    std::array<double, 3> location{};
    std::vector<std::int32_t> actionIndexes;
    std::vector<std::uint32_t> dependencyHandles;
};

// Return false on allocation failure. Malformed input leaves complete false.
bool readActionPrefix(DynamicBlockGroups& groups, ActionPrefix& p,
                      std::size_t tail, bool enabled, bool rejectNoHandle,
                      bool& complete) {
    const auto count = [&](int code, std::int32_t& value) {
        return groups.integer(code, value) && value >= 0
            && value <= std::numeric_limits<std::int16_t>::max();
    };
    complete = enabled && groups.raw.groups.size() >= 18u + tail
        && groups.raw.groups[0].code() == 5
        && groups.raw.groups[1].code() == 330
        && groups.raw.groups[0].type() == DRW_Variant::STRING
        && groups.raw.groups[1].type() == DRW_Variant::STRING
        && groups.marker("AcDbEvalExpr")
        && groups.integer(90, p.nodeId) && groups.integer(98, p.evalMajor)
        && groups.integer(99, p.evalMinor) && groups.marker("AcDbBlockElement")
        && groups.text(300, p.elementName) && groups.integer(98, p.elementMajor)
        && groups.integer(99, p.elementMinor) && groups.integer(1071, p.eed1071)
        && groups.marker("AcDbBlockAction") && count(70, p.actionCount)
        && groups.hasRoom(static_cast<std::size_t>(p.actionCount), 5u + tail);
    if (complete) {
        try { p.actionIndexes.reserve(static_cast<std::size_t>(p.actionCount)); }
        catch (...) { return false; }
        for (std::int32_t i = 0; i < p.actionCount && complete; ++i) {
            std::int32_t value = 0;
            complete = groups.integer(91, value);
            if (complete) p.actionIndexes.push_back(value);
        }
    }
    complete = complete && count(71, p.dependencyCount)
        && groups.hasRoom(static_cast<std::size_t>(p.dependencyCount), 4u + tail);
    if (complete) {
        try { p.dependencyHandles.reserve(static_cast<std::size_t>(p.dependencyCount)); }
        catch (...) { return false; }
        for (std::int32_t i = 0; i < p.dependencyCount && complete; ++i) {
            std::string_view text;
            std::uint64_t handle = 0;
            complete = groups.text(330, text) && parseRawDxfHandleLexeme(text, handle)
                && handle != 0 && handle <= std::numeric_limits<std::uint32_t>::max()
                && (!rejectNoHandle || handle != DRW::NoHandle);
            if (complete) p.dependencyHandles.push_back(static_cast<std::uint32_t>(handle));
        }
    }
    complete = complete && groups.number(1010, p.location[0])
        && groups.number(1020, p.location[1]) && groups.number(1030, p.location[2]);
    return true;
}
} // namespace

bool decodeLinearAction(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* reader, std::shared_ptr<DxfReadRetainedLease>& lease) {
    // AC1024 action subclasses share the exact EvalExpr,
    // BlockElement, and BlockAction prefix. Their tails are
    // admitted independently because their connection ordering,
    // counts, and reference roles differ.
    const bool moveAction = data.m_kind
        == DRW_DynamicBlockObject::Kind::MoveAction
        && data.m_recordName == "BLOCKMOVEACTION";
    const bool scaleAction = data.m_kind
        == DRW_DynamicBlockObject::Kind::ScaleAction
        && data.m_recordName == "BLOCKSCALEACTION";
    const bool stretchAction = data.m_kind
        == DRW_DynamicBlockObject::Kind::StretchAction
        && data.m_recordName == "BLOCKSTRETCHACTION";
    const std::size_t tailAfterMarker = moveAction ? 7u
        : scaleAction ? 18u : 10u;
    std::size_t cursor = 2u;
    DynamicBlockGroups groups{raw, cursor};
    const auto reserveVector = [](auto& values,
                                  std::size_t count) {
        try {
            values.reserve(count);
            return true;
        } catch (...) {
            return false;
        }
    };
    const auto takeHandle = [&](int code,
                                std::uint32_t& value) {
        std::string_view text;
        std::uint64_t handle = 0u;
        if (!groups.text(code, text)
            || !parseRawDxfHandleLexeme(text, handle)
            || handle == 0u
            || handle > std::numeric_limits<std::uint32_t>::max())
            return false;
        value = static_cast<std::uint32_t>(handle);
        return true;
    };
    const auto readCount = [&](int code, std::int32_t& value) {
        return groups.integer(code, value) && value >= 0
            && value <= std::numeric_limits<std::int16_t>::max();
    };

    std::array<std::int32_t, 2> connectionCodes{};
    std::array<std::string_view, 2> connectionNames{};
    std::array<std::int32_t, 2> baseConnectionCodes{};
    std::array<std::string_view, 2> baseConnectionNames{};
    std::array<std::int32_t, 3> scaleConnectionCodes{};
    std::array<std::string_view, 3> scaleConnectionNames{};
    std::array<double, 3> scaleOffset{};
    std::array<double, 3> scaleBasePoint{};
    std::int32_t scaleDependent = 0;
    std::int32_t stretchPointCount = 0;
    std::vector<DRW_Coord> stretchPoints;
    std::int32_t handleReferenceCount = 0;
    std::vector<std::uint32_t> handleReferenceHandles;
    std::vector<std::int32_t> handleReferenceIndexCounts;
    std::vector<std::vector<std::int32_t>>
        handleReferenceIndexes;
    std::int32_t codeReferenceCount = 0;
    std::vector<std::int32_t> codeReferenceCodes;
    std::vector<std::int32_t> codeReferenceIndexCounts;
    std::vector<std::vector<std::int32_t>>
        codeReferenceIndexes;
    std::array<double, 2> actionOffsets{};
    std::int32_t actionXYType = 0;
    ActionPrefix prefix;
    bool completeBody = false;
    if (!readActionPrefix(groups, prefix, tailAfterMarker,
                          moveAction || scaleAction || stretchAction, false, completeBody))
        return false;
    if (completeBody && moveAction) {
        completeBody = groups.marker("AcDbBlockMoveAction")
            && groups.integer(92, connectionCodes[0])
            && groups.text(301, connectionNames[0])
            && groups.integer(93, connectionCodes[1])
            && groups.text(302, connectionNames[1])
            && groups.number(140, actionOffsets[0])
            && groups.number(141, actionOffsets[1])
            && groups.integer(280, actionXYType)
            && actionXYType == 1;
    } else if (completeBody && scaleAction) {
        completeBody = groups.marker("AcDbBlockActionWithBasePt")
            && groups.integer(92, baseConnectionCodes[0])
            && groups.integer(93, baseConnectionCodes[1])
            && groups.text(301, baseConnectionNames[0])
            && groups.text(302, baseConnectionNames[1])
            && groups.number(1011, scaleOffset[0])
            && groups.number(1021, scaleOffset[1])
            && groups.number(1031, scaleOffset[2])
            && groups.integer(280, scaleDependent)
            && (scaleDependent == 0 || scaleDependent == 1)
            && groups.number(1012, scaleBasePoint[0])
            && groups.number(1022, scaleBasePoint[1])
            && groups.number(1032, scaleBasePoint[2])
            && groups.marker("AcDbBlockScaleAction")
            && groups.integer(94, scaleConnectionCodes[0])
            && groups.integer(95, scaleConnectionCodes[1])
            && groups.integer(96, scaleConnectionCodes[2])
            && groups.text(303, scaleConnectionNames[0])
            && groups.text(304, scaleConnectionNames[1])
            && groups.text(305, scaleConnectionNames[2]);
    } else if (completeBody && stretchAction) {
        completeBody = groups.marker("AcDbBlockStretchAction")
            && groups.integer(92, connectionCodes[0])
            && groups.text(301, connectionNames[0])
            && groups.integer(93, connectionCodes[1])
            && groups.text(302, connectionNames[1])
            && readCount(72, stretchPointCount)
            && groups.hasRoom(
                static_cast<std::size_t>(stretchPointCount) * 2u,
                5u);
        if (completeBody) {
            if (!reserveVector(stretchPoints,
                    static_cast<std::size_t>(stretchPointCount)))
                return false;
            for (std::int32_t index = 0;
                 index < stretchPointCount && completeBody;
                 ++index) {
                DRW_Coord point;
                completeBody = groups.number(1011, point.x)
                    && groups.number(1021, point.y);
                if (completeBody)
                    stretchPoints.push_back(point);
            }
        }
        completeBody = completeBody
            && readCount(73, handleReferenceCount)
            && groups.hasRoom(
                static_cast<std::size_t>(handleReferenceCount) * 2u,
                4u);
        if (completeBody) {
            if (!reserveVector(handleReferenceHandles,
                    static_cast<std::size_t>(handleReferenceCount))
                || !reserveVector(handleReferenceIndexCounts,
                    static_cast<std::size_t>(handleReferenceCount))
                || !reserveVector(handleReferenceIndexes,
                    static_cast<std::size_t>(handleReferenceCount)))
                return false;
            for (std::int32_t index = 0;
                 index < handleReferenceCount && completeBody;
                 ++index) {
                std::uint32_t handle = 0u;
                std::int32_t indexCount = 0;
                completeBody = takeHandle(331, handle)
                    && readCount(74, indexCount)
                    && groups.hasRoom(
                        static_cast<std::size_t>(indexCount),
                        4u);
                std::vector<std::int32_t> indexes;
                if (completeBody) {
                    if (!reserveVector(indexes,
                            static_cast<std::size_t>(indexCount)))
                        return false;
                    for (std::int32_t item = 0;
                         item < indexCount && completeBody; ++item) {
                        std::int32_t value = 0;
                        completeBody = groups.integer(94, value);
                        if (completeBody)
                            indexes.push_back(value);
                    }
                }
                if (completeBody) {
                    handleReferenceHandles.push_back(handle);
                    handleReferenceIndexCounts.push_back(
                        indexCount);
                    handleReferenceIndexes.push_back(
                        std::move(indexes));
                }
            }
        }
        completeBody = completeBody
            && readCount(75, codeReferenceCount)
            && groups.hasRoom(
                static_cast<std::size_t>(codeReferenceCount) * 2u,
                3u);
        if (completeBody) {
            if (!reserveVector(codeReferenceCodes,
                    static_cast<std::size_t>(codeReferenceCount))
                || !reserveVector(codeReferenceIndexCounts,
                    static_cast<std::size_t>(codeReferenceCount))
                || !reserveVector(codeReferenceIndexes,
                    static_cast<std::size_t>(codeReferenceCount)))
                return false;
            for (std::int32_t index = 0;
                 index < codeReferenceCount && completeBody;
                 ++index) {
                std::int32_t codeValue = 0;
                std::int32_t indexCount = 0;
                completeBody = groups.integer(95, codeValue)
                    && readCount(76, indexCount)
                    && groups.hasRoom(
                        static_cast<std::size_t>(indexCount),
                        3u);
                std::vector<std::int32_t> indexes;
                if (completeBody) {
                    if (!reserveVector(indexes,
                            static_cast<std::size_t>(indexCount)))
                        return false;
                    for (std::int32_t item = 0;
                         item < indexCount && completeBody; ++item) {
                        std::int32_t value = 0;
                        completeBody = groups.integer(94, value);
                        if (completeBody)
                            indexes.push_back(value);
                    }
                }
                if (completeBody) {
                    codeReferenceCodes.push_back(codeValue);
                    codeReferenceIndexCounts.push_back(
                        indexCount);
                    codeReferenceIndexes.push_back(
                        std::move(indexes));
                }
            }
        }
        completeBody = completeBody
            && groups.number(140, actionOffsets[0])
            && groups.number(141, actionOffsets[1])
            && groups.integer(280, actionXYType)
            && actionXYType == 1;
    }
    completeBody = completeBody
        && cursor == raw.groups.size()
        && prefix.nodeId >= 0 && prefix.evalMajor == 33 && prefix.evalMinor == 29
        && prefix.elementMajor == 33 && prefix.elementMinor == 29;
    if (completeBody) {
        DxfReadRetainedLeaseCheckpoint fieldCheckpoint(
            lease);
        if (!retainDxfReadBytes(lease,
                reader->retainedByteBudget(), prefix.elementName.size()))
            return false;
        const auto retainNames = [&](
                const auto& names) {
            for (const std::string_view name : names) {
                if (!retainDxfReadBytes(
                        lease,
                        reader->retainedByteBudget(), name.size()))
                    return false;
            }
            return true;
        };
        if ((moveAction || stretchAction)
                && !retainNames(connectionNames))
            return false;
        if (scaleAction
            && (!retainNames(baseConnectionNames)
                || !retainNames(scaleConnectionNames)))
            return false;
        try {
            data.m_nodeId = static_cast<std::uint32_t>(prefix.nodeId);
            data.m_major = static_cast<std::uint32_t>(prefix.evalMajor);
            data.m_minor = static_cast<std::uint32_t>(prefix.evalMinor);
            data.m_parentId =
                std::numeric_limits<std::uint32_t>::max();
            data.m_valueCode = -9999;
            data.m_evalExprParsed = true;
            data.m_elementParsed = true;
            data.m_elementName.assign(
                prefix.elementName.data(), prefix.elementName.size());
            data.m_elementMajor =
                static_cast<std::uint32_t>(prefix.elementMajor);
            data.m_elementMinor =
                static_cast<std::uint32_t>(prefix.elementMinor);
            data.m_eed1071 = prefix.eed1071;
            data.m_actionCount = prefix.actionCount;
            data.m_actionIndexes = std::move(prefix.actionIndexes);
            data.m_dependencyCount = prefix.dependencyCount;
            data.m_dependencyHandles =
                std::move(prefix.dependencyHandles);
            data.m_displayLocation = DRW_Coord(
                prefix.location[0], prefix.location[1],
                prefix.location[2]);
            if (moveAction) {
                data.m_connectionCodes.assign(
                    connectionCodes.begin(),
                    connectionCodes.end());
                for (const std::string_view name : connectionNames)
                    data.m_connectionNames.emplace_back(
                        name.data(), name.size());
                data.m_actionOffsetX = actionOffsets[0];
                data.m_actionOffsetY = actionOffsets[1];
            } else if (scaleAction) {
                data.m_baseConnectionCodes.assign(
                    baseConnectionCodes.begin(),
                    baseConnectionCodes.end());
                for (const std::string_view name :
                     baseConnectionNames)
                    data.m_baseConnectionNames.emplace_back(
                        name.data(), name.size());
                data.m_scaleOffset = DRW_Coord(
                    scaleOffset[0], scaleOffset[1],
                    scaleOffset[2]);
                data.m_scaleDependent = scaleDependent != 0;
                data.m_scaleBasePoint = DRW_Coord(
                    scaleBasePoint[0], scaleBasePoint[1],
                    scaleBasePoint[2]);
                data.m_scaleConnectionCodes.assign(
                    scaleConnectionCodes.begin(),
                    scaleConnectionCodes.end());
                for (const std::string_view name :
                     scaleConnectionNames)
                    data.m_scaleConnectionNames.emplace_back(
                        name.data(), name.size());
            } else {
                data.m_connectionCodes.assign(
                    connectionCodes.begin(),
                    connectionCodes.end());
                for (const std::string_view name : connectionNames)
                    data.m_connectionNames.emplace_back(
                        name.data(), name.size());
                data.m_stretchPointCount = stretchPointCount;
                data.m_stretchPoints = std::move(stretchPoints);
                data.m_handleReferenceCount =
                    handleReferenceCount;
                data.m_handleReferenceHandles =
                    std::move(handleReferenceHandles);
                data.m_handleReferenceIndexCounts =
                    std::move(handleReferenceIndexCounts);
                data.m_handleReferenceIndexes =
                    std::move(handleReferenceIndexes);
                data.m_codeReferenceCount = codeReferenceCount;
                data.m_codeReferenceCodes =
                    std::move(codeReferenceCodes);
                data.m_codeReferenceIndexCounts =
                    std::move(codeReferenceIndexCounts);
                data.m_codeReferenceIndexes =
                    std::move(codeReferenceIndexes);
                data.m_actionOffsetX = actionOffsets[0];
                data.m_actionOffsetY = actionOffsets[1];
            }
        } catch (...) {
            return false;
        }
        fieldCheckpoint.commit();
    }
    data.m_bodyFullyDecoded = completeBody;
    return true;
}

bool decodeFlipAction(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* reader, std::shared_ptr<DxfReadRetainedLease>& lease) {
    // AC1024 AcDbBlockAction writes action indexes and dependency
    // handles in separate counted runs, then the four
    // AcDbBlockFlipAction connection points.
    std::size_t cursor = 2u;
    DynamicBlockGroups groups{raw, cursor};
    std::array<std::int32_t, 4> connectionCodes{};
    std::array<std::string_view, 4> connectionNames{};
    ActionPrefix prefix;
    bool completeBody = false;
    if (!readActionPrefix(groups, prefix, 8u, true, true, completeBody))
        return false;
    completeBody = completeBody
        && groups.marker("AcDbBlockFlipAction");
    for (std::size_t index = 0u;
         index < connectionCodes.size() && completeBody; ++index) {
        completeBody = groups.integer(
            92 + static_cast<int>(index), connectionCodes[index]);
    }
    for (std::size_t index = 0u;
         index < connectionNames.size() && completeBody; ++index) {
        const DRW_Variant* group = groups.take(
            301 + static_cast<int>(index));
        completeBody = stringGroup(
            group, 301 + static_cast<int>(index));
        if (completeBody)
            connectionNames[index] = group->c_str();
    }
    completeBody = completeBody
        && cursor == raw.groups.size()
        && prefix.nodeId >= 0
        && prefix.evalMajor == 33 && prefix.evalMinor == 29
        && prefix.elementMajor == 33 && prefix.elementMinor == 29;
    if (completeBody) {
        const char* name = prefix.elementName.data();
        DxfReadRetainedLeaseCheckpoint fieldCheckpoint(
            lease);
        if (!retainDxfReadBytes(lease,
                reader->retainedByteBudget(), std::strlen(name)))
            return false;
        for (const std::string_view value : connectionNames) {
            if (!retainDxfReadBytes(
                    lease,
                    reader->retainedByteBudget(), value.size()))
                return false;
        }
        try {
            data.m_nodeId = static_cast<std::uint32_t>(prefix.nodeId);
            data.m_major = static_cast<std::uint32_t>(prefix.evalMajor);
            data.m_minor = static_cast<std::uint32_t>(prefix.evalMinor);
            data.m_parentId =
                std::numeric_limits<std::uint32_t>::max();
            data.m_valueCode = -9999;
            data.m_evalExprParsed = true;
            data.m_elementParsed = true;
            data.m_elementName = name;
            data.m_elementMajor =
                static_cast<std::uint32_t>(prefix.elementMajor);
            data.m_elementMinor =
                static_cast<std::uint32_t>(prefix.elementMinor);
            data.m_eed1071 = prefix.eed1071;
            data.m_actionCount = prefix.actionCount;
            data.m_actionIndexes = std::move(prefix.actionIndexes);
            data.m_dependencyCount = prefix.dependencyCount;
            data.m_dependencyHandles =
                std::move(prefix.dependencyHandles);
            data.m_displayLocation = DRW_Coord(
                prefix.location[0], prefix.location[1], prefix.location[2]);
            data.m_connectionCodes.assign(
                connectionCodes.begin(), connectionCodes.end());
            data.m_connectionNames.clear();
            data.m_connectionNames.reserve(
                connectionNames.size());
            for (const std::string_view value : connectionNames)
                data.m_connectionNames.emplace_back(
                    value.data(), value.size());
        } catch (...) {
            return false;
        }
        fieldCheckpoint.commit();
    }
    data.m_bodyFullyDecoded = completeBody;
    return true;
}

bool decodeLookupAction(DRW_DynamicBlockObject& data, const DRW_RawDxfObject& raw, dxfReader* reader, std::shared_ptr<DxfReadRetainedLease>& lease) {
    // AC1024 DXF stores the lookup expression matrix row-major,
    // followed by one connection/flag record per column.
    std::size_t cursor = 2u;
    DynamicBlockGroups groups{raw, cursor};
    const auto readCount = [&](int code, std::int32_t& value) {
        return groups.integer(code, value) && value >= 0;
    };
    std::int32_t rowCount = 0;
    std::int32_t columnCount = 0;
    std::vector<std::string_view> expressions;
    std::vector<std::vector<std::int32_t>> connectionCodes;
    std::vector<std::vector<std::string_view>> connectionNames;
    std::vector<bool> entryFlags282;
    std::vector<bool> entryFlags281;
    ActionPrefix prefix;
    bool completeBody = false;
    if (!readActionPrefix(groups, prefix, 4u, true, true, completeBody))
        return false;
    completeBody = completeBody
        && groups.marker("AcDbBlockLookupAction")
        && readCount(92, rowCount)
        && readCount(93, columnCount);
    std::size_t entryCount = 0u;
    std::size_t metadataGroupCount = 0u;
    if (completeBody) {
        const std::size_t rows = static_cast<std::size_t>(rowCount);
        const std::size_t columns =
            static_cast<std::size_t>(columnCount);
        completeBody = rows <= DRW::kMaxDxfRawRecordGroups
            && columns <= DRW::kMaxDxfRawRecordGroups
            && (rows == 0u
                || columns
                    <= std::numeric_limits<std::size_t>::max()
                        / rows);
        if (completeBody) {
            entryCount = rows * columns;
            completeBody = entryCount
                    <= DRW::kMaxDxfRawRecordGroups
                && columns
                    <= DRW::kMaxDxfRawRecordGroups / 8u;
        }
        if (completeBody)
            metadataGroupCount = columns * 8u;
        std::string_view emptyGridMarker;
        completeBody = completeBody
            && groups.text(301, emptyGridMarker)
            && emptyGridMarker.empty()
            && groups.hasRoom(entryCount + metadataGroupCount + 1u, 0u);
    }
    if (completeBody) {
        try {
            expressions.reserve(entryCount);
            connectionCodes.reserve(
                static_cast<std::size_t>(columnCount));
            connectionNames.reserve(
                static_cast<std::size_t>(columnCount));
            entryFlags282.reserve(
                static_cast<std::size_t>(columnCount));
            entryFlags281.reserve(
                static_cast<std::size_t>(columnCount));
        } catch (...) {
            return false;
        }
        for (std::size_t index = 0u;
             index < entryCount && completeBody; ++index) {
            std::string_view expression;
            completeBody = groups.text(302, expression);
            if (completeBody)
                expressions.push_back(expression);
        }
        for (std::int32_t column = 0;
             column < columnCount && completeBody; ++column) {
            std::string_view emptyMarker;
            std::vector<std::int32_t> codes;
            std::vector<std::string_view> names;
            std::int32_t flag282 = 0;
            std::int32_t flag281 = 0;
            try {
                codes.reserve(3u);
                names.reserve(2u);
            } catch (...) {
                return false;
            }
            completeBody = groups.text(303, emptyMarker)
                && emptyMarker.empty();
            for (const int code : {94, 95, 96}) {
                std::int32_t value = 0;
                completeBody = completeBody
                    && groups.integer(code, value);
                if (completeBody)
                    codes.push_back(value);
            }
            completeBody = completeBody
                && groups.integer(282, flag282)
                && (flag282 == 0 || flag282 == 1);
            std::string_view unmatchedName;
            std::string_view connectionName;
            completeBody = completeBody
                && groups.text(305, unmatchedName)
                && groups.integer(281, flag281)
                && (flag281 == 0 || flag281 == 1)
                && groups.text(304, connectionName);
            if (completeBody) {
                names.push_back(unmatchedName);
                names.push_back(connectionName);
                connectionCodes.push_back(std::move(codes));
                connectionNames.push_back(std::move(names));
                entryFlags282.push_back(flag282 != 0);
                entryFlags281.push_back(flag281 != 0);
            }
        }
    }
    std::int32_t flag280 = 0;
    completeBody = completeBody
        && groups.integer(280, flag280)
        && (flag280 == 0 || flag280 == 1)
        && cursor == raw.groups.size()
        && prefix.nodeId >= 0
        && prefix.evalMajor == 33 && prefix.evalMinor == 29
        && prefix.elementMajor == 33 && prefix.elementMinor == 29;
    if (completeBody) {
        DxfReadRetainedLeaseCheckpoint fieldCheckpoint(
            lease);
        const auto retainName = [&](std::string_view value) {
            return retainDxfReadBytes(
                lease,
                reader->retainedByteBudget(), value.size());
        };
        bool retained = retainName(prefix.elementName);
        for (const std::string_view expression : expressions)
            retained = retained && retainName(expression);
        for (const auto& names : connectionNames) {
            for (const std::string_view name : names)
                retained = retained && retainName(name);
        }
        if (!retained)
            return false;
        try {
            data.m_nodeId = static_cast<std::uint32_t>(prefix.nodeId);
            data.m_major = static_cast<std::uint32_t>(prefix.evalMajor);
            data.m_minor = static_cast<std::uint32_t>(prefix.evalMinor);
            data.m_parentId =
                std::numeric_limits<std::uint32_t>::max();
            data.m_valueCode = -9999;
            data.m_evalExprParsed = true;
            data.m_elementParsed = true;
            data.m_elementName.assign(
                prefix.elementName.data(), prefix.elementName.size());
            data.m_elementMajor =
                static_cast<std::uint32_t>(prefix.elementMajor);
            data.m_elementMinor =
                static_cast<std::uint32_t>(prefix.elementMinor);
            data.m_eed1071 = prefix.eed1071;
            data.m_actionCount = prefix.actionCount;
            data.m_actionIndexes = std::move(prefix.actionIndexes);
            data.m_dependencyCount = prefix.dependencyCount;
            data.m_dependencyHandles =
                std::move(prefix.dependencyHandles);
            data.m_displayLocation = DRW_Coord(
                prefix.location[0], prefix.location[1],
                prefix.location[2]);
            data.m_lookupRowCount = rowCount;
            data.m_lookupColumnCount = columnCount;
            data.m_lookupExpressions.reserve(expressions.size());
            for (const std::string_view expression : expressions)
                data.m_lookupExpressions.emplace_back(
                    expression.data(), expression.size());
            data.m_lookupConnectionCodes =
                std::move(connectionCodes);
            data.m_lookupConnectionNames.resize(
                connectionNames.size());
            for (std::size_t column = 0u;
                 column < connectionNames.size(); ++column) {
                auto& names = data.m_lookupConnectionNames[column];
                names.reserve(connectionNames[column].size());
                for (const std::string_view name :
                     connectionNames[column])
                    names.emplace_back(name.data(), name.size());
            }
            data.m_lookupEntryFlags282 =
                std::move(entryFlags282);
            data.m_lookupEntryFlags281 =
                std::move(entryFlags281);
            data.m_lookupFlag280 = flag280 != 0;
        } catch (...) {
            return false;
        }
        fieldCheckpoint.commit();
    }
    data.m_bodyFullyDecoded = completeBody;
    return true;
}

}} // namespace drw_detail::dynamic_block
