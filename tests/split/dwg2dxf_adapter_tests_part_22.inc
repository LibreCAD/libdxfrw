#include <cstdlib>
#include "dx_iface.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"
#include "intern/dxflayout.h"
#include "intern/dwgbufferw.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgsortentsdiagnostic.h"
#include "intern/drw_textcodec.h"
#include "libdxfrw.h"
#include "libdwgr.h"
#include "../xrecord_test_helpers.h"
#include "../appid_test_helpers.h"
#include "../layer_test_helpers.h"
#include "../material_dwg_test_helpers.h"
#include "intern/dxfmaterial.h"
#include "dx_raster_output.h"
#include "dx_standard_output.h"
#include "dx_symbol_output.h"
#include "dx_ac1024_material_eed_wire.h"
#include "dx_ac1024_byblock_material_wire.h"
#include "dx_ac1024_aerial_tile_wire.h"
#include "dx_ac1024_aerial_fbxasset_wire.h"
#include "dx_ac1024_aerial_advmaterial_wire.h"
#include "../independent_dxf_scalar_walker.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <charconv>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>
namespace {
struct TableStyleNestedRawNetState {
    bool binary = false;
    std::uint64_t nonce = 0;
    std::filesystem::path output;
    std::filesystem::path rejectedOutput;
    std::filesystem::path divergentOutput;
    std::filesystem::path coreEditOutput;
    std::filesystem::path absentCoreSlotOutput;
    std::filesystem::path sparseBorderOutput;
    std::filesystem::path absentBorderSlotOutput;
    std::filesystem::path absentValueTypeSlotOutput;
    std::filesystem::path descriptionEditOutput;
    std::filesystem::path invalidDescriptionOutput;
    dx_data* readback = nullptr;
    std::vector<std::pair<std::string, std::string>>* order = nullptr;
    std::vector<UTF8STRING> expectedRawValues;
    std::vector<DRW_Variant> expectedEmittedGroups;
    std::vector<UTF8STRING> expectedEmittedRawValues;
    std::uint32_t nestedStyleOutputHandle = 0;
    std::uint32_t followingStyleOutputHandle = 0;
    dx_data coreEditedReadback;
    std::error_code ignored;
};

std::filesystem::path tableStyleNestedRawNetPath(
        bool binary, std::uint64_t nonce, const char* suffix) {
    return std::filesystem::temp_directory_path()
        / (std::string("libdxfrw-tablestyle-raw-net-")
           + std::to_string(nonce) + suffix
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
}

bool sameTableStyleGroups(const std::vector<DRW_Variant>& expected,
                          const std::vector<DRW_Variant>& actual) {
    if (expected.size() != actual.size())
        return false;
    for (std::size_t index = 0; index < expected.size(); ++index) {
        const DRW_Variant& left = expected[index];
        const DRW_Variant& right = actual[index];
        if (left.code() != right.code() || left.type() != right.type())
            return false;
        switch (left.type()) {
        case DRW_Variant::STRING:
            if (left.c_str() == nullptr || right.c_str() == nullptr
                || std::string(left.c_str()) != right.c_str())
                return false;
            break;
        case DRW_Variant::INTEGER:
            if (left.i_val() != right.i_val())
                return false;
            break;
        case DRW_Variant::INTEGER64:
            if (left.i64_val() != right.i64_val())
                return false;
            break;
        case DRW_Variant::DOUBLE:
            if (left.d_val() != right.d_val())
                return false;
            break;
        default:
            return false;
        }
    }
    return true;
}

std::size_t tableStyleRawGroupIndex(
        const std::vector<DRW_Variant>& groups, int code,
        std::size_t occurrence) {
    for (std::size_t index = 0; index < groups.size(); ++index) {
        if (groups[index].code() != code)
            continue;
        if (occurrence == 0u)
            return index;
        --occurrence;
    }
    return groups.size();
}

bool validateTableStyleNestedRawNetEmission(
        TableStyleNestedRawNetState& state,
        const std::vector<DRW_Variant>& expectedGroups,
        const std::vector<UTF8STRING>& expectedRawValues) {
    const bool binary = state.binary;
    dx_data& readback = *state.readback;
    std::vector<std::pair<std::string, std::string>>& order = *state.order;
    const DRW_RawDxfObject& captured = readback.rawTableStyles.front();
    state.nestedStyleOutputHandle = captured.handle;
    state.followingStyleOutputHandle = readback.rawTableStyles.back().handle;
    state.expectedRawValues = expectedRawValues;
    state.expectedEmittedGroups = expectedGroups;
    state.expectedEmittedRawValues = expectedRawValues;
    if (!state.expectedEmittedGroups.empty()
        && state.expectedEmittedGroups.front().code() == 5) {
        state.expectedEmittedGroups.front() = DRW_Variant(
            5, DRW::toHexStr(state.nestedStyleOutputHandle));
        state.expectedEmittedRawValues.front() =
            DRW::toHexStr(state.nestedStyleOutputHandle);
    }
    if (state.nestedStyleOutputHandle == 0u
        || state.nestedStyleOutputHandle == DRW::NoHandle
        || state.nestedStyleOutputHandle != readback.tables.front().m_tableStyleHandle
        || !sameTableStyleGroups(state.expectedEmittedGroups, captured.groups)
        || (binary
            ? captured.hasRawValues
            : (!captured.hasRawValues
               || captured.rawValues != state.expectedEmittedRawValues)))
        return fail("nested TABLESTYLE payload changed or emitted identity was not rebound");

    const auto indexOf = [&order](std::uint32_t handle) {
        const std::string text = std::to_string(handle);
        const auto found = std::find_if(order.begin(), order.end(),
            [&text](const auto& item) {
                return item.first == "TABLESTYLE" && item.second == text;
            });
        return found == order.end() ? order.size()
            : static_cast<std::size_t>(std::distance(order.begin(), found));
    };
    const std::size_t nestedStyleIndex = indexOf(state.nestedStyleOutputHandle);
    const std::size_t followingObjectIndex =
        indexOf(state.followingStyleOutputHandle);
    if (nestedStyleIndex == order.size()
        || followingObjectIndex == order.size()
        || followingObjectIndex <= nestedStyleIndex
        || state.followingStyleOutputHandle == 0u
        || state.followingStyleOutputHandle == DRW::NoHandle
        || state.followingStyleOutputHandle == state.nestedStyleOutputHandle)
        return fail("following TABLESTYLE OBJECT sentinel lost ordering or identity");
    return true;
}

bool editTableStyleNestedRawNetCore(TableStyleNestedRawNetState& state) {
    const bool binary = state.binary;
    const std::filesystem::path& coreEditOutput = state.coreEditOutput;
    const std::filesystem::path& absentCoreSlotOutput = state.absentCoreSlotOutput;
    dx_data& readback = *state.readback;
    std::error_code& ignored = state.ignored;
    const std::vector<DRW_Variant>& expectedEmittedGroups =
        state.expectedEmittedGroups;
    const std::vector<UTF8STRING>& expectedEmittedRawValues =
        state.expectedEmittedRawValues;
    const std::uint32_t nestedStyleOutputHandle =
        state.nestedStyleOutputHandle;
    dx_data& coreEditedReadback = state.coreEditedReadback;
    const std::vector<UTF8STRING>& expectedRawValues = state.expectedRawValues;
    if (std::filesystem::exists(coreEditOutput)
        || std::filesystem::exists(absentCoreSlotOutput))
        return fail("TABLESTYLE core-edit scratch path already exists");
    DRW_TableStyle& editedSourceStyle = readback.tableStyles.front();
    editedSourceStyle.m_flowDirection = 1;
    editedSourceStyle.m_flags = 5;
    editedSourceStyle.m_horizontalCellMargin = 0.07;
    editedSourceStyle.m_verticalCellMargin = 0.09;
    editedSourceStyle.m_titleSuppressed = true;
    editedSourceStyle.m_headerSuppressed = true;
    editedSourceStyle.m_rowStyles[0].m_textHeight = 1.75;
    editedSourceStyle.m_rowStyles[0].m_textAlignment = 4;
    editedSourceStyle.m_rowStyles[0].m_textColor = 18;
    editedSourceStyle.m_rowStyles[0].m_fillColor = 23;
    editedSourceStyle.m_rowStyles[0].m_hasBackgroundColor = true;
    editedSourceStyle.m_rowStyles[0].m_valueDataType = 2;
    editedSourceStyle.m_rowStyles[0].m_valueUnitType = 8;
    for (std::size_t borderIndex = 0; borderIndex < 6u; ++borderIndex) {
        editedSourceStyle.m_rowStyles[0].m_borders[borderIndex].m_lineWeight =
            18 + static_cast<int>(borderIndex);
        editedSourceStyle.m_rowStyles[0].m_borders[borderIndex].m_visible =
            static_cast<int>(borderIndex % 2u);
        editedSourceStyle.m_rowStyles[0].m_borders[borderIndex].m_color =
            9 + static_cast<int>(borderIndex);
    }
    dx_iface coreEditWriter;
    coreEditWriter.cData = &readback;
    coreEditWriter.currentBlock = readback.mBlock;
    const bool coreEditExported = coreEditWriter.fileExport(
        coreEditOutput.string(), DRW::AC1027, binary, &readback, false);
    dx_iface coreEditReader;
    const bool coreEditImported = coreEditExported
        && coreEditReader.fileImport(coreEditOutput.string(),
                                     &coreEditedReadback, false);
    std::filesystem::remove(coreEditOutput, ignored);

    std::vector<DRW_Variant> expectedEditedGroups = expectedEmittedGroups;
    const std::size_t flowIndex = tableStyleRawGroupIndex(expectedEditedGroups, 70, 0u);
    const std::size_t flagsIndex = tableStyleRawGroupIndex(expectedEditedGroups, 71, 0u);
    const std::size_t horizontalMarginIndex =
        tableStyleRawGroupIndex(expectedEditedGroups, 40, 0u);
    const std::size_t verticalMarginIndex =
        tableStyleRawGroupIndex(expectedEditedGroups, 41, 0u);
    const std::size_t titleSuppressedIndex =
        tableStyleRawGroupIndex(expectedEditedGroups, 280, 1u);
    const std::size_t headerSuppressedIndex =
        tableStyleRawGroupIndex(expectedEditedGroups, 281, 0u);
    const std::size_t firstRowTextHeightIndex =
        tableStyleRawGroupIndex(expectedEditedGroups, 140, 0u);
    const std::size_t firstRowAlignmentIndex =
        tableStyleRawGroupIndex(expectedEditedGroups, 170, 0u);
    const std::size_t firstRowTextColorIndex =
        tableStyleRawGroupIndex(expectedEditedGroups, 62, 0u);
    const std::size_t firstRowFillColorIndex =
        tableStyleRawGroupIndex(expectedEditedGroups, 63, 0u);
    const std::size_t firstRowBackgroundIndex =
        tableStyleRawGroupIndex(expectedEditedGroups, 283, 0u);
    const std::size_t firstRowDataTypeIndex =
        tableStyleRawGroupIndex(expectedEditedGroups, 90, 0u);
    const std::size_t firstRowUnitTypeIndex =
        tableStyleRawGroupIndex(expectedEditedGroups, 91, 0u);
    const std::size_t firstRowBorderLineWeightIndex =
        tableStyleRawGroupIndex(expectedEditedGroups, 274, 0u);
    const std::size_t firstRowBorderVisibilityIndex =
        tableStyleRawGroupIndex(expectedEditedGroups, 284, 0u);
    const std::size_t firstRowBorderColorIndex =
        tableStyleRawGroupIndex(expectedEditedGroups, 64, 0u);
    const std::array<std::size_t, 16> baseEditedFieldIndices{{
        flowIndex, flagsIndex, horizontalMarginIndex, verticalMarginIndex,
        titleSuppressedIndex, headerSuppressedIndex, firstRowTextHeightIndex,
        firstRowAlignmentIndex, firstRowTextColorIndex, firstRowFillColorIndex,
        firstRowBackgroundIndex, firstRowDataTypeIndex, firstRowUnitTypeIndex,
        firstRowBorderLineWeightIndex, firstRowBorderVisibilityIndex,
        firstRowBorderColorIndex}};
    std::vector<std::size_t> editedFieldIndices(
        baseEditedFieldIndices.begin(), baseEditedFieldIndices.end());
    for (int borderIndex = 1; borderIndex < 6; ++borderIndex) {
        editedFieldIndices.push_back(tableStyleRawGroupIndex(
            expectedEditedGroups, 274 + borderIndex, 0u));
        editedFieldIndices.push_back(tableStyleRawGroupIndex(
            expectedEditedGroups, 284 + borderIndex, 0u));
        editedFieldIndices.push_back(tableStyleRawGroupIndex(
            expectedEditedGroups, 64 + borderIndex, 0u));
    }
    const bool coreSlotsPresent = std::all_of(
        editedFieldIndices.begin(), editedFieldIndices.end(),
        [&expectedEditedGroups](std::size_t index) {
            return index < expectedEditedGroups.size();
        });
    if (!coreEditImported || !coreSlotsPresent
        || coreEditedReadback.tableStyles.size() != 2u
        || coreEditedReadback.rawTableStyles.size() != 2u)
        return fail("TABLESTYLE supported core-field edit did not round-trip");
    expectedEditedGroups[flowIndex] = DRW_Variant(70, std::int32_t(1));
    expectedEditedGroups[flagsIndex] = DRW_Variant(71, std::int32_t(5));
    expectedEditedGroups[horizontalMarginIndex] = DRW_Variant(40, 0.07);
    expectedEditedGroups[verticalMarginIndex] = DRW_Variant(41, 0.09);
    expectedEditedGroups[titleSuppressedIndex] =
        DRW_Variant(280, std::int32_t(1));
    expectedEditedGroups[headerSuppressedIndex] =
        DRW_Variant(281, std::int32_t(1));
    expectedEditedGroups[firstRowTextHeightIndex] =
        DRW_Variant(140, 1.75);
    expectedEditedGroups[firstRowAlignmentIndex] =
        DRW_Variant(170, std::int32_t(4));
    expectedEditedGroups[firstRowTextColorIndex] =
        DRW_Variant(62, std::int32_t(18));
    expectedEditedGroups[firstRowFillColorIndex] =
        DRW_Variant(63, std::int32_t(23));
    expectedEditedGroups[firstRowBackgroundIndex] =
        DRW_Variant(283, std::int32_t(1));
    expectedEditedGroups[firstRowDataTypeIndex] =
        DRW_Variant(90, std::int32_t(2));
    expectedEditedGroups[firstRowUnitTypeIndex] =
        DRW_Variant(91, std::int32_t(8));
    for (int borderIndex = 0; borderIndex < 6; ++borderIndex) {
        const std::int32_t lineWeight = 18 + borderIndex;
        const std::int32_t visible = borderIndex % 2;
        const std::int32_t color = 9 + borderIndex;
        const std::size_t lineWeightIndex = tableStyleRawGroupIndex(
            expectedEditedGroups, 274 + borderIndex, 0u);
        const std::size_t visibilityIndex = tableStyleRawGroupIndex(
            expectedEditedGroups, 284 + borderIndex, 0u);
        const std::size_t colorIndex = tableStyleRawGroupIndex(
            expectedEditedGroups, 64 + borderIndex, 0u);
        expectedEditedGroups[lineWeightIndex] = DRW_Variant(
            274 + borderIndex, lineWeight);
        expectedEditedGroups[visibilityIndex] = DRW_Variant(
            284 + borderIndex, visible);
        expectedEditedGroups[colorIndex] = DRW_Variant(
            64 + borderIndex, color);
    }
    const DRW_TableStyle& editedReadbackStyle =
        coreEditedReadback.tableStyles.front();
    const DRW_RawDxfObject& editedReadbackRaw =
        coreEditedReadback.rawTableStyles.front();
    bool unchangedRawLexemesPreserved = binary
        || (editedReadbackRaw.hasRawValues
            && editedReadbackRaw.rawValues.size() == expectedRawValues.size());
    if (unchangedRawLexemesPreserved && !binary) {
        for (std::size_t index = 0; index < expectedRawValues.size(); ++index) {
            const bool isEdited = std::find(
                editedFieldIndices.begin(), editedFieldIndices.end(), index)
                != editedFieldIndices.end();
            if (!isEdited
                && editedReadbackRaw.rawValues[index]
                != expectedEmittedRawValues[index]) {
                unchangedRawLexemesPreserved = false;
                break;
            }
        }
    }
    bool changedIntegerLexemesSynchronized = binary
        || (editedReadbackRaw.hasRawValues
            && editedReadbackRaw.rawValues.size()
                == expectedEditedGroups.size());
    if (changedIntegerLexemesSynchronized && !binary) {
        for (const std::size_t index : editedFieldIndices) {
            if (expectedEditedGroups[index].type() != DRW_Variant::INTEGER)
                continue;
            if (editedReadbackRaw.rawValues[index]
                != std::to_string(expectedEditedGroups[index].i_val())) {
                changedIntegerLexemesSynchronized = false;
                break;
            }
        }
    }
    const bool changedRowLexemesSynchronized = binary
        || ((editedReadbackRaw.rawValues.size()
                == expectedRawValues.size()
            && editedReadbackRaw.rawValues[firstRowTextHeightIndex] == "1.75"
            && editedReadbackRaw.rawValues[firstRowAlignmentIndex] == "4"
            && editedReadbackRaw.rawValues[firstRowTextColorIndex] == "18"
            && editedReadbackRaw.rawValues[firstRowFillColorIndex] == "23"
            && editedReadbackRaw.rawValues[firstRowBackgroundIndex] == "1"
            && editedReadbackRaw.rawValues[firstRowBorderLineWeightIndex]
                == "18"
            && editedReadbackRaw.rawValues[firstRowBorderVisibilityIndex]
                == "0"
            && editedReadbackRaw.rawValues[firstRowBorderColorIndex] == "9")
            && changedIntegerLexemesSynchronized);
    bool editedBorderProjectionMatches =
        editedReadbackStyle.m_rowStyles.size() == 3u;
    if (editedBorderProjectionMatches) {
        for (std::size_t borderIndex = 0; borderIndex < 6u; ++borderIndex) {
            const DRW_TableStyleBorder& border =
                editedReadbackStyle.m_rowStyles[0].m_borders[borderIndex];
            if (border.m_lineWeight != 18 + static_cast<int>(borderIndex)
                || border.m_visible != static_cast<int>(borderIndex % 2u)
                || border.m_color != 9 + static_cast<int>(borderIndex)) {
                editedBorderProjectionMatches = false;
                break;
            }
        }
    }
    if (editedReadbackStyle.handle != nestedStyleOutputHandle
        || editedReadbackStyle.m_flowDirection != 1
        || editedReadbackStyle.m_flags != 5
        || editedReadbackStyle.m_horizontalCellMargin != 0.07
        || editedReadbackStyle.m_verticalCellMargin != 0.09
        || !editedReadbackStyle.m_titleSuppressed
        || !editedReadbackStyle.m_headerSuppressed
        || editedReadbackStyle.m_rowStyles.size() != 3u
        || editedReadbackStyle.m_rowStyles[0].m_textHeight != 1.75
        || editedReadbackStyle.m_rowStyles[0].m_textAlignment != 4
        || editedReadbackStyle.m_rowStyles[0].m_textColor != 18
        || editedReadbackStyle.m_rowStyles[0].m_fillColor != 23
        || !editedReadbackStyle.m_rowStyles[0].m_hasBackgroundColor
        || editedReadbackStyle.m_rowStyles[0].m_valueDataType != 2
        || editedReadbackStyle.m_rowStyles[0].m_valueUnitType != 8
        || !editedBorderProjectionMatches
        || editedReadbackStyle.m_rowStyles[1].m_textColorCmc.m_name
            != "Header ink"
        || editedReadbackStyle.m_rowStyles[2].m_borders[5].m_color != 24
        || !sameTableStyleGroups(expectedEditedGroups, editedReadbackRaw.groups)
        || !unchangedRawLexemesPreserved || !changedRowLexemesSynchronized)
        return fail("TABLESTYLE core/row edit changed nested/raw groups or values");
    return true;
}

bool editTableStyleNestedRawNetDescription(
        TableStyleNestedRawNetState& state) {
    const bool binary = state.binary;
    const std::filesystem::path& descriptionEditOutput =
        state.descriptionEditOutput;
    const std::filesystem::path& invalidDescriptionOutput =
        state.invalidDescriptionOutput;
    const std::filesystem::path& absentCoreSlotOutput =
        state.absentCoreSlotOutput;
    dx_data& coreEditedReadback = state.coreEditedReadback;
    const auto pathFor = [&state](const char* suffix) {
        return tableStyleNestedRawNetPath(state.binary, state.nonce, suffix);
    };
    std::error_code& ignored = state.ignored;
    // The typed description is semantic UTF-8, but the retained raw group-3
    // value is the source encoding. Edited text must therefore go through the
    // DXF writer's code-page-aware string path while untouched groups keep
    // their original spelling and order.
    constexpr const char* editedDescription = "Résumé 表格";
    if (std::filesystem::exists(descriptionEditOutput)
        || std::filesystem::exists(invalidDescriptionOutput))
        return fail("TABLESTYLE description-edit scratch path already exists");
    DRW_TableStyle& descriptionStyle =
        coreEditedReadback.tableStyles.front();
    const DRW_TableStyle descriptionStyleBefore = descriptionStyle;
    DRW_RawDxfObject expectedDescriptionRaw =
        coreEditedReadback.rawTableStyles.front();
    const std::size_t descriptionIndex = tableStyleRawGroupIndex(
        expectedDescriptionRaw.groups, 3, 0u);
    if (descriptionIndex >= expectedDescriptionRaw.groups.size()
        || descriptionStyle.dxfOriginalDescription().empty())
        return fail("TABLESTYLE description baseline is unavailable");
    expectedDescriptionRaw.groups[descriptionIndex] =
        DRW_Variant(3, std::string(editedDescription));
    descriptionStyle.m_name = editedDescription;
    dx_iface descriptionWriter;
    descriptionWriter.cData = &coreEditedReadback;
    descriptionWriter.currentBlock = coreEditedReadback.mBlock;
    const bool descriptionExported = descriptionWriter.fileExport(
        descriptionEditOutput.string(), DRW::AC1027, binary,
        &coreEditedReadback, false);
    dx_data descriptionReadback;
    dx_iface descriptionReader;
    const bool descriptionImported = descriptionExported
        && descriptionReader.fileImport(descriptionEditOutput.string(),
                                        &descriptionReadback, false);
    std::filesystem::remove(descriptionEditOutput, ignored);
    bool otherDescriptionLexemesPreserved = binary;
    if (!binary && descriptionImported
        && !descriptionReadback.rawTableStyles.empty()) {
        const DRW_RawDxfObject& actualRaw =
            descriptionReadback.rawTableStyles.front();
        otherDescriptionLexemesPreserved = actualRaw.hasRawValues
            && actualRaw.rawValues.size()
                == expectedDescriptionRaw.rawValues.size();
        for (std::size_t index = 0;
             otherDescriptionLexemesPreserved
                && index < actualRaw.rawValues.size(); ++index) {
            if (index != descriptionIndex
                && actualRaw.rawValues[index]
                    != expectedDescriptionRaw.rawValues[index])
                otherDescriptionLexemesPreserved = false;
        }
        if (otherDescriptionLexemesPreserved
            && actualRaw.rawValues[descriptionIndex]
                == expectedDescriptionRaw.rawValues[descriptionIndex])
            otherDescriptionLexemesPreserved = false;
    }
    if (!descriptionImported || descriptionReadback.tableStyles.size() != 2u
        || descriptionReadback.rawTableStyles.size() != 2u
        || descriptionReadback.tableStyles.front().m_name != editedDescription
        || !sameTableStyleGroups(expectedDescriptionRaw.groups,
                       descriptionReadback.rawTableStyles.front().groups)
        || !otherDescriptionLexemesPreserved) {
        descriptionStyle = descriptionStyleBefore;
        return fail("TABLESTYLE edited UTF-8 description did not round-trip losslessly");
    }
    {
        std::ofstream existing(invalidDescriptionOutput,
                               std::ios::binary | std::ios::trunc);
        existing << "existing TABLESTYLE description destination\n";
    }
    descriptionStyle.m_name.assign("invalid\0description", 19u);
    dx_iface invalidDescriptionWriter;
    invalidDescriptionWriter.cData = &coreEditedReadback;
    invalidDescriptionWriter.currentBlock = coreEditedReadback.mBlock;
    const bool invalidDescriptionExported =
        invalidDescriptionWriter.fileExport(
            invalidDescriptionOutput.string(), DRW::AC1027, binary,
            &coreEditedReadback, false);
    std::ifstream invalidDescriptionInput(invalidDescriptionOutput,
                                          std::ios::binary);
    const std::string invalidDescriptionContents(
        (std::istreambuf_iterator<char>(invalidDescriptionInput)),
        std::istreambuf_iterator<char>());
    std::filesystem::remove(invalidDescriptionOutput, ignored);
    descriptionStyle = descriptionStyleBefore;
    if (invalidDescriptionExported
        || invalidDescriptionContents
            != "existing TABLESTYLE description destination\n")
        return fail("invalid TABLESTYLE description replaced its destination");

    coreEditedReadback.tableStyles.back().m_flowDirection = 1;
    {
        std::ofstream existing(absentCoreSlotOutput,
                               std::ios::binary | std::ios::trunc);
        existing << "existing TABLESTYLE absent-slot destination\n";
    }
    dx_iface absentCoreSlotWriter;
    absentCoreSlotWriter.cData = &coreEditedReadback;
    absentCoreSlotWriter.currentBlock = coreEditedReadback.mBlock;
    const bool absentCoreSlotExported = absentCoreSlotWriter.fileExport(
        absentCoreSlotOutput.string(), DRW::AC1027, binary,
        &coreEditedReadback, false);
    std::ifstream absentCoreSlotInput(absentCoreSlotOutput, std::ios::binary);
    const std::string absentCoreSlotContents(
        (std::istreambuf_iterator<char>(absentCoreSlotInput)),
        std::istreambuf_iterator<char>());
    std::filesystem::remove(absentCoreSlotOutput, ignored);
    const bool absentCoreSlotRejected = !absentCoreSlotExported
        && absentCoreSlotContents
            == "existing TABLESTYLE absent-slot destination\n";
    coreEditedReadback.tableStyles.back().m_flowDirection = 0;
    if (!absentCoreSlotRejected)
        return fail("TABLESTYLE core edit synthesized an absent raw field");

    const auto invalidRowEditPreservesDestination = [&] (
            const char* suffix, auto edit) {
        const std::filesystem::path invalidOutput = pathFor(suffix);
        if (std::filesystem::exists(invalidOutput))
            return false;
        DRW_TableStyleRowStyle& row =
            coreEditedReadback.tableStyles.front().m_rowStyles[0];
        DRW_TableStyleRowStyle originalRow = row;
        edit(row);
        {
            std::ofstream existing(invalidOutput,
                                   std::ios::binary | std::ios::trunc);
            existing << "existing TABLESTYLE invalid-row destination\n";
        }
        dx_iface invalidWriter;
        invalidWriter.cData = &coreEditedReadback;
        invalidWriter.currentBlock = coreEditedReadback.mBlock;
        const bool exported = invalidWriter.fileExport(
            invalidOutput.string(), DRW::AC1027, binary,
            &coreEditedReadback, false);
        std::ifstream invalidInput(invalidOutput, std::ios::binary);
        const std::string contents(
            (std::istreambuf_iterator<char>(invalidInput)),
            std::istreambuf_iterator<char>());
        std::filesystem::remove(invalidOutput, ignored);
        row = std::move(originalRow);
        return !exported
            && contents == "existing TABLESTYLE invalid-row destination\n";
    };
    if (!invalidRowEditPreservesDestination("-invalid-height",
            [](DRW_TableStyleRowStyle& row) { row.m_textHeight = -1.0; })
        || !invalidRowEditPreservesDestination("-invalid-alignment",
            [](DRW_TableStyleRowStyle& row) {
                row.m_textAlignment = 65536;
            })
        || !invalidRowEditPreservesDestination("-invalid-color",
            [](DRW_TableStyleRowStyle& row) { row.m_textColor = 256; })
        || !invalidRowEditPreservesDestination("-invalid-lineweight",
            [](DRW_TableStyleRowStyle& row) {
                row.m_borders[0].m_lineWeight = 32768;
            })
        || !invalidRowEditPreservesDestination("-invalid-visibility",
            [](DRW_TableStyleRowStyle& row) {
                row.m_borders[0].m_visible = 2;
            })
        || !invalidRowEditPreservesDestination("-invalid-value-data-type",
            [](DRW_TableStyleRowStyle& row) {
                row.m_valueDataType = 3;
            })
        || !invalidRowEditPreservesDestination("-invalid-value-unit-type",
            [](DRW_TableStyleRowStyle& row) {
                row.m_valueUnitType = 3;
            }))
        return fail("TABLESTYLE invalid row edit replaced its destination");
    return true;
}

bool editTableStyleNestedRawNetSparseSlots(
        TableStyleNestedRawNetState& state) {
    const bool binary = state.binary;
    const std::filesystem::path& sparseBorderOutput = state.sparseBorderOutput;
    const std::filesystem::path& absentValueTypeSlotOutput =
        state.absentValueTypeSlotOutput;
    const std::filesystem::path& absentBorderSlotOutput =
        state.absentBorderSlotOutput;
    const std::filesystem::path& divergentOutput = state.divergentOutput;
    const std::filesystem::path& rejectedOutput = state.rejectedOutput;
    dx_data& readback = *state.readback;
    dx_data& coreEditedReadback = state.coreEditedReadback;
    std::error_code& ignored = state.ignored;
    const auto pathFor = [&state](const char* suffix) {
        return tableStyleNestedRawNetPath(state.binary, state.nonce, suffix);
    };
    // Border-family values are optional in the row grammar. Editing another
    // present row field must preserve a sparse border representation, while
    // changing an omitted border slot must refuse instead of silently losing
    // the typed edit.
    DRW_TableStyle& sparseStyle = coreEditedReadback.tableStyles.front();
    DRW_RawDxfObject& sparseRaw =
        coreEditedReadback.rawTableStyles.front();
    const DRW_TableStyle savedSparseStyle = sparseStyle;
    const DRW_RawDxfObject savedSparseRaw = sparseRaw;
    const auto eraseRawGroupOccurrence = [](
            DRW_RawDxfObject& object, int code, std::size_t occurrence,
            std::size_t& erasedIndex) {
        const bool rawValuesAligned =
            object.rawValues.size() == object.groups.size();
        if (object.hasRawValues && !rawValuesAligned)
            return false;
        for (std::size_t index = 0; index < object.groups.size(); ++index) {
            if (object.groups[index].code() != code)
                continue;
            if (occurrence != 0u) {
                --occurrence;
                continue;
            }
            object.groups.erase(object.groups.begin()
                                + static_cast<std::ptrdiff_t>(index));
            if (rawValuesAligned)
                object.rawValues.erase(object.rawValues.begin()
                                       + static_cast<std::ptrdiff_t>(index));
            erasedIndex = index;
            return true;
        }
        return false;
    };
    std::size_t erasedLineWeightIndex = 0u;
    if (!eraseRawGroupOccurrence(sparseRaw, 279, 0u,
                                 erasedLineWeightIndex))
        return fail("TABLESTYLE sparse border control could not remove a slot");
    std::size_t erasedDataTypeIndex = 0u;
    std::size_t erasedUnitTypeIndex = 0u;
    if (!eraseRawGroupOccurrence(sparseRaw, 90, 0u, erasedDataTypeIndex)
        || !eraseRawGroupOccurrence(sparseRaw, 91, 0u, erasedUnitTypeIndex))
        return fail("TABLESTYLE sparse value-type control could not remove a slot");
    sparseStyle.m_rowStyles[0].m_borders[5].m_lineWeight = 0;
    sparseStyle.m_rowStyles[0].m_valueDataType = 0;
    sparseStyle.m_rowStyles[0].m_valueUnitType = 0;
    sparseStyle.m_rowStyles[0].m_textHeight = 1.875;
    DRW_RawDxfObject expectedSparseRaw = savedSparseRaw;
    std::size_t expectedErasedIndex = 0u;
    std::size_t expectedErasedDataTypeIndex = 0u;
    std::size_t expectedErasedUnitTypeIndex = 0u;
    if (!eraseRawGroupOccurrence(expectedSparseRaw, 279, 0u,
                                 expectedErasedIndex)
        || expectedErasedIndex != erasedLineWeightIndex
        || !eraseRawGroupOccurrence(expectedSparseRaw, 90, 0u,
                                    expectedErasedDataTypeIndex)
        || expectedErasedDataTypeIndex != erasedDataTypeIndex
        || !eraseRawGroupOccurrence(expectedSparseRaw, 91, 0u,
                                    expectedErasedUnitTypeIndex)
        || expectedErasedUnitTypeIndex != erasedUnitTypeIndex)
        return fail("TABLESTYLE sparse border expected projection changed");
    std::size_t sparseTextHeightIndex = 0u;
    for (; sparseTextHeightIndex < expectedSparseRaw.groups.size();
         ++sparseTextHeightIndex) {
        if (expectedSparseRaw.groups[sparseTextHeightIndex].code() == 140)
            break;
    }
    if (sparseTextHeightIndex == expectedSparseRaw.groups.size())
        return fail("TABLESTYLE sparse row lost its text-height slot");
    expectedSparseRaw.groups[sparseTextHeightIndex] =
        DRW_Variant(140, 1.875);
    if (expectedSparseRaw.hasRawValues)
        expectedSparseRaw.rawValues[sparseTextHeightIndex] = "1.875";
    dx_iface sparseWriter;
    sparseWriter.cData = &coreEditedReadback;
    sparseWriter.currentBlock = coreEditedReadback.mBlock;
    const bool sparseExported = sparseWriter.fileExport(
        sparseBorderOutput.string(), DRW::AC1027, binary,
        &coreEditedReadback, false);
    dx_data sparseReadback;
    dx_iface sparseReader;
    const bool sparseImported = sparseExported
        && sparseReader.fileImport(sparseBorderOutput.string(),
                                   &sparseReadback, false);
    std::filesystem::remove(sparseBorderOutput, ignored);
    const std::size_t sparseLineWeightCount = sparseImported
            && !sparseReadback.rawTableStyles.empty()
        ? static_cast<std::size_t>(std::count_if(
            sparseReadback.rawTableStyles.front().groups.begin(),
            sparseReadback.rawTableStyles.front().groups.end(),
            [](const DRW_Variant& group) { return group.code() == 279; }))
        : 0u;
    const bool sparseModelsPresent = sparseImported
        && !sparseReadback.tableStyles.empty()
        && !sparseReadback.rawTableStyles.empty()
        && sparseReadback.tableStyles.front().m_rowStyles.size() == 3u;
    const bool sparseGroupsMatch = sparseModelsPresent
        && sameTableStyleGroups(expectedSparseRaw.groups,
                      sparseReadback.rawTableStyles.front().groups);
    const bool sparseLexemesMatch = binary || (sparseModelsPresent
        && sparseReadback.rawTableStyles.front().hasRawValues
        && sparseReadback.rawTableStyles.front().rawValues
            == expectedSparseRaw.rawValues);
    const bool sparseProjectionMatches = sparseModelsPresent
        && sparseReadback.tableStyles.front().m_rowStyles[0].m_textHeight
            == 1.875
        && sparseReadback.tableStyles.front().m_rowStyles[0].m_valueDataType
            == 0
        && sparseReadback.tableStyles.front().m_rowStyles[0].m_valueUnitType
            == 0
        && sparseReadback.tableStyles.front().m_rowStyles[0].m_borders[5]
               .m_lineWeight == 0;
    if (!sparseModelsPresent || sparseLineWeightCount != 2u
        || !sparseProjectionMatches || !sparseGroupsMatch
        || !sparseLexemesMatch) {
        sparseStyle = savedSparseStyle;
        sparseRaw = savedSparseRaw;
        return fail("TABLESTYLE sparse border edit changed presence or order: binary="
            + std::to_string(binary) + " imported="
            + std::to_string(sparseImported) + " models="
            + std::to_string(sparseModelsPresent) + " count="
            + std::to_string(sparseLineWeightCount) + " projection="
            + std::to_string(sparseProjectionMatches) + " groups="
            + std::to_string(sparseGroupsMatch) + " lexemes="
            + std::to_string(sparseLexemesMatch));
    }

    sparseStyle.m_rowStyles[0].m_valueDataType = 1;
    sparseStyle.m_rowStyles[0].m_valueUnitType = 1;
    {
        std::ofstream existing(absentValueTypeSlotOutput,
                               std::ios::binary | std::ios::trunc);
        existing << "existing TABLESTYLE absent value-type destination\n";
    }
    dx_iface absentValueTypeWriter;
    absentValueTypeWriter.cData = &coreEditedReadback;
    absentValueTypeWriter.currentBlock = coreEditedReadback.mBlock;
    const bool absentValueTypeExported = absentValueTypeWriter.fileExport(
        absentValueTypeSlotOutput.string(), DRW::AC1027, binary,
        &coreEditedReadback, false);
    std::ifstream absentValueTypeInput(absentValueTypeSlotOutput,
                                      std::ios::binary);
    const std::string absentValueTypeContents(
        (std::istreambuf_iterator<char>(absentValueTypeInput)),
        std::istreambuf_iterator<char>());
    std::filesystem::remove(absentValueTypeSlotOutput, ignored);
    sparseStyle.m_rowStyles[0].m_valueDataType = 0;
    sparseStyle.m_rowStyles[0].m_valueUnitType = 0;
    if (absentValueTypeExported
        || absentValueTypeContents
            != "existing TABLESTYLE absent value-type destination\n") {
        sparseStyle = savedSparseStyle;
        sparseRaw = savedSparseRaw;
        return fail("TABLESTYLE edit synthesized absent value-type slots");
    }

    sparseStyle.m_rowStyles[0].m_borders[5].m_lineWeight = 18;
    {
        std::ofstream existing(absentBorderSlotOutput,
                               std::ios::binary | std::ios::trunc);
        existing << "existing TABLESTYLE absent-border destination\n";
    }
    dx_iface absentBorderWriter;
    absentBorderWriter.cData = &coreEditedReadback;
    absentBorderWriter.currentBlock = coreEditedReadback.mBlock;
    const bool absentBorderExported = absentBorderWriter.fileExport(
        absentBorderSlotOutput.string(), DRW::AC1027, binary,
        &coreEditedReadback, false);
    std::ifstream absentBorderInput(absentBorderSlotOutput,
                                   std::ios::binary);
    const std::string absentBorderContents(
        (std::istreambuf_iterator<char>(absentBorderInput)),
        std::istreambuf_iterator<char>());
    std::filesystem::remove(absentBorderSlotOutput, ignored);
    sparseStyle = savedSparseStyle;
    sparseRaw = savedSparseRaw;
    if (absentBorderExported
        || absentBorderContents
            != "existing TABLESTYLE absent-border destination\n")
        return fail("TABLESTYLE edit synthesized an absent border slot");

    const std::filesystem::path malformedOutput = pathFor("-malformed-row");
    if (!tableStyleMalformedRawAndDivergentControls(
            binary, malformedOutput, divergentOutput,
            rejectedOutput, readback))
        return false;
    return true;
}

bool tableStyleNestedRawNetRoundTrip(bool binary, std::uint64_t nonce) {
    TableStyleNestedRawNetState state;

    const auto pathFor = [binary, nonce](const char* suffix) {
        return std::filesystem::temp_directory_path()
            / (std::string("libdxfrw-tablestyle-raw-net-")
               + std::to_string(nonce) + suffix
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
    };
    const std::filesystem::path output = pathFor("-roundtrip");
    const std::filesystem::path rejectedOutput = pathFor("-refusal");
    const std::filesystem::path divergentOutput = pathFor("-typed-divergent");
    const std::filesystem::path coreEditOutput = pathFor("-core-edit");
    const std::filesystem::path absentCoreSlotOutput =
        pathFor("-core-absent-slot");
    const std::filesystem::path sparseBorderOutput =
        pathFor("-sparse-border-edit");
    const std::filesystem::path absentBorderSlotOutput =
        pathFor("-border-absent-slot");
    const std::filesystem::path absentValueTypeSlotOutput =
        pathFor("-value-type-absent-slot");
    const std::filesystem::path descriptionEditOutput =
        pathFor("-description-edit");
    const std::filesystem::path invalidDescriptionOutput =
        pathFor("-description-invalid");

    state.binary = binary;
    state.nonce = nonce;
    state.output = output;
    state.rejectedOutput = rejectedOutput;
    state.divergentOutput = divergentOutput;
    state.coreEditOutput = coreEditOutput;
    state.absentCoreSlotOutput = absentCoreSlotOutput;
    state.sparseBorderOutput = sparseBorderOutput;
    state.absentBorderSlotOutput = absentBorderSlotOutput;
    state.absentValueTypeSlotOutput = absentValueTypeSlotOutput;
    state.descriptionEditOutput = descriptionEditOutput;
    state.invalidDescriptionOutput = invalidDescriptionOutput;

    dx_data source;
    populateTableStyleGraph(source);
    DRW_TableStyle& typedSourceStyle = source.tableStyles.front();
    typedSourceStyle.m_flags = 3;
    typedSourceStyle.m_horizontalCellMargin = 0.06;
    typedSourceStyle.m_verticalCellMargin = 0.08;
    const std::array<int, 3> rowDataTypes{{4, 8, 16}};
    const std::array<int, 3> rowUnitTypes{{0x10, 0x20, 0x10000}};
    for (int rowIndex = 0; rowIndex < 3; ++rowIndex) {
        DRW_TableStyleRowStyle row;
        row.m_textStyleName = "TABLE_FONT";
        row.m_textHeight = 1.25 + static_cast<double>(rowIndex);
        row.m_textAlignment = 2 + rowIndex;
        row.m_textColor = 17 + rowIndex;
        row.m_textColorCmc.m_rgb = 0x102030 + rowIndex;
        row.m_textColorCmc.m_name = rowIndex == 0 ? "Title ink"
            : rowIndex == 1 ? "Header ink" : "Data ink";
        row.m_textColorCmc.m_bookName = "Generated color book";
        row.m_fillColor = 22 + rowIndex;
        row.m_fillColorCmc.m_rgb = 0x405060 + rowIndex;
        row.m_hasBackgroundColor = rowIndex == 1;
        row.m_valueDataType = rowDataTypes[
            static_cast<std::size_t>(rowIndex)];
        row.m_valueUnitType = rowUnitTypes[
            static_cast<std::size_t>(rowIndex)];
        for (int borderIndex = 0; borderIndex < 6; ++borderIndex) {
            DRW_TableStyleBorder border;
            border.m_edgeFlags = 1 << borderIndex;
            border.m_lineWeight = 13 + rowIndex * 6 + borderIndex;
            border.m_visible = (rowIndex + borderIndex) % 2 == 0 ? 1 : 0;
            border.m_color = 7 + rowIndex * 6 + borderIndex;
            row.m_borders.push_back(std::move(border));
        }
        typedSourceStyle.m_rowStyles.push_back(std::move(row));
    }
    DRW_RawDxfObject& raw = source.rawTableStyles.front();
    raw.groups.clear();
    raw.rawValues.clear();
    const auto addString = [&raw](int code, const char* value) {
        raw.groups.emplace_back(code, std::string(value));
        raw.rawValues.emplace_back(value);
    };
    const auto addInteger = [&raw](int code, std::int32_t value,
                                   const char* spelling) {
        raw.groups.emplace_back(code, value);
        raw.rawValues.emplace_back(spelling);
    };
    const auto addDouble = [&raw](int code, double value,
                                  const char* spelling) {
        raw.groups.emplace_back(code, value);
        raw.rawValues.emplace_back(spelling);
    };
    addString(5, "520");
    addString(330, "700");
    addString(100, "AcDbTableStyle");
    addInteger(280, 0, "0");
    addString(3, "Generated table style description");
    addInteger(70, 0, "0");
    addInteger(71, 3, "3");
    addDouble(40, 0.06, "0.0600");
    addDouble(41, 0.08, "0.0800");
    addInteger(280, 0, "0");
    addInteger(281, 0, "0");
    // Autodesk documents these repeated-per-row/cell-style values. Generate
    // all three table row roles with unique scalars and colors so the typed
    // projection is checked independently of raw-net equality.
    for (int row = 0; row < 3; ++row) {
        addString(7, "TABLE_FONT");
        const double textHeight = 1.25 + static_cast<double>(row);
        const std::string textHeightSpelling = row == 0
            ? "001.2500" : std::to_string(textHeight);
        addDouble(140, textHeight, textHeightSpelling.c_str());
        const int alignment = 2 + row;
        addInteger(170, alignment,
                   row == 0 ? "0002" : std::to_string(alignment).c_str());
        const int textColor = 17 + row;
        addInteger(62, textColor,
                   row == 0 ? "017" : std::to_string(textColor).c_str());
        const int textRgb = 0x102030 + row;
        addInteger(420, textRgb, std::to_string(textRgb).c_str());
        addString(430, row == 0 ? "Title ink" : row == 1
                                      ? "Header ink" : "Data ink");
        addString(431, "Generated color book");
        const int fillColor = 22 + row;
        addInteger(63, fillColor,
                   row == 0 ? "022" : std::to_string(fillColor).c_str());
        const int fillRgb = 0x405060 + row;
        addInteger(420, fillRgb, std::to_string(fillRgb).c_str());
        addInteger(283, row == 1 ? 1 : 0, row == 1 ? "1" : "0");
        const int valueDataType = rowDataTypes[static_cast<std::size_t>(row)];
        const int valueUnitType = rowUnitTypes[static_cast<std::size_t>(row)];
        addInteger(90, valueDataType, std::to_string(valueDataType).c_str());
        addInteger(91, valueUnitType, std::to_string(valueUnitType).c_str());
        for (int border = 0; border < 6; ++border) {
            const int lineWeight = 13 + row * 6 + border;
            const int visible = (row + border) % 2 == 0 ? 1 : 0;
            const int color = 7 + row * 6 + border;
            addInteger(274 + border, lineWeight,
                       std::to_string(lineWeight).c_str());
            addInteger(284 + border, visible,
                       visible != 0 ? "1" : "0");
            addInteger(64 + border, color, std::to_string(color).c_str());
        }
    }
    raw.hasRawValues = true;
    const std::vector<DRW_Variant> expectedGroups = raw.groups;
    const std::vector<UTF8STRING> expectedRawValues = raw.rawValues;
    if (std::filesystem::exists(output)
        || std::filesystem::exists(rejectedOutput)
        || std::filesystem::exists(sparseBorderOutput)
        || std::filesystem::exists(absentBorderSlotOutput)
        || std::filesystem::exists(absentValueTypeSlotOutput)
        || std::filesystem::exists(descriptionEditOutput)
        || std::filesystem::exists(invalidDescriptionOutput))
        return fail("nested TABLESTYLE test scratch path already exists");

    // The second style is an ordered OBJECT sentinel after the raw-captured
    // nested payload. Both belong to the same generated style dictionary.
    source.dictionaries.front().m_entries.push_back(
        {"FOLLOWING_SENTINEL", 0x521u});
    DRW_TableStyle sentinelStyle;
    sentinelStyle.handle = 0x521u;
    sentinelStyle.parentHandle = 0x700u;
    sentinelStyle.m_name = "Following table style sentinel";
    source.tableStyles.push_back(sentinelStyle);
    DRW_RawDxfObject sentinelRaw;
    sentinelRaw.name = "TABLESTYLE";
    sentinelRaw.handle = sentinelStyle.handle;
    sentinelRaw.parentHandle = sentinelStyle.parentHandle;
    sentinelRaw.m_version = DRW::AC1027;
    sentinelRaw.groups = {
        DRW_Variant(5, std::string("521")),
        DRW_Variant(330, std::string("700")),
        DRW_Variant(100, std::string("AcDbTableStyle")),
        DRW_Variant(3, sentinelStyle.m_name)};
    sentinelRaw.rawValues = {"521", "700", "AcDbTableStyle",
                             sentinelStyle.m_name};
    sentinelRaw.hasRawValues = true;
    source.rawTableStyles.push_back(std::move(sentinelRaw));

    dx_iface writer;
    writer.cData = &source;
    writer.currentBlock = source.mBlock;
    DRW_Table table = makeTextTableControl();
    table.handle = 0x510u;
    table.m_tableStyleHandle = 0x520u;
    table.m_content.m_tableStyleHandle = 0x520u;
    writer.addTable(table);
    if (std::filesystem::exists(output)
        || !writer.fileExport(output.string(), DRW::AC1027, binary,
                              &source, false)) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("nested TABLESTYLE raw-net generated export failed");
    }

    dx_data readback;
    dx_iface reader;
    std::vector<std::pair<std::string, std::string>> order;
    const bool imported = reader.fileImport(output.string(), &readback, false);
    const bool orderRead = readDxfObjectsRecordOrder(output, binary, order);
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    if (!imported || !orderRead || readback.rawTableStyles.size() != 2u
        || readback.tableStyles.size() != 2u
        || readback.tables.size() != 1u)
        return fail("nested TABLESTYLE raw-net or following OBJECT did not parse");

    const DRW_TableStyle& typedStyle = readback.tableStyles.front();
    const bool typedRowsMatch = typedStyle.m_rowStyles.size() == 3u
        && typedStyle.m_rowStyles[0].m_textStyleName == "TABLE_FONT"
        && typedStyle.m_rowStyles[0].m_textHeight == 1.25
        && typedStyle.m_rowStyles[0].m_textAlignment == 2
        && typedStyle.m_rowStyles[0].m_textColor == 17
        && typedStyle.m_rowStyles[0].m_textColorCmc.m_rgb == 0x102030
        && typedStyle.m_rowStyles[0].m_textColorCmc.m_name == "Title ink"
        && typedStyle.m_rowStyles[0].m_textColorCmc.m_bookName
               == "Generated color book"
        && typedStyle.m_rowStyles[0].m_fillColor == 22
        && typedStyle.m_rowStyles[0].m_fillColorCmc.m_rgb == 0x405060
        && !typedStyle.m_rowStyles[0].m_hasBackgroundColor
        && typedStyle.m_rowStyles[0].m_valueDataType == 4
        && typedStyle.m_rowStyles[0].m_valueUnitType == 0x10
        && typedStyle.m_rowStyles[1].m_valueUnitType == 0x20
        && typedStyle.m_rowStyles[2].m_valueUnitType == 0x10000
        && typedStyle.m_rowStyles[0].m_borders.size() == 6u
        && typedStyle.m_rowStyles[0].m_borders[5].m_lineWeight == 18
        && typedStyle.m_rowStyles[0].m_borders[5].m_visible == 0
        && typedStyle.m_rowStyles[0].m_borders[5].m_color == 12
        && typedStyle.m_rowStyles[1].m_textHeight == 2.25
        && typedStyle.m_rowStyles[1].m_hasBackgroundColor
        && typedStyle.m_rowStyles[2].m_textColor == 19;
    if (!typedRowsMatch)
        return fail("TABLESTYLE nested row/cell values were not projected into typed state");

    DRW_TableStyle copiedTypedStyle(typedStyle);
    if (copiedTypedStyle.m_rowStyles.size() != typedStyle.m_rowStyles.size()
        || copiedTypedStyle.m_rowStyles[0].m_textStyleName
            != typedStyle.m_rowStyles[0].m_textStyleName
        || copiedTypedStyle.m_rowStyles[0].m_textColorCmc.m_name
            != typedStyle.m_rowStyles[0].m_textColorCmc.m_name
        || copiedTypedStyle.m_rowStyles[0].m_textColorCmc.m_bookName
            != typedStyle.m_rowStyles[0].m_textColorCmc.m_bookName
        || copiedTypedStyle.m_rowStyles[0].m_borders[5].m_color
            != typedStyle.m_rowStyles[0].m_borders[5].m_color)
        return fail("TABLESTYLE nested rows or CMC strings failed copy semantics");
    copiedTypedStyle.reset();
    if (!copiedTypedStyle.m_rowStyles.empty()
        || !copiedTypedStyle.m_name.empty()
        || typedStyle.m_rowStyles.size() != 3u)
        return fail("TABLESTYLE reset aliased or retained copied nested rows");

    class RetainedNameProbe final : public DRW_TableStyle {
    public:
        bool parseRecord(int code,
                         const std::unique_ptr<dxfReader>& reader) {
            return parseCode(code, reader);
        }
    };
    const auto parseRetainedNameAtBudget = [](
            bool useBinary, const std::string& textStyleName,
            std::size_t byteBudget, std::size_t& usedAtName) {
        std::ostringstream output(std::ios::out | std::ios::binary);
        if (useBinary)
            output.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
        std::unique_ptr<dxfWriter> writer = useBinary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        writer->setVersion("AC1027", true);
        const bool wrote = writer->writeInt16(71, 0)
            && writer->writeInt16(281, 0)
            && writer->writeUtf8String(7, textStyleName)
            && writer->writeDouble(140, 1.0)
            && writer->writeInt16(170, 2)
            && writer->writeInt16(62, 17)
            && writer->writeInt16(63, 22)
            && writer->writeInt16(283, 0)
            && !writer->hasWriteError();
        writer.reset();
        if (!wrote)
            return false;

        const std::string encoded = output.str();
        std::istringstream input(encoded, std::ios::in | std::ios::binary);
        if (useBinary)
            input.seekg(22);
        std::unique_ptr<dxfReader> reader = useBinary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion("AC1027", true);
        const auto retainedBudget =
            std::make_shared<DxfReadRetainedBudget>(byteBudget);
        reader->setRetainedByteBudget(retainedBudget);
        RetainedNameProbe parsed;
        int code = 0;
        usedAtName = 0u;
        while (reader->readRec(&code)) {
            if (!parsed.parseRecord(code, reader))
                return false;
            if (code == 7)
                usedAtName = retainedBudget->used();
        }
        return parsed.m_rowStyles.size() == 1u
            && parsed.m_rowStyles.front().m_textStyleName == textStyleName
            && parsed.finalizeDxfNestedStyles();
    };
    const std::string budgetedTextStyleName(8u, 'A');
    // The current DXF record retains its source token and raw spelling, plus
    // a four-byte-per-input-byte getter-output reservation; the typed row
    // owns one more decoded copy. This ASCII probe therefore needs exactly
    // seven logical bytes per source byte at the group-7 parse boundary.
    const std::size_t exactTextNameBudget =
        budgetedTextStyleName.size() * 7u;
    for (bool useBinary : {false, true}) {
        std::size_t exactUsed = 0u;
        std::size_t underUsed = 0u;
        const bool exactPassed = parseRetainedNameAtBudget(
            useBinary, budgetedTextStyleName,
            exactTextNameBudget, exactUsed);
        const bool underPassed = parseRetainedNameAtBudget(
            useBinary, budgetedTextStyleName,
            exactTextNameBudget - 1u, underUsed);
        if (!exactPassed || exactUsed != exactTextNameBudget || underPassed)
            return fail("TABLESTYLE nested text-style retained-byte boundary changed: binary="
                + std::to_string(useBinary)
                + " exactPassed=" + std::to_string(exactPassed)
                + " exactUsed=" + std::to_string(exactUsed)
                + " exactBudget=" + std::to_string(exactTextNameBudget)
                + " underPassed=" + std::to_string(underPassed)
                + " underUsed=" + std::to_string(underUsed));
    }


    state.readback = &readback;
    state.order = &order;
    if (!validateTableStyleNestedRawNetEmission(
            state, expectedGroups, expectedRawValues)
        || !editTableStyleNestedRawNetCore(state)
        || !editTableStyleNestedRawNetDescription(state)
        || !editTableStyleNestedRawNetSparseSlots(state))
        return false;
    return true;
}

template<class Nonce>
bool verifyTableUnsupportedLinksAndFallback(bool binary, Nonce nonce,
                                             std::error_code& ignored) {
    // A semantically complete table that references a TABLESTYLE must not be
    // serialized with a dangling 342 pointer while the style graph is absent.
    const std::filesystem::path rejected =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-write-reject-" + std::to_string(nonce) + ".dxf");
    dx_data unsupported;
    dx_iface unsupportedWriter;
    unsupportedWriter.cData = &unsupported;
    unsupportedWriter.currentBlock = unsupported.mBlock;
    DRW_Table styled = makeTextTableControl();
    styled.handle = 0x510u;
    styled.m_tableStyleHandle = 0x520u;
    styled.m_content.m_tableStyleHandle = 0x520u;
    unsupportedWriter.addTable(styled);
    if (unsupportedWriter.fileExport(rejected.string(), DRW::AC1027, binary,
                                     &unsupported, false)
        || std::filesystem::exists(rejected)) {
        std::filesystem::remove(rejected, ignored);
        return fail("TABLE writer accepted an unresolved TABLESTYLE graph");
    }

    const std::filesystem::path linkedRejected =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-linked-data-reject-" + std::to_string(nonce)
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    dx_data linkedData;
    dx_iface linkedWriter;
    linkedWriter.cData = &linkedData;
    linkedWriter.currentBlock = linkedData.mBlock;
    DRW_Table linkedTable = makeTextTableControl();
    linkedTable.handle = 0x515u;
    DRW_TableCell& linkedCell = linkedTable.m_content.m_rows[0].m_cells[0];
    linkedCell.m_hasLinkedData = true;
    linkedCell.m_dataLinkHandle = 0xA710u;
    linkedCell.m_linkedDataRowCount = 2;
    linkedCell.m_linkedDataColumnCount = 3;
    linkedCell.m_linkedDataUnknown = 0x55;
    linkedWriter.addTable(linkedTable);
    if (linkedWriter.fileExport(linkedRejected.string(), DRW::AC1027, binary,
                                &linkedData, false)
        || std::filesystem::exists(linkedRejected)) {
        std::filesystem::remove(linkedRejected, ignored);
        return fail("TABLE writer published a table whose DATALINK graph is not represented");
    }

    const std::filesystem::path fallbackOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-linked-fallback-" + std::to_string(nonce)
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    dx_data fallbackData;
    dx_iface fallbackWriter;
    fallbackWriter.cData = &fallbackData;
    fallbackWriter.currentBlock = fallbackData.mBlock;
    DRW_Table incompleteLinkedTable = makeTextTableControl();
    incompleteLinkedTable.handle = 0x516u;
    incompleteLinkedTable.m_semanticContentComplete = false;
    incompleteLinkedTable.proxyGraphics = generatedDwgTableProxyGraphic();
    incompleteLinkedTable.numProxyGraph = static_cast<int>(
        incompleteLinkedTable.proxyGraphics.size());
    DrwEntityEncodeTestAccess::setParsedDwgProxy(
        incompleteLinkedTable, DRW::AC1027);
    if (!incompleteLinkedTable.authorizeParsedDwgProxyGraphicsReplay())
        return fail("could not authorize generated incomplete TABLE proxy cache");
    DRW_TableCell& incompleteLinkedCell =
        incompleteLinkedTable.m_content.m_rows[0].m_cells[0];
    incompleteLinkedCell.m_hasLinkedData = true;
    incompleteLinkedCell.m_dataLinkHandle = 0xA710u;
    incompleteLinkedCell.m_linkedDataRowCount = 2;
    incompleteLinkedCell.m_linkedDataColumnCount = 3;
    incompleteLinkedCell.m_linkedDataUnknown = 0x55;
    fallbackWriter.addTable(incompleteLinkedTable);
    if (!fallbackWriter.fileExport(fallbackOutput.string(), DRW::AC1027,
                                   binary, &fallbackData, false)) {
        std::filesystem::remove(fallbackOutput, ignored);
        return fail("incomplete linked TABLE did not retain the legacy INSERT projection");
    }
    dx_data fallbackReadback;
    dx_iface fallbackReader;
    const bool fallbackImported = fallbackReader.fileImport(
        fallbackOutput.string(), &fallbackReadback, false);
    std::filesystem::remove(fallbackOutput, ignored);
    const std::size_t retainedInserts = fallbackReadback.mBlock != nullptr
        ? static_cast<std::size_t>(std::count_if(
              fallbackReadback.mBlock->ent.begin(),
              fallbackReadback.mBlock->ent.end(),
            [&incompleteLinkedTable](const DRW_Entity* entity) {
                const auto* insert = dynamic_cast<const DRW_Insert*>(entity);
                return insert != nullptr
                    && insert->name == incompleteLinkedTable.name;
            }))
        : 0u;
    bool retainedProxyGraphics = false;
    if (fallbackReadback.mBlock != nullptr) {
        for (const DRW_Entity* entity : fallbackReadback.mBlock->ent) {
            const auto* insert = dynamic_cast<const DRW_Insert*>(entity);
            if (insert != nullptr
                && insert->name == incompleteLinkedTable.name
                && insert->proxyGraphics == incompleteLinkedTable.proxyGraphics) {
                retainedProxyGraphics = true;
                break;
            }
        }
    }
    if (!fallbackImported || !fallbackReadback.tables.empty()
        || retainedInserts != 1u || !retainedProxyGraphics)
        return fail("incomplete linked TABLE was not downgraded to one readable INSERT fallback: imported="
            + std::to_string(fallbackImported) + " tables="
            + std::to_string(fallbackReadback.tables.size()) + " insert="
            + std::to_string(retainedInserts) + " entities="
            + std::to_string(fallbackReadback.mBlock != nullptr
                ? fallbackReadback.mBlock->ent.size() : 0u)
            + " proxyGraphics=" + std::to_string(retainedProxyGraphics));

    const std::filesystem::path fallbackRejected =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-linked-fallback-reject-" + std::to_string(nonce)
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    const std::string fallbackSentinel = "prior incomplete TABLE proxy output";
    {
        std::ofstream output(fallbackRejected, std::ios::binary | std::ios::trunc);
        output << fallbackSentinel;
    }
    if (fallbackWriter.fileExport(
            fallbackRejected.string(), DRW::AC1024, binary, &fallbackData,
            false, false, dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::FailIfNotPreserved)) {
        std::filesystem::remove(fallbackRejected, ignored);
        return fail("incomplete TABLE proxy cache was accepted for another revision");
    }
    std::ifstream fallbackPreserved(fallbackRejected, std::ios::binary);
    if (std::string(std::istreambuf_iterator<char>(fallbackPreserved), {})
        != fallbackSentinel) {
        std::filesystem::remove(fallbackRejected, ignored);
        return fail("wrong-revision TABLE proxy refusal replaced its destination");
    }
    std::filesystem::remove(fallbackRejected, ignored);
    if (!fallbackWriter.fileExport(
            fallbackOutput.string(), DRW::AC1027, binary, &fallbackData,
            false, false, dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::FailIfNotPreserved))
        return fail("same-adapter TABLE proxy retry failed after revision refusal");
    dx_data fallbackRetryReadback;
    dx_iface fallbackRetryReader;
    if (!fallbackRetryReader.fileImport(
            fallbackOutput.string(), &fallbackRetryReadback, false)
        || !fallbackRetryReadback.tables.empty()
        || fallbackRetryReadback.mBlock == nullptr
        || std::count_if(
               fallbackRetryReadback.mBlock->ent.cbegin(),
               fallbackRetryReadback.mBlock->ent.cend(),
               [&incompleteLinkedTable](const DRW_Entity* entity) {
                   const auto* insert = dynamic_cast<const DRW_Insert*>(entity);
                   return insert != nullptr
                       && insert->name == incompleteLinkedTable.name
                       && insert->proxyGraphics
                           == incompleteLinkedTable.proxyGraphics;
               }) != 1)
        return fail("same-adapter TABLE proxy retry lost exact INSERT fallback bytes");
    std::filesystem::remove(fallbackOutput, ignored);
    return true;
}

template<class Nonce>
bool verifyTableStyleGraphAndFallback(bool binary, Nonce nonce,
                                      std::error_code& ignored) {
    // Keep the table's style reference closed through NOD -> style dictionary
    // -> typed/raw TABLESTYLE records. Use a generated file in the temp folder;
    // no fixture is added to the repository.
    const std::filesystem::path styledOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-style-write-" + std::to_string(nonce)
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    dx_data styledData;
    populateTableStyleGraph(styledData);
    dx_iface styledWriter;
    styledWriter.cData = &styledData;
    styledWriter.currentBlock = styledData.mBlock;
    DRW_Table styledTable = makeTextTableControl();
    styledTable.handle = 0x510u;
    styledTable.m_tableStyleHandle = 0x520u;
    styledTable.m_content.m_tableStyleHandle = 0x520u;
    styledWriter.addTable(styledTable);
    if (std::filesystem::exists(styledOutput)
        || !styledWriter.fileExport(styledOutput.string(), DRW::AC1027,
                                    binary, &styledData, false)) {
        std::filesystem::remove(styledOutput, ignored);
        return fail("closed TABLESTYLE graph export failed");
    }
    dx_data styledReadback;
    dx_iface styledReader;
    const bool styledImported = styledReader.fileImport(
        styledOutput.string(), &styledReadback, false);
    std::vector<std::pair<std::string, std::string>> styledObjectRecordOrder;
    const bool styledOrderRead = readDxfObjectsRecordOrder(
        styledOutput, binary, styledObjectRecordOrder);
    std::filesystem::remove(styledOutput, ignored);
    if (!styledImported || styledReadback.tables.size() != 1u
        || !styledReadback.hasNamedObjectDictionary
        || styledReadback.rawTableStyles.size() != 1u
        || styledReadback.tableStyles.size() != 1u) {
        return fail("closed TABLESTYLE graph did not round-trip all records");
    }
    const auto styleRoot = std::find_if(
        styledReadback.namedObjectDictionary.m_entries.begin(),
        styledReadback.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_TABLESTYLE";
        });
    const std::size_t styleRootEntryCount =
        static_cast<std::size_t>(std::count_if(
            styledReadback.namedObjectDictionary.m_entries.begin(),
            styledReadback.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_TABLESTYLE";
            }));
    const DRW_Dictionary* readbackStyleDictionary = nullptr;
    if (styleRoot != styledReadback.namedObjectDictionary.m_entries.end()) {
        for (const DRW_Dictionary& dictionary : styledReadback.dictionaries) {
            if (dictionary.handle == styleRoot->m_handle)
                readbackStyleDictionary = &dictionary;
        }
    }
    const std::uint32_t readbackStyleHandle =
        styledReadback.tables.front().m_tableStyleHandle;
    const auto objectRecordIndex = [&styledObjectRecordOrder](
            const char* recordName, std::uint32_t handle) {
        const std::string handleText = std::to_string(handle);
        const auto found = std::find_if(styledObjectRecordOrder.begin(),
            styledObjectRecordOrder.end(), [&recordName, &handleText](
                    const auto& record) {
                return record.first == recordName
                    && record.second == handleText;
            });
        return found == styledObjectRecordOrder.end()
            ? styledObjectRecordOrder.size()
            : static_cast<std::size_t>(std::distance(
                styledObjectRecordOrder.begin(), found));
    };
    const std::size_t rootDictionaryIndex = objectRecordIndex(
        "DICTIONARY", styledReadback.namedObjectDictionary.handle);
    const std::size_t tableStyleDictionaryIndex = readbackStyleDictionary
        == nullptr ? styledObjectRecordOrder.size()
        : objectRecordIndex("DICTIONARY", readbackStyleDictionary->handle);
    const std::size_t tableStyleRecordIndex = objectRecordIndex(
        "TABLESTYLE", readbackStyleHandle);
    if (!styledOrderRead || styledObjectRecordOrder.empty()
        || styledObjectRecordOrder.front().first != "DICTIONARY"
        || styledObjectRecordOrder.front().second
            != std::to_string(styledReadback.namedObjectDictionary.handle)
        || styledReadback.namedObjectDictionary.parentHandle != 0u
        || styleRootEntryCount != 1u
        || rootDictionaryIndex != 0u
        || tableStyleDictionaryIndex == styledObjectRecordOrder.size()
        || tableStyleRecordIndex == styledObjectRecordOrder.size()
        || tableStyleDictionaryIndex >= tableStyleRecordIndex)
        return fail("TABLESTYLE output did not emit the actual NOD first and its dictionary before the style");
    std::set<std::string> emittedTableStyleObjectHandles;
    for (const auto& record : styledObjectRecordOrder) {
        if (record.second.empty()
            || !emittedTableStyleObjectHandles.insert(record.second).second)
            return fail("TABLESTYLE output has a missing or duplicate OBJECTS handle");
    }
    const auto rawTableFont = std::find_if(
        styledReadback.rawTableStyles.front().groups.begin(),
        styledReadback.rawTableStyles.front().groups.end(),
        [](const DRW_Variant& group) { return group.code() == 7; });
    const auto readbackTableFont = std::find_if(
        styledReadback.textStyles.begin(), styledReadback.textStyles.end(),
        [](const DRW_Textstyle& style) { return style.name == "TABLE_FONT"; });
    if (readbackStyleDictionary == nullptr
        || readbackStyleDictionary->parentHandle
            != styledReadback.namedObjectDictionary.handle
        || readbackStyleDictionary->m_entries.size() != 1u
        || readbackStyleDictionary->m_entries.front().m_name != "STANDARD"
        || readbackStyleDictionary->m_entries.front().m_handle
            != readbackStyleHandle
        || readbackStyleHandle == 0u
        || styledReadback.tableStyles.front().handle != readbackStyleHandle
        || styledReadback.tableStyles.front().m_name
            != "Generated table style description"
        || styledReadback.tableStyles.front().parentHandle
            != readbackStyleDictionary->handle
        || styledReadback.rawTableStyles.front().handle != readbackStyleHandle
        || styledReadback.rawTableStyles.front().parentHandle
            != readbackStyleDictionary->handle
        || rawTableFont == styledReadback.rawTableStyles.front().groups.end()
        || rawTableFont->type() != DRW_Variant::STRING
        || rawTableFont->c_str() == nullptr
        || std::string(rawTableFont->c_str()) != "TABLE_FONT"
        || readbackTableFont == styledReadback.textStyles.end())
        return fail("TABLE -> TABLESTYLE dictionary/carrier references diverged");

