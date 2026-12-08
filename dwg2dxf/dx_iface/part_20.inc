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

#include <iostream>
#include <algorithm>
#include <charconv>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include "../dx_iface.h"
#include "../dx_partial_dwg_integrity.h"
#include "intern/dwgreader.h"
#include "intern/dwg_table_model.h"
#include "../dwg_table_projection_ac1018_candidate.h"
#include "../dx_ac1024_byblock_material_wire.h"
#include "../dx_ac1024_material_eed_wire.h"
#include "../dx_ac1024_aerial_appid_wire.h"
#include "../dx_ac1024_aerial_tile_wire.h"
#include "../dx_ac1024_mechanical_tile_wire.h"
#include "../dx_ac1024_aerial_fbxasset_wire.h"
#include "../dx_ac1024_aerial_advmaterial_wire.h"
#include "../dx_ac1014_dictionaryvar_wire.h"
#include "../dx_legacy_mlinestyle_wire.h"
#include "../dx_ac1021_dictionaryvar_wire.h"
#include "../dx_ac1024_dictionaryvar_wire.h"
#include "../dx_current_tablestyle_reference.h"
#include "../dx_ac1024_mentalray_wire.h"
#include "../dx_ac1024_mleaderstyle_wire.h"
#include "../dx_ac1024_mlinestyle_wire.h"
#include "../dx_ac1024_renderglobal_wire.h"
#include "../dx_ac1024_tablestyle_wire.h"
#include "../dx_ac1024_visualstyle_wire.h"
#include "../dx_ac1027_plotstyle_wire.h"
#include "../dx_ac1027_material_wire.h"
#include "../dx_ac1027_layer_wire.h"
#include "../dx_wide_dictionary_source.h"
#include "../dx_raster_dwg_wire.h"
#include "../dx_layerstates_dwg_wire.h"
#include "../dx_mline_dictionary_source_live.h"
#include "../dx_sunstudy_dxf_profile.h"
#include "../dx_mline_layer_source_live.h"
#include "intern/dwg_ac1024_oda_line_source.h"
#include "../dx_mline_ltype_source_live.h"
#include "../dx_legacy_blockref_source_relation.h"
#include "../dx_layout_associations.h"
#include "../dx_legacy_layout_wire.h"
#include "../dx_legacy_block_record_wire.h"
#include "../dx_standard_output.h"
#include "../dx_material_body.h"
#include "../dx_legacy_identity_join.h"
#include "../dx_legacy_attribute_compound_join.h"
#include "../dx_raster_output.h"
#include "../dx_symbol_output.h"
#include "../dx_symbol_name_key.h"
#include "libdwgr.h"
#include "libdxfrw.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/drw_dbg.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/sabheader.h"
#include "intern/dwgreader.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfmleadercolor.h"
namespace {
bool makeDwgDynamicTwoPointParameterGroups(
        const DRW_DynamicBlockObject& source, dxfRW& writer,
        std::vector<DRW_Variant>& groups, std::string* failure = nullptr) {
    const auto reject = [failure](const char* reason) {
        if (failure != nullptr)
            *failure = reason;
        return false;
    };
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
    const bool versions =
        (source.m_major == 29u && source.m_minor == 2u
            && source.m_elementMajor == 29u
            && source.m_elementMinor == 2u)
        || (source.m_major == 33u && source.m_minor == 29u
            && source.m_elementMajor == 33u
            && source.m_elementMinor == 29u);
    if (recordName[0] == '\0' || source.m_recordName != recordName
        || !source.m_bodyFullyDecoded || !source.m_evalExprParsed
        || !source.m_elementParsed || !versions
        || source.m_nodeId > static_cast<std::uint32_t>(
               std::numeric_limits<std::int32_t>::max())
        || source.m_valueCode != -9999 || source.m_hasValueDouble
        || source.m_valueHandle != 0u
        || (source.m_parentId != DRW::NoHandle
            && source.m_parentId != std::numeric_limits<std::uint32_t>::max())
        || source.m_twoPointPropertyCodes.size()
            != source.m_twoPointPropertyNames.size()
        || !std::isfinite(source.m_firstPoint.x)
        || !std::isfinite(source.m_firstPoint.y)
        || !std::isfinite(source.m_firstPoint.z)
        || !std::isfinite(source.m_secondPoint.x)
        || !std::isfinite(source.m_secondPoint.y)
        || !std::isfinite(source.m_secondPoint.z))
        return reject("common two-point parameter fields");

    std::size_t groupCount = 31u;
    std::size_t stringBytes = source.m_elementName.size();
    if (stringBytes > DRW::kMaxDxfBinaryPayloadBytes)
        return reject("element string budget");
    const auto addGroups = [&groupCount](std::size_t count) {
        if (groupCount > DRW::kMaxDxfRawRecordGroups
            || count > DRW::kMaxDxfRawRecordGroups - groupCount)
            return false;
        groupCount += count;
        return true;
    };
    const auto addString = [&stringBytes](std::size_t bytes) {
        if (stringBytes > DRW::kMaxDxfBinaryPayloadBytes
            || bytes > DRW::kMaxDxfBinaryPayloadBytes - stringBytes)
            return false;
        stringBytes += bytes;
        return true;
    };
    for (const auto& application : source.appData) {
        if (!addGroups(application.size()))
            return reject("application-data group budget");
        for (const DRW_Variant& value : application) {
            if (value.type() == DRW_Variant::STRING
                && (value.c_str() == nullptr || !addString(
                    std::strlen(value.c_str()))))
                return reject("application-data string budget");
        }
    }
    for (const DRW_Variant* value : source.extData) {
        if (value == nullptr)
            return reject("null extended-data value");
        const bool point = value->code() >= 1010 && value->code() <= 1013
            && value->type() == DRW_Variant::COORD;
        if (!addGroups(point ? 3u : 1u))
            return reject("extended-data group budget");
        if (value->type() == DRW_Variant::STRING
            && (value->c_str() == nullptr
                || !addString(std::strlen(value->c_str()))))
            return reject("extended-data string budget");
        if (value->type() == DRW_Variant::BINARY
            && (value->binary() == nullptr
                || value->binary()->size()
                    > DRW::kMaxDxfBinaryPayloadBytes))
            return reject("extended-data binary payload");
    }
    for (std::size_t property = 0u;
         property < source.m_twoPointPropertyCodes.size(); ++property) {
        const auto& codes = source.m_twoPointPropertyCodes[property];
        const auto& names = source.m_twoPointPropertyNames[property];
        if (codes.size() != names.size()
            || codes.size() > static_cast<std::size_t>(
                   std::numeric_limits<std::int16_t>::max())
            || !addGroups(1u + codes.size() * 2u))
            return reject("two-point property-array shape or group budget");
        for (const UTF8STRING& name : names)
            if (!addString(name.size()))
                return reject("two-point property-name string budget");
    }

    if (flip) {
        if (!addGroups(10u)
            || !addString(source.m_flipCaption.size())
            || !addString(source.m_flipDescription.size())
            || !addString(source.m_flipBaseStateName.size())
            || !addString(source.m_flipFlippedStateName.size())
            || !addString(source.m_flipTooltip.size())
            || !std::isfinite(source.m_flipCaptionLocation.x)
            || !std::isfinite(source.m_flipCaptionLocation.y)
            || !std::isfinite(source.m_flipCaptionLocation.z))
            return reject("flip parameter tail fields");
    } else if (linear) {
        if (source.m_linearDeclaredValueCount != source.m_linearValues.size()
            || source.m_linearValues.size() > static_cast<std::size_t>(
                   std::numeric_limits<std::int16_t>::max())
            || !addGroups(10u + source.m_linearValues.size())
            || !addString(source.m_linearDistanceName.size())
            || !addString(source.m_linearDistanceDescription.size())
            || !addString(source.m_parameterValueDescription.size())
            || !std::isfinite(source.m_linearDistance)
            || !std::isfinite(source.m_linearValue141)
            || !std::isfinite(source.m_linearValue142)
            || !std::isfinite(source.m_linearValue143)
            || !std::all_of(source.m_linearValues.begin(),
                source.m_linearValues.end(),
                [](double value) { return std::isfinite(value); }))
            return reject("linear parameter tail fields");
    } else if (constraint) {
        // Keep the source identity in the projection. The staged-output
        // inspector resolves it through the transaction's source-to-emitted
        // binding when comparing the serialized 330 reference.
        const std::uint32_t dependency =
            source.m_constraintDependencyHandle;
        if (source.m_constraintDependencyHandle == 0u
            || source.m_constraintDependencyHandle == DRW::NoHandle
            || dependency == 0u || dependency == DRW::NoHandle
            || source.m_constraintDeclaredValueCount
                != source.m_constraintValues.size()
            || source.m_constraintValues.size() > static_cast<std::size_t>(
                   std::numeric_limits<std::int16_t>::max())
            || !addGroups(13u + source.m_constraintValues.size())
            || !addString(source.m_constraintExpressionName.size())
            || !addString(source.m_constraintExpressionDescription.size())
            || !addString(source.m_parameterValueDescription.size())
            || !std::isfinite(source.m_constraintValue)
            || !std::isfinite(source.m_constraintMinimum)
            || !std::isfinite(source.m_constraintMaximum)
            || !std::isfinite(source.m_constraintIncrement)
            || !std::all_of(source.m_constraintValues.begin(),
                source.m_constraintValues.end(),
                [](double value) { return std::isfinite(value); }))
            return reject("constraint parameter tail fields");
    }

    if (source.parentHandle == 0u
        || !appendDwgDynamicObjectHeader(
            groups, source, source.parentHandle, writer, false, true, true))
        return reject("table-entry header, owner, or application-data profile");
    appendDwgDynamicString(groups, 100, "AcDbEvalExpr");
    appendDwgDynamicInt(groups, 90,
                        static_cast<std::int32_t>(source.m_nodeId));
    appendDwgDynamicInt(groups, 98, 33);
    appendDwgDynamicInt(groups, 99, 29);
    appendDwgDynamicString(groups, 100, "AcDbBlockElement");
    appendDwgDynamicString(groups, 300, source.m_elementName);
    appendDwgDynamicInt(groups, 98, 33);
    appendDwgDynamicInt(groups, 99, 29);
    appendDwgDynamicInt(groups, 1071, source.m_eed1071);
    appendDwgDynamicString(groups, 100, "AcDbBlockParameter");
    appendDwgDynamicInt(groups, 280, source.m_showProperties ? 1 : 0);
    appendDwgDynamicInt(groups, 281, source.m_chainActions ? 1 : 0);
    appendDwgDynamicString(groups, 100, "AcDbBlock2PtParameter");
    groups.emplace_back(1010, source.m_firstPoint.x);
    groups.emplace_back(1020, source.m_firstPoint.y);
    groups.emplace_back(1030, source.m_firstPoint.z);
    groups.emplace_back(1011, source.m_secondPoint.x);
    groups.emplace_back(1021, source.m_secondPoint.y);
    groups.emplace_back(1031, source.m_secondPoint.z);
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
    if (flip) {
        appendDwgDynamicString(groups, 100, "AcDbBlockFlipParameter");
        appendDwgDynamicString(groups, 305, source.m_flipCaption);
        appendDwgDynamicString(groups, 306, source.m_flipDescription);
        appendDwgDynamicString(groups, 307, source.m_flipBaseStateName);
        appendDwgDynamicString(groups, 308, source.m_flipFlippedStateName);
        groups.emplace_back(1012, source.m_flipCaptionLocation.x);
        groups.emplace_back(1022, source.m_flipCaptionLocation.y);
        groups.emplace_back(1032, source.m_flipCaptionLocation.z);
        appendDwgDynamicInt(groups, 96, source.m_flipValue96);
        appendDwgDynamicString(groups, 309, source.m_flipTooltip);
    } else if (linear) {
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
            horizontal ? "AcDbBlockHorizontalConstraintParameter"
                       : "AcDbBlockVerticalConstraintParameter");
    }
    return appendDwgDynamicObjectXdata(groups, source, writer)
        ? true : reject("extended-data serialization profile");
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
    const bool twoPointParameter =
        source.m_kind == DRW_DynamicBlockObject::Kind::FlipParameter
        || source.m_kind == DRW_DynamicBlockObject::Kind::LinearParameter
        || source.m_kind
            == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
        || source.m_kind
            == DRW_DynamicBlockObject::Kind::VerticalConstraintParameter;
    if (source.parentHandle == 0u
        || (!twoPointParameter
            && !appendDwgDynamicObjectHeader(
                groups, source, source.parentHandle, writer, false,
                false, false))) {
        if (failure != nullptr)
            *failure = "table-entry header or supported metadata";
        return false;
    }
    if (source.m_kind
            == DRW_DynamicBlockObject::Kind::EvalExprOnly) {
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
        appendDwgDynamicString(groups, 100, "AcDbEvalExpr");
        appendDwgDynamicInt(groups, 90,
                            static_cast<std::int32_t>(source.m_nodeId));
        appendDwgDynamicInt(groups, 98, 33);
        appendDwgDynamicInt(groups, 99, 29);
        return true;
    }
    if (source.m_kind
            == DRW_DynamicBlockObject::Kind::ParameterDependencyBody) {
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
    }
    if (source.m_kind == DRW_DynamicBlockObject::Kind::PurgePreventer) {
        appendDwgDynamicString(
            groups, 100, "AcDbDynamicBlockPurgePreventer");
        appendDwgDynamicInt(groups, 70, source.m_purgeFlag);
        return true;
    }
    if (source.m_kind
            == DRW_DynamicBlockObject::Kind::GripLocationComponent) {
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
        appendDwgDynamicString(groups, 100, "AcDbEvalExpr");
        appendDwgDynamicInt(groups, 90,
                            static_cast<std::int32_t>(source.m_nodeId));
        appendDwgDynamicInt(groups, 98, 33);
        appendDwgDynamicInt(groups, 99, 29);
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
    const bool alignmentGrip =
        source.m_recordName == "BLOCKALIGNMENTGRIP";
    const bool flipGrip = source.m_recordName == "BLOCKFLIPGRIP";
    const bool linearGrip = source.m_recordName == "BLOCKLINEARGRIP";
    if (source.m_kind == DRW_DynamicBlockObject::Kind::Grip
        && (alignmentGrip || flipGrip || linearGrip)) {
        const bool versions =
            (source.m_major == 29u && source.m_minor == 2u
                && source.m_elementMajor == 29u
                && source.m_elementMinor == 2u)
            || (source.m_major == 33u && source.m_minor == 29u
                && source.m_elementMajor == 33u
                && source.m_elementMinor == 29u);
        if (!source.m_bodyFullyDecoded || !source.m_evalExprParsed
            || !source.m_elementParsed || !source.m_gripHasOrientation
            || source.m_nodeId > static_cast<std::uint32_t>(
                   std::numeric_limits<std::int32_t>::max())
            || !versions || source.m_valueCode != -9999
            || source.m_hasValueDouble || source.m_valueHandle != 0u
            || (source.m_parentId != DRW::NoHandle
                && source.m_parentId
                    != std::numeric_limits<std::uint32_t>::max())
            || source.m_elementName.empty()
            || !std::isfinite(source.m_gripLocation.x)
            || !std::isfinite(source.m_gripLocation.y)
            || !std::isfinite(source.m_gripLocation.z)
            || !std::isfinite(source.m_gripOrientation.x)
            || !std::isfinite(source.m_gripOrientation.y)
            || !std::isfinite(source.m_gripOrientation.z)
            || (!flipGrip && source.m_gripCombinedState != 0))
            return false;
        appendDwgDynamicString(groups, 100, "AcDbEvalExpr");
        appendDwgDynamicInt(groups, 90,
                            static_cast<std::int32_t>(source.m_nodeId));
        appendDwgDynamicInt(groups, 98, 33);
        appendDwgDynamicInt(groups, 99, 29);
        appendDwgDynamicString(groups, 100, "AcDbBlockElement");
        appendDwgDynamicString(groups, 300, source.m_elementName);
        appendDwgDynamicInt(groups, 98, 33);
        appendDwgDynamicInt(groups, 99, 29);
        appendDwgDynamicInt(groups, 1071, source.m_eed1071);
        appendDwgDynamicString(groups, 100, "AcDbBlockGrip");
        appendDwgDynamicInt(groups, 91, source.m_gripValue91);
        appendDwgDynamicInt(groups, 92, source.m_gripValue92);
        groups.emplace_back(1010, source.m_gripLocation.x);
        groups.emplace_back(1020, source.m_gripLocation.y);
        groups.emplace_back(1030, source.m_gripLocation.z);
        appendDwgDynamicInt(groups, 280,
                            source.m_gripValue280 ? 1 : 0);
        appendDwgDynamicInt(groups, 93, source.m_gripValue93);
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
    if (source.m_kind == DRW_DynamicBlockObject::Kind::Grip
        && source.m_recordName == "BLOCKVISIBILITYGRIP") {
        const bool noValue = source.m_valueCode == -9999
            && !source.m_hasValueDouble && source.m_valueDouble == 0.0;
        constexpr std::size_t profileGroups = 18u;
        if (!source.m_bodyFullyDecoded || !source.m_evalExprParsed
            || source.m_nodeId > static_cast<std::uint32_t>(
                   std::numeric_limits<std::int32_t>::max())
            || source.m_major != 29u || source.m_minor != 2u
            || (source.m_parentId != 0u
                && source.m_parentId
                    != std::numeric_limits<std::uint32_t>::max())
            || !noValue || source.m_valueHandle != 0u
            || !source.m_elementParsed || source.m_elementName.empty()
            || source.m_elementName.size()
                > DRW::kMaxDxfBinaryPayloadBytes
            || source.m_elementMajor != 29u || source.m_elementMinor != 2u
            || !std::isfinite(source.m_gripLocation.x)
            || !std::isfinite(source.m_gripLocation.y)
            || !std::isfinite(source.m_gripLocation.z)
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
        appendDwgDynamicString(groups, 100, "AcDbEvalExpr");
        appendDwgDynamicInt(groups, 90,
                            static_cast<std::int32_t>(source.m_nodeId));
        appendDwgDynamicInt(groups, 98, 33);
        appendDwgDynamicInt(groups, 99, 29);
        appendDwgDynamicString(groups, 100, "AcDbBlockElement");
        appendDwgDynamicString(groups, 300, source.m_elementName);
        appendDwgDynamicInt(groups, 98, 33);
        appendDwgDynamicInt(groups, 99, 29);
        appendDwgDynamicInt(groups, 1071, source.m_eed1071);
        appendDwgDynamicString(groups, 100, "AcDbBlockGrip");
        appendDwgDynamicInt(groups, 91, source.m_gripValue91);
        appendDwgDynamicInt(groups, 92, source.m_gripValue92);
        groups.emplace_back(1010, source.m_gripLocation.x);
        groups.emplace_back(1020, source.m_gripLocation.y);
        groups.emplace_back(1030, source.m_gripLocation.z);
        appendDwgDynamicInt(groups, 280,
                            source.m_gripValue280 ? 1 : 0);
        appendDwgDynamicInt(groups, 93, source.m_gripValue93);
        appendDwgDynamicString(
            groups, 100, "AcDbBlockVisibilityGrip");
        return true;
    }
    if (source.m_kind
            == DRW_DynamicBlockObject::Kind::BasePointParameter) {
        appendDwgDynamicString(groups, 100, "AcDbEvalExpr");
        appendDwgDynamicInt(groups, 90,
                            static_cast<std::int32_t>(source.m_nodeId));
        appendDwgDynamicInt(groups, 98, 33);
        appendDwgDynamicInt(groups, 99, 29);
        appendDwgDynamicString(groups, 100, "AcDbBlockElement");
        appendDwgDynamicString(groups, 300, source.m_elementName);
        appendDwgDynamicInt(groups, 98, 33);
        appendDwgDynamicInt(groups, 99, 29);
        appendDwgDynamicInt(groups, 1071, source.m_eed1071);
        appendDwgDynamicString(groups, 100, "AcDbBlockParameter");
        appendDwgDynamicInt(groups, 280, source.m_showProperties ? 1 : 0);
        appendDwgDynamicInt(groups, 281, source.m_chainActions ? 1 : 0);
        appendDwgDynamicString(groups, 100, "AcDbBlock1PtParameter");
        groups.emplace_back(1010, source.m_defPoint.x);
        groups.emplace_back(1020, source.m_defPoint.y);
        groups.emplace_back(1030, source.m_defPoint.z);
        appendDwgDynamicInt(groups, 93, source.m_parameterValue93);
        appendDwgDynamicInt(groups, 170, source.m_parameterValue170);
        appendDwgDynamicInt(groups, 171, source.m_parameterValue171);
        appendDwgDynamicString(
            groups, 100, "AcDbBlockBasepointParameter");
        groups.emplace_back(1011, source.m_point.x);
        groups.emplace_back(1021, source.m_point.y);
        groups.emplace_back(1031, source.m_point.z);
        groups.emplace_back(1012, source.m_basePoint.x);
        groups.emplace_back(1022, source.m_basePoint.y);
        groups.emplace_back(1032, source.m_basePoint.z);
        return true;
    }
    if (source.m_kind
            == DRW_DynamicBlockObject::Kind::FlipParameter
        || source.m_kind
            == DRW_DynamicBlockObject::Kind::LinearParameter
        || source.m_kind
            == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
        || source.m_kind
            == DRW_DynamicBlockObject::Kind::VerticalConstraintParameter)
        return makeDwgDynamicTwoPointParameterGroups(
            source, writer, groups, failure);
    if (source.m_kind
            == DRW_DynamicBlockObject::Kind::AlignmentParameter) {
        const bool versions =
            (source.m_major == 29u && source.m_minor == 2u
                && source.m_elementMajor == 29u
                && source.m_elementMinor == 2u)
            || (source.m_major == 33u && source.m_minor == 29u
                && source.m_elementMajor == 33u
                && source.m_elementMinor == 29u);
        std::size_t groupCount = 33u;
        std::size_t stringBytes = source.m_elementName.size();
        if (!source.m_bodyFullyDecoded || !source.m_evalExprParsed
            || !source.m_elementParsed || !versions
            || source.m_nodeId > static_cast<std::uint32_t>(
                   std::numeric_limits<std::int32_t>::max())
            || source.m_valueCode != -9999 || source.m_hasValueDouble
            || source.m_valueHandle != 0u
            || (source.m_parentId != DRW::NoHandle
                && source.m_parentId
                    != std::numeric_limits<std::uint32_t>::max())
            || !std::isfinite(source.m_firstPoint.x)
            || !std::isfinite(source.m_firstPoint.y)
            || !std::isfinite(source.m_firstPoint.z)
            || !std::isfinite(source.m_secondPoint.x)
            || !std::isfinite(source.m_secondPoint.y)
            || !std::isfinite(source.m_secondPoint.z)
            || stringBytes > DRW::kMaxDxfBinaryPayloadBytes)
            return false;
        for (std::size_t property = 0u;
             property < source.m_twoPointPropertyCodes.size();
             ++property) {
            const auto& codes = source.m_twoPointPropertyCodes[property];
            const auto& names = source.m_twoPointPropertyNames[property];
            if (codes.size() != names.size()
                || codes.size() > static_cast<std::size_t>(
                       std::numeric_limits<std::int16_t>::max())
                || codes.size()
                    > (DRW::kMaxDxfRawRecordGroups - groupCount) / 2u)
                return false;
            groupCount += codes.size() * 2u;
            for (const UTF8STRING& name : names) {
                if (name.size() > DRW::kMaxDxfBinaryPayloadBytes
                        - stringBytes)
                    return false;
                stringBytes += name.size();
            }
        }
        appendDwgDynamicString(groups, 100, "AcDbEvalExpr");
        appendDwgDynamicInt(groups, 90,
                            static_cast<std::int32_t>(source.m_nodeId));
        appendDwgDynamicInt(groups, 98, 33);
        appendDwgDynamicInt(groups, 99, 29);
        appendDwgDynamicString(groups, 100, "AcDbBlockElement");
        appendDwgDynamicString(groups, 300, source.m_elementName);
        appendDwgDynamicInt(groups, 98, 33);
        appendDwgDynamicInt(groups, 99, 29);
        appendDwgDynamicInt(groups, 1071, source.m_eed1071);
        appendDwgDynamicString(groups, 100, "AcDbBlockParameter");
        appendDwgDynamicInt(groups, 280,
                            source.m_showProperties ? 1 : 0);
        appendDwgDynamicInt(groups, 281,
                            source.m_chainActions ? 1 : 0);
        appendDwgDynamicString(groups, 100, "AcDbBlock2PtParameter");
        groups.emplace_back(1010, source.m_firstPoint.x);
        groups.emplace_back(1020, source.m_firstPoint.y);
        groups.emplace_back(1030, source.m_firstPoint.z);
        groups.emplace_back(1011, source.m_secondPoint.x);
        groups.emplace_back(1021, source.m_secondPoint.y);
        groups.emplace_back(1031, source.m_secondPoint.z);
        appendDwgDynamicInt(groups, 170, 4);
        for (const std::int32_t state : source.m_propertyStates)
            appendDwgDynamicInt(groups, 91, state);
        for (std::size_t property = 0u;
             property < source.m_twoPointPropertyCodes.size(); ++property) {
            const auto& codes = source.m_twoPointPropertyCodes[property];
            const auto& names = source.m_twoPointPropertyNames[property];
            const int countCode = 171 + static_cast<int>(property);
            const int connectionCode = 92 + static_cast<int>(property);
            const int connectionNameCode = 301 + static_cast<int>(property);
            appendDwgDynamicInt(groups, countCode,
                static_cast<std::int32_t>(codes.size()));
            for (std::size_t index = 0u; index < codes.size(); ++index) {
                appendDwgDynamicInt(groups, connectionCode, codes[index]);
                appendDwgDynamicString(
                    groups, connectionNameCode, names[index]);
            }
        }
        appendDwgDynamicInt(
            groups, 177, source.m_parameterBaseLocation);
        appendDwgDynamicString(
            groups, 100, "AcDbBlockAlignmentParameter");
        appendDwgDynamicInt(
            groups, 280, source.m_alignPerpendicular ? 1 : 0);
        return true;
    }
    if (source.m_kind == DRW_DynamicBlockObject::Kind::FlipAction) {
        const bool versions =
            (source.m_major == 29u && source.m_minor == 2u
                && source.m_elementMajor == 29u
                && source.m_elementMinor == 2u)
            || (source.m_major == 33u && source.m_minor == 29u
                && source.m_elementMajor == 33u
                && source.m_elementMinor == 29u);
        std::size_t groupCount = 26u;
        std::size_t stringBytes = source.m_elementName.size();
        if (!source.m_bodyFullyDecoded || !source.m_evalExprParsed
            || !source.m_elementParsed || !versions
            || source.m_nodeId > static_cast<std::uint32_t>(
                   std::numeric_limits<std::int32_t>::max())
            || source.m_valueCode != -9999 || source.m_hasValueDouble
            || source.m_valueHandle != 0u
            || (source.m_parentId != DRW::NoHandle
                && source.m_parentId
                    != std::numeric_limits<std::uint32_t>::max())
            || source.m_actionCount < 0 || source.m_dependencyCount < 0
            || source.m_actionCount > std::numeric_limits<std::int16_t>::max()
            || source.m_dependencyCount
                > std::numeric_limits<std::int16_t>::max()
            || source.m_actionIndexes.size()
                != static_cast<std::size_t>(source.m_actionCount)
            || source.m_dependencyHandles.size()
                != static_cast<std::size_t>(source.m_dependencyCount)
            || source.m_connectionCodes.size() != 4u
            || source.m_connectionNames.size() != 4u
            || !std::isfinite(source.m_displayLocation.x)
            || !std::isfinite(source.m_displayLocation.y)
            || !std::isfinite(source.m_displayLocation.z)
            || stringBytes > DRW::kMaxDxfBinaryPayloadBytes)
            return false;
        const std::size_t totalReferences =
            static_cast<std::size_t>(source.m_actionCount)
            + static_cast<std::size_t>(source.m_dependencyCount);
        if (totalReferences
            > DRW::kMaxDxfRawRecordGroups - groupCount)
            return false;
        groupCount += totalReferences;
        for (const std::uint32_t handle : source.m_dependencyHandles) {
            if (handle == 0u || handle == DRW::NoHandle)
                return false;
        }
        for (const UTF8STRING& name : source.m_connectionNames) {
            if (name.size() > DRW::kMaxDxfBinaryPayloadBytes - stringBytes)
                return false;
            stringBytes += name.size();
        }
        appendDwgDynamicString(groups, 100, "AcDbEvalExpr");
        appendDwgDynamicInt(groups, 90,
                            static_cast<std::int32_t>(source.m_nodeId));
        appendDwgDynamicInt(groups, 98, 33);
        appendDwgDynamicInt(groups, 99, 29);
        appendDwgDynamicString(groups, 100, "AcDbBlockElement");
        appendDwgDynamicString(groups, 300, source.m_elementName);
        appendDwgDynamicInt(groups, 98, 33);
        appendDwgDynamicInt(groups, 99, 29);
        appendDwgDynamicInt(groups, 1071, source.m_eed1071);
        appendDwgDynamicString(groups, 100, "AcDbBlockAction");
        appendDwgDynamicInt(groups, 70, source.m_actionCount);
        for (const std::int32_t actionIndex : source.m_actionIndexes)
            appendDwgDynamicInt(groups, 91, actionIndex);
        appendDwgDynamicInt(groups, 71, source.m_dependencyCount);
        for (const std::uint32_t handle : source.m_dependencyHandles)
            appendDwgDynamicHandle(groups, 330, handle, writer);
        groups.emplace_back(1010, source.m_displayLocation.x);
        groups.emplace_back(1020, source.m_displayLocation.y);
        groups.emplace_back(1030, source.m_displayLocation.z);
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
    const auto appendActionPrefix = [&]() {
        const bool versions =
            (source.m_major == 29u && source.m_minor == 2u
                && source.m_elementMajor == 29u
                && source.m_elementMinor == 2u)
            || (source.m_major == 33u && source.m_minor == 29u
                && source.m_elementMajor == 33u
                && source.m_elementMinor == 29u);
        if (!source.m_bodyFullyDecoded || !source.m_evalExprParsed
            || !source.m_elementParsed || !versions
            || source.m_nodeId > static_cast<std::uint32_t>(
                   std::numeric_limits<std::int32_t>::max())
            || source.m_valueCode != -9999 || source.m_hasValueDouble
            || source.m_valueHandle != 0u
            || (source.m_parentId != DRW::NoHandle
                && source.m_parentId
                    != std::numeric_limits<std::uint32_t>::max())
            || source.m_actionCount < 0 || source.m_dependencyCount < 0
            || source.m_actionCount
                > std::numeric_limits<std::int16_t>::max()
            || source.m_dependencyCount
                > std::numeric_limits<std::int16_t>::max()
            || source.m_actionIndexes.size()
                != static_cast<std::size_t>(source.m_actionCount)
            || source.m_dependencyHandles.size()
                != static_cast<std::size_t>(source.m_dependencyCount)
            || !std::isfinite(source.m_displayLocation.x)
            || !std::isfinite(source.m_displayLocation.y)
            || !std::isfinite(source.m_displayLocation.z)
            || !source.reactorHandles.empty()
            || source.m_elementName.size()
                > DRW::kMaxDxfBinaryPayloadBytes)
            return false;
        for (const std::uint32_t handle : source.m_dependencyHandles)
            if (handle == 0u || handle == DRW::NoHandle)
                return false;
        const std::size_t commonGroups = 17u
            + static_cast<std::size_t>(source.m_actionCount)
            + static_cast<std::size_t>(source.m_dependencyCount);
        if (commonGroups > DRW::kMaxDxfRawRecordGroups)
            return false;
        appendDwgDynamicString(groups, 100, "AcDbEvalExpr");
        appendDwgDynamicInt(groups, 90,
                            static_cast<std::int32_t>(source.m_nodeId));
        appendDwgDynamicInt(groups, 98, 33);
        appendDwgDynamicInt(groups, 99, 29);
        appendDwgDynamicString(groups, 100, "AcDbBlockElement");
        appendDwgDynamicString(groups, 300, source.m_elementName);
        appendDwgDynamicInt(groups, 98, 33);
        appendDwgDynamicInt(groups, 99, 29);
        appendDwgDynamicInt(groups, 1071, source.m_eed1071);
        appendDwgDynamicString(groups, 100, "AcDbBlockAction");
        appendDwgDynamicInt(groups, 70, source.m_actionCount);
        for (const std::int32_t actionIndex : source.m_actionIndexes)
            appendDwgDynamicInt(groups, 91, actionIndex);
        appendDwgDynamicInt(groups, 71, source.m_dependencyCount);
        for (const std::uint32_t handle : source.m_dependencyHandles)
            appendDwgDynamicHandle(groups, 330, handle, writer);
        groups.emplace_back(1010, source.m_displayLocation.x);
        groups.emplace_back(1020, source.m_displayLocation.y);
        groups.emplace_back(1030, source.m_displayLocation.z);
        return true;
    };
    const auto actionStringBytesWithinLimit = [&source](
            const std::vector<UTF8STRING>& first,
            const std::vector<UTF8STRING>& second) {
        std::size_t total = source.m_elementName.size();
        const auto add = [&total](std::size_t size) {
            if (total > DRW::kMaxDxfBinaryPayloadBytes
                || size > DRW::kMaxDxfBinaryPayloadBytes - total)
                return false;
            total += size;
            return true;
        };
        for (const UTF8STRING& value : first)
            if (!add(value.size()))
                return false;
        for (const UTF8STRING& value : second)
            if (!add(value.size()))
                return false;
        return true;
    };
    if (source.m_kind == DRW_DynamicBlockObject::Kind::MoveAction) {
        if (source.m_recordName != "BLOCKMOVEACTION"
            || source.m_actionCount < 0 || source.m_dependencyCount < 0
            || source.m_actionCount
                > std::numeric_limits<std::int16_t>::max()
            || source.m_dependencyCount
                > std::numeric_limits<std::int16_t>::max()
            || source.m_connectionCodes.size() != 2u
            || source.m_connectionNames.size() != 2u
            || !actionStringBytesWithinLimit(source.m_connectionNames, {})
            || !std::isfinite(source.m_actionOffsetX)
            || !std::isfinite(source.m_actionOffsetY)
            || source.m_angleOffset != 0.0
            || groups.size() > DRW::kMaxDxfRawRecordGroups - 25u
            || static_cast<std::size_t>(source.m_actionCount)
                + static_cast<std::size_t>(source.m_dependencyCount)
                > DRW::kMaxDxfRawRecordGroups - 25u)
            return false;
        if (!appendActionPrefix())
            return false;
        appendDwgDynamicString(groups, 100, "AcDbBlockMoveAction");
        appendDwgDynamicInt(groups, 92, source.m_connectionCodes[0]);
        appendDwgDynamicString(groups, 301, source.m_connectionNames[0]);
        appendDwgDynamicInt(groups, 93, source.m_connectionCodes[1]);
        appendDwgDynamicString(groups, 302, source.m_connectionNames[1]);
        groups.emplace_back(140, source.m_actionOffsetX);
        groups.emplace_back(141, source.m_actionOffsetY);
        appendDwgDynamicInt(groups, 280, 1);
        return true;
    }
    if (source.m_kind == DRW_DynamicBlockObject::Kind::ScaleAction) {
        if (source.m_recordName != "BLOCKSCALEACTION"
            || source.m_actionCount < 0 || source.m_dependencyCount < 0
            || source.m_actionCount
                > std::numeric_limits<std::int16_t>::max()
            || source.m_dependencyCount
                > std::numeric_limits<std::int16_t>::max()
            || source.m_baseConnectionCodes.size() != 2u
            || source.m_baseConnectionNames.size() != 2u
            || source.m_scaleConnectionCodes.size() != 3u
            || source.m_scaleConnectionNames.size() != 3u
            || !actionStringBytesWithinLimit(
                source.m_baseConnectionNames, source.m_scaleConnectionNames)
            || !std::isfinite(source.m_scaleOffset.x)
            || !std::isfinite(source.m_scaleOffset.y)
            || !std::isfinite(source.m_scaleOffset.z)
            || !std::isfinite(source.m_scaleBasePoint.x)
            || !std::isfinite(source.m_scaleBasePoint.y)
            || !std::isfinite(source.m_scaleBasePoint.z)
            || source.m_angleOffset != 0.0
            || groups.size() > DRW::kMaxDxfRawRecordGroups - 36u
            || static_cast<std::size_t>(source.m_actionCount)
                + static_cast<std::size_t>(source.m_dependencyCount)
                > DRW::kMaxDxfRawRecordGroups - 36u)
            return false;
        if (!appendActionPrefix())
            return false;
        appendDwgDynamicString(groups, 100, "AcDbBlockActionWithBasePt");
        appendDwgDynamicInt(groups, 92, source.m_baseConnectionCodes[0]);
        appendDwgDynamicInt(groups, 93, source.m_baseConnectionCodes[1]);
        appendDwgDynamicString(groups, 301, source.m_baseConnectionNames[0]);
        appendDwgDynamicString(groups, 302, source.m_baseConnectionNames[1]);
        groups.emplace_back(1011, source.m_scaleOffset.x);
        groups.emplace_back(1021, source.m_scaleOffset.y);
        groups.emplace_back(1031, source.m_scaleOffset.z);
        appendDwgDynamicInt(groups, 280,
                            source.m_scaleDependent ? 1 : 0);
        groups.emplace_back(1012, source.m_scaleBasePoint.x);
        groups.emplace_back(1022, source.m_scaleBasePoint.y);
        groups.emplace_back(1032, source.m_scaleBasePoint.z);
        appendDwgDynamicString(groups, 100, "AcDbBlockScaleAction");
        appendDwgDynamicInt(groups, 94, source.m_scaleConnectionCodes[0]);
        appendDwgDynamicInt(groups, 95, source.m_scaleConnectionCodes[1]);
        appendDwgDynamicInt(groups, 96, source.m_scaleConnectionCodes[2]);
        appendDwgDynamicString(groups, 303, source.m_scaleConnectionNames[0]);
        appendDwgDynamicString(groups, 304, source.m_scaleConnectionNames[1]);
        appendDwgDynamicString(groups, 305, source.m_scaleConnectionNames[2]);
        return true;
    }
    if (source.m_kind == DRW_DynamicBlockObject::Kind::StretchAction) {
        if (source.m_recordName != "BLOCKSTRETCHACTION"
            || source.m_actionCount < 0 || source.m_dependencyCount < 0
            || source.m_actionCount
                > std::numeric_limits<std::int16_t>::max()
            || source.m_dependencyCount
                > std::numeric_limits<std::int16_t>::max()
            || source.m_connectionCodes.size() != 2u
            || source.m_connectionNames.size() != 2u
            || !actionStringBytesWithinLimit(source.m_connectionNames, {})
            || source.m_stretchPointCount < 0
            || source.m_stretchPointCount
                > std::numeric_limits<std::int16_t>::max()
            || source.m_stretchPoints.size()
                != static_cast<std::size_t>(source.m_stretchPointCount)
            || source.m_handleReferenceCount < 0
            || source.m_handleReferenceCount
                > std::numeric_limits<std::int16_t>::max()
            || source.m_handleReferenceHandles.size()
                != static_cast<std::size_t>(source.m_handleReferenceCount)
            || source.m_handleReferenceIndexCounts.size()
                != static_cast<std::size_t>(source.m_handleReferenceCount)
            || source.m_handleReferenceIndexes.size()
                != static_cast<std::size_t>(source.m_handleReferenceCount)
            || source.m_codeReferenceCount < 0
            || source.m_codeReferenceCount
                > std::numeric_limits<std::int16_t>::max()
            || source.m_codeReferenceCodes.size()
                != static_cast<std::size_t>(source.m_codeReferenceCount)
            || source.m_codeReferenceIndexCounts.size()
                != static_cast<std::size_t>(source.m_codeReferenceCount)
            || source.m_codeReferenceIndexes.size()
                != static_cast<std::size_t>(source.m_codeReferenceCount)
            || !std::isfinite(source.m_actionOffsetX)
            || !std::isfinite(source.m_actionOffsetY)
            || source.m_angleOffset != 0.0)
            return false;
        std::size_t groupCount = 28u
            + static_cast<std::size_t>(source.m_actionCount)
            + static_cast<std::size_t>(source.m_dependencyCount);
        const auto addGroups = [&groupCount](std::size_t count) {
            if (groupCount > DRW::kMaxDxfRawRecordGroups
                || count > DRW::kMaxDxfRawRecordGroups - groupCount)
                return false;
            groupCount += count;
            return true;
        };
        bool bounded = addGroups(source.m_stretchPoints.size() * 2u);
        for (std::size_t index = 0u;
             index < source.m_handleReferenceIndexes.size() && bounded;
             ++index) {
            const std::int32_t count =
                source.m_handleReferenceIndexCounts[index];
            const auto& indexes = source.m_handleReferenceIndexes[index];
            bounded = count >= 0
                && count <= std::numeric_limits<std::int16_t>::max()
                && indexes.size() == static_cast<std::size_t>(count)
                && addGroups(2u) && addGroups(indexes.size());
        }
        for (std::size_t index = 0u;
             index < source.m_codeReferenceIndexes.size() && bounded;
             ++index) {
            const std::int32_t count =
                source.m_codeReferenceIndexCounts[index];
            const auto& indexes = source.m_codeReferenceIndexes[index];
            bounded = count >= 0
                && count <= std::numeric_limits<std::int16_t>::max()
                && indexes.size() == static_cast<std::size_t>(count)
                && addGroups(2u) && addGroups(indexes.size());
        }
        for (const std::uint32_t handle : source.m_handleReferenceHandles)
            if (handle == 0u || handle == DRW::NoHandle)
                bounded = false;
        for (const DRW_Coord& point : source.m_stretchPoints)
            if (!std::isfinite(point.x) || !std::isfinite(point.y)
                || point.z != 0.0)
                bounded = false;
        if (!bounded)
            return false;
        if (!appendActionPrefix())
            return false;
        appendDwgDynamicString(groups, 100, "AcDbBlockStretchAction");
        appendDwgDynamicInt(groups, 92, source.m_connectionCodes[0]);
        appendDwgDynamicString(groups, 301, source.m_connectionNames[0]);
        appendDwgDynamicInt(groups, 93, source.m_connectionCodes[1]);
        appendDwgDynamicString(groups, 302, source.m_connectionNames[1]);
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
        groups.emplace_back(140, source.m_actionOffsetX);
        groups.emplace_back(141, source.m_actionOffsetY);
        appendDwgDynamicInt(groups, 280, 1);
        return true;
    }
    if (source.m_kind
            != DRW_DynamicBlockObject::Kind::VisibilityParameter)
        return false;
    appendDwgDynamicString(groups, 100, "AcDbEvalExpr");
    appendDwgDynamicInt(groups, 90,
                        static_cast<std::int32_t>(source.m_nodeId));
    appendDwgDynamicInt(groups, 98, 33);
    appendDwgDynamicInt(groups, 99, 29);
    appendDwgDynamicString(groups, 100, "AcDbBlockElement");
    appendDwgDynamicString(groups, 300, source.m_elementName);
    appendDwgDynamicInt(groups, 98, 33);
    appendDwgDynamicInt(groups, 99, 29);
    appendDwgDynamicInt(groups, 1071, source.m_eed1071);
    appendDwgDynamicString(groups, 100, "AcDbBlockParameter");
    appendDwgDynamicInt(groups, 280, source.m_showProperties ? 1 : 0);
    appendDwgDynamicInt(groups, 281, source.m_chainActions ? 1 : 0);
    appendDwgDynamicString(groups, 100, "AcDbBlock1PtParameter");
    groups.emplace_back(1010, source.m_defPoint.x);
    groups.emplace_back(1020, source.m_defPoint.y);
    groups.emplace_back(1030, source.m_defPoint.z);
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

bool dx_iface::hasUnchangedDxfDynamicBlockReplaySources() const noexcept {
    if (!m_dxfDynamicReplayPrepared)
        return m_dxfDynamicBlockReplaySources.empty();
    if (cData == nullptr || cData != m_dxfDynamicReplayOwner
        || cData->sourceFormat != dx_source_format::DXF
        || cData->importGeneration != m_dxfDynamicReplayGeneration
        || cData->sourceVersion != m_dxfDynamicReplayVersion
        || cData->rawDynamicBlockObjects.size()
            != m_dxfDynamicBlockReplaySources.size())
        return false;
    try {
        std::unordered_map<std::uint32_t,
            const DRW_DynamicBlockObject*> typedByHandle;
        typedByHandle.reserve(cData->dynamicBlockObjects.size());
        for (const DRW_DynamicBlockObject& model :
             cData->dynamicBlockObjects)
            if (!typedByHandle.emplace(model.handle, &model).second)
                return false;
        std::size_t typedSnapshots = 0u;
        for (std::size_t index = 0u;
             index < m_dxfDynamicBlockReplaySources.size(); ++index) {
            const DxfDynamicBlockReplaySource& source =
                m_dxfDynamicBlockReplaySources[index];
            if (!retainedRawDxfObjectsEqual(
                    source.raw, cData->rawDynamicBlockObjects[index]))
                return false;
            const auto typed = typedByHandle.find(source.raw.handle);
            if (source.hasTypedModel) {
                if (typed == typedByHandle.end()
                    || !dxfDynamicReplayModelEqual(
                        source.model, *typed->second))
                    return false;
                ++typedSnapshots;
            } else if (typed != typedByHandle.end()) {
                return false;
            }
        }
        std::size_t blockRepresentationSnapshots = 0u;
        std::unordered_set<std::uint32_t> blockRepresentationHandles;
        blockRepresentationHandles.reserve(
            cData->blockRepresentationData.size());
        for (const DRW_BlockRepresentationData& object :
             cData->blockRepresentationData)
            if (!blockRepresentationHandles.insert(object.handle).second)
                return false;
        for (const DxfDynamicBlockReplaySource& source :
             m_dxfDynamicBlockReplaySources) {
            const bool hasBlockRepresentationModel =
                blockRepresentationHandles.count(source.raw.handle) != 0u;
            if (hasBlockRepresentationModel
                != source.hasBlockRepresentationModel)
                return false;
            if (hasBlockRepresentationModel)
                ++blockRepresentationSnapshots;
        }
        return typedSnapshots == cData->dynamicBlockObjects.size()
            && blockRepresentationSnapshots
                == cData->blockRepresentationData.size();
    } catch (...) {
        return false;
    }
}

bool dx_iface::prepareDxfAssociativeReplaySources(
        DRW::Version version, bool debug) noexcept {
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "DXF associative replay preparation rejected: "
                      << reason << '\n';
        return false;
    };
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DXF
        || cData->associativeObjects.empty()) {
        m_dxfAssociativeReplaySources.clear();
        m_dxfAssociativeReplayOwner = nullptr;
        m_dxfAssociativeReplayGeneration = 0u;
        m_dxfAssociativeReplayVersion = DRW::UNKNOWNV;
        m_dxfAssociativeReplayPreparedRecords = 0u;
        m_dxfAssociativeReplayPrepared = false;
        m_dxfAssociativeReplayInspected = false;
        return true;
    }
    if (m_dxfAssociativeReplayPrepared
        && m_dxfAssociativeReplayOwner == cData
        && m_dxfAssociativeReplayGeneration == cData->importGeneration
        && m_dxfAssociativeReplayVersion == version
        && hasUnchangedDxfAssociativeReplaySources())
        return true;

    m_dxfAssociativeReplaySources.clear();
    m_dxfAssociativeReplayOwner = nullptr;
    m_dxfAssociativeReplayGeneration = 0u;
    m_dxfAssociativeReplayVersion = DRW::UNKNOWNV;
    m_dxfAssociativeReplayPreparedRecords = 0u;
    m_dxfAssociativeReplayPrepared = false;
    m_dxfAssociativeReplayInspected = false;
    if (version != DRW::AC1024 || version != cData->sourceVersion
        || !hasCompleteDxfAssociativeCarrierPairs(*cData))
        return reject("same-version AC1024 typed/raw identity");
    try {
        std::size_t retainedBytes = 0u;
        m_dxfAssociativeReplaySources.reserve(
            cData->associativeObjects.size());
        for (std::size_t index = 0u;
             index < cData->associativeObjects.size(); ++index) {
            const DRW_AssociativeObject& model =
                cData->associativeObjects[index];
            const DRW_RawDxfObject& raw =
                cData->rawAssociativeObjects[index];
            if (!associativeDxfReplayModelEqual(model, model))
                return reject("unsupported associative typed profile");
            std::size_t typedBytes = 0u;
            std::size_t rawBytes = 0u;
            if (!estimateAssociativeTypedBytes(model, typedBytes)
                || !estimateRawDxfObjectListNodeBytes(raw, rawBytes)
                || typedBytes > kMaxAssociativeDxfRetainedBytes
                    - retainedBytes
                || rawBytes > kMaxAssociativeDxfRetainedBytes
                    - retainedBytes - typedBytes)
                return reject("bounded associative typed/raw source snapshot");
            retainedBytes += typedBytes + rawBytes;
            m_dxfAssociativeReplaySources.push_back(
                DxfAssociativeReplaySource{model, raw});
        }
        m_dxfAssociativeReplayOwner = cData;
        m_dxfAssociativeReplayGeneration = cData->importGeneration;
        m_dxfAssociativeReplayVersion = version;
        m_dxfAssociativeReplayPreparedRecords =
            m_dxfAssociativeReplaySources.size();
        m_dxfAssociativeReplayPrepared = true;
        return true;
    } catch (...) {
        m_dxfAssociativeReplaySources.clear();
        m_dxfAssociativeReplayOwner = nullptr;
        m_dxfAssociativeReplayGeneration = 0u;
        m_dxfAssociativeReplayVersion = DRW::UNKNOWNV;
        m_dxfAssociativeReplayPreparedRecords = 0u;
        m_dxfAssociativeReplayPrepared = false;
        return reject("bounded source snapshot allocation");
    }
}

bool dx_iface::hasUnchangedDxfAssociativeReplaySources() const noexcept {
    if (!m_dxfAssociativeReplayPrepared)
        return m_dxfAssociativeReplaySources.empty();
    if (cData == nullptr || cData != m_dxfAssociativeReplayOwner
        || cData->sourceFormat != dx_source_format::DXF
        || cData->importGeneration != m_dxfAssociativeReplayGeneration
        || cData->sourceVersion != m_dxfAssociativeReplayVersion
        || cData->associativeObjects.size()
            != m_dxfAssociativeReplaySources.size()
        || cData->rawAssociativeObjects.size()
            != m_dxfAssociativeReplaySources.size())
        return false;
    for (std::size_t index = 0u;
         index < m_dxfAssociativeReplaySources.size(); ++index) {
        const DxfAssociativeReplaySource& source =
            m_dxfAssociativeReplaySources[index];
        if (!associativeDxfReplayModelEqual(
                source.model, cData->associativeObjects[index])
            || !retainedRawDxfObjectsEqual(
                source.raw, cData->rawAssociativeObjects[index]))
            return false;
    }
    return true;
}

bool dx_iface::inspectDxfDynamicBlockReplay(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    m_dxfDynamicReplayInspected = false;
    if (!m_dxfDynamicReplayPrepared)
        return true;
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "DXF dynamic-block replay output rejected: "
                      << reason << '\n';
        return false;
    };
    if (dxfW == nullptr || cData == nullptr
        || view.version != m_dxfDynamicReplayVersion
        || !hasUnchangedDxfDynamicBlockReplaySources())
        return reject("source snapshot/version");
    try {
        std::unordered_map<std::uint32_t,
            const DxfDynamicBlockReplaySource*> expected;
        expected.reserve(m_dxfDynamicBlockReplaySources.size());
        for (const DxfDynamicBlockReplaySource& source :
             m_dxfDynamicBlockReplaySources)
            if (!expected.emplace(source.raw.handle, &source).second)
                return reject("duplicate source identity");
        std::unordered_set<std::uint32_t> seen;
        seen.reserve(expected.size());
        std::string_view selectedName;
        const auto mapHandle = [this](std::uint32_t source,
                                      std::uint32_t& emitted) {
            emitted = source == 0u || source == DRW::NoHandle
                ? source : dxfW->remapHandle(source);
            if (emitted == 0u || emitted == DRW::NoHandle)
                return source == emitted;
            return dxfW->dxfWriteRecordHandleCount(emitted) == 1u;
        };
        const auto inspectRecord = [&](const dx_standard_output::Shape& shape,
                                       std::string_view body) {
            const auto found = expected.find(shape.handle);
            if (found == expected.end()
                || found->second->raw.name != selectedName
                || !seen.insert(shape.handle).second
                || !dx_standard_output::rawScalarTransportEqual(
                    found->second->raw.groups, body, view, mapHandle,
                    false, DRW::kMaxDxfBinaryPayloadBytes, false,
                    dx_standard_output::RawHandleTransport::ObjectScopes))
                return false;
            return true;
        };
        if (!dx_standard_output::inspectSelected(view,
                [&selectedName](std::string_view name, std::uint32_t) {
                    selectedName = name;
                    const UTF8STRING recordName(name.data(), name.size());
                    return DRW_DynamicBlockObject::isDynamicBlockRecName(
                        recordName);
                }, inspectRecord)
            || seen.size() != expected.size())
            return reject("exact staged dynamic bodies and references");
        m_dxfDynamicReplayInspected = true;
        return true;
    } catch (...) {
        return reject("bounded staged inspection");
    }
}

bool dx_iface::inspectDxfAssociativeReplay(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    m_dxfAssociativeReplayInspected = false;
    if (!m_dxfAssociativeReplayPrepared)
        return true;
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "DXF associative replay output rejected: "
                      << reason << '\n';
        return false;
    };
    if (dxfW == nullptr || cData == nullptr)
        return reject("writer/context");
    if (view.version != m_dxfAssociativeReplayVersion)
        return reject("target version");
    if (!hasUnchangedDxfAssociativeReplaySources()) {
        if (cData != m_dxfAssociativeReplayOwner
            || cData->sourceFormat != dx_source_format::DXF
            || cData->importGeneration != m_dxfAssociativeReplayGeneration
            || cData->sourceVersion != m_dxfAssociativeReplayVersion
            || cData->associativeObjects.size()
                != m_dxfAssociativeReplaySources.size()
            || cData->rawAssociativeObjects.size()
                != m_dxfAssociativeReplaySources.size())
            return reject("source import identity/cardinality");
        for (std::size_t index = 0u;
             index < m_dxfAssociativeReplaySources.size(); ++index) {
            const DxfAssociativeReplaySource& source =
                m_dxfAssociativeReplaySources[index];
            if (!associativeDxfReplayModelEqual(
                    source.model, cData->associativeObjects[index])) {
                const DRW_AssociativeObject& actual =
                    cData->associativeObjects[index];
                if (debug)
                    std::cerr << "DXF associative replay changed typed record: "
                              << actual.m_recordName << " handle="
                              << actual.handle << '\n';
                return reject("typed source record changed");
            }
            if (!retainedRawDxfObjectsEqual(
                    source.raw, cData->rawAssociativeObjects[index]))
                return reject("raw source record changed");
        }
        return reject("source snapshot state");
    }
    try {
        std::unordered_map<std::uint32_t,
            const DxfAssociativeReplaySource*> expected;
        expected.reserve(m_dxfAssociativeReplaySources.size());
        for (const DxfAssociativeReplaySource& source :
             m_dxfAssociativeReplaySources)
            if (!expected.emplace(source.raw.handle, &source).second)
                return reject("duplicate source identity");
        std::unordered_set<std::uint32_t> seen;
        seen.reserve(expected.size());
        std::string_view selectedName;
        const auto mapHandle = [this](std::uint32_t source,
                                      std::uint32_t& emitted) {
            emitted = source == 0u || source == DRW::NoHandle
                ? source : dxfW->remapHandle(source);
            if (emitted == 0u || emitted == DRW::NoHandle)
                return source == emitted;
            return dxfW->dxfWriteRecordHandleCount(emitted) == 1u;
        };
        const auto inspectRecord = [&](const dx_standard_output::Shape& shape,
                                       std::string_view body) {
            const auto found = expected.find(shape.handle);
            if (found == expected.end()
                || found->second->raw.name != selectedName
                || !seen.insert(shape.handle).second
                || !dx_standard_output::rawScalarTransportEqual(
                    found->second->raw.groups, body, view, mapHandle,
                    false, DRW::kMaxDxfBinaryPayloadBytes, false,
                    dx_standard_output::RawHandleTransport::ObjectScopes))
                return false;
            return true;
        };
        if (!dx_standard_output::inspectSelected(view,
                [&selectedName](std::string_view name, std::uint32_t) {
                    selectedName = name;
                    return isDxfDynamicReplayAssociativeName(name);
                }, inspectRecord)
            || seen.size() != expected.size())
            return reject("exact staged associative bodies and references");
        m_dxfAssociativeReplayInspected = true;
        return true;
    } catch (...) {
        return reject("bounded staged inspection");
    }
}

bool dx_iface::prepareDwgDynamicBlockOutputSources(bool debug) noexcept {
    m_dwgDynamicBlockOutputSources.clear();
    m_dwgDynamicAssociativeDependencies.clear();
    m_dwgDynamicAssociativeGroups.clear();
    m_dwgDynamicAssociativeOutputProofs.clear();
    m_dwgDynamicBlockSourceFrameSnapshots.clear();
    m_dwgDynamicBlockEntityOutputSources.clear();
    m_dwgDynamicBlockOutputDictionaries.clear();
    m_dwgDynamicBlockOutputBlocks.clear();
    m_dwgDynamicBlockOutputOwners.clear();
    m_dwgDynamicBlockOutputSourceOwner = nullptr;
    m_dwgDynamicBlockOutputGeneration = 0u;
    m_dwgDynamicBlockOutputDictionary = 0u;
    m_dwgDynamicBlockOutputBlock = 0u;
    m_dwgDynamicBlockOutputPrepared = false;
    m_dwgDynamicBlockOutputInspected = false;
    if (cData == nullptr || dxfW == nullptr
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024
        || !cData->dwgReadOutcome.attempted
        || cData->importGeneration == 0u
        || cData->dynamicBlockObjects.empty())
        return true;
    if (!hasCompleteAc1024TitleBlockVisibilityProfile(*cData))
        return prepareDwgDynamicBlockOutputGraphSet(debug);
    const auto reject = [debug](const char* stage) {
        if (debug)
            std::cerr << "dynamic-block output source preparation rejected: "
                      << stage << '\n';
        return false;
    };

    try {
        const DRW_Dictionary* owner = nullptr;
        std::size_t ownerCount = 0u;
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            if (!hasAc1024TitleBlockVisibilityOwnerGraph(
                    *cData, dictionary.handle))
                continue;
            owner = &dictionary;
            ++ownerCount;
        }
        if (ownerCount != 1u || owner == nullptr)
            return reject("unique enhanced-block owner DICTIONARY");

        const DRW_EvaluationGraph* graph = nullptr;
        std::size_t graphCount = 0u;
        for (const DRW_EvaluationGraph& candidate : cData->evaluationGraphs) {
            if (candidate.handle != owner->m_entries[0].m_handle)
                continue;
            graph = &candidate;
            ++graphCount;
        }
        if (graphCount != 1u || graph == nullptr)
            return reject("unique EvaluationGraph target");

        const DRW_Block_Record* block = nullptr;
        std::size_t blockCount = 0u;
        for (const DRW_Block_Record& candidate : cData->blockRecords) {
            if (candidate.handle != owner->parentHandle)
                continue;
            block = &candidate;
            ++blockCount;
        }
        const dx_ifaceBlock* definition = nullptr;
        std::size_t definitionCount = 0u;
        for (const dx_ifaceBlock* candidate : cData->blocks) {
            if (candidate == nullptr || block == nullptr
                || candidate->parentHandle != block->handle
                || candidate->name != block->name)
                continue;
            definition = candidate;
            ++definitionCount;
        }
        if (blockCount != 1u || block == nullptr || definitionCount != 1u
            || definition == nullptr)
            return reject("unique owning BLOCK_RECORD and block definition");

        std::map<std::uint32_t, const DRW_DynamicBlockObject*> objects;
        for (const DRW_DynamicBlockObject& object :
             cData->dynamicBlockObjects) {
            if (!objects.emplace(object.handle, &object).second)
                return reject("unique dynamic-block object identities");
        }
        std::set<std::uint32_t> expectedHandles;
        expectedHandles.insert(graph->handle);
        for (const DRW_EvaluationGraphNode& node : graph->m_nodes)
            if (!expectedHandles.insert(node.m_expressionHandle).second)
                return reject("unique EvaluationGraph expression identities");
        if (!expectedHandles.insert(owner->m_entries[2].m_handle).second
            || expectedHandles.size() != 6u)
            return reject("six selected graph/object handles");

        for (const std::uint32_t handle : expectedHandles) {
            const dx_data::StandardDwgFrameKey key{
                cData->importGeneration, handle};
            if (cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u)
                return true; // Keep partial export available; strict gate refuses.
        }
        const auto identityCount = [this](std::uint32_t handle) {
            return cData->m_opaqueDwgSourceFrameIdentities.count(
                {cData->importGeneration, handle});
        };

        DRW_UnsupportedObject graphFrame;
        std::size_t graphFrameCount = 0u;
        for (const DRW_UnsupportedObject& candidate :
             cData->acdsHistoryDwgFrames) {
            if (candidate.m_handle != graph->handle)
                continue;
            graphFrame = candidate;
            ++graphFrameCount;
        }
        if (graphFrameCount != 1u
            || graphFrame.m_objectType
                != kAc1024TitleBlockEvaluationGraphObjectType
            || graphFrame.m_version != DRW::AC1024
            || graphFrame.m_recordName != "ACAD_EVALUATION_GRAPH"
            || graphFrame.m_className != "AcDbEvalGraph"
            || graphFrame.m_handle != graph->handle
            || graphFrame.m_parentHandle != graph->parentHandle
            || !graphFrame.m_isCustomClass
            || graphFrame.m_isEntity
            || graphFrame.m_rawBytes.size() != graphFrame.m_objectSize
            || graphFrame.m_bodyBitSize
                > static_cast<std::uint64_t>(graphFrame.m_objectSize) * 8u)
            return reject("retained EvaluationGraph ACDS-history source frame");
        m_dwgDynamicBlockSourceFrameSnapshots.emplace(
            graphFrame.m_handle, graphFrame);

        std::map<std::uint32_t, const DRW_DynamicBlockObject*> selected;
        for (const std::uint32_t handle : graph->m_nodes.empty()
                 ? std::vector<std::uint32_t>{}
                 : std::vector<std::uint32_t>{
                       graph->m_nodes[0].m_expressionHandle,
                       graph->m_nodes[1].m_expressionHandle,
                       graph->m_nodes[2].m_expressionHandle,
                       graph->m_nodes[3].m_expressionHandle,
                       owner->m_entries[2].m_handle}) {
            const auto object = objects.find(handle);
            if (object == objects.end()
                || !selected.emplace(handle, object->second).second)
                return reject("unique graph-node object binding");
        }
        if (selected.size() != 5u)
            return reject("five graph-node object records");

        for (const auto& item : selected) {
            const DRW_DynamicBlockObject& object = *item.second;
            int expectedType = 0;
            switch (object.m_kind) {
            case DRW_DynamicBlockObject::Kind::VisibilityParameter:
                expectedType = 513;
                break;
            case DRW_DynamicBlockObject::Kind::Grip:
                expectedType = 514;
                break;
            case DRW_DynamicBlockObject::Kind::GripLocationComponent:
                expectedType = 515;
                break;
            case DRW_DynamicBlockObject::Kind::PurgePreventer:
                expectedType = 519;
                break;
            default:
                return reject("admitted dynamic-block object kind");
            }
            const dx_data::StandardDwgFrameKey key{
                cData->importGeneration, object.handle};
            const auto frame = cData->m_opaqueDwgSourceFrames.find(key);
            if (identityCount(object.handle) != 1u
                || frame == cData->m_opaqueDwgSourceFrames.end()
                || frame->second.m_handle != object.handle
                || frame->second.m_objectType != expectedType
                || frame->second.m_version != DRW::AC1024
                || frame->second.m_recordName != object.m_recordName
                || frame->second.m_parentHandle != object.parentHandle
                || !frame->second.m_isCustomClass
                || frame->second.m_isEntity
                || frame->second.m_rawBytes.size()
                    != frame->second.m_objectSize
                || frame->second.m_bodyBitSize
                    > static_cast<std::uint64_t>(
                           frame->second.m_objectSize) * 8u)
                return reject("retained dynamic-block object source frame");
            if (!m_dwgDynamicBlockSourceFrameSnapshots.emplace(
                    object.handle, frame->second).second)
                return false;

            DwgDynamicBlockOutputSource output;
            output.recordName = object.m_recordName;
            output.ownerHandle = object.parentHandle;
            if (!makeDwgDynamicOutputGroups(object, *dxfW, output.groups)
                || !m_dwgDynamicBlockOutputSources.emplace(
                    object.handle, std::move(output)).second)
                return reject("dynamic-block object output field projection");
        }

        DwgDynamicBlockOutputSource graphOutput;
        graphOutput.recordName = "ACAD_EVALUATION_GRAPH";
        graphOutput.ownerHandle = graph->parentHandle;
        if (!makeDwgDynamicOutputGroups(*graph, *dxfW, graphOutput.groups)
            || !m_dwgDynamicBlockOutputSources.emplace(
                    graph->handle, std::move(graphOutput)).second)
            return reject("EvaluationGraph output field projection");

        const DRW_DynamicBlockObject* visibility = nullptr;
        for (const DRW_DynamicBlockObject& object :
             cData->dynamicBlockObjects) {
            if (object.handle == graph->m_nodes[0].m_expressionHandle
                && object.m_kind
                    == DRW_DynamicBlockObject::Kind::VisibilityParameter) {
                visibility = &object;
                break;
            }
        }
        if (visibility == nullptr || visibility->m_blockHandles.size() != 117u)
            return reject("117 source visibility targets");
        m_dwgDynamicBlockEntityOutputSources.reserve(
            visibility->m_blockHandles.size());
        std::unordered_set<std::uint32_t> entityHandles;
        entityHandles.reserve(visibility->m_blockHandles.size());
        for (const std::uint32_t handle : visibility->m_blockHandles) {
            if (!entityHandles.insert(handle).second)
                return reject("unique visibility target handles");
            const DRW_Entity* entity = nullptr;
            std::size_t matches = 0u;
            for (const DRW_Entity* candidate : definition->ent) {
                if (candidate == nullptr)
                    return false;
                if (candidate->handle != handle)
                    continue;
                entity = candidate;
                ++matches;
            }
            const char* recordName = entity == nullptr
                ? nullptr : commonReferenceRecordName(*entity);
            if (matches != 1u || entity == nullptr || recordName == nullptr)
                return reject("unique emitted visibility target entity identity");
            m_dwgDynamicBlockEntityOutputSources.push_back(
                {handle, block->handle, recordName});
        }

        m_dwgDynamicBlockOutputSourceOwner = cData;
        m_dwgDynamicBlockOutputGeneration = cData->importGeneration;
        m_dwgDynamicBlockOutputDictionary = owner->handle;
        m_dwgDynamicBlockOutputBlock = block->handle;
        m_dwgDynamicBlockOutputPrepared = true;
        if (!hasUnchangedDwgDynamicBlockOutputSources()) {
            return reject("immutable physical source snapshot closure");
        }
        return true;
    } catch (...) {
        m_dwgDynamicBlockOutputSources.clear();
        m_dwgDynamicAssociativeDependencies.clear();
        m_dwgDynamicAssociativeGroups.clear();
        m_dwgDynamicAssociativeOutputProofs.clear();
        m_dwgDynamicBlockSourceFrameSnapshots.clear();
        m_dwgDynamicBlockEntityOutputSources.clear();
        m_dwgDynamicBlockOutputSourceOwner = nullptr;
        m_dwgDynamicBlockOutputGeneration = 0u;
        m_dwgDynamicBlockOutputDictionary = 0u;
        m_dwgDynamicBlockOutputBlock = 0u;
        m_dwgDynamicBlockOutputPrepared = false;
        m_dwgDynamicBlockOutputInspected = false;
        return reject("allocation or source-projection exception");
    }
}

