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
bool tableStyleTypedCaptureLimitsFailClosed() {
    DRW_TableStyle style;
    style.name = "generated-table-style-object";
    style.m_name = "generated-table-style";
    style.m_tableCellStyle.m_name = "base-cell-style";
    style.m_tableCellStyle.m_contentFormat.m_valueFormatString = "base-format";
    style.m_tableCellStyle.m_borders.emplace_back();
    DRW_TableStyleRowStyle row;
    row.m_textStyleName = "generated-row-text-style";
    row.m_valueFormatString = "row-format";
    row.m_borders.emplace_back();
    style.m_rowStyles.push_back(row);
    DRW_TableStyleCellStyle cell;
    cell.m_name = "cell-style";
    cell.m_contentFormat.m_valueFormatString = "cell-format";
    cell.m_borders.resize(2u);
    style.m_cellStyles.push_back(cell);
    style.m_subrecordRanges.push_back(
        {"generated-subrecord", 1u, 8u, DRW::AC1027, 1u, true});

    const auto cmcPayloadBytes = [](const DRW_TableStyleCmcColor& color) {
        return color.m_name.size() + 1u + color.m_bookName.size() + 1u;
    };
    std::size_t cmcBytes = cmcPayloadBytes(
        style.m_tableCellStyle.m_backgroundColorCmc)
        + cmcPayloadBytes(
            style.m_tableCellStyle.m_contentFormat.m_contentColorCmc)
        + cmcPayloadBytes(style.m_rowStyles.front().m_textColorCmc)
        + cmcPayloadBytes(style.m_rowStyles.front().m_fillColorCmc)
        + cmcPayloadBytes(
            style.m_cellStyles.front().m_backgroundColorCmc)
        + cmcPayloadBytes(
            style.m_cellStyles.front().m_contentFormat.m_contentColorCmc);
    for (const DRW_TableStyleBorder& border :
            style.m_tableCellStyle.m_borders)
        cmcBytes += cmcPayloadBytes(border.m_colorCmc);
    for (const DRW_TableStyleBorder& border :
            style.m_rowStyles.front().m_borders)
        cmcBytes += cmcPayloadBytes(border.m_colorCmc);
    for (const DRW_TableStyleBorder& border :
            style.m_cellStyles.front().m_borders)
        cmcBytes += cmcPayloadBytes(border.m_colorCmc);

    const std::size_t expectedItems = style.m_rowStyles.size()
        + style.m_cellStyles.size() + style.m_subrecordRanges.size()
        + style.m_tableCellStyle.m_borders.size()
        + style.m_rowStyles.front().m_borders.size()
        + style.m_cellStyles.front().m_borders.size();
    const std::size_t expectedBytes = sizeof(DRW_TableStyle)
        + style.name.size() + 1u + style.m_name.size() + 1u
        + style.m_rowStyles.size() * sizeof(DRW_TableStyleRowStyle)
        + style.m_cellStyles.size() * sizeof(DRW_TableStyleCellStyle)
        + style.m_subrecordRanges.size() * sizeof(DRW_DwgSubrecordRange)
        + style.m_tableCellStyle.m_borders.size()
            * sizeof(DRW_TableStyleBorder)
        + style.m_rowStyles.front().m_borders.size()
            * sizeof(DRW_TableStyleBorder)
        + style.m_cellStyles.front().m_borders.size()
            * sizeof(DRW_TableStyleBorder)
        + style.m_tableCellStyle.m_name.size() + 1u
        + style.m_tableCellStyle.m_contentFormat.m_valueFormatString.size() + 1u
        + style.m_rowStyles.front().m_valueFormatString.size() + 1u
        + style.m_rowStyles.front().m_textStyleName.size() + 1u
        + style.m_cellStyles.front().m_name.size() + 1u
        + style.m_cellStyles.front().m_contentFormat
            .m_valueFormatString.size() + 1u
        + style.m_subrecordRanges.front().m_name.size() + 1u
        + cmcBytes
        + 2u * sizeof(void*);

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addTableStyle(style);
    if (captured.tableStylesCaptureFailed
        || captured.tableStyles.size() != 1u
        || captured.tableStylesRetainedRecords != 1u
        || captured.tableStylesRetainedItems != expectedItems
        || captured.tableStylesRetainedBytes != expectedBytes)
        return fail("typed TABLESTYLE callback copy was not bounded and accounted: failed="
            + std::to_string(captured.tableStylesCaptureFailed)
            + " records=" + std::to_string(captured.tableStylesRetainedRecords)
            + " expected-records=1 items="
            + std::to_string(captured.tableStylesRetainedItems)
            + " expected-items=" + std::to_string(expectedItems)
            + " bytes=" + std::to_string(captured.tableStylesRetainedBytes)
            + " expected-bytes=" + std::to_string(expectedBytes));

    if (expectedBytes > DRW::kMaxDxfBinaryPayloadBytes)
        return fail("typed TABLESTYLE generated estimate exceeds its budget");
    dx_data exact;
    exact.tableStylesRetainedBytes =
        DRW::kMaxDxfBinaryPayloadBytes - expectedBytes;
    dx_iface exactIface;
    exactIface.cData = &exact;
    exactIface.addTableStyle(style);
    if (exact.tableStylesCaptureFailed || exact.tableStyles.size() != 1u
        || exact.tableStylesRetainedRecords != 1u
        || exact.tableStylesRetainedItems != expectedItems
        || exact.tableStylesRetainedBytes != DRW::kMaxDxfBinaryPayloadBytes)
        return fail("typed TABLESTYLE exact byte cap was not admitted");

    const auto rejected = [&style](const std::string& label,
                                   std::size_t retainedBytes,
                                   std::size_t retainedRecords,
                                   std::size_t retainedItems) {
        dx_data data;
        data.tableStylesRetainedBytes = retainedBytes;
        data.tableStylesRetainedRecords = retainedRecords;
        data.tableStylesRetainedItems = retainedItems;
        dx_iface iface;
        iface.cData = &data;
        iface.addTableStyle(style);
        iface.addTableStyle(style);
        if (!data.tableStylesCaptureFailed || !data.tableStyles.empty()
            || data.tableStylesRetainedRecords != retainedRecords
            || data.tableStylesRetainedItems != retainedItems
            || data.tableStylesRetainedBytes != retainedBytes)
            return fail("typed TABLESTYLE " + label
                        + " limit did not refuse copy and remain sticky");

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-table-style-typed-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("typed TABLESTYLE guard output path unexpectedly exists");
        if (iface.fileExport(output.string(), DRW::AC1027, false, &data, true))
            return fail("export passed after typed TABLESTYLE capture rejection");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected typed TABLESTYLE capture published a DXF");
    };
    if (!rejected("bytes-one-over",
                  DRW::kMaxDxfBinaryPayloadBytes - expectedBytes + 1u,
                  0u, 0u)
        || !rejected("records", 0u, 100000u, 0u)
        || !rejected("items", 0u, 0u, 4000000u))
        return false;
    return true;
}