    const std::filesystem::path duplicateStyleRootOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-style-duplicate-root-" + std::to_string(nonce)
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    dx_data duplicateStyleRootData;
    populateTableStyleGraph(duplicateStyleRootData);
    const auto canonicalStyleRoot = std::find_if(
        duplicateStyleRootData.namedObjectDictionary.m_entries.begin(),
        duplicateStyleRootData.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_TABLESTYLE";
        });
    if (canonicalStyleRoot
        == duplicateStyleRootData.namedObjectDictionary.m_entries.end())
        return fail("could not construct canonical TABLESTYLE root edge");
    const DRW_Dictionary::Entry canonicalStyleRootEntry = *canonicalStyleRoot;
    duplicateStyleRootData.namedObjectDictionary.m_entries.push_back(
        canonicalStyleRootEntry);
    dx_iface duplicateStyleRootWriter;
    duplicateStyleRootWriter.cData = &duplicateStyleRootData;
    duplicateStyleRootWriter.currentBlock = duplicateStyleRootData.mBlock;
    DRW_Table duplicateStyleRootTable = makeTextTableControl();
    duplicateStyleRootTable.handle = 0x514u;
    duplicateStyleRootTable.m_tableStyleHandle = 0x520u;
    duplicateStyleRootTable.m_content.m_tableStyleHandle = 0x520u;
    duplicateStyleRootWriter.addTable(duplicateStyleRootTable);
    const std::string duplicateRootSentinel =
        "existing duplicate TABLESTYLE root destination survives\n";
    {
        std::ofstream existing(duplicateStyleRootOutput,
                               std::ios::binary | std::ios::trunc);
        existing << duplicateRootSentinel;
        if (!existing)
            return fail("could not seed duplicate TABLESTYLE root destination");
    }
    if (duplicateStyleRootWriter.fileExport(
            duplicateStyleRootOutput.string(), DRW::AC1027, binary,
            &duplicateStyleRootData, false))
        return fail("TABLESTYLE writer accepted a duplicate canonical NOD root");
    {
        std::ifstream preservedInput(duplicateStyleRootOutput,
                                     std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(preservedInput)),
            std::istreambuf_iterator<char>());
        if (preserved != duplicateRootSentinel)
            return fail("duplicate TABLESTYLE root refusal replaced destination");
    }
    duplicateStyleRootData.namedObjectDictionary.m_entries.pop_back();
    if (!duplicateStyleRootWriter.fileExport(
            duplicateStyleRootOutput.string(), DRW::AC1027, binary,
            &duplicateStyleRootData, false))
        return fail("TABLESTYLE same-adapter retry failed after root repair: "
            + duplicateStyleRootWriter.extensionGraphFailureDetail());
    dx_data duplicateStyleRootReadback;
    dx_iface duplicateStyleRootReader;
    const bool duplicateRootRetryRead = duplicateStyleRootReader.fileImport(
        duplicateStyleRootOutput.string(), &duplicateStyleRootReadback, false);
    const std::size_t repairedRootCount = static_cast<std::size_t>(
        std::count_if(
            duplicateStyleRootReadback.namedObjectDictionary.m_entries.begin(),
            duplicateStyleRootReadback.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_TABLESTYLE";
            }));
    if (!duplicateRootRetryRead || repairedRootCount != 1u
        || duplicateStyleRootReadback.tableStyles.size() != 1u
        || duplicateStyleRootReadback.tables.size() != 1u
        || duplicateStyleRootReadback.tables.front().m_tableStyleHandle
            != duplicateStyleRootReadback.tableStyles.front().handle)
        return fail("corrected TABLESTYLE root retry lost graph or table reference");

    dx_data aliasedStyleRootData;
    populateTableStyleGraph(aliasedStyleRootData);
    const auto aliasedCanonicalStyleRoot = std::find_if(
        aliasedStyleRootData.namedObjectDictionary.m_entries.begin(),
        aliasedStyleRootData.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_TABLESTYLE";
        });
    if (aliasedCanonicalStyleRoot
        == aliasedStyleRootData.namedObjectDictionary.m_entries.end())
        return fail("could not construct canonical TABLESTYLE root for alias control");
    DRW_Dictionary::Entry aliasedStyleRootEntry =
        *aliasedCanonicalStyleRoot;
    aliasedStyleRootEntry.m_name = "ACAD_TABLESTYLE_ALIAS";
    aliasedStyleRootData.namedObjectDictionary.m_entries.push_back(
        aliasedStyleRootEntry);
    dx_iface aliasedStyleRootWriter;
    aliasedStyleRootWriter.cData = &aliasedStyleRootData;
    aliasedStyleRootWriter.currentBlock = aliasedStyleRootData.mBlock;
    DRW_Table aliasedStyleRootTable = makeTextTableControl();
    aliasedStyleRootTable.handle = 0x516u;
    aliasedStyleRootTable.m_tableStyleHandle = 0x520u;
    aliasedStyleRootTable.m_content.m_tableStyleHandle = 0x520u;
    aliasedStyleRootWriter.addTable(aliasedStyleRootTable);
    const std::string aliasedRootSentinel =
        "existing aliased TABLESTYLE root destination survives\n";
    {
        std::ofstream existing(duplicateStyleRootOutput,
                               std::ios::binary | std::ios::trunc);
        existing << aliasedRootSentinel;
        if (!existing)
            return fail("could not seed aliased TABLESTYLE root destination");
    }
    if (aliasedStyleRootWriter.fileExport(
            duplicateStyleRootOutput.string(), DRW::AC1027, binary,
            &aliasedStyleRootData, false))
        return fail("TABLESTYLE writer accepted a NOD alias to the style dictionary");
    {
        std::ifstream preservedInput(duplicateStyleRootOutput,
                                     std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(preservedInput)),
            std::istreambuf_iterator<char>());
        if (preserved != aliasedRootSentinel)
            return fail("aliased TABLESTYLE root refusal replaced destination");
    }
    aliasedStyleRootData.namedObjectDictionary.m_entries.pop_back();
    if (!aliasedStyleRootWriter.fileExport(
            duplicateStyleRootOutput.string(), DRW::AC1027, binary,
            &aliasedStyleRootData, false))
        return fail("TABLESTYLE same-adapter retry failed after alias repair: "
            + aliasedStyleRootWriter.extensionGraphFailureDetail());
    dx_data aliasedRootRetryReadback;
    dx_iface aliasedRootRetryReader;
    const bool aliasedRootRetryRead = aliasedRootRetryReader.fileImport(
        duplicateStyleRootOutput.string(), &aliasedRootRetryReadback, false);
    const std::size_t aliasedRootRetryCount = static_cast<std::size_t>(
        std::count_if(
            aliasedRootRetryReadback.namedObjectDictionary.m_entries.begin(),
            aliasedRootRetryReadback.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_TABLESTYLE";
            }));
    std::filesystem::remove(duplicateStyleRootOutput, ignored);
    if (!aliasedRootRetryRead || aliasedRootRetryCount != 1u
        || aliasedRootRetryReadback.tableStyles.size() != 1u
        || aliasedRootRetryReadback.tables.size() != 1u
        || aliasedRootRetryReadback.tables.front().m_tableStyleHandle
            != aliasedRootRetryReadback.tableStyles.front().handle)
        return fail("corrected TABLESTYLE alias retry lost graph or table reference");

    const std::filesystem::path invalidStyleOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-style-reject-" + std::to_string(nonce) + ".dxf");
    dx_data invalidStyleData;
    populateTableStyleGraph(invalidStyleData);
    invalidStyleData.rawTableStyles.front().parentHandle = 0x701u;
    invalidStyleData.rawTableStyles.front().groups[1].addString(330, "701");
    dx_iface invalidStyleWriter;
    invalidStyleWriter.cData = &invalidStyleData;
    invalidStyleWriter.currentBlock = invalidStyleData.mBlock;
    DRW_Table invalidStyledTable = makeTextTableControl();
    invalidStyledTable.handle = 0x511u;
    invalidStyledTable.m_tableStyleHandle = 0x520u;
    invalidStyledTable.m_content.m_tableStyleHandle = 0x520u;
    invalidStyleWriter.addTable(invalidStyledTable);
    if (std::filesystem::exists(invalidStyleOutput)
        || invalidStyleWriter.fileExport(invalidStyleOutput.string(),
                                         DRW::AC1027, binary,
                                         &invalidStyleData, false)
        || std::filesystem::exists(invalidStyleOutput)) {
        std::filesystem::remove(invalidStyleOutput, ignored);
        return fail("TABLE writer published a TABLESTYLE with a mismatched owner");
    }

    const std::filesystem::path missingFontOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-style-font-reject-" + std::to_string(nonce)
           + ".dxf");
    dx_data missingFontData;
    populateTableStyleGraph(missingFontData);
    auto& missingFontGroups = missingFontData.rawTableStyles.front().groups;
    missingFontGroups.insert(
        missingFontGroups.begin() + 4,
        DRW_Variant(281, static_cast<std::int32_t>(0)));
    const auto missingFontGroup = std::find_if(
        missingFontGroups.begin(), missingFontGroups.end(),
        [](const DRW_Variant& group) { return group.code() == 7; });
    if (missingFontGroup == missingFontGroups.end())
        return fail("could not locate generated TABLESTYLE row text-style group");
    missingFontGroup->addString(7, "UNRESOLVED_TABLE_FONT");
    dx_iface missingFontWriter;
    missingFontWriter.cData = &missingFontData;
    missingFontWriter.currentBlock = missingFontData.mBlock;
    DRW_Table missingFontTable = makeTextTableControl();
    missingFontTable.handle = 0x512u;
    missingFontTable.m_tableStyleHandle = 0x520u;
    missingFontTable.m_content.m_tableStyleHandle = 0x520u;
    missingFontWriter.addTable(missingFontTable);
    if (std::filesystem::exists(missingFontOutput)
        || missingFontWriter.fileExport(missingFontOutput.string(),
                                        DRW::AC1027, binary,
                                        &missingFontData, false)
        || std::filesystem::exists(missingFontOutput)) {
        std::filesystem::remove(missingFontOutput, ignored);
        return fail("TABLE writer published an unresolved TABLESTYLE text style");
    }

    const std::filesystem::path missingCellFontOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-cell-font-reject-" + std::to_string(nonce)
           + ".dxf");
    dx_data missingCellFontData;
    dx_iface missingCellFontWriter;
    missingCellFontWriter.cData = &missingCellFontData;
    missingCellFontWriter.currentBlock = missingCellFontData.mBlock;
    DRW_Table missingCellFontTable = makeTextTableControl();
    missingCellFontTable.handle = 0x513u;
    missingCellFontTable.m_content.m_rows[0].m_cells[0].m_textStyleName =
        "UNRESOLVED_CELL_FONT";
    missingCellFontWriter.addTable(missingCellFontTable);
    if (std::filesystem::exists(missingCellFontOutput)
        || missingCellFontWriter.fileExport(missingCellFontOutput.string(),
                                            DRW::AC1027, binary,
                                            &missingCellFontData, false)
        || std::filesystem::exists(missingCellFontOutput)) {
        std::filesystem::remove(missingCellFontOutput, ignored);
        return fail("TABLE writer published a cell with an unresolved text style");
    }

    return verifyTableUnsupportedLinksAndFallback(binary, nonce, ignored);
}