bool dx_iface::prepareDwgDynamicBlockOutputGraphSet(bool debug) noexcept {
    const auto reject = [debug](const char* stage) {
        if (debug)
            std::cerr << "dynamic-block graph-set preparation rejected: "
                      << stage << '\n';
        return false;
    };
    if (cData == nullptr || dxfW == nullptr
        || !hasCompleteAc1024DynamicBlockGraphSet(*cData, debug))
        return reject("complete AC1024 dynamic-block graph set");
    try {
        std::unordered_map<std::uint32_t, std::uint32_t> roleCounts;
        std::unordered_map<std::uint32_t, const DRW_Entity*> entities;
        std::unordered_map<std::uint32_t, std::uint32_t> entityOwners;
        const auto addRole = [&roleCounts](std::uint32_t handle) {
            if (handle == 0u || handle == DRW::NoHandle)
                return false;
            return ++roleCounts[handle] == 1u;
        };
        const auto addEntities = [&entities, &entityOwners, &addRole](
                const std::list<DRW_Entity*>& records,
                std::uint32_t ownerBlock) {
            for (const DRW_Entity* entity : records) {
                if (entity == nullptr || !addRole(entity->handle)
                    || !entities.emplace(entity->handle, entity).second
                    || !entityOwners.emplace(
                        entity->handle, ownerBlock).second)
                    return false;
            }
            return true;
        };
        for (const DRW_DynamicBlockObject& object :
             cData->dynamicBlockObjects)
            if (!addRole(object.handle))
                return reject("unique dynamic-block source identities");
        for (const DRW_EvaluationGraph& graph : cData->evaluationGraphs)
            if (!addRole(graph.handle))
                return reject("unique EvaluationGraph source identities");
        for (const DRW_Dictionary& dictionary : cData->dictionaries)
            if (!addRole(dictionary.handle))
                return reject("unique dictionary source identities");
        for (const DRW_Block_Record& block : cData->blockRecords)
            if (!addRole(block.handle))
                return reject("unique BLOCK_RECORD source identities");
        for (const DRW_AssociativeObject& object :
             cData->dwgAssociativeObjects)
            if (!addRole(object.handle))
                return reject("unique associative source identities");
        for (const DRW_AppId& appId : cData->appIds)
            if (!addRole(appId.handle))
                return reject("unique APPID source identities");
        for (const DRW_Layer& layer : cData->layers)
            if (!addRole(layer.handle))
                return reject("unique LAYER source identities");
        if (cData->mBlock != nullptr
            && !addEntities(cData->mBlock->ent,
                            cData->mBlock->parentHandle))
            return reject("unique model-space entity identities");
        for (const dx_ifaceBlock* block : cData->blocks)
            if (block == nullptr
                || !addEntities(block->ent, block->parentHandle))
                return reject("unique block-definition entity identities");

        const auto findEntry = [](const DRW_Dictionary& dictionary,
                                  std::string_view key)
                -> const DRW_Dictionary::Entry* {
            const auto found = std::find_if(
                dictionary.m_entries.begin(), dictionary.m_entries.end(),
                [key](const DRW_Dictionary::Entry& entry) {
                    return layoutSymbolKey(entry.m_name) == key;
                });
            return found == dictionary.m_entries.end() ? nullptr : &*found;
        };

        std::size_t roots = 0u;
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            const DRW_Dictionary::Entry* graphEntry =
                findEntry(dictionary, "ACAD_ENHANCEDBLOCK");
            if (graphEntry == nullptr)
                continue;
            if (!hasAc1024DynamicBlockOwnerDictionary(
                    *cData, dictionary.handle))
                return reject("validated dynamic-block owner dictionary");
            const DRW_Block_Record* block = nullptr;
            std::size_t blockMatches = 0u;
            for (const DRW_Block_Record& candidate : cData->blockRecords) {
                if (candidate.handle != dictionary.parentHandle)
                    continue;
                block = &candidate;
                ++blockMatches;
            }
            const DRW_EvaluationGraph* graph = nullptr;
            std::size_t graphMatches = 0u;
            for (const DRW_EvaluationGraph& candidate :
                 cData->evaluationGraphs) {
                if (candidate.handle != graphEntry->m_handle)
                    continue;
                graph = &candidate;
                ++graphMatches;
            }
            const DRW_Dictionary::Entry* sortEntry =
                findEntry(dictionary, "ACAD_SORTENTS");
            const DRW_Dictionary::Entry* purgeEntry =
                findEntry(dictionary,
                    "ACDBDYNAMICBLOCKROUNDTRIPPURGEPREVENTER");
            const DRW_Dictionary::Entry* networkEntry =
                findEntry(dictionary, "ACAD_ASSOCNETWORK");
            if (blockMatches != 1u || block == nullptr || graphMatches != 1u
                || graph == nullptr || purgeEntry == nullptr
                || (sortEntry == nullptr && networkEntry == nullptr))
                return reject("unique root graph, block and dictionary entries");

            DwgDynamicBlockOwnerOutputSource route;
            route.blockHandle = block->handle;
            route.graphHandle = graph->handle;
            route.sortEntsHandle = sortEntry == nullptr
                ? 0u : sortEntry->m_handle;
            route.purgeHandle = purgeEntry->m_handle;
            route.blockName = block->name;
            if (networkEntry != nullptr) {
                const DRW_Dictionary* nested = nullptr;
                std::size_t nestedMatches = 0u;
                for (const DRW_Dictionary& candidate : cData->dictionaries) {
                    if (candidate.handle != networkEntry->m_handle)
                        continue;
                    nested = &candidate;
                    ++nestedMatches;
                }
                if (nestedMatches != 1u || nested == nullptr
                    || nested->parentHandle != dictionary.handle
                    || nested->m_entries.size() != 1u
                    || layoutSymbolKey(nested->m_entries.front().m_name)
                        != "ACAD_ASSOCNETWORK")
                    return reject("nested associative-network dictionary route");
                route.nestedNetworkDictionaryHandle = nested->handle;
                if (!m_dwgDynamicBlockOutputDictionaries.emplace(
                        nested->handle, nested->parentHandle).second)
                    return reject("unique nested dictionary identity");
            }
            if (!m_dwgDynamicBlockOutputOwners.emplace(
                    dictionary.handle, route).second
                || !m_dwgDynamicBlockOutputDictionaries.emplace(
                    dictionary.handle, block->handle).second
                || !m_dwgDynamicBlockOutputBlocks.emplace(
                    block->handle, block->name).second)
                return reject("unique root dictionary/block routes");
            ++roots;
        }
        if (roots != cData->evaluationGraphs.size()
            || roots != m_dwgDynamicBlockOutputOwners.size()
            || roots == 0u)
            return reject("one validated owner route per EvaluationGraph");

        std::map<std::uint32_t, const DRW_DynamicBlockObject*> objects;
        for (const DRW_DynamicBlockObject& object :
             cData->dynamicBlockObjects)
            if (!objects.emplace(object.handle, &object).second)
                return reject("unique dynamic-block object map");

        // Freeze the dynamic-parameter associative callbacks alongside the
        // dynamic objects they connect. The dimension-dependency proof below
        // intentionally covers only dimension bodies; these parameter bodies
        // use BLOCKPARAMDEPENDENCYBODY and need their own role bindings.
        std::unordered_map<std::uint32_t,
                           const DRW_AssociativeObject*> associative;
        associative.reserve(cData->dwgAssociativeObjects.size());
        for (const DRW_AssociativeObject& object :
             cData->dwgAssociativeObjects)
            if (!associative.emplace(object.handle, &object).second)
                return reject("unique dynamic associative object map");
        std::unordered_set<std::uint32_t> dynamicBodyHandles;
        for (const DRW_AssociativeObject& dependency :
             cData->dwgAssociativeObjects) {
            if (!asciiIdentifierEquals(dependency.m_recordName,
                                       "ACDBASSOCDEPENDENCY"))
                continue;
            const auto body = objects.find(
                dependency.m_dependencyBodyHandle);
            if (body == objects.end()
                || body->second->m_kind
                    != DRW_DynamicBlockObject::Kind::ParameterDependencyBody)
                continue;
            const auto parameter = objects.find(
                dependency.m_dependencyHandle);
            if (dependency.parentHandle == 0u
                || dependency.parentHandle >
                    (std::numeric_limits<std::uint32_t>::max)())
                return reject("dynamic dependency owning group handle range");
            const auto owner = associative.find(
                static_cast<std::uint32_t>(dependency.parentHandle));
            const DRW_DynamicBlockObject& bodySource = *body->second;
            const bool parameterProfile = parameter != objects.end()
                && parameter->second->m_bodyFullyDecoded
                && parameter->second->m_evalExprParsed
                && parameter->second->m_elementParsed
                && (parameter->second->m_kind
                        == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
                    || parameter->second->m_kind
                        == DRW_DynamicBlockObject::Kind::VerticalConstraintParameter);
            const bool bodyProfile = bodySource.m_recordName
                    == "BLOCKPARAMDEPENDENCYBODY"
                && bodySource.m_bodyFullyDecoded
                && bodySource.parentHandle == dependency.handle
                && bodySource.m_adbVersion == 1
                && bodySource.m_dimensionBaseVersion == 1
                && bodySource.m_classVersion == 0
                && !bodySource.m_dependencyName.empty()
                && bodySource.xDictHandle == 0u
                && bodySource.appData.empty()
                && bodySource.extData.empty()
                && bodySource.reactorHandles.empty();
            if (!parameterProfile || !bodyProfile
                || dependency.tType != DRW::ASSOCIATIVEOBJECT
                || !dependency.m_dependencyFieldsParsed
                || !dependency.m_dependencyWireComplete
                || dependency.m_classVersion != 1u
                || dependency.m_status != 0
                || dependency.m_dependencyOrder != 0
                || dependency.m_dependencyIsRead
                || !dependency.m_dependencyIsWrite
                || dependency.m_dependencyIsAttachedToObject
                || !dependency.m_dependencyIsDelegatingToOwningAction
                || dependency.m_dependencyNamePresent
                || !dependency.m_dependencyName.empty()
                || dependency.xDictHandle != 0u
                || !dependency.appData.empty()
                || !dependency.extData.empty()
                || !dependency.reactorHandles.empty()
                || owner == associative.end()
                || !asciiIdentifierEquals(owner->second->m_recordName,
                    "ACDBASSOC2DCONSTRAINTGROUP")
                || !owner->second->m_constraintGroupBodyParsed
                || !owner->second->m_constraintActionsParsed
                || std::count(owner->second->m_constraintActions.begin(),
                    owner->second->m_constraintActions.end(),
                    dependency.handle) != 1
                || !dynamicBodyHandles.insert(
                    dependency.m_dependencyBodyHandle).second)
                return reject("dynamic parameter dependency/body/group profile");

            const auto groupInsert = m_dwgDynamicAssociativeGroups.emplace(
                owner->first, *owner->second);
            if (!groupInsert.second
                && !associativeConstraintGroupSourceModelEqual(
                    groupInsert.first->second, *owner->second))
                return reject("consistent dynamic dependency constraint-group source");
            DwgDynamicAssociativeDependencySource source;
            source.dependency = dependency;
            source.constraintGroup = *owner->second;
            source.dependencyBodyHandle = bodySource.handle;
            source.parameterHandle = parameter->second->handle;
            if (!m_dwgDynamicAssociativeDependencies.emplace(
                    dependency.handle, std::move(source)).second)
                return reject("unique dynamic dependency source identity");
        }
        if (m_dwgDynamicAssociativeDependencies.empty()
            != m_dwgDynamicAssociativeGroups.empty())
            return reject("complete dynamic dependency/group source set");

        for (const auto& root : m_dwgDynamicBlockOutputOwners) {
            const auto graph = std::find_if(
                cData->evaluationGraphs.begin(), cData->evaluationGraphs.end(),
                [&root](const DRW_EvaluationGraph& candidate) {
                    return candidate.handle == root.second.graphHandle;
                });
            if (graph == cData->evaluationGraphs.end())
                return reject("root EvaluationGraph snapshot");
            DRW_UnsupportedObject graphFrame;
            std::size_t graphFrameMatches = 0u;
            for (const DRW_UnsupportedObject& candidate :
                 cData->acdsHistoryDwgFrames) {
                if (candidate.m_handle != graph->handle)
                    continue;
                graphFrame = candidate;
                ++graphFrameMatches;
            }
            if (graphFrameMatches != 1u || graphFrame.m_objectType == 0
                || graphFrame.m_version != DRW::AC1024
                || graphFrame.m_recordName != "ACAD_EVALUATION_GRAPH"
                || graphFrame.m_className != "AcDbEvalGraph"
                || graphFrame.m_handle != graph->handle
                || graphFrame.m_parentHandle != graph->parentHandle
                || !graphFrame.m_isCustomClass || graphFrame.m_isEntity
                || graphFrame.m_rawBytes.size() != graphFrame.m_objectSize
                || graphFrame.m_bodyBitSize
                    > static_cast<std::uint64_t>(graphFrame.m_objectSize) * 8u
                || cData->m_opaqueDwgSourceFrameIdentities.count(
                       {cData->importGeneration, graph->handle}) != 1u
                || !m_dwgDynamicBlockSourceFrameSnapshots.emplace(
                    graph->handle, graphFrame).second)
                return reject("retained physical EvaluationGraph source frame");
            DwgDynamicBlockOutputSource graphOutput;
            graphOutput.recordName = "ACAD_EVALUATION_GRAPH";
            graphOutput.ownerHandle = graph->parentHandle;
            if (!makeDwgDynamicOutputGroups(
                    *graph, *dxfW, graphOutput.groups)
                || !m_dwgDynamicBlockOutputSources.emplace(
                    graph->handle, std::move(graphOutput)).second)
                return reject("EvaluationGraph output-field projection");
        }

        std::unordered_set<std::uint32_t> referencedEntities;
        referencedEntities.reserve(cData->dynamicBlockObjects.size() * 4u);
        for (const DRW_DynamicBlockObject& object :
             cData->dynamicBlockObjects) {
            if (object.m_kind
                    == DRW_DynamicBlockObject::Kind::VisibilityParameter) {
                const auto graphRoute = std::find_if(
                    m_dwgDynamicBlockOutputOwners.begin(),
                    m_dwgDynamicBlockOutputOwners.end(),
                    [&object](const auto& owner) {
                        return owner.second.graphHandle == object.parentHandle;
                    });
                if (graphRoute == m_dwgDynamicBlockOutputOwners.end())
                    return reject("visibility parameter graph owner route");
                const auto collectEntity = [&](std::uint32_t handle) {
                    if (handle == 0u || handle == DRW::NoHandle)
                        return false;
                    const auto entity = entities.find(handle);
                    const auto entityOwner = entityOwners.find(handle);
                    if (entity == entities.end()
                        || entityOwner == entityOwners.end()
                        || entityOwner->second != graphRoute->second.blockHandle)
                        return false;
                    referencedEntities.insert(handle);
                    return true;
                };
                for (const std::uint32_t handle : object.m_blockHandles)
                    if (!collectEntity(handle))
                        return reject("visibility flat block entity target");
                for (const auto& state : object.m_stateBlockHandles)
                    for (const std::uint32_t handle : state)
                        if (!collectEntity(handle))
                            return reject("visibility-state block entity target");
                for (const auto& state : object.m_stateParameterHandles)
                    for (const std::uint32_t handle : state) {
                        const auto target = objects.find(handle);
                        if (target == objects.end()
                            || target->second->parentHandle
                                != object.parentHandle)
                            return reject("visibility-state parameter target");
                    }
            }

            const dx_data::StandardDwgFrameKey key{
                cData->importGeneration, object.handle};
            const auto frame = cData->m_opaqueDwgSourceFrames.find(key);
            if (cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u
                || frame == cData->m_opaqueDwgSourceFrames.end()
                || frame->second.m_handle != object.handle
                || frame->second.m_recordName != object.m_recordName
                || frame->second.m_parentHandle != object.parentHandle
                || frame->second.m_version != DRW::AC1024
                || !frame->second.m_isCustomClass
                || frame->second.m_isEntity
                || frame->second.m_rawBytes.size()
                    != frame->second.m_objectSize
                || frame->second.m_bodyBitSize
                    > static_cast<std::uint64_t>(
                           frame->second.m_objectSize) * 8u
                || !m_dwgDynamicBlockSourceFrameSnapshots.emplace(
                    object.handle, frame->second).second)
                return reject("retained dynamic-block object source frame");
            DwgDynamicBlockOutputSource output;
            output.recordName = object.m_recordName;
            output.ownerHandle = object.parentHandle;
            std::string projectionFailure;
            const bool outputFieldsBuilt = makeDwgDynamicOutputGroups(
                object, *dxfW, output.groups, &projectionFailure);
            const bool outputSourceInserted = outputFieldsBuilt
                && m_dwgDynamicBlockOutputSources.emplace(
                    object.handle, std::move(output)).second;
            if (!outputSourceInserted) {
                if (debug)
                    std::cerr << "dynamic-block projection detail: record="
                              << object.m_recordName << " handle="
                              << object.handle << " kind="
                              << static_cast<unsigned>(object.m_kind)
                              << " body-decoded="
                              << (object.m_bodyFullyDecoded ? 1 : 0)
                              << " fields-built="
                              << (outputFieldsBuilt ? 1 : 0)
                              << " reason=" << projectionFailure << '\n';
                return reject("dynamic-block object output-field projection");
            }
        }
        for (const std::uint32_t handle : referencedEntities) {
            const auto entity = entities.find(handle);
            const auto owner = entityOwners.find(handle);
            if (entity == entities.end() || owner == entityOwners.end())
                return reject("unique visibility entity source");
            const char* recordName = commonReferenceRecordName(*entity->second);
            if (recordName == nullptr)
                return reject("visibility entity DXF identity");
            m_dwgDynamicBlockEntityOutputSources.push_back(
                {handle, owner->second, recordName});
        }

        m_dwgDynamicBlockOutputSourceOwner = cData;
        m_dwgDynamicBlockOutputGeneration = cData->importGeneration;
        m_dwgDynamicBlockOutputPrepared = true;
        m_dwgDynamicBlockOutputInspected = false;
        if (!hasUnchangedDwgDynamicBlockOutputGraphSet())
            return reject("immutable graph-set source snapshot closure");
        return true;
    } catch (...) {
        m_dwgDynamicBlockOutputSources.clear();
        m_dwgDynamicAssociativeDependencies.clear();
        m_dwgDynamicAssociativeGroups.clear();
        m_dwgDynamicAssociativeOutputProofs.clear();
        m_dwgDynamicBlockSourceFrameSnapshots.clear();
        m_dwgDynamicBlockEntityOutputSources.clear();
        m_dwgDynamicBlockOutputDictionaries.clear();
        m_dwgDynamicBlockOutputBlocks.clear();
        m_dwgDynamicBlockOutputOwners.clear();
        m_dwgDynamicBlockOutputSourceOwner = nullptr;
        m_dwgDynamicBlockOutputGeneration = 0u;
        m_dwgDynamicBlockOutputPrepared = false;
        m_dwgDynamicBlockOutputInspected = false;
        return reject("graph-set source-projection exception");
    }
}