bool cellStyleMapTypedCaptureFailClosed() {
    DRW_CellStyleMap styleMap;
    styleMap.name = "generated-cell-style-map-object";
    DRW_TableStyleCellStyle cell;
    cell.m_name = "generated-custom-cell";
    cell.m_contentFormat.m_valueFormatString = "generated-format";
    cell.m_backgroundColorCmc.m_name = "background-color";
    cell.m_backgroundColorCmc.m_bookName = "background-book";
    cell.m_contentFormat.m_contentColorCmc.m_name = "content-color";
    cell.m_contentFormat.m_contentColorCmc.m_bookName = "content-book";
    DRW_TableStyleBorder border;
    border.m_colorCmc.m_name = "border-color";
    border.m_colorCmc.m_bookName = "border-book";
    cell.m_borders.push_back(border);
    styleMap.m_cellStyles.push_back(cell);
    styleMap.m_subrecordRanges.push_back(
        {"generated-cell-subrecord", 2u, 16u, DRW::AC1027, 1u, true});

    const DRW_TableStyleCellStyle& retainedCell =
        styleMap.m_cellStyles.front();
    const DRW_TableStyleBorder& retainedBorder =
        retainedCell.m_borders.front();
    const DRW_DwgSubrecordRange& retainedRange =
        styleMap.m_subrecordRanges.front();
    const std::size_t expectedItems = styleMap.m_cellStyles.size()
        + styleMap.m_subrecordRanges.size()
        + retainedCell.m_borders.size();
    const std::size_t expectedBytes = sizeof(DRW_CellStyleMap)
        + styleMap.name.size() + 1u
        + styleMap.m_cellStyles.size() * sizeof(DRW_TableStyleCellStyle)
        + styleMap.m_subrecordRanges.size() * sizeof(DRW_DwgSubrecordRange)
        + retainedCell.m_borders.size() * sizeof(DRW_TableStyleBorder)
        + retainedCell.m_name.size() + 1u
        + retainedCell.m_contentFormat.m_valueFormatString.size() + 1u
        + retainedCell.m_backgroundColorCmc.m_name.size() + 1u
        + retainedCell.m_backgroundColorCmc.m_bookName.size() + 1u
        + retainedCell.m_contentFormat.m_contentColorCmc.m_name.size() + 1u
        + retainedCell.m_contentFormat.m_contentColorCmc.m_bookName.size() + 1u
        + retainedBorder.m_colorCmc.m_name.size() + 1u
        + retainedBorder.m_colorCmc.m_bookName.size() + 1u
        + retainedRange.m_name.size() + 1u
        + 2u * sizeof(void*);

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addCellStyleMap(styleMap);
    if (captured.cellStyleMapsCaptureFailed
        || captured.cellStyleMaps.size() != 1u
        || captured.cellStyleMapsRetainedRecords != 1u
        || captured.cellStyleMapsRetainedItems != expectedItems
        || captured.cellStyleMapsRetainedBytes != expectedBytes
        || captured.cellStyleMaps.front().m_cellStyles.front().m_name
            != retainedCell.m_name
        || captured.cellStyleMaps.front().m_subrecordRanges.front().m_name
            != retainedRange.m_name)
        return fail("typed CELLSTYLEMAP callback was not fully retained and accounted");

    if (expectedBytes > DRW::kMaxDxfBinaryPayloadBytes)
        return fail("typed CELLSTYLEMAP generated estimate exceeds its budget");
    dx_data exact;
    exact.cellStyleMapsRetainedBytes =
        DRW::kMaxDxfBinaryPayloadBytes - expectedBytes;
    dx_iface exactIface;
    exactIface.cData = &exact;
    exactIface.addCellStyleMap(styleMap);
    if (exact.cellStyleMapsCaptureFailed || exact.cellStyleMaps.size() != 1u
        || exact.cellStyleMapsRetainedRecords != 1u
        || exact.cellStyleMapsRetainedItems != expectedItems
        || exact.cellStyleMapsRetainedBytes
            != DRW::kMaxDxfBinaryPayloadBytes)
        return fail("typed CELLSTYLEMAP exact byte cap was not admitted");

    dx_data dxfBaselineExact;
    dxfBaselineExact.sourceFormat = dx_source_format::DXF;
    dxfBaselineExact.cellStyleMapsRetainedBytes =
        DRW::kMaxDxfBinaryPayloadBytes - 2u * expectedBytes;
    dx_iface dxfBaselineExactIface;
    dxfBaselineExactIface.cData = &dxfBaselineExact;
    dxfBaselineExactIface.addCellStyleMap(styleMap);
    if (dxfBaselineExact.cellStyleMapsCaptureFailed
        || dxfBaselineExact.cellStyleMaps.size() != 1u)
        return fail("typed CELLSTYLEMAP DXF snapshot exact combined budget was not admitted");
    dx_data dxfBaselineOneOver;
    dxfBaselineOneOver.sourceFormat = dx_source_format::DXF;
    dxfBaselineOneOver.cellStyleMapsRetainedBytes =
        DRW::kMaxDxfBinaryPayloadBytes - 2u * expectedBytes + 1u;
    dx_iface dxfBaselineOneOverIface;
    dxfBaselineOneOverIface.cData = &dxfBaselineOneOver;
    dxfBaselineOneOverIface.addCellStyleMap(styleMap);
    if (!dxfBaselineOneOver.cellStyleMapsCaptureFailed
        || !dxfBaselineOneOver.cellStyleMaps.empty())
        return fail("typed CELLSTYLEMAP DXF snapshot one-byte-over budget was admitted");

    const auto rejected = [&styleMap](const std::string& label,
                                      std::size_t retainedBytes,
                                      std::size_t retainedRecords,
                                      std::size_t retainedItems) {
        dx_data data;
        data.cellStyleMapsRetainedBytes = retainedBytes;
        data.cellStyleMapsRetainedRecords = retainedRecords;
        data.cellStyleMapsRetainedItems = retainedItems;
        dx_iface iface;
        iface.cData = &data;
        iface.addCellStyleMap(styleMap);
        if (!data.cellStyleMapsCaptureFailed || !data.cellStyleMaps.empty()
            || data.cellStyleMapsRetainedRecords != retainedRecords
            || data.cellStyleMapsRetainedItems != retainedItems
            || data.cellStyleMapsRetainedBytes != retainedBytes)
            return fail("typed CELLSTYLEMAP " + label
                        + " limit did not refuse copy and remain sticky");
        return true;
    };
    if (!rejected("bytes-one-over",
                  DRW::kMaxDxfBinaryPayloadBytes - expectedBytes + 1u,
                  0u, 0u)
        || !rejected("records", 0u, 100000u, 0u)
        || !rejected("items", 0u, 0u, 4000000u))
        return false;

    const auto verifyExportRefused = [](dx_data& data,
                                        const std::string& expectedDiagnostic,
                                        const std::string& label) {
        data.sourceFormat = dx_source_format::DXF;
        dx_iface iface;
        iface.cData = &data;
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-cell-style-map-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("CELLSTYLEMAP guard output path unexpectedly exists");
        std::ostringstream diagnostics;
        struct CerrRestore {
            std::streambuf* previous;
            explicit CerrRestore(std::streambuf* replacement)
                : previous(std::cerr.rdbuf(replacement)) {}
            ~CerrRestore() { std::cerr.rdbuf(previous); }
        } cerrRestore(diagnostics.rdbuf());
        const bool exported =
            iface.fileExport(output.string(), DRW::AC1027, false, &data, true);
        const std::string exportDiagnostics = diagnostics.str();
        std::cerr.rdbuf(cerrRestore.previous);
        if (exported
            || exportDiagnostics.find(expectedDiagnostic)
                == std::string::npos) {
            if (std::filesystem::exists(output)) {
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            return fail("CELLSTYLEMAP " + label
                        + " did not fail closed at its explicit export gate");
        }
        if (std::filesystem::exists(output)) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("CELLSTYLEMAP " + label
                        + " refusal published a DXF");
        }
        return true;
    };
    if (!verifyExportRefused(captured,
            "DXF-origin CELLSTYLEMAP replay requires the successful exact source version",
            "unserialized")
        || !verifyExportRefused(exact,
            "DXF-origin CELLSTYLEMAP replay requires the successful exact source version",
            "exact-budget"))
        return false;

    dx_data rejectedCapture;
    rejectedCapture.cellStyleMapsRetainedBytes =
        DRW::kMaxDxfBinaryPayloadBytes - expectedBytes + 1u;
    dx_iface rejectedCaptureIface;
    rejectedCaptureIface.cData = &rejectedCapture;
    rejectedCaptureIface.addCellStyleMap(styleMap);
    return verifyExportRefused(rejectedCapture,
        "typed CELLSTYLEMAP capture incomplete or over budget",
        "capture-failed");
}

bool associativeSourceHandleInventory() {
    const auto makeAssociative = [](std::uint32_t handle) {
        DRW_AssociativeObject object("ACDBASSOCNETWORK");
        object.handle = handle;
        return object;
    };

    dx_data uniqueDwg;
    uniqueDwg.sourceFormat = dx_source_format::DWG;
    uniqueDwg.dwgAssociativeObjects.push_back(makeAssociative(0x501u));
    dx_iface uniqueDwgGraph;
    if (!DxIfaceExtensionGraphTestAccess::prepare(
            uniqueDwgGraph, uniqueDwg, false))
        return fail("unique DWG associative identity was not admitted to the extension graph inventory");

    dx_data uniqueDxf;
    uniqueDxf.sourceFormat = dx_source_format::DXF;
    uniqueDxf.associativeObjects.push_back(makeAssociative(0x502u));
    dx_iface uniqueDxfGraph;
    if (!DxIfaceExtensionGraphTestAccess::prepare(
            uniqueDxfGraph, uniqueDxf, false))
        return fail("unique DXF associative identity was not admitted to the extension graph inventory");

    dx_data crossFamilyAlias;
    crossFamilyAlias.sourceFormat = dx_source_format::DWG;
    DRW_LType lineType;
    lineType.handle = 0x503u;
    crossFamilyAlias.lineTypes.push_back(lineType);
    crossFamilyAlias.dwgAssociativeObjects.push_back(
        makeAssociative(0x503u));
    dx_iface crossFamilyGraph;
    if (DxIfaceExtensionGraphTestAccess::prepare(
            crossFamilyGraph, crossFamilyAlias, false)
        || crossFamilyGraph.extensionGraphFailure()
            != dx_iface::ExtensionGraphFailure::InvalidGraph
        || crossFamilyGraph.extensionGraphFailureDetail().find(
               "associative source handle") == std::string::npos)
        return fail("associative handle alias with an LTYPE record was not rejected as a source identity collision");

    dx_data dictionaryAlias;
    dictionaryAlias.sourceFormat = dx_source_format::DWG;
    DRW_Dictionary dictionary;
    dictionary.handle = 0x504u;
    dictionaryAlias.dictionaries.push_back(dictionary);
    dictionaryAlias.dwgAssociativeObjects.push_back(
        makeAssociative(dictionary.handle));
    dx_iface dictionaryAliasGraph;
    if (DxIfaceExtensionGraphTestAccess::prepare(
            dictionaryAliasGraph, dictionaryAlias, false)
        || dictionaryAliasGraph.extensionGraphFailure()
            != dx_iface::ExtensionGraphFailure::InvalidGraph
        || dictionaryAliasGraph.extensionGraphFailureDetail().find(
               "DICTIONARY handle") == std::string::npos)
        return fail("associative handle alias with a DICTIONARY record was not rejected as a source identity collision");

    dx_data duplicateAssociative;
    duplicateAssociative.sourceFormat = dx_source_format::DWG;
    duplicateAssociative.dwgAssociativeObjects.push_back(
        makeAssociative(0x505u));
    duplicateAssociative.dwgAssociativeObjects.push_back(
        makeAssociative(0x505u));
    dx_iface duplicateGraph;
    if (DxIfaceExtensionGraphTestAccess::prepare(
            duplicateGraph, duplicateAssociative, false)
        || duplicateGraph.extensionGraphFailure()
            != dx_iface::ExtensionGraphFailure::InvalidGraph
        || duplicateGraph.extensionGraphFailureDetail().find(
               "associative source handle") == std::string::npos)
        return fail("duplicate associative source identities were not rejected");

    dx_data zeroHandle;
    zeroHandle.sourceFormat = dx_source_format::DWG;
    zeroHandle.dwgAssociativeObjects.push_back(makeAssociative(0u));
    dx_iface zeroHandleGraph;
    if (DxIfaceExtensionGraphTestAccess::prepare(
            zeroHandleGraph, zeroHandle, false)
        || zeroHandleGraph.extensionGraphFailure()
            != dx_iface::ExtensionGraphFailure::InvalidGraph)
        return fail("unaddressable associative source identity was admitted");

    dx_data noHandle;
    noHandle.sourceFormat = dx_source_format::DXF;
    noHandle.associativeObjects.push_back(makeAssociative(DRW::NoHandle));
    dx_iface noHandleGraph;
    if (DxIfaceExtensionGraphTestAccess::prepare(
            noHandleGraph, noHandle, false)
        || noHandleGraph.extensionGraphFailure()
            != dx_iface::ExtensionGraphFailure::InvalidGraph)
        return fail("sentinel associative source identity was admitted");
    return true;
}