bool tableWriterRoundTrip(bool binary) {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-write-" + std::to_string(nonce)
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    if (std::filesystem::exists(output))
        return fail("generated ACAD_TABLE writer path unexpectedly exists");

    const std::filesystem::path fieldRejectedOutput =
        output.string() + "-field-rejected";
    {
        std::ofstream sentinel(fieldRejectedOutput,
            std::ios::binary | std::ios::trunc);
        if (!sentinel)
            return fail("could not create FIELD refusal sentinel destination");
        sentinel << "existing destination";
    }
    dx_data fieldData;
    dx_iface fieldWriter;
    fieldWriter.cData = &fieldData;
    fieldWriter.currentBlock = fieldData.mBlock;
    DRW_Table fieldTable = makeTextTableControl();
    fieldTable.m_content.m_fieldHandles = {0x303u};
    fieldWriter.addTable(fieldTable);
    const bool fieldAccepted = fieldWriter.fileExport(
        fieldRejectedOutput.string(), DRW::AC1027, binary, &fieldData, false);
    std::ifstream fieldSentinel(fieldRejectedOutput, std::ios::binary);
    const std::string fieldSentinelContents{
        std::istreambuf_iterator<char>(fieldSentinel),
        std::istreambuf_iterator<char>()};
    std::error_code fieldIgnored;
    std::filesystem::remove(fieldRejectedOutput, fieldIgnored);
    if (fieldAccepted || fieldSentinelContents != "existing destination")
        return fail("TABLE FIELD reference was not refused without replacing output");

    dx_data authored;
    dx_iface writer;
    writer.cData = &authored;
    writer.currentBlock = authored.mBlock;
    DRW_Textstyle tableFont;
    tableFont.handle = 0x560u;
    tableFont.name = "TABLE_FONT";
    authored.textStyles.push_back(tableFont);
    DRW_Table table = makeTextTableControl();
    DRW_TableCell& overriddenCell = table.m_content.m_rows[1].m_cells[1];
    overriddenCell.m_flags = 7;
    overriddenCell.m_edgeFlags = 5;
    overriddenCell.m_autoFit = true;
    overriddenCell.m_textStyleName = "TABLE_FONT";
    overriddenCell.m_overrideFlags = 0x80u;
    overriddenCell.m_virtualEdgeFlags = 3;
    overriddenCell.m_textHeight = 2.5;
    overriddenCell.m_textAlignment = 5;
    overriddenCell.m_textColorRgb = 123;
    overriddenCell.m_fillColorRgb = 456;
    overriddenCell.m_backgroundEnabled = true;
    overriddenCell.m_borders[0].m_colorRgb = 321;
    overriddenCell.m_borders[0].m_lineWeight = 18;
    overriddenCell.m_borders[0].m_visible = false;
    writer.addTable(table);
    DRW_Line suffix;
    suffix.handle = 0x501u;
    suffix.basePoint = DRW_Coord(1.0, 2.0, 0.0);
    suffix.secPoint = DRW_Coord(3.0, 4.0, 0.0);
    writer.addLine(suffix);
    if (authored.tables.size() != 1u || authored.mBlock->ent.size() != 2u
        || !writer.fileExport(output.string(), DRW::AC1027, binary,
                              &authored, false))
        return fail("bounded text ACAD_TABLE writer export failed");

    dx_data reread;
    dx_iface reader;
    if (!reader.fileImport(output.string(), &reread, false)) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("could not re-import generated ACAD_TABLE output");
    }
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    if (reread.tables.size() != 1u || reread.mBlock == nullptr
        || reread.mBlock->ent.size() != 2u)
        return fail("TABLE writer emitted no typed TABLE or duplicated its fallback");
    const DRW_Table& parsed = reread.tables.front();
    const auto* fallback =
        dynamic_cast<const DRW_Insert*>(reread.mBlock->ent.front());
    const auto* parsedSuffix =
        dynamic_cast<const DRW_Line*>(*std::next(reread.mBlock->ent.begin()));
    const std::string parsedText = parsed.m_content.m_rows.size() == 2u
            && parsed.m_content.m_rows[0].m_cells.size() == 2u
            && !parsed.m_content.m_rows[0].m_cells[0].m_contents.empty()
        ? parsed.m_content.m_rows[0].m_cells[0].m_contents.front().m_text
        : std::string("<missing>");
    const DRW_TableCell& parsedOverriddenCell =
        parsed.m_content.m_rows[1].m_cells[1];
    if (parsed.m_content.m_rows.size() != 2u
        || parsed.m_content.m_columns.size() != 2u
        || parsed.m_content.m_mergedRanges.size() != 1u
        || !parsed.m_content.m_rows[0].m_cells[0].m_isMerged
        || parsedText != std::string(250, 'T') + "X"
        || parsed.m_content.m_rows[0].m_cells[1].m_contents.front().m_text != ""
        || parsedOverriddenCell.m_flags != overriddenCell.m_flags
        || parsedOverriddenCell.m_edgeFlags != overriddenCell.m_edgeFlags
        || !parsedOverriddenCell.m_autoFit
        || parsedOverriddenCell.m_textStyleName != "TABLE_FONT"
        || parsedOverriddenCell.m_overrideFlags != overriddenCell.m_overrideFlags
        || parsedOverriddenCell.m_virtualEdgeFlags
            != overriddenCell.m_virtualEdgeFlags
        || parsedOverriddenCell.m_textHeight != overriddenCell.m_textHeight
        || parsedOverriddenCell.m_textAlignment != overriddenCell.m_textAlignment
        || parsedOverriddenCell.m_textColorRgb != overriddenCell.m_textColorRgb
        || parsedOverriddenCell.m_fillColorRgb != overriddenCell.m_fillColorRgb
        || !parsedOverriddenCell.m_backgroundEnabled
        || parsedOverriddenCell.m_borders[0].m_colorRgb != 321
        || parsedOverriddenCell.m_borders[0].m_lineWeight != 18
        || parsedOverriddenCell.m_borders[0].m_visible
        || std::none_of(reread.textStyles.begin(), reread.textStyles.end(),
            [](const DRW_Textstyle& style) {
                return style.name == "TABLE_FONT";
            })
        || fallback == nullptr || fallback->eType != DRW::INSERT
        || fallback->name != "*T500" || parsedSuffix == nullptr
        || parsedSuffix->handle == 0u || parsedSuffix->secPoint.y != 4.0)
        return fail("TABLE writer changed cell semantics or the 2D fallback sequence: rows="
            + std::to_string(parsed.m_content.m_rows.size()) + " columns="
            + std::to_string(parsed.m_content.m_columns.size()) + " merges="
            + std::to_string(parsed.m_content.m_mergedRanges.size()) + " text-size="
            + std::to_string(parsedText.size()) + " fallback="
            + std::to_string(fallback != nullptr) + " name="
            + (fallback != nullptr ? fallback->name : std::string("<missing>"))
            + " suffix=" + std::to_string(parsedSuffix != nullptr)
            + " suffix-handle="
            + std::to_string(parsedSuffix != nullptr ? parsedSuffix->handle : 0u));

    for (DRW::Version version : {DRW::AC1018, DRW::AC1021, DRW::AC1024}) {
        if (!tableWriterVersionRoundTrip(version, binary, nonce))
            return false;
    }
    if (!typedDwgTableStyleDxfRoundTrip(binary, nonce))
        return false;
    for (const auto& suppression : {
             std::pair<bool, bool>{false, false},
             std::pair<bool, bool>{false, true},
             std::pair<bool, bool>{true, true}}) {
        if (!tableWriterVersionRoundTrip(
                DRW::AC1024, binary, nonce + 1u
                    + static_cast<std::uint64_t>(suppression.first ? 2u : 0u)
                    + static_cast<std::uint64_t>(suppression.second ? 1u : 0u),
                suppression.first, suppression.second)
            || !typedDwgTableStyleDxfRoundTrip(
                binary, nonce + 5u
                    + static_cast<std::uint64_t>(suppression.first ? 2u : 0u)
                    + static_cast<std::uint64_t>(suppression.second ? 1u : 0u),
                suppression.first, suppression.second)
            || !typedDwgTableStyleIdentityCollision(binary))
            return false;
    }
    if (!tableBlockCellWriterRoundTrip(binary, nonce))
        return false;

    return verifyTableStyleGraphAndFallback(binary, nonce, ignored);
}