bool dx_iface::hasUnchangedDwgDynamicAssociativeSources() const noexcept {
    if (m_dwgDynamicAssociativeDependencies.empty())
        return m_dwgDynamicAssociativeGroups.empty()
            && m_dwgDynamicAssociativeOutputProofs.empty();
    if (cData == nullptr || dxfW == nullptr
        || cData != m_dwgDynamicBlockOutputSourceOwner
        || cData->importGeneration != m_dwgDynamicBlockOutputGeneration
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024)
        return false;
    try {
        std::unordered_map<std::uint32_t, const DRW_AssociativeObject*> objects;
        objects.reserve(cData->dwgAssociativeObjects.size());
        for (const DRW_AssociativeObject& object :
             cData->dwgAssociativeObjects)
            if (!objects.emplace(object.handle, &object).second)
                return false;
        std::unordered_map<std::uint32_t, const DRW_DynamicBlockObject*> dynamic;
        dynamic.reserve(cData->dynamicBlockObjects.size());
        for (const DRW_DynamicBlockObject& object :
             cData->dynamicBlockObjects)
            if (!dynamic.emplace(object.handle, &object).second)
                return false;

        std::size_t dynamicDependencyCount = 0u;
        std::unordered_set<std::uint32_t> groups;
        std::unordered_set<std::uint32_t> bodies;
        groups.reserve(m_dwgDynamicAssociativeGroups.size());
        bodies.reserve(m_dwgDynamicAssociativeDependencies.size());
        for (const DRW_AssociativeObject& dependency :
             cData->dwgAssociativeObjects) {
            if (!asciiIdentifierEquals(dependency.m_recordName,
                                       "ACDBASSOCDEPENDENCY"))
                continue;
            const auto body = dynamic.find(
                dependency.m_dependencyBodyHandle);
            if (body == dynamic.end()
                || body->second->m_kind
                    != DRW_DynamicBlockObject::Kind::ParameterDependencyBody)
                continue;
            ++dynamicDependencyCount;
            const auto snapshot = m_dwgDynamicAssociativeDependencies.find(
                dependency.handle);
            const auto parameter = dynamic.find(
                dependency.m_dependencyHandle);
            const auto group = objects.find(
                static_cast<std::uint32_t>(dependency.parentHandle));
            const auto groupSnapshot = m_dwgDynamicAssociativeGroups.find(
                group == objects.end() ? 0u : group->first);
            if (snapshot == m_dwgDynamicAssociativeDependencies.end()
                || parameter == dynamic.end() || group == objects.end()
                || groupSnapshot == m_dwgDynamicAssociativeGroups.end()
                || !associativeDimensionDependencySourceModelEqual(
                    snapshot->second.dependency, dependency)
                || !associativeConstraintGroupSourceModelEqual(
                    groupSnapshot->second, *group->second)
                || snapshot->second.dependencyBodyHandle
                    != dependency.m_dependencyBodyHandle
                || snapshot->second.parameterHandle
                    != dependency.m_dependencyHandle
                || body->second->parentHandle != dependency.handle
                || body->second->m_recordName != "BLOCKPARAMDEPENDENCYBODY"
                || !body->second->m_bodyFullyDecoded
                || (parameter->second->m_kind
                        != DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
                    && parameter->second->m_kind
                        != DRW_DynamicBlockObject::Kind::VerticalConstraintParameter)
                || !parameter->second->m_bodyFullyDecoded
                || !parameter->second->m_evalExprParsed
                || !parameter->second->m_elementParsed
                || !asciiIdentifierEquals(group->second->m_recordName,
                    "ACDBASSOC2DCONSTRAINTGROUP")
                || std::count(group->second->m_constraintActions.begin(),
                    group->second->m_constraintActions.end(),
                    dependency.handle) != 1
                || !bodies.insert(body->first).second)
                return false;
            groups.insert(group->first);
            const auto bodyOutput = m_dwgDynamicBlockOutputSources.find(
                body->first);
            const auto parameterOutput = m_dwgDynamicBlockOutputSources.find(
                parameter->first);
            if (bodyOutput == m_dwgDynamicBlockOutputSources.end()
                || bodyOutput->second.recordName
                    != "BLOCKPARAMDEPENDENCYBODY"
                || parameterOutput == m_dwgDynamicBlockOutputSources.end()
                || parameterOutput->second.recordName
                    != parameter->second->m_recordName)
                return false;
            for (const std::uint32_t peerHandle : {
                    dependency.m_readDependencyHandle,
                    dependency.m_writeDependencyHandle,
                    dependency.m_dependencyNodeHandle}) {
                if (peerHandle == 0u)
                    continue;
                const auto peer = objects.find(peerHandle);
                if (peer == objects.end()
                    || !asciiIdentifierEquals(
                        peer->second->m_recordName,
                        "ACDBASSOCDEPENDENCY")
                    || peer->second->m_dependencyHandle
                        != dependency.m_dependencyHandle)
                    return false;
            }
        }
        if (dynamicDependencyCount
                != m_dwgDynamicAssociativeDependencies.size()
            || groups.size() != m_dwgDynamicAssociativeGroups.size()
            || bodies.size() != dynamicDependencyCount)
            return false;
        for (const auto& source : m_dwgDynamicAssociativeGroups) {
            const auto current = objects.find(source.first);
            if (current == objects.end()
                || !associativeConstraintGroupSourceModelEqual(
                    source.second, *current->second))
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasUnchangedDwgDynamicBlockOutputSources() const noexcept {
    if (!m_dwgDynamicBlockOutputOwners.empty())
        return hasUnchangedDwgDynamicBlockOutputGraphSet();
    if (!m_dwgDynamicBlockOutputPrepared)
        return m_dwgDynamicBlockOutputSources.empty()
            && m_dwgDynamicBlockSourceFrameSnapshots.empty()
            && m_dwgDynamicBlockEntityOutputSources.empty()
            && m_dwgDynamicBlockOutputSourceOwner == nullptr
            && m_dwgDynamicBlockOutputGeneration == 0u
            && m_dwgDynamicBlockOutputDictionary == 0u
            && m_dwgDynamicBlockOutputBlock == 0u;
    if (cData == nullptr || cData != m_dwgDynamicBlockOutputSourceOwner
        || cData->importGeneration != m_dwgDynamicBlockOutputGeneration
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024
        || !cData->dwgReadOutcome.attempted
        || cData->acdsHistoryDwgFrameCaptureFailed
        || cData->dynamicBlockCaptureFailed
        || !hasCompleteAc1024TitleBlockVisibilityProfile(*cData)
        || m_dwgDynamicBlockOutputSources.size() != 6u
        || m_dwgDynamicBlockSourceFrameSnapshots.size() != 6u
        || m_dwgDynamicBlockEntityOutputSources.size() != 117u
        || m_dwgDynamicBlockOutputDictionary == 0u
        || m_dwgDynamicBlockOutputBlock == 0u)
        return false;
    try {
        const DRW_Dictionary* owner = nullptr;
        std::size_t ownerMatches = 0u;
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            if (dictionary.handle != m_dwgDynamicBlockOutputDictionary)
                continue;
            owner = &dictionary;
            ++ownerMatches;
        }
        if (ownerMatches != 1u || owner == nullptr
            || owner->parentHandle != m_dwgDynamicBlockOutputBlock
            || !hasAc1024TitleBlockVisibilityOwnerGraph(
                *cData, m_dwgDynamicBlockOutputDictionary))
            return false;
        const DRW_Block_Record* ownerBlock = nullptr;
        std::size_t ownerBlockMatches = 0u;
        for (const DRW_Block_Record& block : cData->blockRecords) {
            if (block.handle != m_dwgDynamicBlockOutputBlock)
                continue;
            ownerBlock = &block;
            ++ownerBlockMatches;
        }
        if (ownerBlockMatches != 1u || ownerBlock == nullptr
            || ownerBlock->name != "Title_Block-ARCH"
            || ownerBlock->xDictHandle != owner->handle)
            return false;
        const DRW_EvaluationGraph* graph = nullptr;
        std::size_t graphMatches = 0u;
        for (const DRW_EvaluationGraph& candidate : cData->evaluationGraphs) {
            if (candidate.handle != owner->m_entries[0].m_handle)
                continue;
            graph = &candidate;
            ++graphMatches;
        }
        if (graphMatches != 1u || graph == nullptr
            || graph->parentHandle != owner->handle)
            return false;
        std::set<std::uint32_t> sourceHandles;
        for (const auto& source : m_dwgDynamicBlockOutputSources) {
            if (source.first == 0u || source.first == DRW::NoHandle
                || source.second.recordName.empty()
                || source.second.ownerHandle == 0u
                || source.second.ownerHandle == DRW::NoHandle
                || !sourceHandles.insert(source.first).second
                || cData->m_opaqueDwgSourceFrameIdentities.count(
                       {cData->importGeneration, source.first}) != 1u)
                return false;
        }
        std::set<std::uint32_t> expectedHandles{graph->handle};
        for (const DRW_EvaluationGraphNode& node : graph->m_nodes)
            if (!expectedHandles.insert(node.m_expressionHandle).second)
                return false;
        if (!expectedHandles.insert(owner->m_entries[2].m_handle).second
            || expectedHandles != sourceHandles)
            return false;
        for (const auto& source : m_dwgDynamicBlockOutputSources) {
            if (source.first == graph->handle) {
                if (source.second.recordName != "ACAD_EVALUATION_GRAPH"
                    || source.second.ownerHandle != graph->parentHandle)
                    return false;
                continue;
            }
            const DRW_DynamicBlockObject* object = nullptr;
            std::size_t objectMatches = 0u;
            for (const DRW_DynamicBlockObject& candidate :
                 cData->dynamicBlockObjects) {
                if (candidate.handle != source.first)
                    continue;
                object = &candidate;
                ++objectMatches;
            }
            if (objectMatches != 1u || object == nullptr
                || object->m_recordName != source.second.recordName
                || object->parentHandle != source.second.ownerHandle)
                return false;
        }
        std::size_t genericDynamicFrames = 0u;
        for (const auto& item : cData->m_opaqueDwgSourceFrames) {
            if (item.first.first != cData->importGeneration)
                continue;
            const DRW_UnsupportedObject& frame = item.second;
            if (frame.m_objectType < 513 || frame.m_objectType > 519)
                continue;
            if (sourceHandles.count(frame.m_handle) != 1u)
                return false;
            ++genericDynamicFrames;
        }
        if (genericDynamicFrames != 5u)
            return false;

        for (const auto& snapshot : m_dwgDynamicBlockSourceFrameSnapshots) {
            const dx_data::StandardDwgFrameKey key{
                cData->importGeneration, snapshot.first};
            if (snapshot.first == 0u || snapshot.first == DRW::NoHandle
                || snapshot.second.m_handle != snapshot.first
                || cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u)
                return false;
            const DRW_UnsupportedObject* current = nullptr;
            std::size_t matches = 0u;
            if (snapshot.second.m_objectType
                == kAc1024TitleBlockEvaluationGraphObjectType) {
                for (const DRW_UnsupportedObject& frame :
                     cData->acdsHistoryDwgFrames) {
                    if (frame.m_handle != snapshot.first)
                        continue;
                    current = &frame;
                    ++matches;
                }
            } else {
                const auto frame = cData->m_opaqueDwgSourceFrames.find(key);
                if (frame != cData->m_opaqueDwgSourceFrames.end()) {
                    current = &frame->second;
                    matches = 1u;
                }
            }
            if (matches != 1u || current == nullptr
                || !sameOpaqueDwgSourceFrame(snapshot.second, *current))
                return false;
        }

        const DRW_DynamicBlockObject* visibility = nullptr;
        for (const DRW_DynamicBlockObject& object : cData->dynamicBlockObjects) {
            if (object.m_kind
                    != DRW_DynamicBlockObject::Kind::VisibilityParameter)
                continue;
            if (visibility != nullptr)
                return false;
            visibility = &object;
        }
        if (visibility == nullptr
            || visibility->m_blockHandles.size()
                != m_dwgDynamicBlockEntityOutputSources.size())
            return false;
        std::set<std::uint32_t> entityHandles;
        for (const DwgDynamicBlockEntityOutputSource& expected :
             m_dwgDynamicBlockEntityOutputSources) {
            if (expected.handle == 0u || expected.handle == DRW::NoHandle
                || expected.recordName.empty()
                || !entityHandles.insert(expected.handle).second
                || std::find(visibility->m_blockHandles.begin(),
                             visibility->m_blockHandles.end(), expected.handle)
                    == visibility->m_blockHandles.end())
                return false;
        }
        return entityHandles.size() == visibility->m_blockHandles.size();
    } catch (...) {
        return false;
    }
}