bool associativeSourceHandleReservation() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const auto directory = std::filesystem::temp_directory_path();
    const auto pathFor = [&directory, nonce](const char* suffix) {
        return directory / (std::string("libdxfrw-associative-reservation-")
            + std::to_string(nonce) + suffix + ".dxf");
    };
    const auto baselinePath = pathFor("-baseline");
    const auto identityPath = pathFor("-identity");
    const auto fixedPath = pathFor("-fixed");
    struct Cleanup {
        std::array<std::filesystem::path, 3> paths;
        ~Cleanup() {
            for (const auto& path : paths) {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        }
    } cleanup{{baselinePath, identityPath, fixedPath}};

    const auto exportLineAndReadHandle = [](const std::filesystem::path& path,
                                            bool addAssociative,
                                            std::uint32_t associativeHandle,
                                            std::uint32_t& lineHandle) {
        dx_data source;
        source.sourceFormat = dx_source_format::DWG;
        source.sourceVersion = DRW::AC1024;
        auto* line = new DRW_Line();
        line->layer = "0";
        line->basePoint = DRW_Coord(1.0, 2.0, 0.0);
        line->secPoint = DRW_Coord(3.0, 4.0, 0.0);
        source.mBlock->ent.push_back(line);
        if (addAssociative) {
            source.importGeneration = 1u;
            source.hasNamedObjectDictionary = true;
            source.namedObjectDictionary.handle = 0x900u;
            source.namedObjectDictionary.name = "NOD";
            source.namedObjectDictionary.m_entries.push_back(
                {"ACAD_ASSOCNETWORK", 0x901u});

            DRW_Dictionary associationDictionary;
            associationDictionary.handle = 0x901u;
            associationDictionary.parentHandle = 0x900u;
            associationDictionary.m_entries.push_back(
                {"ACAD_ASSOCNETWORK", 0x902u});
            source.dictionaries.push_back(associationDictionary);

            DRW_AssociativeObject network("ACDBASSOCNETWORK");
            network.handle = 0x902u;
            network.parentHandle = associationDictionary.handle;
            network.reactorHandles.push_back(associationDictionary.handle);
            network.m_classVersion = 1u;
            network.m_networkFieldsParsed = true;
            network.m_networkVersion = 0;
            network.m_networkActionIndex = 1;
            network.m_actions.push_back({true, associativeHandle});
            network.m_prefixStatuses.push_back({
                DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
                0u, 0u, 1u,
                DRW_AssociativePrefixStatus::ParseStatus::Complete,
                2u, 0u, 0, "authored reservation action profile"});
            network.m_prefixStatuses.push_back({
                DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork,
                0u, 0u, 1u,
                DRW_AssociativePrefixStatus::ParseStatus::Complete,
                1u, 0u, 1, "authored reservation network profile"});

            DRW_AssociativeObject variable("ACDBASSOCVARIABLE");
            variable.handle = associativeHandle;
            variable.parentHandle = network.handle;
            variable.m_classVersion = 1u;
            variable.m_owningNetworkHandle = network.handle;
            variable.m_associativeVariableFieldsParsed = true;
            variable.m_associativeVariableWireComplete = true;
            variable.m_variableOwnedDependenciesParsed = true;
            variable.m_variableClassVersion = 2;
            variable.m_variableName = "RESERVED_SOURCE_ID";
            variable.m_variableExpression = "1";
            variable.m_variableEvaluator =
                "AcDbAssocExpressionEvaluator";
            variable.m_variableDescription = "handle reservation control";
            variable.m_variableValueParsed = true;
            variable.m_variableValueCode = 90;
            variable.m_variableValueKind =
                DRW_AssociativeObject::EvalVariantKind::Int32;
            variable.m_variableValueInt32 = 1;
            variable.m_prefixStatuses.push_back({
                DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
                0u, 0u, 1u,
                DRW_AssociativePrefixStatus::ParseStatus::Complete,
                2u, 0u, 0, "authored reservation variable action"});
            variable.m_prefixStatuses.push_back({
                DRW_AssociativePrefixStatus::Kind::AcDbAssocVariable,
                0u, 0u, 2u,
                DRW_AssociativePrefixStatus::ParseStatus::Complete,
                0u, 10u, 0, "authored reservation variable profile"});
            source.dwgAssociativeObjects.push_back(network);
            source.dwgAssociativeObjects.push_back(variable);

            dx_associativeDwgImportReceipt& receipt =
                source.associativeDwgImport;
            receipt.generation = source.importGeneration;
            receipt.sourceVersion = source.sourceVersion;
            receipt.typedRange.begin = 0u;
            receipt.typedRange.end = source.dwgAssociativeObjects.size();
            receipt.typedCallbacks = source.dwgAssociativeObjects.size();
            receipt.successful = true;
            receipt.captureComplete = true;
        }

        dx_iface writer;
        if (!writer.fileExport(path.string(), DRW::AC1024, false,
                               &source, false))
            return false;
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false)
            || readback.mBlock == nullptr)
            return false;
        std::size_t lines = 0u;
        for (const DRW_Entity* entity : readback.mBlock->ent) {
            if (entity != nullptr && entity->eType == DRW::LINE) {
                lineHandle = entity->handle;
                ++lines;
            }
        }
        return lines == 1u && lineHandle != 0u
            && lineHandle != DRW::NoHandle;
    };

    std::uint32_t baselineLineHandle = 0u;
    if (!exportLineAndReadHandle(baselinePath, false, 0u,
                                 baselineLineHandle))
        return fail("could not export/read the generated LINE allocator baseline");

    std::uint32_t identityLineHandle = 0u;
    if (!exportLineAndReadHandle(identityPath, true, baselineLineHandle,
                                 identityLineHandle)
        || identityLineHandle == baselineLineHandle)
        return fail("associative source identity was not reserved before generated LINE allocation: baseline="
            + std::to_string(baselineLineHandle) + " identity="
            + std::to_string(identityLineHandle));

    std::uint32_t fixedCollisionLineHandle = 0u;
    if (!exportLineAndReadHandle(fixedPath, true, 0x10u,
                                 fixedCollisionLineHandle)
        || fixedCollisionLineHandle == baselineLineHandle)
        return fail("fixed-handle associative source did not reserve its remapped output identity");
    return true;
}