bool tableFallbackRuntimeTypeRoundTrip(bool binary) {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-fallback-runtime-" + std::to_string(nonce)
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    dx_data authored;
    dx_iface writer;
    writer.cData = &authored;
    writer.currentBlock = authored.mBlock;

    DRW_Table table;
    table.handle = 0x650u;
    table.parentHandle = 0x1Fu;
    table.name = "*T650";
    table.m_hasSemanticContent = true;
    table.m_semanticContentComplete = true;
    table.m_content.m_columns.push_back(DRW_TableColumn{"", 2.0});
    table.m_content.m_rows.resize(1u);
    DRW_TableCell cell;
    cell.m_type = 1;
    DRW_TableCellContent content;
    content.m_type = 1;
    content.m_text = "fallback runtime sentinel";
    cell.m_contents.push_back(content);
    table.m_content.m_rows.front().m_cells.push_back(cell);
    writer.addTable(table);

    const auto fallbackPosition = std::find_if(
        authored.mBlock->ent.begin(), authored.mBlock->ent.end(),
        [&table](const DRW_Entity* entity) {
            return entity != nullptr && entity->eType == DRW::INSERT
                && entity->handle == table.handle;
        });
    DRW_Entity* const originalFallback =
        fallbackPosition == authored.mBlock->ent.end()
            ? nullptr : *fallbackPosition;
    if (originalFallback == nullptr
        || typeid(*originalFallback) != typeid(DRW_Insert))
        return fail("ACAD_TABLE did not retain its exact INSERT projection");

    auto* mismatchedFallback = new DRW_Point;
    mismatchedFallback->handle = table.handle;
    mismatchedFallback->eType = DRW::INSERT;
    *fallbackPosition = mismatchedFallback;
    const std::string sentinel = "TABLE_RUNTIME_DESTINATION\n";
    {
        std::ofstream existing(output, std::ios::binary | std::ios::trunc);
        existing << sentinel;
        if (!existing) {
            *fallbackPosition = originalFallback;
            delete mismatchedFallback;
            return fail("could not create TABLE runtime-dispatch sentinel");
        }
    }
    const bool refused = !writer.fileExport(
        output.string(), DRW::AC1027, binary, &authored, false);
    std::ifstream previous(output, std::ios::binary);
    const std::string preserved{
        std::istreambuf_iterator<char>(previous), {}};
    *fallbackPosition = originalFallback;
    delete mismatchedFallback;
    if (!refused || preserved != sentinel) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("mismatched TABLE fallback was accepted or replaced output");
    }

    if (!writer.fileExport(output.string(), DRW::AC1027, binary,
                           &authored, false)) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("corrected TABLE fallback did not retry on the same adapter");
    }
    dx_data readback;
    dx_iface reader;
    const bool imported = reader.fileImport(output.string(), &readback, false);
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    if (!imported || readback.tables.size() != 1u
        || readback.tables.front().m_content.m_rows.size() != 1u
        || readback.tables.front().m_content.m_rows.front().m_cells.size() != 1u
        || readback.tables.front().m_content.m_rows.front().m_cells.front()
               .m_contents.empty()
        || readback.tables.front().m_content.m_rows.front().m_cells.front()
               .m_contents.front().m_text != "fallback runtime sentinel")
        return fail("TABLE fallback retry lost typed readback content");
    return true;
}

