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

bool makeDwgDynamicGripGroups(const DRW_DynamicBlockObject& source,
        std::vector<DRW_Variant>& groups, std::string* failure, bool& handled) {
    handled = true;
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
    handled = false;
    return false;
}

bool makeDwgDynamicActionOrVisibilityGroups(const DRW_DynamicBlockObject& source,
        dxfRW& writer, std::vector<DRW_Variant>& groups) {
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
    bool gripHandled = false;
    const bool gripResult = makeDwgDynamicGripGroups(source,groups,failure,gripHandled);
    if (gripHandled) return gripResult;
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
    return makeDwgDynamicActionOrVisibilityGroups(source,writer,groups);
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