bool associativeDwgGeometryDependencyGraphExport() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const auto directory = std::filesystem::temp_directory_path();
    for (const bool binary : {false, true}) {
        const auto path = directory / ("libdxfrw-associative-geometry-"
            + std::to_string(nonce)
            + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{path};

        dx_data source;
        source.sourceFormat = dx_source_format::DWG;
        source.sourceVersion = DRW::AC1024;
        source.importGeneration = 1u;
        source.hasNamedObjectDictionary = true;
        source.namedObjectDictionary.handle = 0x900u;
        source.namedObjectDictionary.name = "NOD";
        source.namedObjectDictionary.m_entries.push_back(
            {"ACAD_ASSOCNETWORK", 0x901u});

        DRW_Dictionary associationDictionary;
        associationDictionary.handle = 0x901u;
        associationDictionary.parentHandle =
            source.namedObjectDictionary.handle;
        associationDictionary.m_entries.push_back(
            {"ACAD_ASSOCNETWORK", 0x902u});
        source.dictionaries.push_back(associationDictionary);

        auto* line = new DRW_Line();
        line->handle = 0x905u;
        line->layer = "0";
        line->basePoint = DRW_Coord(1.0, 2.0, 0.0);
        line->secPoint = DRW_Coord(3.0, 4.0, 0.0);
        line->reactorHandles.push_back(0x904u);
        source.mBlock->ent.push_back(line);

        DRW_AssociativeObject network("ACDBASSOCNETWORK");
        network.handle = 0x902u;
        network.parentHandle = associationDictionary.handle;
        network.reactorHandles.push_back(associationDictionary.handle);
        network.m_classVersion = 1u;
        network.m_networkFieldsParsed = true;
        network.m_networkVersion = 0;
        network.m_networkActionIndex = 1;
        network.m_actions.push_back({true, 0x903u});
        network.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            2u, 0u, 0, "authored root-network action profile"});
        network.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            1u, 0u, 1, "authored root-network group membership"});

        DRW_AssociativeObject group("ACDBASSOC2DCONSTRAINTGROUP");
        group.handle = 0x903u;
        group.parentHandle = network.handle;
        group.m_classVersion = 1u;
        group.m_maxDependencyIndex = 143;
        group.m_owningNetworkHandle = network.handle;
        group.m_constraintGroupBodyParsed = true;
        group.m_constraintGroupVersion = 0;
        group.m_constraintActionsParsed = true;
        group.m_constraintActionCount = 1;
        group.m_constraintActions.push_back(0x904u);
        group.m_constraintNextNodeIdRead = true;
        group.m_constraintNextNodeId = 2;
        group.m_constraintNodesParsed = true;
        group.m_constraintNodeCount = 1;
        DRW_AssociativeConstraintNode node;
        node.m_className = "AcConstrainedImplicitPoint";
        node.m_nodeId = 1;
        node.m_dataKind =
            DRW_AssociativeConstraintNode::DataKind::ImplicitPoint;
        node.m_hasGeometryDependency = true;
        node.m_geometryDependencyCode = DRW::DwgSoftPointer;
        node.m_geometryDependencyHandle = 0x904u;
        node.m_geometryNodeId = 7;
        node.m_classDataParsed = true;
        group.m_constraintNodes.push_back(node);
        group.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            2u, 0u, 0, "authored constraint-group action profile"});
        group.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssoc2dConstraintGroup,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            2u, 1u, 1, "authored inline implicit-point profile"});

        DRW_AssociativeObject dependency("ACDBASSOCGEOMDEPENDENCY");
        dependency.handle = 0x904u;
        dependency.parentHandle = group.handle;
        dependency.m_classVersion = 1u;
        dependency.m_dependencyFieldsParsed = true;
        dependency.m_dependencyWireComplete = true;
        dependency.m_dependencyIsRead = true;
        dependency.m_dependencyIsAttachedToObject = true;
        dependency.m_dependencyIsDelegatingToOwningAction = true;
        dependency.m_dependencyOrder = -10000;
        dependency.m_dependencyHandle = line->handle;
        dependency.m_geomDependencyFieldsParsed = true;
        dependency.m_geomClassVersion = 0;
        dependency.m_geomEnabled = true;
        dependency.m_geomPersistentSubentityClassName =
            "AcDbAssocEdgePersSubentId";
        dependency.m_geomPersistentSubentityFieldsParsed = true;
        dependency.m_geomPersistentSubentityClassVersion = 0;
        dependency.m_geomPersistentSubentityIndex1 = 201;
        dependency.m_geomPersistentSubentityIndex2 = 202;
        dependency.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            4u, 0u, 0, "authored geometry-dependency prefix"});
        dependency.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocGeomDependency,
            0u, 0u, 0u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            0u, 4u, 0, "authored SingleEdge subclass profile"});

        source.dwgAssociativeObjects = {network, group, dependency};
        dx_associativeDwgImportReceipt& receipt =
            source.associativeDwgImport;
        receipt.generation = source.importGeneration;
        receipt.sourceVersion = source.sourceVersion;
        receipt.typedRange.begin = 0u;
        receipt.typedRange.end = source.dwgAssociativeObjects.size();
        receipt.typedCallbacks = source.dwgAssociativeObjects.size();
        receipt.successful = true;
        receipt.captureComplete = true;

        struct MutatingGeometryExporter final : dx_iface {
            dx_data* source{nullptr};
            bool mutateGeometryTargetAfterEntities{false};
            int mutateEdgeFieldAfterEntities{-1};
            bool edgeMutationApplied{false};

            void writeEntities() override {
                dx_iface::writeEntities();
                if (source == nullptr
                    || (!mutateGeometryTargetAfterEntities
                        && mutateEdgeFieldAfterEntities < 0))
                    return;
                for (DRW_AssociativeObject& object :
                     source->dwgAssociativeObjects) {
                    if (object.m_recordName
                            == "ACDBASSOCGEOMDEPENDENCY") {
                        if (mutateGeometryTargetAfterEntities) {
                            mutateGeometryTargetAfterEntities = false;
                            object.m_dependencyHandle = 0xDEADu;
                        }
                        switch (mutateEdgeFieldAfterEntities) {
                        case 0:
                            object.m_geomPersistentSubentityFieldsParsed =
                                false;
                            edgeMutationApplied = true;
                            break;
                        case 1:
                            ++object.m_geomPersistentSubentityClassVersion;
                            edgeMutationApplied = true;
                            break;
                        case 2:
                            ++object.m_geomPersistentSubentityIndex1;
                            edgeMutationApplied = true;
                            break;
                        case 3:
                            ++object.m_geomPersistentSubentityIndex2;
                            edgeMutationApplied = true;
                            break;
                        default:
                            break;
                        }
                        mutateEdgeFieldAfterEntities = -1;
                        return;
                    }
                }
            }
        } exporter;
        exporter.source = &source;
        const auto retainedDestination = [&path](const std::string& marker) {
            std::ifstream input(path, std::ios::binary);
            const std::string contents{
                std::istreambuf_iterator<char>(input),
                std::istreambuf_iterator<char>()};
            return contents == marker;
        };
        const std::string sentinel = "associative graph destination sentinel";
        {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            if (!output || !(output << sentinel))
                return fail("could not seed geometry-associative output sentinel");
        }
        source.dwgAssociativeObjects[1].m_constraintActions.front() = 0xDEADu;
        if (exporter.fileExport(path.string(), DRW::AC1024, binary, &source,
                false, true, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete)
            || !retainedDestination(sentinel))
            return fail("unresolved geometry-dependency action did not refuse atomically");

        source.dwgAssociativeObjects[1].m_constraintActions.front() = 0x904u;
        for (int field = 0; field < 4; ++field) {
            exporter.edgeMutationApplied = false;
            exporter.mutateEdgeFieldAfterEntities = field;
            if (exporter.fileExport(path.string(), DRW::AC1024, binary,
                    &source, false, true,
                    dx_dxfSourceTextPolicy::Compatible,
                    DRW::DxfTextWritePolicy::RequireLossless,
                    dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                    dx_dwgReadCompletenessPolicy::RequireComplete)
                || !exporter.edgeMutationApplied
                || !retainedDestination(sentinel))
                return fail("late Edge subentity-field mutation was not refused atomically: field="
                    + std::to_string(field));
            DRW_AssociativeObject& mutated =
                source.dwgAssociativeObjects[2];
            switch (field) {
            case 0:
                mutated.m_geomPersistentSubentityFieldsParsed = true;
                break;
            case 1:
                --mutated.m_geomPersistentSubentityClassVersion;
                break;
            case 2:
                --mutated.m_geomPersistentSubentityIndex1;
                break;
            case 3:
                --mutated.m_geomPersistentSubentityIndex2;
                break;
            default:
                return fail("unexpected Edge field mutation selector");
            }
        }

        exporter.mutateGeometryTargetAfterEntities = true;
        if (exporter.fileExport(path.string(), DRW::AC1024, binary, &source,
                false, true, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete)
            || source.dwgAssociativeObjects[2].m_dependencyHandle != 0xDEADu
            || !retainedDestination(sentinel))
            return fail("late geometry-dependency source mutation did not refuse atomically");

        source.dwgAssociativeObjects[2].m_dependencyHandle = line->handle;
        if (!exporter.fileExport(path.string(), DRW::AC1024, binary, &source,
                false, true, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete))
            return fail("corrected geometry-dependency graph could not retry: "
                + std::string(exporter.extensionGraphFailureName()) + ": "
                + exporter.extensionGraphFailureDetail());

        if (countDxfRecord(path, binary, "ACDBASSOCNETWORK") != 1u
            || countDxfRecord(path, binary,
                              "ACDBASSOC2DCONSTRAINTGROUP") != 1u
            || countDxfRecord(path, binary,
                              "ACDBASSOCGEOMDEPENDENCY") != 1u)
            return fail("geometry-associative graph output has missing or duplicate records");

        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false)
            || readback.associativeObjects.size() != 3u
            || readback.mBlock == nullptr)
            return fail("geometry-associative graph output did not re-import");
        const auto readNetwork = std::find_if(
            readback.associativeObjects.begin(),
            readback.associativeObjects.end(),
            [](const DRW_AssociativeObject& object) {
                return object.m_recordName == "ACDBASSOCNETWORK";
            });
        const auto readGroup = std::find_if(
            readback.associativeObjects.begin(),
            readback.associativeObjects.end(),
            [](const DRW_AssociativeObject& object) {
                return object.m_recordName
                    == "ACDBASSOC2DCONSTRAINTGROUP";
            });
        const auto readDependency = std::find_if(
            readback.associativeObjects.begin(),
            readback.associativeObjects.end(),
            [](const DRW_AssociativeObject& object) {
                return object.m_recordName
                    == "ACDBASSOCGEOMDEPENDENCY";
            });
        const DRW_Line* readLine = nullptr;
        std::size_t lineCount = 0u;
        for (const DRW_Entity* entity : readback.mBlock->ent) {
            if (entity != nullptr && entity->eType == DRW::LINE) {
                readLine = dynamic_cast<const DRW_Line*>(entity);
                ++lineCount;
            }
        }
        if (readNetwork == readback.associativeObjects.end()
            || readGroup == readback.associativeObjects.end()
            || readDependency == readback.associativeObjects.end()
            || readLine == nullptr || lineCount != 1u)
            return fail("geometry-associative graph is missing a network, group, dependency, or LINE after readback");
        if (readNetwork->m_actions.size() != 1u
            || !readNetwork->m_actions.front().m_isOwned
            || readNetwork->m_actions.front().m_handle != readGroup->handle
            || readGroup->parentHandle != readNetwork->handle
            || readGroup->m_maxDependencyIndex != 143)
            return fail("geometry-associative network to group ownership changed on readback");
        if (readGroup->m_constraintActions !=
                std::vector<std::uint32_t>{readDependency->handle}
            || readGroup->m_constraintNodes.size() != 1u
            || !readGroup->m_constraintNodes.front().m_hasGeometryDependency
            || readGroup->m_constraintNodes.front().m_geometryDependencyHandle
                != readDependency->handle)
            return fail("geometry-associative group action or inline node reference changed on readback: actions="
                + std::to_string(readGroup->m_constraintActions.size())
                + " expected-action=" + std::to_string(readDependency->handle)
                + " nodes=" + std::to_string(readGroup->m_constraintNodes.size())
                + (readGroup->m_constraintNodes.empty() ? std::string()
                    : " has-geometry="
                        + std::to_string(readGroup->m_constraintNodes.front()
                                .m_hasGeometryDependency)
                        + " geometry="
                        + std::to_string(readGroup->m_constraintNodes.front()
                                .m_geometryDependencyHandle)));
        if (readDependency->parentHandle != readGroup->handle
            || !readDependency->m_dependencyWireComplete
            || readDependency->m_dependencyOrder != -10000
            || readDependency->m_dependencyHandle != readLine->handle
            || !readDependency->m_geomDependencyFieldsParsed
            || readDependency->m_geomClassVersion != 0
            || readDependency->m_geomPersistentSubentityClassName
                != "AcDbAssocEdgePersSubentId"
            || !readDependency->m_geomPersistentSubentityFieldsParsed
            || readDependency->m_geomPersistentSubentityClassVersion != 0
            || readDependency->m_geomPersistentSubentityIndex1 != 201
            || readDependency->m_geomPersistentSubentityIndex2 != 202)
            return fail("geometry-associative dependency owner, target, or subclass fields changed on readback: owner="
                + std::to_string(readDependency->parentHandle)
                + " expected-owner=" + std::to_string(readGroup->handle)
                + " wire-complete="
                + std::to_string(readDependency->m_dependencyWireComplete)
                + " target=" + std::to_string(readDependency->m_dependencyHandle)
                + " expected-target=" + std::to_string(readLine->handle)
                + " geom-parsed="
                + std::to_string(readDependency->m_geomDependencyFieldsParsed)
                + " geom-version="
                + std::to_string(readDependency->m_geomClassVersion)
                + " subentity="
                + readDependency->m_geomPersistentSubentityClassName);
        if (readLine->reactorHandles
            != std::vector<std::uint32_t>{readDependency->handle})
            return fail("geometry-associative target reactor backlink changed on readback");

        if (readback.sourceFormat != dx_source_format::DXF
            || readback.sourceVersion != DRW::AC1024
            || !readback.dynamicBlockObjects.empty()
            || readback.associativeObjects.size() != 3u
            || readback.rawAssociativeObjects.size() != 3u)
            return fail("generated associative-only DXF replay control has an unexpected carrier set");

        const auto replayPath = directory / ("libdxfrw-associative-dxf-replay-"
            + std::to_string(nonce)
            + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct ReplayCleanup {
            std::filesystem::path path;
            ~ReplayCleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } replayCleanup{replayPath};
        const std::string replaySentinel =
            "associative-only replay must preserve this destination\n";
        const auto seedReplayDestination = [&]() {
            std::ofstream output(replayPath,
                std::ios::binary | std::ios::trunc);
            return output && static_cast<bool>(output << replaySentinel);
        };
        const auto replayDestinationPreserved = [&]() {
            std::ifstream input(replayPath, std::ios::binary);
            return input && std::string{
                std::istreambuf_iterator<char>(input), {}} == replaySentinel;
        };
        class LateAssociativeMutationExporter final : public dx_iface {
        public:
            bool mutateAfterObjects{false};
            bool applied{false};

            void writeObjects() override {
                dx_iface::writeObjects();
                if (!mutateAfterObjects || cData == nullptr)
                    return;
                for (DRW_AssociativeObject& object :
                     cData->associativeObjects) {
                    if (object.m_recordName != "ACDBASSOCNETWORK")
                        continue;
                    ++object.m_networkVersion;
                    applied = true;
                    return;
                }
            }
        } replayExporter;
        const auto exportAssociativeOnlyDxf = [&]() {
            return replayExporter.fileExport(
                replayPath.string(), DRW::AC1024, binary, &readback,
                false, true, dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete);
        };
        const auto networkOriginal = std::find_if(
            readback.associativeObjects.begin(),
            readback.associativeObjects.end(),
            [](const DRW_AssociativeObject& object) {
                return object.m_recordName == "ACDBASSOCNETWORK";
            });
        if (networkOriginal == readback.associativeObjects.end()
            || !seedReplayDestination())
            return fail("could not prepare associative-only DXF replay control");
        const std::int32_t originalNetworkVersion =
            networkOriginal->m_networkVersion;
        const std::uint32_t networkHandle = networkOriginal->handle;
        replayExporter.mutateAfterObjects = true;
        replayExporter.applied = false;
        const bool mutationRefused = !exportAssociativeOnlyDxf();
        replayExporter.mutateAfterObjects = false;
        auto networkAfterMutation = std::find_if(
            readback.associativeObjects.begin(),
            readback.associativeObjects.end(),
            [networkHandle](const DRW_AssociativeObject& object) {
                return object.handle == networkHandle
                    && object.m_recordName == "ACDBASSOCNETWORK";
            });
        if (networkAfterMutation != readback.associativeObjects.end())
            networkAfterMutation->m_networkVersion = originalNetworkVersion;
        if (!mutationRefused || !replayExporter.applied
            || !replayDestinationPreserved()
            || readback.associativeDxfImport.qualifiedRecords != 0u)
            return fail("associative-only late mutation was not refused atomically");

        const bool retrySucceeded = exportAssociativeOnlyDxf();
        if (!retrySucceeded
            || readback.associativeDxfImport.qualifiedRecords
                != readback.associativeObjects.size()) {
            return fail("corrected associative-only DXF replay did not retry with complete qualification");
        }
        dx_data replayReadback;
        dx_iface replayReader;
        if (!replayReader.fileImport(replayPath.string(), &replayReadback,
                false)
            || replayReadback.sourceFormat != dx_source_format::DXF
            || replayReadback.sourceVersion != DRW::AC1024
            || !replayReadback.dynamicBlockObjects.empty()
            || replayReadback.associativeObjects.size() != 3u
            || replayReadback.rawAssociativeObjects.size() != 3u)
            return fail("associative-only DXF replay did not freshly read back all typed/raw records");
        for (const DRW_AssociativeObject& original :
             readback.associativeObjects) {
            const auto actual = std::find_if(
                replayReadback.associativeObjects.begin(),
                replayReadback.associativeObjects.end(),
                [&original](const DRW_AssociativeObject& object) {
                    return object.handle == original.handle;
                });
            if (actual == replayReadback.associativeObjects.end()
                || actual->m_recordName != original.m_recordName
                || actual->parentHandle != original.parentHandle)
                return fail("associative-only DXF replay changed a record identity or field: "
                    + original.m_recordName + " "
                    + (binary ? "binary" : "ascii"));
            if (original.m_recordName == "ACDBASSOCNETWORK"
                && (actual->m_networkVersion != original.m_networkVersion
                    || actual->m_networkActionIndex
                        != original.m_networkActionIndex
                    || actual->m_actions.size() != original.m_actions.size()))
                return fail(std::string(
                    "associative-only replay changed network fields: ")
                    + (binary ? "binary" : "ascii"));
            if (original.m_recordName
                    == "ACDBASSOC2DCONSTRAINTGROUP"
                && (actual->m_constraintActions
                        != original.m_constraintActions
                    || actual->m_constraintNodes.size()
                        != original.m_constraintNodes.size()
                    || actual->m_constraintNodeCount
                        != original.m_constraintNodeCount))
                return fail(std::string(
                    "associative-only replay changed constraint-group fields: ")
                    + (binary ? "binary" : "ascii"));
            if (original.m_recordName == "ACDBASSOCGEOMDEPENDENCY"
                && (actual->m_dependencyHandle
                        != original.m_dependencyHandle
                    || actual->m_dependencyOrder
                        != original.m_dependencyOrder
                    || actual->m_geomDependencyFieldsParsed
                        != original.m_geomDependencyFieldsParsed
                    || actual->m_geomPersistentSubentityClassName
                        != original.m_geomPersistentSubentityClassName
                    || actual->m_geomPersistentSubentityFieldsParsed
                        != original.m_geomPersistentSubentityFieldsParsed
                    || actual->m_geomPersistentSubentityClassVersion
                        != original.m_geomPersistentSubentityClassVersion
                    || actual->m_geomPersistentSubentityIndex1
                        != original.m_geomPersistentSubentityIndex1
                    || actual->m_geomPersistentSubentityIndex2
                        != original.m_geomPersistentSubentityIndex2))
                return fail(std::string(
                    "associative-only replay changed geometry-dependency fields: ")
                    + (binary ? "binary" : "ascii"));
        }
    }
    return true;
}