bool tableMergeMatrixWriterRoundTrip(bool binary, std::uint64_t nonce) {
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-merge-matrix-" + std::to_string(nonce)
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    if (std::filesystem::exists(output))
        return fail("generated ACAD_TABLE merge-matrix path unexpectedly exists");

    dx_data authored;
    dx_iface writer;
    writer.cData = &authored;
    writer.currentBlock = authored.mBlock;
    DRW_Table table;
    table.handle = 0x540u;
    table.parentHandle = 0x1Fu;
    table.name = "*T540";
    table.m_hasSemanticContent = true;
    table.m_semanticContentComplete = true;
    table.m_content.m_columns = {
        DRW_TableColumn{"", 3.0}, DRW_TableColumn{"", 4.0},
        DRW_TableColumn{"", 5.0}, DRW_TableColumn{"", 6.0}};
    table.m_content.m_rows.resize(4u);
    for (std::size_t row = 0; row < table.m_content.m_rows.size(); ++row) {
        DRW_TableRow& tableRow = table.m_content.m_rows[row];
        tableRow.m_height = static_cast<double>(row + 1u);
        tableRow.m_cells.resize(4u);
        for (std::size_t column = 0; column < tableRow.m_cells.size(); ++column) {
            DRW_TableCell& cell = tableRow.m_cells[column];
            cell.m_type = 1;
            cell.m_mergedWidth = 1;
            cell.m_mergedHeight = 1;
            DRW_TableCellContent content;
            content.m_type = 1;
            content.m_text = "R" + std::to_string(row) + "C"
                + std::to_string(column);
            cell.m_contents.push_back(std::move(content));
        }
    }
    const std::vector<DRW_TableMergedRange> mergedRanges = {
        {0, 0, 0, 1}, // horizontal
        {0, 2, 1, 2}, // vertical
        {1, 0, 2, 1}, // rectangle
        {3, 2, 3, 3}  // disjoint horizontal
    };
    table.m_content.m_mergedRanges = mergedRanges;
    for (const DRW_TableMergedRange& range : mergedRanges) {
        DRW_TableCell& anchor = table.m_content.m_rows[
            static_cast<std::size_t>(range.m_topRow)].m_cells[
                static_cast<std::size_t>(range.m_leftColumn)];
        anchor.m_isMerged = true;
        anchor.m_mergedWidth = range.m_rightColumn - range.m_leftColumn + 1;
        anchor.m_mergedHeight = range.m_bottomRow - range.m_topRow + 1;
    }
    writer.addTable(table);
    if (!writer.fileExport(output.string(), DRW::AC1027, binary,
                           &authored, false)) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("generated 4x4 ACAD_TABLE merge-matrix export failed");
    }

    std::vector<std::pair<int, int>> actualMergeGroups;
    if (!readTableMergeWireGroups(output, binary, actualMergeGroups)) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("could not inspect literal ACAD_TABLE merge groups");
    }
    std::vector<std::pair<int, int>> expectedMergeGroups;
    for (std::size_t row = 0; row < 4u; ++row) {
        for (std::size_t column = 0; column < 4u; ++column) {
            const DRW_TableCell& cell =
                table.m_content.m_rows[row].m_cells[column];
            expectedMergeGroups.emplace_back(173,
                                              cell.m_isMerged ? 1 : 0);
            expectedMergeGroups.emplace_back(175,
                cell.m_isMerged ? cell.m_mergedWidth : 1);
            expectedMergeGroups.emplace_back(176,
                cell.m_isMerged ? cell.m_mergedHeight : 1);
        }
    }
    if (actualMergeGroups != expectedMergeGroups) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("ASCII/Binary ACAD_TABLE merge wire groups differ from source anchors/spans");
    }

    dx_data readback;
    dx_iface reader;
    const bool imported = reader.fileImport(output.string(), &readback, false);
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    if (!imported || readback.tables.size() != 1u)
        return fail("generated 4x4 ACAD_TABLE merge-matrix readback failed");

    const DRW_Table& parsed = readback.tables.front();
    if (!parsed.m_semanticContentComplete
        || parsed.m_content.m_rows.size() != 4u
        || parsed.m_content.m_columns.size() != 4u
        || parsed.m_content.m_mergedRanges.size() != mergedRanges.size())
        return fail("4x4 ACAD_TABLE merge matrix changed dimensions or range count");

    for (std::size_t index = 0; index < mergedRanges.size(); ++index) {
        const DRW_TableMergedRange& actual =
            parsed.m_content.m_mergedRanges[index];
        const DRW_TableMergedRange& expected = mergedRanges[index];
        if (actual.m_topRow != expected.m_topRow
            || actual.m_leftColumn != expected.m_leftColumn
            || actual.m_bottomRow != expected.m_bottomRow
            || actual.m_rightColumn != expected.m_rightColumn)
            return fail("4x4 ACAD_TABLE merged-range coordinates changed on readback");
    }

    for (std::size_t row = 0; row < parsed.m_content.m_rows.size(); ++row) {
        const DRW_TableRow& parsedRow = parsed.m_content.m_rows[row];
        if (parsedRow.m_cells.size() != 4u
            || parsedRow.m_height != static_cast<double>(row + 1u))
            return fail("4x4 ACAD_TABLE row shape changed on readback");
        for (std::size_t column = 0; column < parsedRow.m_cells.size(); ++column) {
            const DRW_TableCell& cell = parsedRow.m_cells[column];
            const auto range = std::find_if(mergedRanges.begin(),
                mergedRanges.end(), [row, column](
                    const DRW_TableMergedRange& value) {
                    return value.m_topRow == static_cast<int>(row)
                        && value.m_leftColumn == static_cast<int>(column);
                });
            const bool anchor = range != mergedRanges.end();
            const int expectedWidth = anchor
                ? range->m_rightColumn - range->m_leftColumn + 1 : 1;
            const int expectedHeight = anchor
                ? range->m_bottomRow - range->m_topRow + 1 : 1;
            const std::string expected = "R" + std::to_string(row) + "C"
                + std::to_string(column);
            if (cell.m_isMerged != anchor
                || cell.m_mergedWidth != expectedWidth
                || cell.m_mergedHeight != expectedHeight
                || cell.m_contents.size() != 1u
                || cell.m_contents.front().m_text != expected)
                return fail("4x4 ACAD_TABLE merge span, covered-cell flag, or cell value changed");
        }
    }
    return true;
}

