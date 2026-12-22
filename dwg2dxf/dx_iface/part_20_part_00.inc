/******************************************************************************
**  dwg2dxf - Program to convert dwg/dxf to dxf(ascii & binary)              **
**                                                                           **
**  Copyright (C) 2015 José F. Soriano, rallazz@gmail.com                    **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#line 104
namespace {

bool validDynamicElement(const DRW_DynamicBlockObject& source) {
    return source.m_bodyFullyDecoded && source.m_evalExprParsed
        && source.m_elementParsed
        && ((source.m_major == 29u && source.m_minor == 2u)
            || (source.m_major == 33u && source.m_minor == 29u))
        && source.m_elementMajor == source.m_major
        && source.m_elementMinor == source.m_minor
        && source.m_nodeId <= static_cast<std::uint32_t>(
               std::numeric_limits<std::int32_t>::max())
        && source.m_valueCode == -9999 && !source.m_hasValueDouble
        && source.m_valueHandle == 0u
        && (source.m_parentId == DRW::NoHandle
            || source.m_parentId == std::numeric_limits<std::uint32_t>::max());
}

bool finiteDynamicPoint(const DRW_Coord& point) {
    return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z);
}

void appendDwgDynamicPoint(std::vector<DRW_Variant>& groups, int code,
                           const DRW_Coord& point) {
    groups.emplace_back(code, point.x);
    groups.emplace_back(code + 10, point.y);
    groups.emplace_back(code + 20, point.z);
}

void appendDwgDynamicExpression(std::vector<DRW_Variant>& groups,
                                const DRW_DynamicBlockObject& source) {
    appendDwgDynamicString(groups, 100, "AcDbEvalExpr");
    appendDwgDynamicInt(groups, 90,
                        static_cast<std::int32_t>(source.m_nodeId));
    appendDwgDynamicInt(groups, 98, 33);
    appendDwgDynamicInt(groups, 99, 29);
}

void appendDwgDynamicElement(std::vector<DRW_Variant>& groups,
                             const DRW_DynamicBlockObject& source) {
    appendDwgDynamicExpression(groups, source);
    appendDwgDynamicString(groups, 100, "AcDbBlockElement");
    appendDwgDynamicString(groups, 300, source.m_elementName);
    appendDwgDynamicInt(groups, 98, 33);
    appendDwgDynamicInt(groups, 99, 29);
    appendDwgDynamicInt(groups, 1071, source.m_eed1071);
}

void appendDwgDynamicParameter(std::vector<DRW_Variant>& groups,
                               const DRW_DynamicBlockObject& source) {
    appendDwgDynamicElement(groups, source);
    appendDwgDynamicString(groups, 100, "AcDbBlockParameter");
    appendDwgDynamicInt(groups, 280, source.m_showProperties ? 1 : 0);
    appendDwgDynamicInt(groups, 281, source.m_chainActions ? 1 : 0);
}

void appendDwgDynamicOnePoint(std::vector<DRW_Variant>& groups,
                              const DRW_DynamicBlockObject& source) {
    appendDwgDynamicParameter(groups, source);
    appendDwgDynamicString(groups, 100, "AcDbBlock1PtParameter");
    appendDwgDynamicPoint(groups, 1010, source.m_defPoint);
}

void appendDwgDynamicTwoPoint(std::vector<DRW_Variant>& groups,
                              const DRW_DynamicBlockObject& source) {
    appendDwgDynamicParameter(groups, source);
    appendDwgDynamicString(groups, 100, "AcDbBlock2PtParameter");
    appendDwgDynamicPoint(groups, 1010, source.m_firstPoint);
    appendDwgDynamicPoint(groups, 1011, source.m_secondPoint);
    appendDwgDynamicInt(groups, 170, 4);
    for (const std::int32_t state : source.m_propertyStates)
        appendDwgDynamicInt(groups, 91, state);
    for (std::size_t property = 0u;
         property < source.m_twoPointPropertyCodes.size(); ++property) {
        const auto& codes = source.m_twoPointPropertyCodes[property];
        const auto& names = source.m_twoPointPropertyNames[property];
        appendDwgDynamicInt(groups,
            171 + static_cast<int>(property),
            static_cast<std::int32_t>(codes.size()));
        for (std::size_t index = 0u; index < codes.size(); ++index) {
            appendDwgDynamicInt(groups,
                92 + static_cast<int>(property), codes[index]);
            appendDwgDynamicString(groups,
                301 + static_cast<int>(property), names[index]);
        }
    }
    appendDwgDynamicInt(groups, 177, source.m_parameterBaseLocation);
}

struct DynamicGroupBudget {
    std::size_t groupCount;
    std::size_t stringBytes;

    bool addGroups(std::size_t count) {
        if (groupCount > DRW::kMaxDxfRawRecordGroups
            || count > DRW::kMaxDxfRawRecordGroups - groupCount)
            return false;
        groupCount += count;
        return true;
    }

    bool addString(std::size_t bytes) {
        if (stringBytes > DRW::kMaxDxfBinaryPayloadBytes
            || bytes > DRW::kMaxDxfBinaryPayloadBytes - stringBytes)
            return false;
        stringBytes += bytes;
        return true;
    }

    bool addNames(const std::vector<UTF8STRING>& names) {
        for (const auto& name : names)
            if (!addString(name.size()))
                return false;
        return true;
    }
};

const char* checkDynamicTwoPointProperties(
        const DRW_DynamicBlockObject& source, DynamicGroupBudget& budget) {
    for (std::size_t property = 0u;
         property < source.m_twoPointPropertyCodes.size(); ++property) {
        const auto& codes = source.m_twoPointPropertyCodes[property];
        const auto& names = source.m_twoPointPropertyNames[property];
        if (codes.size() != names.size()
            || codes.size() > static_cast<std::size_t>(
                   std::numeric_limits<std::int16_t>::max())
            || !budget.addGroups(1u + codes.size() * 2u))
            return "two-point property-array shape or group budget";
        if (!budget.addNames(names))
            return "two-point property-name string budget";
    }
    return nullptr;
}

const char* checkDynamicParameterMetadata(
        const DRW_DynamicBlockObject& source, DynamicGroupBudget& budget) {
    if (budget.stringBytes > DRW::kMaxDxfBinaryPayloadBytes)
        return "element string budget";
    for (const auto& application : source.appData) {
        if (!budget.addGroups(application.size()))
            return "application-data group budget";
        for (const DRW_Variant& value : application) {
            if (value.type() == DRW_Variant::STRING
                && (value.c_str() == nullptr || !budget.addString(
                    std::strlen(value.c_str()))))
                return "application-data string budget";
        }
    }
    for (const DRW_Variant* value : source.extData) {
        if (value == nullptr)
            return "null extended-data value";
        const bool point = value->code() >= 1010 && value->code() <= 1013
            && value->type() == DRW_Variant::COORD;
        if (!budget.addGroups(point ? 3u : 1u))
            return "extended-data group budget";
        if (value->type() == DRW_Variant::STRING
            && (value->c_str() == nullptr
                || !budget.addString(std::strlen(value->c_str()))))
            return "extended-data string budget";
        if (value->type() == DRW_Variant::BINARY
            && (value->binary() == nullptr
                || value->binary()->size()
                    > DRW::kMaxDxfBinaryPayloadBytes))
            return "extended-data binary payload";
    }
    return checkDynamicTwoPointProperties(source, budget);
}

const char* checkDynamicTwoPointParameter(const DRW_DynamicBlockObject& source) {
    const bool flip = source.m_kind
        == DRW_DynamicBlockObject::Kind::FlipParameter;
    const bool linear = source.m_kind
        == DRW_DynamicBlockObject::Kind::LinearParameter;
    const bool horizontal = source.m_kind
        == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter;
    const bool vertical = source.m_kind
        == DRW_DynamicBlockObject::Kind::VerticalConstraintParameter;
    const bool constraint = horizontal || vertical;
    const char* recordName = flip ? "BLOCKFLIPPARAMETER"
        : linear ? "BLOCKLINEARPARAMETER"
        : horizontal ? "BLOCKHORIZONTALCONSTRAINTPARAMETER"
        : vertical ? "BLOCKVERTICALCONSTRAINTPARAMETER" : "";
    if (recordName[0] == '\0' || source.m_recordName != recordName
        || !validDynamicElement(source)
        || !finiteDynamicPoint(source.m_firstPoint)
        || !finiteDynamicPoint(source.m_secondPoint))
        return "common two-point parameter fields";

    DynamicGroupBudget budget{31u, source.m_elementName.size()};
    if (const char* reason = checkDynamicParameterMetadata(source, budget))
        return reason;
    if (flip) {
        if (!budget.addGroups(10u)
            || !budget.addString(source.m_flipCaption.size())
            || !budget.addString(source.m_flipDescription.size())
            || !budget.addString(source.m_flipBaseStateName.size())
            || !budget.addString(source.m_flipFlippedStateName.size())
            || !budget.addString(source.m_flipTooltip.size())
            || !finiteDynamicPoint(source.m_flipCaptionLocation))
            return "flip parameter tail fields";
    } else if (linear) {
        if (source.m_linearDeclaredValueCount != source.m_linearValues.size()
            || source.m_linearValues.size() > static_cast<std::size_t>(
                   std::numeric_limits<std::int16_t>::max())
            || !budget.addGroups(10u + source.m_linearValues.size())
            || !budget.addString(source.m_linearDistanceName.size())
            || !budget.addString(source.m_linearDistanceDescription.size())
            || !budget.addString(source.m_parameterValueDescription.size())
            || !std::isfinite(source.m_linearDistance)
            || !std::isfinite(source.m_linearValue141)
            || !std::isfinite(source.m_linearValue142)
            || !std::isfinite(source.m_linearValue143)
            || !std::all_of(source.m_linearValues.begin(),
                source.m_linearValues.end(),
                [](double value) { return std::isfinite(value); }))
            return "linear parameter tail fields";
    } else if (constraint) {
        // Keep the source identity in the projection. The staged-output
        // inspector resolves it through the transaction's source-to-emitted
        // binding when comparing the serialized 330 reference.
        if (source.m_constraintDependencyHandle == 0u
            || source.m_constraintDependencyHandle == DRW::NoHandle
            || source.m_constraintDeclaredValueCount
                != source.m_constraintValues.size()
            || source.m_constraintValues.size() > static_cast<std::size_t>(
                   std::numeric_limits<std::int16_t>::max())
            || !budget.addGroups(13u + source.m_constraintValues.size())
            || !budget.addString(source.m_constraintExpressionName.size())
            || !budget.addString(source.m_constraintExpressionDescription.size())
            || !budget.addString(source.m_parameterValueDescription.size())
            || !std::isfinite(source.m_constraintValue)
            || !std::isfinite(source.m_constraintMinimum)
            || !std::isfinite(source.m_constraintMaximum)
            || !std::isfinite(source.m_constraintIncrement)
            || !std::all_of(source.m_constraintValues.begin(),
                source.m_constraintValues.end(),
                [](double value) { return std::isfinite(value); }))
            return "constraint parameter tail fields";
    }
    return nullptr;
}

bool makeDwgDynamicTwoPointParameterGroups(
        const DRW_DynamicBlockObject& source, dxfRW& writer,
        std::vector<DRW_Variant>& groups, std::string* failure = nullptr) {
    const auto reject = [failure](const char* reason) {
        if (failure != nullptr)
            *failure = reason;
        return false;
    };
    if (const char* reason = checkDynamicTwoPointParameter(source))
        return reject(reason);
    if (source.parentHandle == 0u
        || !appendDwgDynamicObjectHeader(
            groups, source, source.parentHandle, writer, false, true, true))
        return reject("table-entry header, owner, or application-data profile");
    appendDwgDynamicTwoPoint(groups, source);
    if (source.m_kind == DRW_DynamicBlockObject::Kind::FlipParameter) {
        appendDwgDynamicString(groups, 100, "AcDbBlockFlipParameter");
        appendDwgDynamicString(groups, 305, source.m_flipCaption);
        appendDwgDynamicString(groups, 306, source.m_flipDescription);
        appendDwgDynamicString(groups, 307, source.m_flipBaseStateName);
        appendDwgDynamicString(groups, 308, source.m_flipFlippedStateName);
        appendDwgDynamicPoint(groups, 1012, source.m_flipCaptionLocation);
        appendDwgDynamicInt(groups, 96, source.m_flipValue96);
        appendDwgDynamicString(groups, 309, source.m_flipTooltip);
    } else if (source.m_kind == DRW_DynamicBlockObject::Kind::LinearParameter) {
        appendDwgDynamicString(groups, 100, "AcDbBlockLinearParameter");
        appendDwgDynamicString(groups, 305, source.m_linearDistanceName);
        appendDwgDynamicString(
            groups, 306, source.m_linearDistanceDescription);
        groups.emplace_back(140, source.m_linearDistance);
        appendDwgDynamicString(
            groups, 307, source.m_parameterValueDescription);
        appendDwgDynamicInt(groups, 96, source.m_linearValue96);
        groups.emplace_back(141, source.m_linearValue141);
        groups.emplace_back(142, source.m_linearValue142);
        groups.emplace_back(143, source.m_linearValue143);
        appendDwgDynamicInt(groups, 175,
            static_cast<std::int32_t>(source.m_linearDeclaredValueCount));
        for (const double value : source.m_linearValues)
            groups.emplace_back(144, value);
    } else {
        appendDwgDynamicString(
            groups, 100, "AcDbBlockConstraintParameter");
        appendDwgDynamicHandle(
            groups, 330, source.m_constraintDependencyHandle, writer);
        appendDwgDynamicString(
            groups, 100, "AcDbBlockLinearConstraintParameter");
        appendDwgDynamicString(
            groups, 305, source.m_constraintExpressionName);
        appendDwgDynamicString(
            groups, 306, source.m_constraintExpressionDescription);
        groups.emplace_back(140, source.m_constraintValue);
        appendDwgDynamicString(
            groups, 307, source.m_parameterValueDescription);
        appendDwgDynamicInt(groups, 96, source.m_constraintValueSetFlags);
        groups.emplace_back(128, source.m_constraintMinimum);
        groups.emplace_back(129, source.m_constraintMaximum);
        groups.emplace_back(130, source.m_constraintIncrement);
        appendDwgDynamicInt(groups, 175,
            static_cast<std::int32_t>(source.m_constraintDeclaredValueCount));
        for (const double value : source.m_constraintValues)
            groups.emplace_back(131, value);
        appendDwgDynamicString(groups, 100,
            source.m_kind == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
                ? "AcDbBlockHorizontalConstraintParameter"
                : "AcDbBlockVerticalConstraintParameter");
    }
    return appendDwgDynamicObjectXdata(groups, source, writer)
        ? true : reject("extended-data serialization profile");
}

bool makeDwgDynamicGripGroups(const DRW_DynamicBlockObject& source,
        std::vector<DRW_Variant>& groups, std::string* failure) {
    const bool alignmentGrip =
        source.m_recordName == "BLOCKALIGNMENTGRIP";
    const bool flipGrip = source.m_recordName == "BLOCKFLIPGRIP";
    const bool linearGrip = source.m_recordName == "BLOCKLINEARGRIP";
    const bool visibilityGrip = source.m_recordName == "BLOCKVISIBILITYGRIP";
    const bool valid = validDynamicElement(source)
        && !source.m_elementName.empty() && finiteDynamicPoint(source.m_gripLocation);
    if (visibilityGrip) {
        constexpr std::size_t profileGroups = 18u;
        if (!valid || source.m_major != 29u || source.m_valueDouble != 0.0
            || source.m_elementName.size() > DRW::kMaxDxfBinaryPayloadBytes
            || source.m_gripCombinedState != 0
            || source.m_gripHasOrientation
            || source.m_gripOrientation.x != 0.0
            || source.m_gripOrientation.y != 0.0
            || source.m_gripOrientation.z != 0.0
            || !source.reactorHandles.empty()
            || groups.size() > DRW::kMaxDxfRawRecordGroups
            || profileGroups
                > DRW::kMaxDxfRawRecordGroups - groups.size()) {
            if (failure != nullptr)
                *failure = "visibility-grip source field profile";
            return false;
        }
    } else if (!valid || !(alignmentGrip || flipGrip || linearGrip)
               || !source.m_gripHasOrientation
               || !finiteDynamicPoint(source.m_gripOrientation)
               || (!flipGrip && source.m_gripCombinedState != 0)) {
        return false;
    }
    appendDwgDynamicElement(groups, source);
    appendDwgDynamicString(groups, 100, "AcDbBlockGrip");
    appendDwgDynamicInt(groups, 91, source.m_gripValue91);
    appendDwgDynamicInt(groups, 92, source.m_gripValue92);
    appendDwgDynamicPoint(groups, 1010, source.m_gripLocation);
    appendDwgDynamicInt(groups, 280,
                        source.m_gripValue280 ? 1 : 0);
    appendDwgDynamicInt(groups, 93, source.m_gripValue93);
    if (visibilityGrip) {
        appendDwgDynamicString(groups, 100, "AcDbBlockVisibilityGrip");
        return true;
    }
    appendDwgDynamicString(groups, 100,
        alignmentGrip ? "AcDbBlockAlignmentGrip"
            : flipGrip ? "AcDbBlockFlipGrip"
                       : "AcDbBlockLinearGrip");
    groups.emplace_back(140, source.m_gripOrientation.x);
    groups.emplace_back(141, source.m_gripOrientation.y);
    groups.emplace_back(142, source.m_gripOrientation.z);
    if (flipGrip)
        appendDwgDynamicInt(groups, 93, source.m_gripCombinedState);
    return true;
}

bool dynamicCountMatches(std::int32_t count, std::size_t size) {
    return count >= 0 && count <= std::numeric_limits<std::int16_t>::max()
        && size == static_cast<std::size_t>(count);
}

bool checkDynamicAction(const DRW_DynamicBlockObject& source,
                        DynamicGroupBudget& budget) {
    if (!validDynamicElement(source)
        || !dynamicCountMatches(source.m_actionCount, source.m_actionIndexes.size())
        || !dynamicCountMatches(source.m_dependencyCount, source.m_dependencyHandles.size())
        || !finiteDynamicPoint(source.m_displayLocation)
        || (source.m_kind != DRW_DynamicBlockObject::Kind::FlipAction
            && !source.reactorHandles.empty())
        || !budget.addGroups(source.m_actionIndexes.size())
        || !budget.addGroups(source.m_dependencyHandles.size())
        || !budget.addString(source.m_elementName.size()))
        return false;
    for (const std::uint32_t handle : source.m_dependencyHandles)
        if (handle == 0u || handle == DRW::NoHandle)
            return false;
    return true;
}

void appendDwgDynamicAction(const DRW_DynamicBlockObject& source,
                            dxfRW& writer, std::vector<DRW_Variant>& groups) {
    appendDwgDynamicElement(groups, source);
    appendDwgDynamicString(groups, 100, "AcDbBlockAction");
    appendDwgDynamicInt(groups, 70, source.m_actionCount);
    for (const std::int32_t actionIndex : source.m_actionIndexes)
        appendDwgDynamicInt(groups, 91, actionIndex);
    appendDwgDynamicInt(groups, 71, source.m_dependencyCount);
    for (const std::uint32_t handle : source.m_dependencyHandles)
        appendDwgDynamicHandle(groups, 330, handle, writer);
    appendDwgDynamicPoint(groups, 1010, source.m_displayLocation);
}

bool checkDynamicStretch(const DRW_DynamicBlockObject& source,
                         DynamicGroupBudget& budget) {
    if (!dynamicCountMatches(source.m_stretchPointCount, source.m_stretchPoints.size())
        || !budget.addGroups(source.m_stretchPoints.size() * 2u))
        return false;
    const auto referencesFit = [&budget](std::int32_t count, std::size_t size,
                                         const auto& counts, const auto& indexes) {
        if (!dynamicCountMatches(count, size) || counts.size() != size
            || indexes.size() != size)
            return false;
        for (std::size_t i = 0u; i < size; ++i) {
            if (!dynamicCountMatches(counts[i], indexes[i].size())
                || !budget.addGroups(2u + indexes[i].size()))
                return false;
        }
        return true;
    };
    if (!referencesFit(source.m_handleReferenceCount, source.m_handleReferenceHandles.size(),
                       source.m_handleReferenceIndexCounts, source.m_handleReferenceIndexes)
        || !referencesFit(source.m_codeReferenceCount, source.m_codeReferenceCodes.size(),
                          source.m_codeReferenceIndexCounts, source.m_codeReferenceIndexes))
        return false;
    for (const std::uint32_t handle : source.m_handleReferenceHandles)
        if (handle == 0u || handle == DRW::NoHandle)
            return false;
    for (const DRW_Coord& point : source.m_stretchPoints)
        if (!std::isfinite(point.x) || !std::isfinite(point.y) || point.z != 0.0)
            return false;
    return true;
}

bool makeDwgDynamicMoveOrStretchGroups(const DRW_DynamicBlockObject& source,
        dxfRW& writer, std::vector<DRW_Variant>& groups) {
    const bool stretch = source.m_kind == DRW_DynamicBlockObject::Kind::StretchAction;
    DynamicGroupBudget budget{stretch ? 28u : 25u, 0u};
    if (source.m_recordName != (stretch ? "BLOCKSTRETCHACTION" : "BLOCKMOVEACTION")
        || !checkDynamicAction(source, budget)
        || source.m_connectionCodes.size() != 2u || source.m_connectionNames.size() != 2u
        || !budget.addNames(source.m_connectionNames)
        || !std::isfinite(source.m_actionOffsetX)
        || !std::isfinite(source.m_actionOffsetY) || source.m_angleOffset != 0.0
        || (stretch ? !checkDynamicStretch(source, budget)
                    : groups.size() > DRW::kMaxDxfRawRecordGroups - 25u))
        return false;
    appendDwgDynamicAction(source, writer, groups);
    appendDwgDynamicString(groups, 100,
        stretch ? "AcDbBlockStretchAction" : "AcDbBlockMoveAction");
    appendDwgDynamicInt(groups, 92, source.m_connectionCodes[0]);
    appendDwgDynamicString(groups, 301, source.m_connectionNames[0]);
    appendDwgDynamicInt(groups, 93, source.m_connectionCodes[1]);
    appendDwgDynamicString(groups, 302, source.m_connectionNames[1]);
    if (stretch) {
        appendDwgDynamicInt(groups, 72, source.m_stretchPointCount);
        for (const DRW_Coord& point : source.m_stretchPoints) {
            groups.emplace_back(1011, point.x);
            groups.emplace_back(1021, point.y);
        }
        appendDwgDynamicInt(groups, 73, source.m_handleReferenceCount);
        for (std::size_t index = 0u;
             index < source.m_handleReferenceHandles.size(); ++index) {
            appendDwgDynamicHandle(
                groups, 331, source.m_handleReferenceHandles[index], writer);
            appendDwgDynamicInt(
                groups, 74, source.m_handleReferenceIndexCounts[index]);
            for (const std::int32_t value :
                 source.m_handleReferenceIndexes[index])
                appendDwgDynamicInt(groups, 94, value);
        }
        appendDwgDynamicInt(groups, 75, source.m_codeReferenceCount);
        for (std::size_t index = 0u;
             index < source.m_codeReferenceCodes.size(); ++index) {
            appendDwgDynamicInt(
                groups, 95, source.m_codeReferenceCodes[index]);
            appendDwgDynamicInt(
                groups, 76, source.m_codeReferenceIndexCounts[index]);
            for (const std::int32_t value :
                 source.m_codeReferenceIndexes[index])
                appendDwgDynamicInt(groups, 94, value);
        }
    }
    groups.emplace_back(140, source.m_actionOffsetX);
    groups.emplace_back(141, source.m_actionOffsetY);
    appendDwgDynamicInt(groups, 280, 1);
    return true;
}

bool makeDwgDynamicScaleGroups(const DRW_DynamicBlockObject& source,
        dxfRW& writer, std::vector<DRW_Variant>& groups) {
    DynamicGroupBudget budget{36u, 0u};
    if (source.m_recordName != "BLOCKSCALEACTION"
        || !checkDynamicAction(source, budget)
        || source.m_baseConnectionCodes.size() != 2u
        || source.m_baseConnectionNames.size() != 2u
        || source.m_scaleConnectionCodes.size() != 3u
        || source.m_scaleConnectionNames.size() != 3u
        || !budget.addNames(source.m_baseConnectionNames)
        || !budget.addNames(source.m_scaleConnectionNames)
        || !finiteDynamicPoint(source.m_scaleOffset)
        || !finiteDynamicPoint(source.m_scaleBasePoint)
        || source.m_angleOffset != 0.0
        || groups.size() > DRW::kMaxDxfRawRecordGroups - 36u)
        return false;
    appendDwgDynamicAction(source, writer, groups);
    appendDwgDynamicString(groups, 100, "AcDbBlockActionWithBasePt");
    appendDwgDynamicInt(groups, 92, source.m_baseConnectionCodes[0]);
    appendDwgDynamicInt(groups, 93, source.m_baseConnectionCodes[1]);
    appendDwgDynamicString(groups, 301, source.m_baseConnectionNames[0]);
    appendDwgDynamicString(groups, 302, source.m_baseConnectionNames[1]);
    appendDwgDynamicPoint(groups, 1011, source.m_scaleOffset);
    appendDwgDynamicInt(groups, 280,
                        source.m_scaleDependent ? 1 : 0);
    appendDwgDynamicPoint(groups, 1012, source.m_scaleBasePoint);
    appendDwgDynamicString(groups, 100, "AcDbBlockScaleAction");
    appendDwgDynamicInt(groups, 94, source.m_scaleConnectionCodes[0]);
    appendDwgDynamicInt(groups, 95, source.m_scaleConnectionCodes[1]);
    appendDwgDynamicInt(groups, 96, source.m_scaleConnectionCodes[2]);
    appendDwgDynamicString(groups, 303, source.m_scaleConnectionNames[0]);
    appendDwgDynamicString(groups, 304, source.m_scaleConnectionNames[1]);
    appendDwgDynamicString(groups, 305, source.m_scaleConnectionNames[2]);
    return true;
}

bool makeDwgDynamicFlipActionGroups(const DRW_DynamicBlockObject& source,
        dxfRW& writer, std::vector<DRW_Variant>& groups) {
    DynamicGroupBudget budget{26u, 0u};
    if (!checkDynamicAction(source, budget)
        || source.m_connectionCodes.size() != 4u || source.m_connectionNames.size() != 4u
        || !budget.addNames(source.m_connectionNames))
        return false;
    appendDwgDynamicAction(source, writer, groups);
    appendDwgDynamicString(groups, 100, "AcDbBlockFlipAction");
    for (std::size_t index = 0u;
         index < source.m_connectionCodes.size(); ++index) {
        appendDwgDynamicInt(groups,
            92 + static_cast<int>(index), source.m_connectionCodes[index]);
    }
    for (std::size_t index = 0u;
         index < source.m_connectionNames.size(); ++index) {
        appendDwgDynamicString(groups,
            301 + static_cast<int>(index), source.m_connectionNames[index]);
    }
    return true;
}

bool makeDwgDynamicVisibilityGroups(const DRW_DynamicBlockObject& source,
        dxfRW& writer, std::vector<DRW_Variant>& groups) {
    appendDwgDynamicOnePoint(groups, source);
    appendDwgDynamicInt(groups, 93, source.m_propertyInfoCount);
    appendDwgDynamicInt(groups, 170, source.m_propertyInfo1Count);
    appendDwgDynamicInt(groups, 171, source.m_propertyInfo2Count);
    appendDwgDynamicString(
        groups, 100, "AcDbBlockVisibilityParameter");
    appendDwgDynamicInt(groups, 281, source.m_isInitialized ? 1 : 0);
    appendDwgDynamicString(groups, 301, source.m_visibilityName);
    appendDwgDynamicString(groups, 302, source.m_visibilityDescription);
    appendDwgDynamicInt(groups, 91, source.m_unknownBool ? 1 : 0);
    appendDwgDynamicInt(groups, 93, source.m_blockCount);
    for (const std::uint32_t handle : source.m_blockHandles)
        appendDwgDynamicHandle(groups, 331, handle, writer);
    appendDwgDynamicInt(groups, 92, source.m_stateCount);
    for (std::size_t state = 0u;
         state < source.m_stateNames.size(); ++state) {
        const auto& handles = source.m_stateBlockHandles[state];
        appendDwgDynamicString(groups, 303, source.m_stateNames[state]);
        appendDwgDynamicInt(groups, 94,
                            static_cast<std::int32_t>(handles.size()));
        for (const std::uint32_t handle : handles)
            appendDwgDynamicHandle(groups, 332, handle, writer);
        appendDwgDynamicInt(groups, 95, static_cast<std::int32_t>(
            source.m_stateParameterHandles[state].size()));
        for (const std::uint32_t handle :
             source.m_stateParameterHandles[state])
            appendDwgDynamicHandle(groups, 333, handle, writer);
    }
    return true;
}

bool makeDwgDynamicOutputGroups(
        const DRW_EvaluationGraph& source, dxfRW& writer,
        std::vector<DRW_Variant>& groups) {
    groups.clear();
    groups.reserve(2u + source.m_nodes.size() * 8u
                   + source.m_edges.size() * 10u + 8u);
    // writeEvaluationGraph writes its owner handle before reserved app-data.
    if (source.parentHandle == 0u
        || !appendDwgDynamicObjectHeader(
            groups, source, source.parentHandle, writer, true))
        return false;
    appendDwgDynamicString(groups, 100, "AcDbEvalGraph");
    appendDwgDynamicInt(groups, 96, source.m_value96);
    appendDwgDynamicInt(groups, 97, source.m_value97);
    for (const DRW_EvaluationGraphNode& node : source.m_nodes) {
        if (node.m_expressionHandle == 0u
            || node.m_expressionHandle == DRW::NoHandle)
            return false;
        appendDwgDynamicInt(groups, 91, node.m_index);
        appendDwgDynamicInt(groups, 93, node.m_flags);
        appendDwgDynamicInt(groups, 95, node.m_nextNodeIndex);
        appendDwgDynamicHandle(groups, 360, node.m_expressionHandle, writer);
        appendDwgDynamicInt(groups, 92, node.m_data1);
        appendDwgDynamicInt(groups, 92, node.m_data2);
        appendDwgDynamicInt(groups, 92, node.m_data3);
        appendDwgDynamicInt(groups, 92, node.m_data4);
    }
    for (const DRW_EvaluationGraphEdge& edge : source.m_edges) {
        appendDwgDynamicInt(groups, 92, edge.m_value92);
        appendDwgDynamicInt(groups, 93, edge.m_value93);
        appendDwgDynamicInt(groups, 94, edge.m_value94);
        appendDwgDynamicInt(groups, 91, edge.m_value91a);
        appendDwgDynamicInt(groups, 91, edge.m_value91b);
        appendDwgDynamicInt(groups, 92, edge.m_value92a);
        appendDwgDynamicInt(groups, 92, edge.m_value92b);
        appendDwgDynamicInt(groups, 92, edge.m_value92c);
        appendDwgDynamicInt(groups, 92, edge.m_value92d);
        appendDwgDynamicInt(groups, 92, edge.m_value92e);
    }
    return true;
}

bool makeDwgDynamicOutputGroups(
        const DRW_DynamicBlockObject& source, dxfRW& writer,
        std::vector<DRW_Variant>& groups,
        std::string* failure = nullptr) {
    groups.clear();
    groups.reserve(400u);
    using Kind = DRW_DynamicBlockObject::Kind;
    const bool twoPointParameter =
        source.m_kind == Kind::FlipParameter || source.m_kind == Kind::LinearParameter
        || source.m_kind == Kind::HorizontalConstraintParameter
        || source.m_kind == Kind::VerticalConstraintParameter;
    if (source.parentHandle == 0u
        || (!twoPointParameter
            && !appendDwgDynamicObjectHeader(
                groups, source, source.parentHandle, writer, false,
                false, false))) {
        if (failure != nullptr)
            *failure = "table-entry header or supported metadata";
        return false;
    }
    if (twoPointParameter)
        return makeDwgDynamicTwoPointParameterGroups(source, writer, groups, failure);
    switch (source.m_kind) {
    case Kind::EvalExprOnly: {
        const bool evalExprVersion =
            (source.m_major == 29u && source.m_minor == 2u)
            || (source.m_major == 33u && source.m_minor == 29u);
        if (source.m_recordName != "ACDB_DYNAMICBLOCKPROXYNODE"
            || !source.m_bodyFullyDecoded || !source.m_evalExprParsed
            || !evalExprVersion
            || source.m_nodeId > static_cast<std::uint32_t>(
                   std::numeric_limits<std::int32_t>::max())
            || source.m_parentId != std::numeric_limits<std::uint32_t>::max()
            || source.m_valueCode != -9999 || source.m_hasValueDouble
            || source.m_valueHandle != 0u || source.m_elementParsed
            || !source.m_elementName.empty() || source.m_elementMajor != 0u
            || source.m_elementMinor != 0u || source.m_eed1071 != 0
            || !source.reactorHandles.empty())
            return false;
        appendDwgDynamicExpression(groups, source);
        return true;
    }
    case Kind::ParameterDependencyBody:
        if (source.m_recordName != "BLOCKPARAMDEPENDENCYBODY"
            || !source.m_bodyFullyDecoded || source.m_evalExprParsed
            || source.m_elementParsed || source.m_adbVersion != 1
            || source.m_dimensionBaseVersion != 1
            || source.m_classVersion != 0
            || source.m_dependencyName.empty()
            || source.m_dependencyName.size()
                > DRW::kMaxDxfBinaryPayloadBytes
            || groups.size() > DRW::kMaxDxfRawRecordGroups - 7u)
            return false;
        appendDwgDynamicString(groups, 100, "AcDbAssocDependencyBody");
        appendDwgDynamicInt(groups, 90, source.m_adbVersion);
        appendDwgDynamicString(
            groups, 100, "AcDbImpAssocDimDependencyBodyBase");
        appendDwgDynamicInt(groups, 90, source.m_dimensionBaseVersion);
        appendDwgDynamicString(groups, 1, source.m_dependencyName);
        appendDwgDynamicString(
            groups, 100, "AcDbBlockParameterDependencyBody");
        appendDwgDynamicInt(groups, 90, source.m_classVersion);
        return true;
    case Kind::PurgePreventer:
        appendDwgDynamicString(
            groups, 100, "AcDbDynamicBlockPurgePreventer");
        appendDwgDynamicInt(groups, 70, source.m_purgeFlag);
        return true;
    case Kind::GripLocationComponent: {
        const bool noValue = source.m_valueCode == -9999
            && !source.m_hasValueDouble && source.m_valueDouble == 0.0;
        const bool doubleValue = source.m_valueCode == 40
            && source.m_hasValueDouble
            && std::isfinite(source.m_valueDouble);
        const std::size_t profileGroups = doubleValue ? 10u : 7u;
        if (source.m_recordName != "BLOCKGRIPLOCATIONCOMPONENT"
            || !source.m_bodyFullyDecoded || !source.m_evalExprParsed
            || source.m_major != 29u || source.m_minor != 2u
            || source.m_nodeId > static_cast<std::uint32_t>(
                   std::numeric_limits<std::int32_t>::max())
            || (!noValue && !doubleValue)
            || source.m_valueHandle != 0u
            || (source.m_parentId != 0u
                && source.m_parentId
                    != std::numeric_limits<std::uint32_t>::max())
            || source.m_gripExpr.empty()
            || source.m_gripExpr.size()
                > DRW::kMaxDxfBinaryPayloadBytes
            || !source.reactorHandles.empty()
            || groups.size() > DRW::kMaxDxfRawRecordGroups
            || profileGroups
                > DRW::kMaxDxfRawRecordGroups - groups.size()) {
            if (failure != nullptr)
                *failure = "GripLocation component source field profile";
            return false;
        }
        appendDwgDynamicExpression(groups, source);
        if (doubleValue) {
            appendDwgDynamicString(groups, 1, "");
            appendDwgDynamicInt(groups, 70, source.m_valueCode);
            groups.emplace_back(40, source.m_valueDouble);
        }
        appendDwgDynamicString(groups, 100, "AcDbBlockGripExpr");
        appendDwgDynamicInt(groups, 91, source.m_gripType);
        appendDwgDynamicString(groups, 300, source.m_gripExpr);
        return true;
    }
    case Kind::Grip:
        return makeDwgDynamicGripGroups(source, groups, failure);
    case Kind::BasePointParameter:
        appendDwgDynamicOnePoint(groups, source);
        appendDwgDynamicInt(groups, 93, source.m_parameterValue93);
        appendDwgDynamicInt(groups, 170, source.m_parameterValue170);
        appendDwgDynamicInt(groups, 171, source.m_parameterValue171);
        appendDwgDynamicString(
            groups, 100, "AcDbBlockBasepointParameter");
        appendDwgDynamicPoint(groups, 1011, source.m_point);
        appendDwgDynamicPoint(groups, 1012, source.m_basePoint);
        return true;
    case Kind::AlignmentParameter: {
        // The 33 fixed alignment groups already include four property counts.
        DynamicGroupBudget budget{33u - source.m_twoPointPropertyCodes.size(),
                                  source.m_elementName.size()};
        if (!validDynamicElement(source)
            || !finiteDynamicPoint(source.m_firstPoint)
            || !finiteDynamicPoint(source.m_secondPoint)
            || budget.stringBytes > DRW::kMaxDxfBinaryPayloadBytes
            || checkDynamicTwoPointProperties(source, budget))
            return false;
        appendDwgDynamicTwoPoint(groups, source);
        appendDwgDynamicString(
            groups, 100, "AcDbBlockAlignmentParameter");
        appendDwgDynamicInt(
            groups, 280, source.m_alignPerpendicular ? 1 : 0);
        return true;
    }
    case Kind::FlipAction:
        return makeDwgDynamicFlipActionGroups(source, writer, groups);
    case Kind::MoveAction:
    case Kind::StretchAction:
        return makeDwgDynamicMoveOrStretchGroups(source, writer, groups);
    case Kind::ScaleAction:
        return makeDwgDynamicScaleGroups(source, writer, groups);
    case Kind::VisibilityParameter:
        return makeDwgDynamicVisibilityGroups(source, writer, groups);
    default:
        return false;
    }
}

bool sameOpaqueDwgSourceFrame(const DRW_UnsupportedObject& a,
                               const DRW_UnsupportedObject& b) noexcept {
    return a.m_objectType == b.m_objectType && a.m_handle == b.m_handle
        && a.m_parentHandle == b.m_parentHandle
        && a.m_commonHandleDataValidated == b.m_commonHandleDataValidated
        && a.m_commonLinkEvidence == b.m_commonLinkEvidence
        && a.m_reactorHandles == b.m_reactorHandles
        && a.m_xDictHandle == b.m_xDictHandle
        && a.m_numReactors == b.m_numReactors
        && a.m_xDictFlag == b.m_xDictFlag
        && a.m_blockOwnerHandle == b.m_blockOwnerHandle
        && a.m_bodyBitSize == b.m_bodyBitSize
        && a.m_objectOffset == b.m_objectOffset
        && a.m_objectSize == b.m_objectSize
        && a.m_isEntity == b.m_isEntity
        && a.m_isCustomClass == b.m_isCustomClass
        && a.m_recordName == b.m_recordName
        && a.m_className == b.m_className
        && a.m_rawBytes == b.m_rawBytes
        && a.m_typedPayloadValidated == b.m_typedPayloadValidated
        && a.m_version == b.m_version
        && a.m_hasDataStorage == b.m_hasDataStorage
        && a.m_hasClassDefinition == b.m_hasClassDefinition
        && a.m_classProxyFlag == b.m_classProxyFlag
        && a.m_classAppName == b.m_classAppName
        && a.m_classWasProxy == b.m_classWasProxy
        && a.m_classEntityFlagRaw == b.m_classEntityFlagRaw
        && a.m_classDwgVersion == b.m_classDwgVersion
        && a.m_classMaintenanceVersion == b.m_classMaintenanceVersion
        && a.m_classUnknown1 == b.m_classUnknown1
        && a.m_classUnknown2 == b.m_classUnknown2;
}

bool dxfDynamicReplayModelEqual(const DRW_DynamicBlockObject& left,
                                const DRW_DynamicBlockObject& right) noexcept {
    return standardDwgCommonEqual(left, right, DRW::AC1024)
        && left.m_recordName == right.m_recordName
        && left.m_kind == right.m_kind
        && left.m_evalExprParsed == right.m_evalExprParsed
        && left.m_parentId == right.m_parentId
        && left.m_major == right.m_major
        && left.m_minor == right.m_minor
        && left.m_valueCode == right.m_valueCode
        && retainedDoubleEqual(left.m_valueDouble, right.m_valueDouble)
        && left.m_hasValueDouble == right.m_hasValueDouble
        && left.m_valueHandle == right.m_valueHandle
        && left.m_nodeId == right.m_nodeId
        && left.m_purgeFlag == right.m_purgeFlag
        && left.m_purgeBlockHandle == right.m_purgeBlockHandle
        && left.m_bodyFullyDecoded == right.m_bodyFullyDecoded;
}

} // namespace

bool dx_iface::prepareDxfDynamicBlockReplaySources(
        DRW::Version version, bool debug) noexcept {
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "DXF dynamic-block replay preparation rejected: "
                      << reason << '\n';
        return false;
    };
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DXF
        || cData->dynamicBlockObjects.empty()) {
        m_dxfDynamicBlockReplaySources.clear();
        m_dxfDynamicReplayOwner = nullptr;
        m_dxfDynamicReplayGeneration = 0u;
        m_dxfDynamicReplayVersion = DRW::UNKNOWNV;
        m_dxfDynamicReplayPrepared = false;
        m_dxfDynamicReplayInspected = false;
        return true;
    }
    if (m_dxfDynamicReplayPrepared
        && m_dxfDynamicReplayOwner == cData
        && m_dxfDynamicReplayGeneration == cData->importGeneration
        && m_dxfDynamicReplayVersion == version
        && hasUnchangedDxfDynamicBlockReplaySources())
        return true;

    m_dxfDynamicBlockReplaySources.clear();
    m_dxfDynamicReplayOwner = nullptr;
    m_dxfDynamicReplayGeneration = 0u;
    m_dxfDynamicReplayVersion = DRW::UNKNOWNV;
    m_dxfDynamicReplayPrepared = false;
    m_dxfDynamicReplayInspected = false;
    if (version != cData->sourceVersion)
        return reject("target version differs from imported DXF version");
    if (!hasCompleteDxfDynamicBlockCarrierPairs(*cData)) {
        if (debug)
            std::cerr << "  dynamic carriers typed="
                      << cData->dynamicBlockObjects.size()
                      << " raw=" << cData->rawDynamicBlockObjects.size()
                      << " typed-failed="
                      << (cData->dynamicBlockCaptureFailed ? 1 : 0)
                      << " raw-failed="
                      << (cData->rawDynamicBlockCaptureFailed ? 1 : 0)
                      << " version="
                      << static_cast<int>(cData->sourceVersion) << '\n';
        return reject("dynamic typed/raw carrier identity");
    }
    if (!hasClosedDynamicBlockOutputProfile(*cData, debug)) {
        if (debug) {
            std::size_t incompleteTypedBodies = 0u;
            for (const DRW_DynamicBlockObject& object :
                 cData->dynamicBlockObjects) {
                if (object.m_bodyFullyDecoded)
                    continue;
                ++incompleteTypedBodies;
                std::cerr << "  incomplete typed dynamic body handle="
                          << object.handle << " name=" << object.m_recordName
                          << " kind=" << static_cast<int>(object.m_kind)
                          << '\n';
            }
            std::cerr << "  dynamic output profile details: graph-set="
                      << (hasCompleteAc1024DynamicBlockGraphSet(
                              *cData, true)
                            ? 1 : 0)
                      << " title-block="
                      << (hasCompleteAc1024TitleBlockVisibilityProfile(
                              *cData) ? 1 : 0)
                      << " incomplete-typed-bodies=" << incompleteTypedBodies
                      << " dictionaries=" << cData->dictionaries.size()
                      << " graphs=" << cData->evaluationGraphs.size()
                      << " associative="
                      << cData->associativeObjects.size() << '\n';
        }
        return reject("closed dynamic-block output profile");
    }
    try {
        std::size_t retainedBytes = 0u;
        std::unordered_map<std::uint32_t,
            const DRW_DynamicBlockObject*> typedByHandle;
        typedByHandle.reserve(cData->dynamicBlockObjects.size());
        for (const DRW_DynamicBlockObject& model :
             cData->dynamicBlockObjects)
            if (!typedByHandle.emplace(model.handle, &model).second)
                return reject("duplicate typed dynamic-block handle");
        std::unordered_set<std::uint32_t> blockRepresentationHandles;
        blockRepresentationHandles.reserve(
            cData->blockRepresentationData.size());
        for (const DRW_BlockRepresentationData& object :
             cData->blockRepresentationData)
            if (!blockRepresentationHandles.insert(object.handle).second)
                return reject("duplicate typed block-representation handle");
        m_dxfDynamicBlockReplaySources.reserve(
            cData->rawDynamicBlockObjects.size());
        for (const DRW_RawDxfObject& raw :
             cData->rawDynamicBlockObjects) {
            const auto typed = typedByHandle.find(raw.handle);
            const bool hasTypedModel = typed != typedByHandle.end();
            const bool hasBlockRepresentationModel =
                blockRepresentationHandles.count(raw.handle) != 0u;
            if (hasTypedModel && hasBlockRepresentationModel)
                return reject("ambiguous typed dynamic/block-representation identity");
            std::size_t typedBytes = 0u;
            std::size_t rawBytes = 0u;
            if ((hasTypedModel
                    && !estimateDynamicBlockTypedBytes(
                        *typed->second, typedBytes))
                || !estimateRawDxfObjectListNodeBytes(raw, rawBytes)
                || typedBytes > kMaxAdapterDynamicBlockRetainedBytes
                    - retainedBytes
                || rawBytes > kMaxAdapterDynamicBlockRetainedBytes
                    - retainedBytes - typedBytes)
                return reject("bounded dynamic typed/raw source snapshot");
            retainedBytes += typedBytes + rawBytes;
            m_dxfDynamicBlockReplaySources.push_back(
                DxfDynamicBlockReplaySource{
                    hasTypedModel,
                    hasBlockRepresentationModel,
                    hasTypedModel ? *typed->second
                                  : DRW_DynamicBlockObject{},
                    raw});
            if (debug && !hasTypedModel
                && !hasBlockRepresentationModel) {
                std::cerr << "  raw-only dynamic carrier handle="
                          << raw.handle << " name=" << raw.name
                          << " translated-codes=";
                bool first = true;
                for (const DRW_Variant& group : raw.groups) {
                    if (!isDxfTranslatedHandleCode(group.code()))
                        continue;
                    std::cerr << (first ? "" : ",") << group.code();
                    first = false;
                }
                std::cerr << '\n';
            }
        }
        if (typedByHandle.size() != cData->dynamicBlockObjects.size())
            return reject("typed dynamic-block handle inventory");
        m_dxfDynamicReplayOwner = cData;
        m_dxfDynamicReplayGeneration = cData->importGeneration;
        m_dxfDynamicReplayVersion = version;
        m_dxfDynamicReplayPrepared = true;
        return true;
    } catch (...) {
        m_dxfDynamicBlockReplaySources.clear();
        m_dxfDynamicReplayOwner = nullptr;
        m_dxfDynamicReplayGeneration = 0u;
        m_dxfDynamicReplayVersion = DRW::UNKNOWNV;
        m_dxfDynamicReplayPrepared = false;
        return reject("bounded source snapshot allocation");
    }
}