bool associativeDwgRootNetworkValueDependencyExport() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const auto directory = std::filesystem::temp_directory_path();
    for (const bool binary : {false, true}) {
        const auto path = directory / ("libdxfrw-associative-graph-"
            + std::to_string(nonce) + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{path};

        dx_data source;
        source.sourceFormat = dx_source_format::DWG;
        source.sourceVersion = DRW::AC1024;
        source.importGeneration = 1u;
        source.hasNamedObjectDictionary = true;
        source.namedObjectDictionary.handle = 0x900u;
        source.namedObjectDictionary.name = "NOD";
        source.namedObjectDictionary.m_entries.push_back(
            {"ACAD_ASSOCNETWORK", 0x901u});

        DRW_Dictionary associationDictionary;
        associationDictionary.handle = 0x901u;
        associationDictionary.parentHandle =
            source.namedObjectDictionary.handle;
        associationDictionary.m_entries.push_back(
            {"ACAD_ASSOCNETWORK", 0xDu});
        source.dictionaries.push_back(associationDictionary);

        DRW_AssociativeObject network("ACDBASSOCNETWORK");
        network.handle = 0xDu;
        network.parentHandle = associationDictionary.handle;
        network.reactorHandles.push_back(associationDictionary.handle);
        network.m_classVersion = 1u;
        network.m_networkFieldsParsed = true;
        network.m_networkVersion = 0;
        network.m_networkActionIndex = 1;
        network.m_actions.push_back({true, 0x903u});
        network.m_actions.push_back({true, 0x904u});
        network.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            2u, 0u, 0, "authored network/action profile"});
        network.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            2u, 0u, 2, "authored root network profile"});

        DRW_AssociativeObject variable("ACDBASSOCVARIABLE");
        variable.handle = 0x903u;
        variable.parentHandle = network.handle;
        variable.m_classVersion = 1u;
        variable.m_owningNetworkHandle = network.handle;
        variable.m_associativeVariableFieldsParsed = true;
        variable.m_associativeVariableWireComplete = true;
        variable.m_variableOwnedDependenciesParsed = true;
        variable.m_variableOwnedDependencies.push_back({true, 0x905u});
        variable.m_variableSuffixMarkerPresent = true;
        variable.m_variableSuffixMarker = 0;
        variable.m_variableClassVersion = 2;
        variable.m_variableName = "AUTHORED_VALUE";
        variable.m_variableExpression = "17";
        variable.m_variableEvaluator = "AcDbAssocExpressionEvaluator";
        variable.m_variableDescription = "locally authored graph test";
        variable.m_variableValueParsed = true;
        variable.m_variableValueCode = 90;
        variable.m_variableValueKind =
            DRW_AssociativeObject::EvalVariantKind::Int32;
        variable.m_variableValueInt32 = 17;
        variable.m_maxDependencyIndex = 1;
        variable.m_variableHasT78 = false;
        variable.m_variableB290 = false;
        variable.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            2u, 0u, 0, "authored variable/action profile"});
        variable.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocVariable,
            0u, 0u, 2u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            1u, 10u, 1, "authored variable with one owned child"});

        DRW_AssociativeObject targetVariable("ACDBASSOCVARIABLE");
        targetVariable.handle = 0x904u;
        targetVariable.parentHandle = network.handle;
        targetVariable.reactorHandles.push_back(0x905u);
        targetVariable.m_classVersion = 1u;
        targetVariable.m_owningNetworkHandle = network.handle;
        targetVariable.m_associativeVariableFieldsParsed = true;
        targetVariable.m_associativeVariableWireComplete = true;
        targetVariable.m_variableOwnedDependenciesParsed = true;
        targetVariable.m_variableClassVersion = 2;
        targetVariable.m_variableName = "TARGET_VALUE";
        targetVariable.m_variableExpression = "17";
        targetVariable.m_variableEvaluator =
            "AcDbAssocExpressionEvaluator";
        targetVariable.m_variableDescription = "dependency target";
        targetVariable.m_variableValueParsed = true;
        targetVariable.m_variableValueCode = 90;
        targetVariable.m_variableValueKind =
            DRW_AssociativeObject::EvalVariantKind::Int32;
        targetVariable.m_variableValueInt32 = 17;
        targetVariable.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            2u, 0u, 0, "authored target-variable action"});
        targetVariable.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocVariable,
            0u, 0u, 2u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            0u, 10u, 0, "authored fully consumed target variable"});

        DRW_AssociativeObject valueDependency(
            "ACDBASSOCVALUEDEPENDENCY");
        valueDependency.handle = 0x905u;
        valueDependency.parentHandle = variable.handle;
        valueDependency.m_classVersion = 1u;
        valueDependency.m_dependencyFieldsParsed = true;
        valueDependency.m_dependencyWireComplete = true;
        valueDependency.m_dependencyIsRead = true;
        valueDependency.m_dependencyIsAttachedToObject = true;
        valueDependency.m_dependencyIsDelegatingToOwningAction = true;
        valueDependency.m_dependencyHandle = targetVariable.handle;
        valueDependency.m_dependencyBodyId = 2;
        valueDependency.m_valueDependencyFieldsParsed = true;
        valueDependency.m_valueDependencyClassVersion = 0;
        valueDependency.m_valueDependencyValueCode = 90;
        valueDependency.m_valueDependencyValueKind =
            DRW_AssociativeObject::EvalVariantKind::Int32;
        valueDependency.m_valueDependencyValueInt32 = 17;
        valueDependency.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            4u, 0u, 0, "authored fully consumed value-dependency profile"});
        valueDependency.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocValueDependency,
            0u, 0u, 0u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            0u, 3u, 90, "authored cached integer value profile"});

        source.dwgAssociativeObjects.push_back(network);
        source.dwgAssociativeObjects.push_back(variable);
        source.dwgAssociativeObjects.push_back(targetVariable);
        source.dwgAssociativeObjects.push_back(valueDependency);
        dx_associativeDwgImportReceipt& receipt =
            source.associativeDwgImport;
        receipt.generation = source.importGeneration;
        receipt.sourceVersion = source.sourceVersion;
        receipt.typedRange.begin = 0u;
        receipt.typedRange.end = source.dwgAssociativeObjects.size();
        receipt.typedCallbacks = source.dwgAssociativeObjects.size();
        receipt.successful = true;
        receipt.captureComplete = true;

        struct LateVariableFailureExporter final : dx_iface {
            bool invalidateVariableBeforeObjects{false};
            bool mutateDependencyTargetAfterEntities{false};
            void writeEntities() override {
                dx_iface::writeEntities();
                if (!mutateDependencyTargetAfterEntities || cData == nullptr)
                    return;
                mutateDependencyTargetAfterEntities = false;
                for (DRW_AssociativeObject& object :
                     cData->dwgAssociativeObjects) {
                    if (object.m_recordName
                            == "ACDBASSOCVALUEDEPENDENCY") {
                        object.m_dependencyHandle = 0xDEADu;
                        return;
                    }
                }
            }
            void writeObjects() override {
                if (invalidateVariableBeforeObjects && cData != nullptr) {
                    for (DRW_AssociativeObject& object :
                         cData->dwgAssociativeObjects) {
                        if (object.m_recordName == "ACDBASSOCVARIABLE") {
                            object.m_associativeVariableWireComplete = false;
                            break;
                        }
                    }
                }
                dx_iface::writeObjects();
            }
        } exporter;

        const auto retainedDestination = [&path](const std::string& marker) {
            std::ifstream input(path, std::ios::binary);
            const std::string content{
                std::istreambuf_iterator<char>(input),
                std::istreambuf_iterator<char>()};
            return content == marker;
        };
        const std::string sentinel = "existing associative destination";
        {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            if (!output || !(output << sentinel))
                return fail("could not seed associative output sentinel");
        }
        exporter.invalidateVariableBeforeObjects = true;
        if (exporter.fileExport(path.string(), DRW::AC1024, binary, &source,
                false, true, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete)
            || !retainedDestination(sentinel))
            return fail("late associative write failure replaced the destination");

        for (DRW_AssociativeObject& object : source.dwgAssociativeObjects) {
            if (object.m_recordName == "ACDBASSOCVARIABLE")
                object.m_associativeVariableWireComplete = true;
        }
        exporter.invalidateVariableBeforeObjects = false;
        exporter.mutateDependencyTargetAfterEntities = true;
        if (exporter.fileExport(path.string(), DRW::AC1024, binary, &source,
                false, true, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete)
            || source.dwgAssociativeObjects[3].m_dependencyHandle != 0xDEADu
            || !retainedDestination(sentinel))
            return fail("late value-dependency target mutation did not refuse atomically");
        source.dwgAssociativeObjects[3].m_dependencyHandle = targetVariable.handle;
        if (!exporter.fileExport(path.string(), DRW::AC1024, binary, &source,
                false, true, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete))
            return fail("corrected AC1024 associative graph could not retry: "
                + std::string(exporter.extensionGraphFailureName()) + ": "
                + exporter.extensionGraphFailureDetail());
        if (countDxfRecord(path, binary, "ACDBASSOCNETWORK") != 1u
            || countDxfRecord(path, binary, "ACDBASSOCVARIABLE") != 2u
            || countDxfRecord(path, binary,
                              "ACDBASSOCVALUEDEPENDENCY") != 1u)
            return fail("AC1024 associative graph output has missing or duplicate records");

        const auto readWireRecord = [&path, binary](const std::string& name,
                std::size_t occurrence,
                std::vector<std::pair<int, std::string>>& groups) {
            std::ifstream input(path, std::ios::binary);
            if (!input)
                return false;
            if (binary)
                input.seekg(22);
            if (!input)
                return false;
            std::unique_ptr<dxfReader> wireReader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            wireReader->setVersion("AC1024", true);
            bool inRecord = false;
            int code = 0;
            while (wireReader->readRec(&code)) {
                if (code == 0) {
                    const std::string value = wireReader->getString();
                    if (inRecord) {
                        if (occurrence == 0u)
                            return !input.bad();
                        --occurrence;
                        groups.clear();
                        inRecord = false;
                    }
                    inRecord = value == name;
                    if (inRecord)
                        groups.emplace_back(code, value);
                    continue;
                }
                if (!inRecord)
                    continue;
                std::string value;
                switch (code) {
                case 5:
                case 330:
                case 360:
                    if (!wireReader->isValidHandleString())
                        return false;
                    value = std::to_string(wireReader->getHandleString());
                    break;
                case 70:
                case 90:
                    value = std::to_string(wireReader->getInt32());
                    break;
                case 290:
                    value = wireReader->getBool() ? "1" : "0";
                    break;
                case 1:
                    value = wireReader->getUtf8String();
                    break;
                case 100:
                case 102:
                    value = wireReader->getString();
                    break;
                default:
                    return false;
                }
                groups.emplace_back(code, std::move(value));
            }
            return inRecord && occurrence == 0u && !input.bad();
        };
        std::vector<std::pair<int, std::string>> networkWire;
        std::vector<std::pair<int, std::string>> variableWire;
        std::vector<std::pair<int, std::string>> targetVariableWire;
        std::vector<std::pair<int, std::string>> dependencyWire;
        if (!readWireRecord("ACDBASSOCNETWORK", 0u, networkWire)
            || !readWireRecord("ACDBASSOCVARIABLE", 0u, variableWire)
            || !readWireRecord("ACDBASSOCVARIABLE", 1u,
                               targetVariableWire)
            || !readWireRecord("ACDBASSOCVALUEDEPENDENCY", 0u,
                               dependencyWire)
            || networkWire.size() != 21u || variableWire.size() != 22u
            || targetVariableWire.size() != 25u
            || dependencyWire.size() != 21u)
            return fail("could not inspect exact associative output group pairs");
        const std::string networkHandle = networkWire[1].second;
        const std::string associationDictionaryHandle = networkWire[3].second;
        const std::string variableHandle = variableWire[1].second;
        const std::string targetVariableHandle = targetVariableWire[1].second;
        const std::string dependencyHandle = dependencyWire[1].second;
        const std::vector<std::pair<int, std::string>> expectedNetworkWire{
            {0, "ACDBASSOCNETWORK"}, {5, networkHandle},
            {102, "{ACAD_REACTORS"}, {330, associationDictionaryHandle},
            {102, "}"}, {330, associationDictionaryHandle},
            {100, "AcDbAssocAction"}, {90, "1"}, {90, "0"},
            {330, "0"}, {360, "0"}, {90, "0"}, {90, "0"},
            {90, "0"}, {100, "AcDbAssocNetwork"}, {90, "0"},
            {90, "1"}, {90, "2"}, {360, variableHandle},
            {360, targetVariableHandle}, {90, "0"}};
        const std::vector<std::pair<int, std::string>> expectedVariableWire{
            {0, "ACDBASSOCVARIABLE"}, {5, variableHandle},
            {330, networkHandle}, {100, "AcDbAssocAction"},
            {90, "1"}, {90, "0"}, {330, networkHandle}, {360, "0"},
            {90, "0"}, {90, "1"}, {90, "0"},
            {100, "AcDbAssocVariable"}, {90, "2"},
            {1, "AUTHORED_VALUE"}, {1, "17"},
            {1, "AcDbAssocExpressionEvaluator"},
            {1, "locally authored graph test"}, {70, "90"}, {90, "17"},
            {290, "0"}, {1, ""}, {290, "0"}};
        const std::vector<std::pair<int, std::string>> expectedTargetVariableWire{
            {0, "ACDBASSOCVARIABLE"}, {5, targetVariableHandle},
            {102, "{ACAD_REACTORS"}, {330, dependencyHandle},
            {102, "}"}, {330, networkHandle},
            {100, "AcDbAssocAction"}, {90, "1"}, {90, "0"},
            {330, networkHandle}, {360, "0"}, {90, "0"}, {90, "0"},
            {90, "0"}, {100, "AcDbAssocVariable"}, {90, "2"},
            {1, "TARGET_VALUE"}, {1, "17"},
            {1, "AcDbAssocExpressionEvaluator"},
            {1, "dependency target"}, {70, "90"}, {90, "17"},
            {290, "0"}, {1, ""}, {290, "0"}};
        const std::vector<std::pair<int, std::string>> expectedDependencyWire{
            {0, "ACDBASSOCVALUEDEPENDENCY"}, {5, dependencyHandle},
            {330, variableHandle}, {100, "AcDbAssocDependency"},
            {90, "1"}, {90, "0"}, {290, "1"}, {290, "0"},
            {290, "1"}, {290, "1"}, {90, "0"},
            {330, targetVariableHandle}, {290, "0"}, {330, "0"},
            {330, "0"}, {360, "0"}, {90, "2"},
            {100, "AcDbAssocValueDependency"}, {90, "0"},
            {1, ""}, {90, "17"}};
        if (networkWire != expectedNetworkWire
            || variableWire != expectedVariableWire
            || targetVariableWire != expectedTargetVariableWire
            || dependencyWire != expectedDependencyWire)
            return fail("associative output group-pair sequence or field roles changed");

        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false)
            || !readback.hasNamedObjectDictionary
            || readback.associativeObjects.size() != 4u)
            return fail("AC1024 associative graph output did not re-import");
        const auto rootEntry = std::find_if(
            readback.namedObjectDictionary.m_entries.begin(),
            readback.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_ASSOCNETWORK";
            });
        if (rootEntry == readback.namedObjectDictionary.m_entries.end())
            return fail("associative root dictionary entry was not emitted");
        const auto dictionary = std::find_if(
            readback.dictionaries.begin(), readback.dictionaries.end(),
            [&rootEntry](const DRW_Dictionary& candidate) {
                return candidate.handle == rootEntry->m_handle;
            });
        if (dictionary == readback.dictionaries.end()
            || dictionary->parentHandle
                != readback.namedObjectDictionary.handle
            || dictionary->m_entries.size() != 1u
            || dictionary->m_entries.front().m_name != "ACAD_ASSOCNETWORK")
            return fail("associative root dictionary owner/key closure changed");
        const auto readNetwork = std::find_if(
            readback.associativeObjects.begin(),
            readback.associativeObjects.end(),
            [](const DRW_AssociativeObject& object) {
                return object.m_recordName == "ACDBASSOCNETWORK";
            });
        const auto readVariable = std::find_if(
            readback.associativeObjects.begin(),
            readback.associativeObjects.end(),
            [](const DRW_AssociativeObject& object) {
                return object.m_recordName == "ACDBASSOCVARIABLE"
                    && object.m_variableName == "AUTHORED_VALUE";
            });
        const auto readTargetVariable = std::find_if(
            readback.associativeObjects.begin(),
            readback.associativeObjects.end(),
            [](const DRW_AssociativeObject& object) {
                return object.m_recordName == "ACDBASSOCVARIABLE"
                    && object.m_variableName == "TARGET_VALUE";
            });
        const auto readValueDependency = std::find_if(
            readback.associativeObjects.begin(),
            readback.associativeObjects.end(),
            [](const DRW_AssociativeObject& object) {
                return object.m_recordName
                    == "ACDBASSOCVALUEDEPENDENCY";
            });
        if (readNetwork == readback.associativeObjects.end()
            || readVariable == readback.associativeObjects.end()
            || readTargetVariable == readback.associativeObjects.end()
            || readValueDependency == readback.associativeObjects.end())
            return fail("associative network, variables, or value dependency are missing on readback");
        if (!readNetwork->m_networkFieldsParsed
            || readNetwork->m_classVersion != 1u
            || readNetwork->m_networkVersion != 0
            || readNetwork->m_networkActionIndex != 1
            || readNetwork->m_actionBodyHandle != 0u
            || readNetwork->m_ownedActions.size() != 0u)
            return fail("associative network action/network fields changed on readback");
        if (readNetwork->handle == 0xDu)
            return fail("associative network fixed-handle collision was not remapped");
        if (readNetwork->parentHandle != dictionary->handle)
            return fail("associative network owner changed on readback: network="
                + std::to_string(readNetwork->parentHandle) + " dictionary="
                + std::to_string(dictionary->handle));
        if (readNetwork->m_owningNetworkHandle != 0u)
            return fail("associative root network reference changed on readback");
        if (readNetwork->reactorHandles
            != std::vector<std::uint32_t>{dictionary->handle})
            return fail("associative network reactor reference changed on readback");
        if (readNetwork->m_actions.size() != 2u
            || !readNetwork->m_actions.front().m_isOwned
            || readNetwork->m_actions.front().m_handle != readVariable->handle
            || !readNetwork->m_actions.back().m_isOwned
            || readNetwork->m_actions.back().m_handle
                != readTargetVariable->handle)
            return fail("associative network action target changed on readback");
        if (readVariable->parentHandle != readNetwork->handle)
            return fail("associative variable owner changed on readback");
        if (readVariable->m_owningNetworkHandle != readNetwork->handle)
            return fail("associative variable owning-network reference changed on readback");
        if (readVariable->m_maxDependencyIndex != 1
            || readTargetVariable->parentHandle != readNetwork->handle
            || readTargetVariable->m_owningNetworkHandle != readNetwork->handle
            || readTargetVariable->reactorHandles
                != std::vector<std::uint32_t>{readValueDependency->handle}
            || !readValueDependency->m_dependencyFieldsParsed
            || !readValueDependency->m_dependencyWireComplete
            || !readValueDependency->m_valueDependencyFieldsParsed
            || readValueDependency->m_valueDependencyClassVersion != 0
            || !readValueDependency->m_valueDependencyName.empty()
            || readValueDependency->m_valueDependencyValueCode != 90
            || readValueDependency->m_valueDependencyValueKind
                != DRW_AssociativeObject::EvalVariantKind::Int32
            || readValueDependency->m_valueDependencyValueInt32 != 17
            || readValueDependency->parentHandle != readVariable->handle
            || readValueDependency->m_dependencyHandle
                != readTargetVariable->handle
            || readValueDependency->m_dependencyBodyHandle != 0u
            || readValueDependency->m_dependencyBodyId != 2
            || readValueDependency->m_dependencyNamePresent
            || !readValueDependency->m_dependencyName.empty())
            return fail("value-dependency owner, target, or payload fields changed on readback");
        if (readVariable->m_variableValueKind
                != DRW_AssociativeObject::EvalVariantKind::Int32
            || readVariable->m_variableValueInt32 != 17
            || !readVariable->m_variableValueParsed
            || !readVariable->m_associativeVariableFieldsParsed
            || readVariable->m_variableClassVersion != 2
            || readVariable->m_variableName != "AUTHORED_VALUE"
            || readVariable->m_variableExpression != "17"
            || readVariable->m_variableEvaluator
                != "AcDbAssocExpressionEvaluator"
            || readVariable->m_variableDescription
                != "locally authored graph test"
            || readVariable->m_variableHasT78
            || !readVariable->m_variableT78.empty()
            || readVariable->m_variableB290)
            return fail("associative variable typed value changed on readback");

        {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            if (!output || !(output << sentinel))
                return fail("could not reseed associative graph refusal sentinel");
        }
        const std::uint32_t actionHandle =
            source.dwgAssociativeObjects.front().m_actions.front().m_handle;
        source.dwgAssociativeObjects.front().m_actions.front().m_handle =
            0xDEADu;
        if (exporter.fileExport(path.string(), DRW::AC1024, binary, &source,
                false, true, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete)
            || !retainedDestination(sentinel))
            return fail("unresolved associative action target did not refuse atomically");
        source.dwgAssociativeObjects.front().m_actions.front().m_handle =
            actionHandle;
        if (!exporter.fileExport(path.string(), DRW::AC1024, binary, &source,
                false, true, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete))
            return fail("corrected associative graph could not retry after missing action target");

        const std::uint32_t ownedDependencyHandle =
            source.dwgAssociativeObjects[1]
                .m_variableOwnedDependencies.front().m_handle;
        source.dwgAssociativeObjects[1]
            .m_variableOwnedDependencies.front().m_handle = 0xDEADu;
        {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            if (!output || !(output << sentinel))
                return fail("could not reseed owned-dependency refusal sentinel");
        }
        if (exporter.fileExport(path.string(), DRW::AC1024, binary, &source,
                false, true, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete)
            || !retainedDestination(sentinel))
            return fail("unresolved variable-owned dependency did not refuse atomically");
        source.dwgAssociativeObjects[1]
            .m_variableOwnedDependencies.front().m_handle =
                ownedDependencyHandle;
        if (!exporter.fileExport(path.string(), DRW::AC1024, binary, &source,
                false, true, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete))
            return fail("corrected variable-owned dependency could not retry");

        const std::uint32_t dependencyTarget =
            source.dwgAssociativeObjects[3].m_dependencyHandle;
        source.dwgAssociativeObjects[3].m_dependencyHandle = 0xDEADu;
        {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            if (!output || !(output << sentinel))
                return fail("could not reseed value-dependency refusal sentinel");
        }
        if (exporter.fileExport(path.string(), DRW::AC1024, binary, &source,
                false, true, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete)
            || !retainedDestination(sentinel))
            return fail("unresolved value-dependency target did not refuse atomically");
        source.dwgAssociativeObjects[3].m_dependencyHandle = dependencyTarget;
        if (!exporter.fileExport(path.string(), DRW::AC1024, binary, &source,
                false, true, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete))
            return fail("corrected value-dependency graph could not retry");
    }
    return true;
}