bool retainTableCallback() {
    // The table-level border-color override mask below is intentionally
    // unsupported by the typed model; retain its callback but keep semantic
    // completeness false while verifying the other parsed fields.
    std::string drawing =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
        "0\nENDSEC\n0\nSECTION\n2\nENTITIES\n"
        "0\nACAD_TABLE\n5\n100\n330\n1F\n"
        "100\nAcDbEntity\n8\n0\n100\nAcDbBlockReference\n"
        "2\n*T1\n10\n0\n20\n0\n30\n0\n"
        "100\nAcDbTable\n280\n0\n342\n200\n343\n1F\n"
        "11\n1\n21\n0\n31\n0\n90\n0\n91\n3\n92\n2\n"
        "93\n3\n94\n4\n95\n5\n96\n6\n"
        "141\n1\n141\n2\n141\n3\n142\n4\n142\n5\n";
    drawing +=
        "171\n1\n172\n5\n173\n1\n174\n1\n175\n2\n176\n2\n"
        "91\n7\n178\n3\n145\n0.25\n7\nCellStyle\n140\n2.5\n"
        "170\n3\n64\n22\n63\n33\n283\n1\n69\n69\n279\n2\n289\n1\n"
        "2\n" + std::string(250, 'A') + "\n1\nB\n"
        "171\n2\n172\n1\n173\n0\n175\n1\n176\n1\n"
        "340\n301\n144\n1.5\n179\n1\n"
        "331\n302\n300\nBLOCK_ATTR\n"
        "171\n1\n173\n0\n175\n1\n176\n1\n"
        "344\n303\n301\nCELL_VALUE\n302\nFIELD_VALUE\n304\nACVALUE_END\n"
        "171\n1\n173\n0\n175\n1\n176\n1\n"
        "301\nCELL_VALUE\n302\n\n304\nACVALUE_END\n"
        "171\n1\n173\n0\n175\n1\n176\n1\n"
        "301\nCELL_VALUE\n302\n" + std::string(250, 'C')
        + "\n303\nD\n304\nACVALUE_END\n"
        "171\n1\n173\n0\n175\n1\n176\n1\n"
        "301\nCELL_VALUE\n302\nR2C1\n304\nACVALUE_END\n"
        "70\n1\n40\n0.5\n41\n0.75\n280\n1\n281\n1\n"
        "0\nINSERT\n5\n102\n330\n1F\n100\nAcDbEntity\n8\n0\n"
        "100\nAcDbBlockReference\n2\nLOCAL_ORDINARY_BLOCK\n"
        "10\n10\n20\n20\n30\n0\n66\n1\n"
        "0\nATTRIB\n5\n103\n100\nAcDbEntity\n8\n0\n"
        "100\nAcDbText\n10\n10\n20\n20\n30\n0\n40\n1\n"
        "1\nLOCAL_ORDINARY_VALUE\n2\nLOCAL_ORDINARY_TAG\n70\n0\n"
        "0\nSEQEND\n5\n104\n100\nAcDbEntity\n8\n0\n"
        "0\nLINE\n5\n105\n100\nAcDbEntity\n8\n0\n"
        "100\nAcDbLine\n10\n1\n20\n2\n30\n0\n"
        "11\n3\n21\n4\n31\n0\n0\nENDSEC\n0\nEOF\n";

    dx_data data;
    dx_iface iface;
    iface.cData = &data;
    iface.currentBlock = data.mBlock;
    dxfRW reader("generated-table-callback-test");
    if (!reader.readAscii(&iface, true, drawing))
        return fail("could not parse generated ACAD_TABLE callback control");
    if (!verifyRetainedTable(data))
        return false;

    std::string multiContentDrawing = drawing;
    const std::string originalBlockCell =
        "171\n2\n172\n1\n173\n0\n175\n1\n176\n1\n"
        "340\n301\n144\n1.5\n179\n1\n"
        "331\n302\n300\nBLOCK_ATTR\n";
    const std::string multiContentBlockCell =
        "171\n2\n173\n0\n175\n1\n176\n1\n"
        "301\nCELL_VALUE\n302\nPRELUDE\n304\nACVALUE_END\n"
        "340\n301\n144\n1.5\n179\n1\n331\n302\n300\nBLOCK_ATTR\n";
    const std::size_t blockCellOffset =
        multiContentDrawing.find(originalBlockCell);
    if (blockCellOffset == std::string::npos)
        return fail("could not locate generated block cell for multi-content parser control");
    multiContentDrawing.replace(blockCellOffset, originalBlockCell.size(),
                                multiContentBlockCell);
    const auto checkMultiContentTable = [](const dx_data& parsed,
                                           const char* route) {
        if (parsed.tables.size() != 1u
            || parsed.tables.front().m_content.m_rows.empty()
            || parsed.tables.front().m_content.m_rows.front().m_cells.size() < 2u)
            return fail(std::string(route) + " did not retain the ACAD_TABLE cell grid");
        const DRW_TableCell& cell =
            parsed.tables.front().m_content.m_rows.front().m_cells[1];
        if (cell.m_contents.size() != 2u
            || cell.m_contents[0].m_type != 1
            || cell.m_contents[0].m_text != "PRELUDE"
            || cell.m_contents[1].m_type != 4
            || cell.m_contents[1].m_handle != 0x301u
            || cell.m_attributes.size() != 1u
            || cell.m_attributes.front().m_contentIndex != 1u
            || cell.m_attributes.front().m_index != 0
            || cell.m_attributes.front().m_attdefHandle != 0x302u
            || cell.m_attributes.front().m_text != "BLOCK_ATTR")
            return fail(std::string(route) + " lost block attribute content association");
        return true;
    };
    dx_data multiContentData;
    dx_iface multiContentIface;
    multiContentIface.cData = &multiContentData;
    multiContentIface.currentBlock = multiContentData.mBlock;
    dxfRW multiContentReader("generated-table-multi-content-test");
    if (!multiContentReader.readAscii(&multiContentIface, true,
                                      multiContentDrawing)
        || !checkMultiContentTable(multiContentData, "ASCII parser"))
        return false;

    const auto multiContentNonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const std::filesystem::path multiContentBinaryPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-multi-content-"
           + std::to_string(multiContentNonce) + ".dxf");
    if (!writeBinaryDxfControl(multiContentBinaryPath.string(),
                               multiContentDrawing))
        return false;
    dx_data multiContentBinaryData;
    dx_iface multiContentBinaryIface;
    const bool multiContentBinaryImported = multiContentBinaryIface.fileImport(
        multiContentBinaryPath.string(), &multiContentBinaryData, false);
    std::error_code multiContentCleanupError;
    std::filesystem::remove(multiContentBinaryPath,
                            multiContentCleanupError);
    if (!multiContentBinaryImported
        || !checkMultiContentTable(multiContentBinaryData, "binary parser"))
        return false;

    std::string unassociatedAttributeDrawing = drawing;
    const std::string unassociatedBlockCell =
        "171\n2\n172\n1\n173\n0\n175\n1\n176\n1\n"
        "179\n1\n331\n302\n"
        "340\n301\n144\n1.5\n300\nBLOCK_ATTR\n";
    const std::size_t associatedBlockCellOffset =
        unassociatedAttributeDrawing.find(originalBlockCell);
    if (associatedBlockCellOffset == std::string::npos)
        return fail("could not locate generated block cell for missing-content association control");
    unassociatedAttributeDrawing.replace(associatedBlockCellOffset,
                                        originalBlockCell.size(),
                                        unassociatedBlockCell);
    dx_data unassociatedAttributeData;
    dx_iface unassociatedAttributeIface;
    unassociatedAttributeIface.cData = &unassociatedAttributeData;
    unassociatedAttributeIface.currentBlock = unassociatedAttributeData.mBlock;
    dxfRW unassociatedAttributeReader("generated-table-unassociated-attribute-test");
    if (!unassociatedAttributeReader.readAscii(&unassociatedAttributeIface, true,
                                               unassociatedAttributeDrawing)
        || unassociatedAttributeData.tables.size() != 1u)
        return fail("could not parse generated unassociated TABLE attribute control");
    const DRW_TableCell& unassociatedCell = unassociatedAttributeData.tables
        .front().m_content.m_rows.front().m_cells[1];
    if (unassociatedAttributeData.tables.front().m_semanticContentComplete
        || unassociatedCell.m_attributes.size() != 1u
        || unassociatedCell.m_attributes.front().m_contentIndex
            != std::numeric_limits<std::uint32_t>::max()
        || unassociatedCell.m_attributes.front().m_text != "BLOCK_ATTR")
        return fail("unassociated DXF ATTDEF tuple was assigned a valid content slot");

    std::string ambiguousCellValueDrawing = drawing;
    const std::string ambiguousBlockCell =
        "171\n2\n172\n1\n173\n0\n175\n1\n176\n1\n"
        "340\n301\n144\n1.5\n"
        "301\nCELL_VALUE\n93\n1\n90\n4\n94\n0\n"
        "300\n\n302\n\n304\nACVALUE_END\n";
    const std::size_t ambiguousBlockCellOffset =
        ambiguousCellValueDrawing.find(originalBlockCell);
    if (ambiguousBlockCellOffset == std::string::npos)
        return fail("could not locate generated block cell for empty CELL_VALUE control");
    ambiguousCellValueDrawing.replace(ambiguousBlockCellOffset,
                                      originalBlockCell.size(),
                                      ambiguousBlockCell);
    const auto checkAmbiguousCellValue = [&ambiguousCellValueDrawing](
            bool binary) {
        const auto nonce = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        const std::filesystem::path path =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-table-empty-cell-value-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        } cleanup{path};
        if (binary) {
            if (!writeBinaryDxfControl(path.string(), ambiguousCellValueDrawing))
                return fail("could not encode binary empty CELL_VALUE control");
        } else {
            std::ofstream output(path, std::ios::binary);
            if (!output)
                return fail("could not create ASCII empty CELL_VALUE control");
            output << ambiguousCellValueDrawing;
            if (!output.good())
                return fail("could not write ASCII empty CELL_VALUE control");
        }

        dx_data parsed;
        dx_iface parser;
        const bool imported = parser.fileImport(path.string(), &parsed, false);
        if (!imported || parsed.tables.size() != 1u
            || !parsed.tables.front().m_hasSemanticContent
            || parsed.tables.front().m_semanticContentComplete
            || parsed.tables.front().m_content.m_rows.size() != 3u
            || parsed.tables.front().m_content.m_rows[0].m_cells.size() != 2u
            || parsed.tables.front().m_content.m_rows[2].m_cells.size() != 2u)
            return fail(std::string(binary ? "binary" : "ASCII")
                + " empty CELL_VALUE control lost its bounded TABLE grid or expected incomplete disposition");

        const DRW_TableCell& blockCell =
            parsed.tables.front().m_content.m_rows[0].m_cells[1];
        if (blockCell.m_type != 2 || blockCell.m_blockHandle != 0x301u
            || !blockCell.m_attributes.empty()
            || blockCell.m_contents.size() != 1u
            || blockCell.m_contents[0].m_type != 4
            || blockCell.m_contents[0].m_handle != 0x301u
            || blockCell.m_contents[0].m_value.m_dataType != 4
            || blockCell.m_contents[0].m_value.m_formatFlags != 1
            || blockCell.m_contents[0].m_value.m_unitType != 0
            || blockCell.m_contents[0].m_value.m_value.type() != DRW_Variant::INVALID
            || !blockCell.m_contents[0].m_text.empty())
            return fail(std::string(binary ? "binary" : "ASCII")
                + " empty CELL_VALUE was attached to an ATTDEF or replaced the block reference");

        const DRW_TableCell& followingCell =
            parsed.tables.front().m_content.m_rows[2].m_cells[1];
        if (followingCell.m_contents.size() != 1u
            || followingCell.m_contents.front().m_text != "R2C1"
            || parsed.mBlock == nullptr || parsed.mBlock->ent.size() < 1u
            || parsed.mBlock->ent.back()->handle != 0x105u
            || dynamic_cast<const DRW_Line*>(parsed.mBlock->ent.back()) == nullptr)
            return fail(std::string(binary ? "binary" : "ASCII")
                + " empty CELL_VALUE shifted later data: following-content-count="
                + std::to_string(followingCell.m_contents.size())
                + " following-text="
                + (followingCell.m_contents.empty()
                    ? std::string("<missing>")
                    : followingCell.m_contents.front().m_text)
                + " block-entities="
                + std::to_string(parsed.mBlock == nullptr
                    ? 0u : parsed.mBlock->ent.size()));
        return true;
    };
    if (!checkAmbiguousCellValue(false) || !checkAmbiguousCellValue(true))
        return false;

    std::string incompleteDrawing = drawing;
    const std::size_t tableEnd = incompleteDrawing.find("0\nINSERT\n");
    if (tableEnd == std::string::npos)
        return fail("could not locate TABLE terminator in generated control");
    incompleteDrawing.insert(tableEnd, "97\n1\n98\n0\n4\nstyle-format\n");
    dx_data incompleteData;
    dx_iface incompleteIface;
    incompleteIface.cData = &incompleteData;
    incompleteIface.currentBlock = incompleteData.mBlock;
    dxfRW incompleteReader("generated-incomplete-table-callback-test");
    if (!incompleteReader.readAscii(&incompleteIface, true, incompleteDrawing)
        || incompleteData.tables.size() != 1u
        || incompleteData.tables.front().m_semanticContentComplete
        || incompleteData.tables.front().m_content.m_rows[2]
               .m_cells[1].m_contents.front().m_text != "R2C1")
        return fail("unmodeled TABLE style-role data was not marked incomplete safely");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path binaryPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-parse-" + std::to_string(nonce) + ".dxf");
    if (!writeBinaryDxfControl(binaryPath.string(), drawing))
        return false;
    dx_data binaryData;
    dx_iface binaryIface;
    if (!binaryIface.fileImport(binaryPath.string(), &binaryData, false)) {
        std::error_code ignored;
        std::filesystem::remove(binaryPath, ignored);
        return fail("could not import generated binary ACAD_TABLE control");
    }
    std::error_code ignored;
    std::filesystem::remove(binaryPath, ignored);
    if (!verifyRetainedTable(binaryData))
        return false;
    return tableWriterRoundTrip(false) && tableWriterRoundTrip(true)
        && tableMergeMatrixWriterRoundTrip(false, nonce)
        && tableMergeMatrixWriterRoundTrip(true, nonce);
}
}