bool associativeDwgNestedNetworkSortEntsOutput() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const auto directory = std::filesystem::temp_directory_path();
    for (const bool binary : {false, true}) {
        const auto path = directory / ("libdxfrw-associative-sortents-"
            + std::to_string(nonce)
            + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{path};

        dx_data source;
        source.sourceFormat = dx_source_format::DWG;
        source.sourceVersion = DRW::AC1024;
        source.importGeneration = 1u;
        source.hasNamedObjectDictionary = true;
        source.namedObjectDictionary.handle = 0x900u;
        source.namedObjectDictionary.name = "NOD";
        source.namedObjectDictionary.m_entries.push_back(
            {"ACAD_ASSOCNETWORK", 0x901u});

        DRW_Dictionary rootDictionary;
        rootDictionary.handle = 0x901u;
        rootDictionary.parentHandle = source.namedObjectDictionary.handle;
        rootDictionary.m_entries.push_back({"ACAD_ASSOCNETWORK", 0x902u});
        source.dictionaries.push_back(rootDictionary);

        DRW_Block_Record modelSpace;
        modelSpace.handle = 0x500u;
        modelSpace.name = "*Model_Space";
        modelSpace.xDictHandle = 0x201u;
        source.blockRecords.push_back(modelSpace);

        dx_iface converter;
        converter.cData = &source;
        converter.currentBlock = source.mBlock;
        DRW_Line line;
        line.handle = 0x100u;
        line.parentHandle = modelSpace.handle;
        line.layer = "0";
        line.basePoint = DRW_Coord(1.0, 2.0, 0.0);
        line.secPoint = DRW_Coord(3.0, 4.0, 0.0);
        converter.addLine(line);

        DRW_Dictionary extensionDictionary;
        extensionDictionary.handle = 0x201u;
        extensionDictionary.parentHandle = modelSpace.handle;
        extensionDictionary.m_entries.push_back({"ACAD_SORTENTS", 0x300u});
        extensionDictionary.m_entries.push_back(
            {"ACAD_ASSOCNETWORK", 0x202u});
        source.dictionaries.push_back(extensionDictionary);

        DRW_Dictionary nestedDictionary;
        nestedDictionary.handle = 0x202u;
        nestedDictionary.parentHandle = extensionDictionary.handle;
        nestedDictionary.reactorHandles.push_back(extensionDictionary.handle);
        nestedDictionary.m_entries.push_back(
            {"ACAD_ASSOCNETWORK", 0x904u});
        source.dictionaries.push_back(nestedDictionary);

        DRW_SortEntsTable table;
        table.handle = 0x300u;
        table.parentHandle = extensionDictionary.handle;
        table.m_blockOwnerHandle = modelSpace.handle;
        table.m_entityHandles = {line.handle};
        table.m_sortHandles = {DRW::NoHandle};
        table.reactorHandles = {extensionDictionary.handle};
        converter.addSortEntsTable(table);

        DRW_DwgSortEntsMembership sortReceipt;
        sortReceipt.m_version = DRW::AC1024;
        sortReceipt.m_tableHandle = table.handle;
        sortReceipt.m_sourceOffset = 0x4000u;
        sortReceipt.m_sourceMapOrdinal = 2u;
        sortReceipt.m_sourceOffsetSpace =
            DRW_DwgFrameOffsetSpace::PhysicalFile;
        sortReceipt.m_hasSourceLocation = true;
        sortReceipt.m_complete = true;
        sortReceipt.m_recordName = "SORTENTSTABLE";
        sortReceipt.m_className = "AcDbSortentsTable";
        sortReceipt.m_classStreamOrdinal = 4u;
        sortReceipt.m_blockOwnerHandle = modelSpace.handle;
        sortReceipt.m_entries.push_back(
            {line.handle, DRW::NoHandle, 0u, true});
        converter.addDwgSortEntsMembership(sortReceipt);

        DRW_AssociativeObject rootNetwork("ACDBASSOCNETWORK");
        rootNetwork.handle = 0x902u;
        rootNetwork.parentHandle = rootDictionary.handle;
        rootNetwork.reactorHandles.push_back(rootDictionary.handle);
        rootNetwork.m_classVersion = 1u;
        rootNetwork.m_networkFieldsParsed = true;
        rootNetwork.m_networkVersion = 0;
        rootNetwork.m_networkActionIndex = 1;
        rootNetwork.m_actions.push_back({false, 0x904u});
        rootNetwork.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            2u, 0u, 0, "authored nested-network root action"});
        rootNetwork.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            1u, 0u, 1, "authored one-edge root network"});

        DRW_AssociativeObject childNetwork("ACDBASSOCNETWORK");
        childNetwork.handle = 0x904u;
        childNetwork.parentHandle = nestedDictionary.handle;
        childNetwork.reactorHandles.push_back(nestedDictionary.handle);
        childNetwork.m_classVersion = 1u;
        childNetwork.m_owningNetworkHandle = rootNetwork.handle;
        childNetwork.m_networkFieldsParsed = true;
        childNetwork.m_networkVersion = 0;
        childNetwork.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            2u, 0u, 0, "authored nested-network action"});
        childNetwork.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            0u, 0u, 0, "authored empty nested network"});
        source.dwgAssociativeObjects = {rootNetwork, childNetwork};
        dx_associativeDwgImportReceipt& associativeReceipt =
            source.associativeDwgImport;
        associativeReceipt.generation = source.importGeneration;
        associativeReceipt.sourceVersion = source.sourceVersion;
        associativeReceipt.typedRange.begin = 0u;
        associativeReceipt.typedRange.end =
            source.dwgAssociativeObjects.size();
        associativeReceipt.typedCallbacks =
            source.dwgAssociativeObjects.size();
        associativeReceipt.successful = true;
        associativeReceipt.captureComplete = true;

        const std::string sentinel =
            "existing nested associative destination";
        const auto seedSentinel = [&]() {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            return output && static_cast<bool>(output << sentinel);
        };
        const auto sentinelSurvives = [&]() {
            std::ifstream input(path, std::ios::binary);
            const std::string contents{
                std::istreambuf_iterator<char>(input),
                std::istreambuf_iterator<char>()};
            return contents == sentinel;
        };
        dx_iface exporter;
        if (!seedSentinel())
            return fail("could not seed nested associative output sentinel");
        source.dwgAssociativeObjects.front().m_actions.front().m_handle =
            0xDEADu;
        if (exporter.fileExport(path.string(), DRW::AC1024, binary, &source,
                false, true, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete)
            || !sentinelSurvives())
            return fail("missing nested-network target was published");
        source.dwgAssociativeObjects.front().m_actions.front().m_handle =
            childNetwork.handle;
        if (!exporter.fileExport(path.string(), DRW::AC1024, binary, &source,
                true, true, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete))
            return fail(std::string(
                "corrected nested-network graph could not retry: ")
                + exporter.extensionGraphFailureName() + ": "
                + exporter.extensionGraphFailureDetail());

        dx_data readback;
        dx_iface reader;
        const bool imported = reader.fileImport(path.string(), &readback, false);
        if (!imported
            || readback.sortEntsTables.size() != 1u
            || readback.associativeObjects.size() != 2u
            || !readback.hasNamedObjectDictionary
            || readback.mBlock == nullptr
            || readback.mBlock->ent.size() != 1u) {
            std::cerr << "nested readback imported=" << imported
                      << " error=" << static_cast<int>(readback.dxfReadOutcome.error)
                      << " sort=" << readback.sortEntsTables.size()
                      << " associative=" << readback.associativeObjects.size()
                      << " nod=" << readback.hasNamedObjectDictionary
                      << " model=" << (readback.mBlock != nullptr)
                      << " entities=" << (readback.mBlock != nullptr
                            ? readback.mBlock->ent.size() : 0u) << '\n';
            return fail("nested-network output did not re-import");
        }
        const auto findNetwork = [&readback](std::uint32_t handle)
                -> const DRW_AssociativeObject* {
            const auto found = std::find_if(
                readback.associativeObjects.begin(),
                readback.associativeObjects.end(),
                [handle](const DRW_AssociativeObject& object) {
                    return object.handle == handle
                        && object.m_recordName == "ACDBASSOCNETWORK";
                });
            return found == readback.associativeObjects.end()
                ? nullptr : &*found;
        };
        const DRW_SortEntsTable& readTable =
            readback.sortEntsTables.front();
        const DRW_Entity* readLine = readback.mBlock->ent.front();
        const auto readBlockRecord = std::find_if(
            readback.blockRecords.begin(), readback.blockRecords.end(),
            [](const DRW_Block_Record& record) {
                return record.name == "*Model_Space";
            });
        const auto readExtension = std::find_if(readback.dictionaries.begin(),
            readback.dictionaries.end(), [&readTable](
                    const DRW_Dictionary& dictionary) {
                return dictionary.handle == readTable.parentHandle;
            });
        if (readExtension == readback.dictionaries.end()
            || readExtension->m_entries.size() != 2u
            || readExtension->parentHandle == 0u
            || readExtension->m_entries[0].m_name != "ACAD_SORTENTS"
            || readExtension->m_entries[0].m_handle != readTable.handle
            || readExtension->m_entries[1].m_name != "ACAD_ASSOCNETWORK")
            return fail("SORTENTSTABLE extension dictionary changed on readback");
        const auto nested = std::find_if(readback.dictionaries.begin(),
            readback.dictionaries.end(), [&readExtension](
                    const DRW_Dictionary& dictionary) {
                return dictionary.handle
                    == readExtension->m_entries[1].m_handle;
            });
        if (nested == readback.dictionaries.end()
            || nested->parentHandle != readExtension->handle
            || nested->reactorHandles
                != std::vector<std::uint32_t>{readExtension->handle}
            || nested->m_entries.size() != 1u
            || nested->m_entries.front().m_name != "ACAD_ASSOCNETWORK")
            return fail("nested associative dictionary owner edge changed");
        const DRW_AssociativeObject* readChild = findNetwork(
            nested->m_entries.front().m_handle);
        const auto rootEntry = std::find_if(
            readback.namedObjectDictionary.m_entries.begin(),
            readback.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_ASSOCNETWORK";
            });
        if (rootEntry == readback.namedObjectDictionary.m_entries.end())
            return fail("root ACAD_ASSOCNETWORK dictionary edge disappeared");
        const auto readRootDictionary = std::find_if(readback.dictionaries.begin(),
            readback.dictionaries.end(), [&rootEntry](
                    const DRW_Dictionary& dictionary) {
                return dictionary.handle == rootEntry->m_handle;
            });
        if (readRootDictionary == readback.dictionaries.end()
            || readRootDictionary->parentHandle
                != readback.namedObjectDictionary.handle
            || readRootDictionary->m_entries.size() != 1u)
            return fail("root associative dictionary owner chain changed");
        const DRW_AssociativeObject* readRoot = findNetwork(
            readRootDictionary->m_entries.front().m_handle);
        if (readRoot == nullptr || readChild == nullptr
            || readRoot->m_owningNetworkHandle != 0u
            || readRoot->parentHandle != readRootDictionary->handle
            || readRoot->m_actions.size() != 1u
            || readRoot->m_actions.front().m_isOwned
            || readRoot->m_actions.front().m_handle != readChild->handle
            || readChild->parentHandle != nested->handle
            || readChild->m_owningNetworkHandle != readRoot->handle
            || !readRoot->m_networkFieldsParsed
            || !readChild->m_networkFieldsParsed
            || readBlockRecord == readback.blockRecords.end()
            || readTable.m_blockOwnerHandle != readBlockRecord->handle
            || readBlockRecord->xDictHandle != readExtension->handle
            || readTable.m_entityHandles
                != std::vector<std::uint32_t>{readLine->handle})
        {
            std::cerr << "nested associations root="
                      << (readRoot != nullptr ? readRoot->handle : 0u)
                      << " child="
                      << (readChild != nullptr ? readChild->handle : 0u)
                      << " root-owner="
                      << (readRoot != nullptr
                            ? readRoot->m_owningNetworkHandle : 0u)
                      << " root-parent="
                      << (readRoot != nullptr ? readRoot->parentHandle : 0u)
                      << " root-dict=" << readRootDictionary->handle
                      << " actions="
                      << (readRoot != nullptr
                            ? readRoot->m_actions.size() : 0u)
                      << " owned="
                      << (readRoot != nullptr && !readRoot->m_actions.empty()
                            ? readRoot->m_actions.front().m_isOwned : false)
                      << " action-target="
                      << (readRoot != nullptr && !readRoot->m_actions.empty()
                            ? readRoot->m_actions.front().m_handle : 0u)
                      << " child-parent="
                      << (readChild != nullptr ? readChild->parentHandle : 0u)
                      << " nested=" << nested->handle
                      << " child-owner="
                      << (readChild != nullptr
                            ? readChild->m_owningNetworkHandle : 0u)
                      << " table-owner=" << readTable.m_blockOwnerHandle
                      << " table-entity="
                      << (readTable.m_entityHandles.empty()
                            ? 0u : readTable.m_entityHandles.front())
                      << " table-key="
                      << (readTable.m_sortHandles.empty()
                            ? 0u : readTable.m_sortHandles.front())
                      << " line=" << readLine->handle << '\n';
            return fail("root-to-nested non-owned network edge changed on readback");
        }
    }
    return true;
}
}
