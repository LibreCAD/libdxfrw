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
bool ucsBaseHeaderNameTargetClosure() {
    const auto nonce = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto readFile = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string{std::istreambuf_iterator<char>{input},
                           std::istreambuf_iterator<char>{}};
    };
    const std::string sentinel = "preserve UCS target destination\n";
    for (const bool binary : {false, true}) {
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-ucs-base-target-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        {
            std::ofstream output(path, std::ios::binary);
            if (!output)
                return fail("could not create UCS base target sentinel");
            output << sentinel;
        }

        dx_data data;
        data.headerC.addStr("$UCSBASE", "MODEL-BASE", 2);
        data.headerC.addStr("$PUCSBASE", "PAPER-BASE", 2);
        dx_iface writer;
        const auto exportStrict = [&]() {
            return writer.fileExport(path.string(), DRW::AC1027, binary,
                                     &data, false, true);
        };
        if (exportStrict() || readFile(path) != sentinel)
            return fail("strict export accepted a missing UCSBASE target or replaced its destination");
        dx_iface completeWriter;
        if (completeWriter.fileExport(
                path.string(), DRW::AC1027, binary, &data, false, false,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::RequireComplete)
            || readFile(path) != sentinel)
            return fail("RequireComplete export accepted a missing UCSBASE target or replaced its destination");

        DRW_UCS modelBase;
        modelBase.handle = 0xA101u;
        modelBase.name = "Model-Base";
        data.ucsList.push_back(modelBase);
        if (exportStrict() || readFile(path) != sentinel)
            return fail("strict export accepted a missing PUCSBASE target or replaced its destination");

        DRW_UCS paperBase;
        paperBase.handle = 0xA102u;
        paperBase.name = "Paper-Base";
        data.ucsList.push_back(paperBase);
        if (!exportStrict())
            return fail("strict export rejected unique ASCII case-insensitive UCSBASE/PUCSBASE targets");
        const std::string acceptedBytes = readFile(path);
        if (acceptedBytes.empty())
            return fail("strict UCS base target export produced an empty file");

        DRW_UCS ambiguousBase;
        ambiguousBase.handle = 0xA103u;
        ambiguousBase.name = "MODEL-BASE";
        data.ucsList.push_back(ambiguousBase);
        if (exportStrict() || readFile(path) != acceptedBytes)
            return fail("strict export accepted an ambiguous UCS name or replaced the prior output");
        data.ucsList.pop_back();
        if (!exportStrict() || readFile(path) != acceptedBytes)
            return fail("same-adapter UCS target correction retry did not restore the original output");

        dx_data readback;
        dx_iface reader;
        std::string modelName;
        std::string paperName;
        const auto readHeaderString = [&readback](const char* key,
                                                   std::string& value) {
            const auto found = readback.headerC.vars.find(key);
            if (found == readback.headerC.vars.end()
                || found->second == nullptr
                || found->second->type() != DRW_Variant::STRING
                || found->second->code() != 2)
                return false;
            value = found->second->c_str();
            return true;
        };
        if (!reader.fileImport(path.string(), &readback, false)
            || !readHeaderString("$UCSBASE", modelName)
            || !readHeaderString("$PUCSBASE", paperName)
            || modelName != "MODEL-BASE" || paperName != "PAPER-BASE"
            || readback.ucsList.size() != 2u)
            return fail("fresh DXF readback did not preserve UCS base names and target table records");

        std::error_code ignored;
        std::filesystem::remove(path, ignored);
    }

    const auto worldPath = std::filesystem::temp_directory_path()
        / ("libdxfrw-ucs-base-world-" + std::to_string(nonce) + ".dxf");
    dx_data worldData;
    worldData.headerC.addStr("$UCSBASE", "WORLD", 2);
    worldData.headerC.addStr("$PUCSBASE", "", 2);
    dx_iface worldWriter;
    if (!worldWriter.fileExport(worldPath.string(), DRW::AC1027, false,
                                &worldData, false, true))
        return fail("strict export rejected built-in WORLD or blank PUCSBASE defaults");
    {
        std::error_code ignored;
        std::filesystem::remove(worldPath, ignored);
    }

    const auto unicodePath = std::filesystem::temp_directory_path()
        / ("libdxfrw-ucs-base-unicode-" + std::to_string(nonce) + ".dxf");
    {
        std::ofstream output(unicodePath, std::ios::binary);
        if (!output)
            return fail("could not create Unicode UCS target sentinel");
        output << sentinel;
    }
    dx_data unicodeData;
    unicodeData.headerC.addStr("$UCSBASE", "Étage", 2);
    DRW_UCS unicodeBase;
    unicodeBase.handle = 0xA201u;
    unicodeBase.name = "ÉTAGE";
    unicodeData.ucsList.push_back(unicodeBase);
    dx_iface unicodeWriter;
    if (unicodeWriter.fileExport(unicodePath.string(), DRW::AC1027, false,
                                 &unicodeData, false, true)
        || readFile(unicodePath) != sentinel)
        return fail("strict export promoted a non-ASCII UCS case variant without native collation evidence");
    {
        std::error_code ignored;
        std::filesystem::remove(unicodePath, ignored);
    }
    return true;
}

template<class Author>
void seedUnderlayDefinitionGraph(Author& author, dx_data& data,
                                 const std::array<DRW_Underlay::Kind, 3>& kinds) {
    for (std::size_t i = 0; i < kinds.size(); ++i) {
        const std::uint32_t dictionaryHandle =
            static_cast<std::uint32_t>(0xC701u + i);
        const std::uint32_t definitionHandle =
            static_cast<std::uint32_t>(0xC710u + i);
        DRW_Dictionary dictionary;
        dictionary.handle = dictionaryHandle;
        dictionary.parentHandle = data.namedObjectDictionary.handle;
        dictionary.hardOwner = 1;
        dictionary.cloning = 2;
        dictionary.m_entries = {{"SOURCE_UNDERLAY", definitionHandle}};
        data.dictionaries.push_back(dictionary);

        DRW_UnderlayDefinition definition;
        definition.handle = definitionHandle;
        definition.parentHandle = dictionaryHandle;
        definition.kind = static_cast<DRW_UnderlayDefinition::Kind>(kinds[i]);
        definition.filename = std::string("underlay-")
            + std::to_string(i) + ".source";
        definition.sheetName = std::string("sheet-") + std::to_string(i);
        author.linkUnderlay(&definition);

        DRW_Underlay underlay;
        underlay.handle = static_cast<std::uint32_t>(0xC720u + i);
        underlay.kind = kinds[i];
        underlay.definitionHandle = definitionHandle;
        underlay.position = DRW_Coord(10.0 + i, 20.0 + i, 30.0 + i);
        underlay.scale = DRW_Coord(2.0 + i, 3.0 + i, 1.0);
        underlay.rotation = 15.0 + i;
        underlay.extPoint = DRW_Coord(0.0, 0.0, 1.0);
        underlay.flags = 0x12;
        underlay.contrast = static_cast<std::uint8_t>(70u + i);
        underlay.fade = static_cast<std::uint8_t>(10u + i);
        underlay.clipBoundary = {DRW_Coord(1.0, 2.0),
                                 DRW_Coord(3.0, 4.0)};
        underlay.inverseClipBoundary = {DRW_Coord(5.0, 6.0),
                                        DRW_Coord(7.0, 8.0)};
        author.addUnderlay(&underlay);
    }

}

bool underlayVersionGateControls(const std::filesystem::path& path,
                                 unsigned& versionGateCells) {
    struct VersionGateCase {
        DRW_Underlay::Kind kind;
        const char* rootName;
        DRW::Version rejectedVersion;
        DRW::Version acceptedVersion;
    };
    constexpr std::array<VersionGateCase, 3> versionGateCases{{
        {DRW_Underlay::DWF, "ACAD_DWFDEFINITIONS",
         DRW::AC1018, DRW::AC1021},
        {DRW_Underlay::DGN, "ACAD_DGNDEFINITIONS",
         DRW::AC1021, DRW::AC1024},
        {DRW_Underlay::PDF, "ACAD_PDFDEFINITIONS",
         DRW::AC1021, DRW::AC1024}}};
    const std::string gateSentinel = "UNDERLAY_VERSION_GATE_DESTINATION\n";
    versionGateCells = 0u;
    for (const VersionGateCase& gate : versionGateCases) {
        for (const bool binary : {false, true}) {
            dx_data gateData;
            dx_iface gateAdapter;
            gateAdapter.cData = &gateData;
            gateAdapter.currentBlock = gateData.mBlock;
            gateData.hasNamedObjectDictionary = true;
            gateData.namedObjectDictionary.handle = 0xC800u;
            gateData.namedObjectDictionary.m_entries = {
                {gate.rootName, 0xC801u}};

            DRW_Dictionary dictionary;
            dictionary.handle = 0xC801u;
            dictionary.parentHandle = 0xC800u;
            dictionary.hardOwner = 1;
            dictionary.cloning = 2;
            dictionary.m_entries = {{"SOURCE_UNDERLAY", 0xC802u}};
            gateData.dictionaries.push_back(dictionary);

            DRW_UnderlayDefinition definition;
            definition.handle = 0xC802u;
            definition.parentHandle = 0xC801u;
            definition.kind = static_cast<DRW_UnderlayDefinition::Kind>(
                gate.kind);
            definition.filename = "version-gate.source";
            gateAdapter.linkUnderlay(&definition);

            DRW_Underlay underlay;
            underlay.handle = 0xC803u;
            underlay.kind = gate.kind;
            underlay.definitionHandle = definition.handle;
            underlay.clipBoundary = {DRW_Coord(0.0, 0.0),
                                     DRW_Coord(1.0, 1.0)};
            gateAdapter.addUnderlay(&underlay);

            { std::ofstream previous(path, std::ios::binary);
              previous << gateSentinel; }
            if (gateAdapter.fileExport(path.string(), gate.rejectedVersion,
                                       binary, &gateData, false, true))
                return fail("underlay kind was emitted below its target-version floor");
            std::ifstream rejectedOutput(path, std::ios::binary);
            const std::string rejectedBytes(
                (std::istreambuf_iterator<char>(rejectedOutput)), {});
            if (rejectedBytes != gateSentinel)
                return fail("underlay version refusal changed the prior destination");

            if (!gateAdapter.fileExport(path.string(), gate.acceptedVersion,
                                        binary, &gateData, false, true))
                return fail("underlay version refusal did not permit same-adapter retry");
            dx_data gateReadback;
            dx_iface gateReader;
            if (!gateReader.fileImport(path.string(), &gateReadback, false)
                || gateReadback.underlays.size() != 1u
                || gateReadback.underlayDefinitions.size() != 1u
                || gateReadback.underlays.front() == nullptr
                || gateReadback.underlays.front()->kind != gate.kind)
                return fail("underlay boundary-version retry failed typed readback");
            ++versionGateCells;
        }
    }

    return true;
}

bool underlayDefinitionGraphRoundTrip() {
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-underlay-graph-"
           + std::to_string(std::chrono::steady_clock::now()
                                .time_since_epoch()
                                .count())
           + ".dxf");
    if (std::filesystem::exists(path))
        return fail("underlay graph scratch path already exists");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{path};

    struct MutatingUnderlayExport : dx_iface {
        std::function<void()> afterHeader;
        void writeHeader(DRW_Header& header) override {
            dx_iface::writeHeader(header);
            if (afterHeader) afterHeader();
        }
    };
    dx_data data;
    MutatingUnderlayExport author;
    author.cData = &data;
    author.currentBlock = data.mBlock;
    data.hasNamedObjectDictionary = true;
    data.namedObjectDictionary.handle = 0xC700u;
    data.namedObjectDictionary.m_entries = {
        {"ACAD_PDFDEFINITIONS", 0xC701u},
        {"ACAD_DGNDEFINITIONS", 0xC702u},
        {"ACAD_DWFDEFINITIONS", 0xC703u}};

    constexpr std::array<DRW_Underlay::Kind, 3> kinds{{
        DRW_Underlay::PDF, DRW_Underlay::DGN, DRW_Underlay::DWF}};
    constexpr std::array<const char*, 3> rootNames{{
        "ACAD_PDFDEFINITIONS", "ACAD_DGNDEFINITIONS",
        "ACAD_DWFDEFINITIONS"}};
    seedUnderlayDefinitionGraph(author, data, kinds);

    unsigned cells = 0u;
    for (const DRW::Version version : {DRW::AC1024, DRW::AC1032}) {
        for (const bool binary : {false, true}) {
            if (!author.fileExport(path.string(), version, binary, &data,
                                   false, true))
                return fail("complete PDF/DGN/DWF definition graph failed export");
            if (const char* directory = std::getenv("LIBDXFRW_UNDERLAY_GRAPH_OUTPUT_DIR")) {
                const auto name = std::string("underlay-") +
                    (version == DRW::AC1024 ? "2010" : "2018") +
                    (binary ? "-binary.dxf" : "-ascii.dxf");
                std::error_code error;
                if (!std::filesystem::copy_file(path, std::filesystem::path(directory) / name,
                                                std::filesystem::copy_options::none, error))
                    return fail("could not retain independent underlay inspection output");
            }
            dx_data readback;
            dx_iface reader;
            if (!reader.fileImport(path.string(), &readback, false)
                || readback.underlays.size() != kinds.size()
                || readback.underlayDefinitions.size() != kinds.size())
                return fail("underlay graph output failed typed ASCII/Binary readback");

            for (std::size_t i = 0; i < kinds.size(); ++i) {
                const auto root = std::find_if(
                    readback.namedObjectDictionary.m_entries.begin(),
                    readback.namedObjectDictionary.m_entries.end(),
                    [&](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == rootNames[i];
                    });
                if (root == readback.namedObjectDictionary.m_entries.end())
                    return fail("underlay root dictionary edge was not emitted");
                const auto dictionary = std::find_if(
                    readback.dictionaries.begin(), readback.dictionaries.end(),
                    [&](const DRW_Dictionary& candidate) {
                        return candidate.handle == root->m_handle;
                    });
                if (dictionary == readback.dictionaries.end()
                    || dictionary->parentHandle
                        != readback.namedObjectDictionary.handle
                    || dictionary->m_entries.size() != 1u
                    || dictionary->m_entries.front().m_name
                        != "SOURCE_UNDERLAY")
                    return fail("underlay child dictionary ownership/key was lost");

                const auto actualDefinitionIt =
                    readback.underlayDefinitions.find({
                        readback.importGeneration,
                        dictionary->m_entries.front().m_handle});
                if (actualDefinitionIt == readback.underlayDefinitions.end())
                    return fail("underlay definition callback was not retained");
                const DRW_UnderlayDefinition* actualDefinition =
                    &actualDefinitionIt->second;
                if (actualDefinition->parentHandle != dictionary->handle
                    || static_cast<int>(actualDefinition->kind)
                        != static_cast<int>(kinds[i])
                    || actualDefinition->filename
                        != std::string("underlay-") + std::to_string(i)
                            + ".source"
                    || actualDefinition->sheetName
                        != std::string("sheet-") + std::to_string(i))
                    return fail("underlay definition handle/kind/fields did not round-trip");

                const auto actualUnderlayIt = std::find_if(
                    readback.underlays.begin(), readback.underlays.end(),
                    [actualDefinition](const dx_ifaceUnderlay* candidate) {
                        return candidate != nullptr
                            && candidate->definitionHandle
                                == actualDefinition->handle;
                    });
                const auto* actualUnderlay =
                    actualUnderlayIt == readback.underlays.end()
                        ? nullptr : *actualUnderlayIt;
                if (actualUnderlay == nullptr
                    || actualUnderlay->definitionHandle
                        != actualDefinition->handle
                    || actualUnderlay->kind != kinds[i]
                    || actualUnderlay->position.x != 10.0 + i
                    || actualUnderlay->position.y != 20.0 + i
                    || actualUnderlay->position.z != 30.0 + i
                    || actualUnderlay->scale.x != 2.0 + i
                    || actualUnderlay->scale.y != 3.0 + i
                    || actualUnderlay->rotation != 15.0 + i
                    || actualUnderlay->flags != 0x12
                    || actualUnderlay->contrast != 70u + i
                    || actualUnderlay->fade != 10u + i
                    || actualUnderlay->clipBoundary.size() != 2u
                    || actualUnderlay->inverseClipBoundary.size() != 2u
                    || actualUnderlay->clipBoundary[0].x != 1.0
                    || actualUnderlay->clipBoundary[0].y != 2.0
                    || actualUnderlay->clipBoundary[1].x != 3.0
                    || actualUnderlay->clipBoundary[1].y != 4.0
                    || actualUnderlay->inverseClipBoundary[0].x != 5.0
                    || actualUnderlay->inverseClipBoundary[0].y != 6.0
                    || actualUnderlay->inverseClipBoundary[1].x != 7.0
                    || actualUnderlay->inverseClipBoundary[1].y != 8.0) {
                    if (actualUnderlay != nullptr)
                        std::cerr << "UNDERLAY mismatch i=" << i
                            << " handle=" << actualUnderlay->handle
                            << " def=" << actualUnderlay->definitionHandle
                            << " kind=" << static_cast<int>(actualUnderlay->kind)
                            << " pos=" << actualUnderlay->position.x << ','
                            << actualUnderlay->position.y << ','
                            << actualUnderlay->position.z << " scale="
                            << actualUnderlay->scale.x << ','
                            << actualUnderlay->scale.y << ','
                            << actualUnderlay->scale.z << " rotation="
                            << actualUnderlay->rotation << " contrast="
                            << static_cast<unsigned>(actualUnderlay->contrast)
                            << " fade=" << static_cast<unsigned>(actualUnderlay->fade)
                            << " clips=" << actualUnderlay->clipBoundary.size()
                            << '/' << actualUnderlay->inverseClipBoundary.size()
                            << " lastInverseY="
                            << (actualUnderlay->inverseClipBoundary.size() > 1u
                                ? actualUnderlay->inverseClipBoundary[1].y : -999.0)
                            << '\n';
                    return fail("underlay entity reference/placement/clip fields did not round-trip");
                }
            }
            ++cells;
        }
    }

    // DWG callbacks retain radians; the adapter must emit DXF degrees without
    // changing the retained carrier or other underlay kinds.
    {
        dx_data provenance;
        dx_iface capture;
        capture.cData = &provenance;
        capture.currentBlock = provenance.mBlock;
        provenance.sourceFormat = dx_source_format::DWG;
        DRW_Underlay observed;
        capture.addUnderlay(&observed);
        if (provenance.underlays.size() != 1u
            || !provenance.underlays.front()->sourceDwgPdfRotationRadians)
            return fail("DWG underlay callback did not capture rotation provenance");
        observed.kind = DRW_Underlay::DGN;
        capture.addUnderlay(&observed);
        if (provenance.underlays.size() != 2u
            || provenance.underlays.back()->sourceDwgPdfRotationRadians)
            return fail("DGN callback acquired PDF angle provenance");
    }
    data.sourceVersion = DRW::AC1024;
    dx_ifaceUnderlay* pdf = data.underlays.front();
    pdf->sourceDwgPdfRotationRadians = true;
    pdf->sourceDwgPdfVersion = DRW::AC1024;
    pdf->rotation = std::acos(-1.0) / 4.0;
    pdf->extPoint = DRW_Coord(1.0, 2.0, 3.0);
    for (const bool binary : {false, true}) {
        constexpr std::uint32_t sourceHandle = 0xCB20u;
        pdf->handle = sourceHandle;
        if (!author.fileExport(path.string(), DRW::AC1024, binary, &data,
                               false, true))
            return fail("DWG PDF rotation export failed");
        dx_data check;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &check, false)
            || check.underlays.size() != 3u
            || pdf->handle != sourceHandle
            || check.underlays.front()->handle == sourceHandle
            || check.underlays.front()->extPoint.x != 1.0
            || check.underlays.front()->extPoint.y != 2.0
            || check.underlays.front()->extPoint.z != 3.0
            || std::abs(check.underlays.front()->rotation - 45.0) > 1e-10
            || (*std::next(check.underlays.begin(), 1))->rotation != 16.0
            || (*std::next(check.underlays.begin(), 2))->rotation != 17.0
            || pdf->rotation != std::acos(-1.0) / 4.0)
            return fail("DWG PDF radians were not emitted as degrees");
    }
    const std::string angleSentinel = "PDF_ROTATION_SENTINEL\n";
    // A later record failure preserves the retained source identity and the
    // destination, including after the earlier PDF record was emitted.
    dx_ifaceUnderlay* later = *std::next(data.underlays.begin());
    const double savedLaterRotation = later->rotation;
    later->rotation = std::numeric_limits<double>::quiet_NaN();
    constexpr std::uint32_t beforeLaterFailure = 0xCB21u;
    pdf->handle = beforeLaterFailure;
    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output << angleSentinel;
    }
    const bool lateRejected = !author.fileExport(path.string(), DRW::AC1024, false, &data, false, true);
    std::ifstream lateInput(path, std::ios::binary);
    const std::string afterLateFailure{std::istreambuf_iterator<char>(lateInput),
                                       std::istreambuf_iterator<char>()};
    if (!lateRejected || afterLateFailure != angleSentinel || pdf->handle != beforeLaterFailure)
        return fail("later failure did not preserve PDF source handle");
    later->rotation = savedLaterRotation;
    if (!author.fileExport(path.string(), DRW::AC1024, false, &data, false, true))
        return fail("PDF retry after later failure failed");
    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output << angleSentinel;
    }
    pdf->rotation = std::numeric_limits<double>::max();
    const bool rejected = !author.fileExport(path.string(), DRW::AC1024, false, &data, false, true);
    std::ifstream input(path, std::ios::binary);
    const std::string afterFailure{std::istreambuf_iterator<char>(input),
                                   std::istreambuf_iterator<char>()};
    if (!rejected || afterFailure != angleSentinel)
        return fail("overflowed PDF angle did not preserve destination");
    pdf->rotation = std::numeric_limits<double>::quiet_NaN();
    if (author.fileExport(path.string(), DRW::AC1024, false, &data, false, true))
        return fail("nonfinite PDF angle was admitted");
    pdf->rotation = std::acos(-1.0) / 4.0;
    if (!author.fileExport(path.string(), DRW::AC1024, false, &data, false, true))
        return fail("PDF angle retry failed");
    data.sourceVersion = DRW::AC1021;
    if (!author.fileExport(path.string(), DRW::AC1024, false, &data, false, true))
        return fail("aggregate metadata change prevented PDF angle export");
    dx_data retainedVersion;
    dx_iface retainedReader;
    if (!retainedReader.fileImport(path.string(), &retainedVersion, false)
        || retainedVersion.underlays.empty()
        || std::abs(retainedVersion.underlays.front()->rotation - 45.0) > 1e-10)
        return fail("PDF angle followed aggregate rather than captured version");
    pdf->sourceDwgPdfVersion = DRW::AC1021;
    if (!author.fileExport(path.string(), DRW::AC1024, false, &data, false, true))
        return fail("unqualified revision changed existing export");
    dx_data neighbor;
    dx_iface neighborReader;
    if (!neighborReader.fileImport(path.string(), &neighbor, false)
        || neighbor.underlays.empty()
        || neighbor.underlays.front()->rotation != pdf->rotation)
        return fail("unqualified revision unexpectedly converted PDF angle");

    unsigned versionGateCells = 0u;
    if (!underlayVersionGateControls(path, versionGateCells)) return false;

    const auto originalDefinitions = data.underlayDefinitions;
    const auto definitionKey = dx_data::UnderlayDefinitionKey{
        data.importGeneration, 0xC710u};
    const std::string sentinel = "UNDERLAY_ATOMIC_DESTINATION\n";
    { std::ofstream previous(path, std::ios::binary); previous << sentinel; }
    data.underlayDefinitions.erase(definitionKey);
    if (author.fileExport(path.string(), DRW::AC1032, true, &data,
                          false, true))
        return fail("underlay reference to missing typed definition was admitted");
    std::ifstream previous(path, std::ios::binary);
    const std::string retained((std::istreambuf_iterator<char>(previous)), {});
    if (retained != sentinel)
        return fail("missing underlay target changed the prior destination");
    data.underlayDefinitions = originalDefinitions;
    if (!author.fileExport(path.string(), DRW::AC1032, true, &data,
                           false, true))
        return fail("restoring the missing underlay definition did not retry successfully");
    { std::ofstream previousOutput(path, std::ios::binary);
      previousOutput << sentinel; }
    data.underlayDefinitions.at(definitionKey).kind =
        DRW_UnderlayDefinition::DGN;
    if (author.fileExport(path.string(), DRW::AC1032, false, &data,
                          false, true))
        return fail("underlay entity whose definition has the wrong kind was admitted");
    std::ifstream wrongKindPrevious(path, std::ios::binary);
    const std::string wrongKindRetained(
        (std::istreambuf_iterator<char>(wrongKindPrevious)), {});
    if (wrongKindRetained != sentinel)
        return fail("wrong-kind underlay definition changed the prior destination");
    data.underlayDefinitions = originalDefinitions;
    if (!author.fileExport(path.string(), DRW::AC1032, true, &data,
                           false, true))
        return fail("correcting the underlay definition kind did not retry successfully");

    // Exercise the staged entity observer in BLOCKS as well as ENTITIES.
    DRW_Block_Record nestedRecord;
    nestedRecord.handle = 0xC730u;
    nestedRecord.name = "UNDERLAY_BLOCK";
    data.blockRecords.push_back(nestedRecord);
    auto* nested = new dx_ifaceBlock();
    nested->name = nestedRecord.name;
    nested->handle = 0xC731u;
    nested->parentHandle = nestedRecord.handle;
    data.blocks.push_back(nested);
    author.currentBlock = nested;
    DRW_Underlay nestedUnderlay;
    nestedUnderlay.handle = 0xC732u;
    nestedUnderlay.parentHandle = nestedRecord.handle;
    nestedUnderlay.definitionHandle = 0xC710u;
    nestedUnderlay.kind = DRW_Underlay::PDF;
    nestedUnderlay.position = {99, 98, 3};
    author.addUnderlay(&nestedUnderlay);
    author.currentBlock = data.mBlock;
    for (const bool binary : {false, true}) {
        if (!author.fileExport(path.string(), DRW::AC1032, binary, &data, false, true))
            return fail("nested underlay staged reference inspection failed");
        dx_data reopened;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &reopened, false) || reopened.underlays.size() != 4u ||
            std::none_of(reopened.underlays.begin(), reopened.underlays.end(), [](const dx_ifaceUnderlay* item) {
                return item && item->kind == DRW_Underlay::PDF && item->position.x == 99 && item->position.y == 98;
            })) return fail("nested underlay staged reference did not reopen");
    }
    // Source-less generated entities retain the existing export behavior and
    // do not enter the source-identity-based entity observer.
    auto* generated = data.underlays.back();
    if (!generated || generated->handle != nestedUnderlay.handle)
        return fail("nested underlay capture missing");
    generated->handle = 0u;
    if (!author.fileExport(path.string(), DRW::AC1032, false, &data, false, true))
        return fail("source-less underlay compatibility export failed");
    generated->handle = nestedUnderlay.handle;

    // Both definitions are valid PDF dictionary members. Retargeting a
    // reference during serialization changes the approved drawing graph.
    constexpr std::uint32_t alternateHandle = 0xC740u;
    DRW_UnderlayDefinition alternate = data.underlayDefinitions.at(definitionKey);
    alternate.handle = alternateHandle;
    alternate.filename = "alternate.pdf";
    author.linkUnderlay(&alternate);
    data.dictionaries.front().m_entries.push_back({"ALTERNATE", alternateHandle});

    const auto rejectsLateEdit = [&](bool binary, const std::function<void()>& mutate,
                                     const std::function<void()>& restore) {
        { std::ofstream existing(path, std::ios::binary); existing << sentinel; }
        bool called = false;
        author.afterHeader = [&] { called = true; mutate(); };
        const bool accepted = author.fileExport(path.string(), DRW::AC1032, binary,
                                                &data, false, true);
        author.afterHeader = {};
        restore();
        {
            std::ifstream saved(path, std::ios::binary);
            const std::string retainedOutput{std::istreambuf_iterator<char>(saved), {}};
            if (!called || accepted || retainedOutput != sentinel) return false;
        }
        return author.fileExport(path.string(), DRW::AC1032, binary, &data, false, true);
    };
    for (const bool binary : {false, true}) {
        auto& definition = data.underlayDefinitions.at(definitionKey);
        const auto sheet = definition.sheetName;
        const bool definitionRefused = rejectsLateEdit(binary,
            [&] { definition.sheetName = "changed after preflight"; },
            [&] { definition.sheetName = sheet; });
        const bool retargetRefused = rejectsLateEdit(binary,
            [&] { pdf->definitionHandle = alternateHandle; },
            [&] { pdf->definitionHandle = definitionKey.second; });
        if (!definitionRefused || !retargetRefused) {
            std::cerr << "late UNDERLAY definition refusal=" << definitionRefused
                      << " reference refusal=" << retargetRefused << " binary=" << binary << '\n';
            return fail("late underlay edits were not refused atomically");
        }
    }

    std::cout << "Underlay definition graph: " << cells
              << " ASCII/Binary version cells, all 3 kinds; "
              << versionGateCells
              << " minimum-version refusal/readback retry cells; missing-target, wrong-kind and late-edit atomic refusals plus corrected retries passed\n";
    return true;
}

bool toleranceDimstyleReferenceBinding() {
    const auto nonce = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-tolerance-dimstyle-" + std::to_string(nonce));
    std::error_code filesystemError;
    std::filesystem::create_directories(directory, filesystemError);
    if (filesystemError)
        return fail("could not create the TOLERANCE DIMSTYLE scratch directory");
    struct Cleanup final {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{directory};

    class Author final : public dx_iface {
    public:
        Author(dwgRW& output, bool missingTarget) : output(output) {
            cData = &storage;
            currentBlock = storage.mBlock;
            style.name = "ANSI-25";
            storage.dimStyles.push_back(style);
            tolerance.handle = 0xA220u;
            tolerance.dimStyleName = style.name;
            tolerance.text = "%%c20 H7";
            tolerance.insertionPoint = DRW_Coord(12.0, 34.0, 0.0);
            tolerance.xAxisDirectionVector = DRW_Coord(1.0, 0.0, 0.0);
            wrongTarget = missingTarget;
        }

        void writeHeader(DRW_Header& header) override { header.vars.clear(); }
        void writeLayers() override {
            DRW_Layer layer;
            layer.name = "0";
            layersWritten = output.addLayer(&layer) && layersWritten;
        }
        void writeDimstyles() override {
            for (DRW_Dimstyle& dimstyle : storage.dimStyles)
                stylesWritten = output.addDimstyle(&dimstyle) && stylesWritten;
        }
        void writeEntities() override {
            if (storage.dimStyles.size() != 1u)
                return;
            const std::uint32_t styleHandle = storage.dimStyles.front().handle;
            tolerance.dimStyleH.ref = wrongTarget
                ? styleHandle + 0x100u : styleHandle;
            toleranceWritten = output.writeTolerance(&tolerance);
        }
        bool finalizeDwgWrite() override {
            return layersWritten && stylesWritten && toleranceWritten;
        }

        dwgRW& output;
        dx_data storage;
        DRW_Dimstyle style;
        DRW_Tolerance tolerance;
        bool wrongTarget{false};
        bool layersWritten{true};
        bool stylesWritten{true};
        bool toleranceWritten{false};
    };

    const auto sourcePath = directory / "tolerance-source.dwg";
    dwgRW sourceWriter(sourcePath.string().c_str());
    Author sourceAuthor(sourceWriter, false);
    if (!sourceWriter.write(&sourceAuthor, DRW::AC1024, true))
        return fail("could not author the custom-DIMSTYLE TOLERANCE DWG control");

    dx_data imported;
    dx_iface importer;
    if (!importer.fileImport(sourcePath.string(), &imported, false))
        return fail("could not read the generated TOLERANCE DWG control");
    const auto toleranceIn = [](dx_data& data) -> DRW_Tolerance* {
        if (data.mBlock == nullptr)
            return nullptr;
        for (DRW_Entity* entity : data.mBlock->ent)
            if (auto* tolerance = dynamic_cast<DRW_Tolerance*>(entity))
                return tolerance;
        return nullptr;
    };
    DRW_Tolerance* tolerance = toleranceIn(imported);
    const auto style = std::find_if(imported.dimStyles.begin(),
        imported.dimStyles.end(), [](const DRW_Dimstyle& value) {
            return value.name == "ANSI-25";
        });
    if (tolerance == nullptr || style == imported.dimStyles.end()
        || tolerance->dimStyleH.ref != style->handle
        || tolerance->dimStyleName != style->name)
        return fail("DWG TOLERANCE DIMSTYLE handle was not resolved to its exact table name");

    dx_iface exporter;
    unsigned outputReadbacks = 0u;
    for (const bool binary : {false, true}) {
        const auto outputPath = directory
            / (binary ? "tolerance-boundary.dxf" : "tolerance-boundary-ascii.dxf");
        if (!exporter.fileExport(outputPath.string(), DRW::AC1024, binary,
                                 &imported, false, true))
            return fail("resolved custom TOLERANCE DIMSTYLE did not export");
        dx_data readback;
        dx_iface dxfReader;
        if (!dxfReader.fileImport(outputPath.string(), &readback, false))
            return fail("custom-style TOLERANCE DXF readback failed");
        DRW_Tolerance* actual = toleranceIn(readback);
        const auto actualStyle = std::find_if(readback.dimStyles.begin(),
            readback.dimStyles.end(), [](const DRW_Dimstyle& value) {
                return value.name == "ANSI-25";
            });
        if (actual == nullptr || actual->dimStyleName != "ANSI-25"
            || actual->text != tolerance->text
            || actualStyle == readback.dimStyles.end())
            return fail("DXF TOLERANCE group-3 name or DIMSTYLE target changed on readback");
        ++outputReadbacks;
    }

    const auto missingSourcePath = directory / "tolerance-missing-target.dwg";
    dwgRW missingWriter(missingSourcePath.string().c_str());
    Author missingAuthor(missingWriter, true);
    if (!missingWriter.write(&missingAuthor, DRW::AC1024, true))
        return fail("could not author the missing-DIMSTYLE-target DWG control");
    dx_data missingData;
    dx_iface missingReader;
    if (!missingReader.fileImport(missingSourcePath.string(), &missingData, false))
        return fail("could not read the missing-DIMSTYLE-target DWG control");
    DRW_Tolerance* missingTolerance = toleranceIn(missingData);
    const auto missingStyle = std::find_if(missingData.dimStyles.begin(),
        missingData.dimStyles.end(), [](const DRW_Dimstyle& value) {
            return value.name == "ANSI-25";
        });
    if (missingTolerance == nullptr || missingStyle == missingData.dimStyles.end()
        || missingTolerance->dimStyleH.ref == missingStyle->handle
        || !missingTolerance->dimStyleName.empty())
        return fail("missing TOLERANCE DIMSTYLE target was not preserved as unresolved");

    dx_iface retryExporter;
    unsigned refusals = 0u;
    unsigned retries = 0u;
    for (const bool binary : {false, true}) {
        const auto outputPath = directory
            / (binary ? "tolerance-missing-target.dxf" : "tolerance-missing-target-ascii.dxf");
        const std::string sentinel = "TOLERANCE_DIMSTYLE_DESTINATION";
        {
            std::ofstream prior(outputPath, std::ios::binary);
            prior << sentinel;
        }
        if (retryExporter.fileExport(outputPath.string(), DRW::AC1024, binary,
                                     &missingData, false, true))
            return fail("unresolved TOLERANCE DIMSTYLE target was written");
        std::ifstream preserved(outputPath, std::ios::binary);
        const std::string actual((std::istreambuf_iterator<char>(preserved)),
                                 std::istreambuf_iterator<char>());
        if (actual != sentinel)
            return fail("unresolved TOLERANCE failure modified the destination");
        ++refusals;

        missingTolerance->dimStyleH.ref = missingStyle->handle;
        missingTolerance->dimStyleName = missingStyle->name;
        if (!retryExporter.fileExport(outputPath.string(), DRW::AC1024, binary,
                                     &missingData, false, true))
            return fail("corrected TOLERANCE DIMSTYLE did not retry on the same adapter");
        dx_data readback;
        dx_iface dxfReader;
        if (!dxfReader.fileImport(outputPath.string(), &readback, false))
            return fail("corrected TOLERANCE retry produced unreadable DXF");
        DRW_Tolerance* actualTolerance = toleranceIn(readback);
        const auto actualStyle = std::find_if(readback.dimStyles.begin(),
            readback.dimStyles.end(), [](const DRW_Dimstyle& value) {
                return value.name == "ANSI-25";
            });
        if (actualTolerance == nullptr
            || actualTolerance->dimStyleName != "ANSI-25"
            || actualStyle == readback.dimStyles.end())
            return fail("corrected TOLERANCE retry lost its group-3 name or DIMSTYLE target");
        ++retries;
        missingTolerance->dimStyleH.ref = missingStyle->handle + 0x100u;
        missingTolerance->dimStyleName.clear();
    }

    std::cout << "TOLERANCE DIMSTYLE handle/name binding: exact custom mapping, "
              << outputReadbacks << " ASCII/Binary readbacks, " << refusals
              << " atomic unresolved-target refusals, " << retries
              << " same-adapter retries; generated drawing only\n";
    return outputReadbacks == 2u && refusals == 2u && retries == 2u;
}

bool dimensionDimstyleReferenceBinding() {
    const auto nonce = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-dimension-dimstyle-" + std::to_string(nonce));
    std::error_code filesystemError;
    std::filesystem::create_directories(directory, filesystemError);
    if (filesystemError)
        return fail("could not create the DIMENSION DIMSTYLE scratch directory");
    struct Cleanup final {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{directory};

    class Author final : public dx_iface {
    public:
        Author(dwgRW& output, bool missingTarget) : output(output) {
            cData = &storage;
            currentBlock = storage.mBlock;
            style.name = "ANSI-25";
            dimension.handle = 0xA230u;
            dimension.setStyle(style.name);
            dimension.setName("");
            dimension.setText("20");
            dimension.setDef1Point(DRW_Coord(1.0, 2.0, 0.0));
            dimension.setDef2Point(DRW_Coord(5.0, 2.0, 0.0));
            dimension.setDimPoint(DRW_Coord(3.0, 4.0, 0.0));
            dimension.setTextPoint(DRW_Coord(3.0, 5.0, 0.0));
            wrongTarget = missingTarget;
        }

        void writeHeader(DRW_Header& header) override { header.vars.clear(); }
        void writeLayers() override {
            DRW_Layer layer;
            layer.name = "0";
            layersWritten = output.addLayer(&layer) && layersWritten;
        }
        void writeDimstyles() override {
            stylesWritten = output.addDimstyle(&style) && stylesWritten;
        }
        void writeEntities() override {
            const std::uint32_t target = wrongTarget
                ? style.handle + 0x100u : style.handle;
            DxfDimensionDstyleTestAccess::setStyleHandle(dimension, target);
            dimensionWritten = output.writeDimension(&dimension);
        }
        bool finalizeDwgWrite() override {
            return layersWritten && stylesWritten && dimensionWritten;
        }

        dwgRW& output;
        dx_data storage;
        DRW_Dimstyle style;
        DRW_DimAligned dimension;
        bool wrongTarget{false};
        bool layersWritten{true};
        bool stylesWritten{true};
        bool dimensionWritten{false};
    };

    const auto authorSource = [&](const std::filesystem::path& path,
                                  bool missingTarget) {
        dwgRW sourceWriter(path.string().c_str());
        Author sourceAuthor(sourceWriter, missingTarget);
        return sourceWriter.write(&sourceAuthor, DRW::AC1024, true);
    };
    const auto dimensionIn = [](dx_data& data) -> DRW_Dimension* {
        if (data.mBlock == nullptr)
            return nullptr;
        for (DRW_Entity* entity : data.mBlock->ent)
            if (auto* dimension = dynamic_cast<DRW_Dimension*>(entity))
                return dimension;
        return nullptr;
    };
    const auto styleIn = [](dx_data& data) -> DRW_Dimstyle* {
        const auto style = std::find_if(data.dimStyles.begin(),
            data.dimStyles.end(), [](const DRW_Dimstyle& value) {
                return value.name == "ANSI-25";
            });
        return style == data.dimStyles.end() ? nullptr : &*style;
    };

    const auto sourcePath = directory / "dimension-source.dwg";
    if (!authorSource(sourcePath, false))
        return fail("could not author the custom-DIMSTYLE DIMENSION DWG control");
    dx_data imported;
    dx_iface importer;
    if (!importer.fileImport(sourcePath.string(), &imported, false))
        return fail("could not read the generated DIMENSION DWG control");
    DRW_Dimension* dimension = dimensionIn(imported);
    DRW_Dimstyle* style = styleIn(imported);
    if (dimension == nullptr || style == nullptr
        || dimension->getStyle() != style->name) {
        std::cerr << "DIMENSION DIMSTYLE source diagnostics: dimension="
                  << (dimension != nullptr) << " style=" << (style != nullptr);
        if (dimension != nullptr)
            std::cerr << " resolvedName='" << dimension->getStyle() << "'";
        if (style != nullptr)
            std::cerr << " tableHandle=" << style->handle
                      << " tableName='" << style->name << "'";
        std::cerr << '\n';
        return fail("DWG DIMENSION DIMSTYLE handle was not resolved to its exact table name");
    }

    dx_iface exporter;
    unsigned outputReadbacks = 0u;
    for (const bool binary : {false, true}) {
        const auto outputPath = directory
            / (binary ? "dimension-boundary.dxf"
                      : "dimension-boundary-ascii.dxf");
        if (!exporter.fileExport(outputPath.string(), DRW::AC1024, binary,
                                 &imported, false, true))
            return fail("resolved custom DIMENSION DIMSTYLE did not export");
        dx_data readback;
        dx_iface dxfReader;
        if (!dxfReader.fileImport(outputPath.string(), &readback, false))
            return fail("custom-style DIMENSION DXF readback failed");
        DRW_Dimension* actual = dimensionIn(readback);
        DRW_Dimstyle* actualStyle = styleIn(readback);
        if (actual == nullptr || actual->getStyle() != "ANSI-25"
            || actualStyle == nullptr || actual->getText() != dimension->getText())
            return fail("DXF DIMENSION group-3 name or DIMSTYLE target changed on readback");
        ++outputReadbacks;
    }

    const auto missingSourcePath = directory / "dimension-missing-target.dwg";
    if (!authorSource(missingSourcePath, true))
        return fail("could not author the missing-DIMSTYLE-target DIMENSION DWG control");
    dx_data missingData;
    dx_iface missingReader;
    if (!missingReader.fileImport(missingSourcePath.string(), &missingData, false))
        return fail("could not read the missing-DIMSTYLE-target DIMENSION DWG control");
    DRW_Dimension* missingDimension = dimensionIn(missingData);
    DRW_Dimstyle* missingStyle = styleIn(missingData);
    if (missingDimension == nullptr || missingStyle == nullptr
        || !missingDimension->getStyle().empty())
        return fail("missing DIMENSION DIMSTYLE target was not preserved as unresolved");

    dx_iface retryExporter;
    unsigned refusals = 0u;
    unsigned retries = 0u;
    for (const bool binary : {false, true}) {
        const auto outputPath = directory
            / (binary ? "dimension-missing-target.dxf"
                      : "dimension-missing-target-ascii.dxf");
        const std::string sentinel = "DIMENSION_DIMSTYLE_DESTINATION";
        {
            std::ofstream prior(outputPath, std::ios::binary);
            prior << sentinel;
        }
        if (retryExporter.fileExport(outputPath.string(), DRW::AC1024, binary,
                                     &missingData, false, true))
            return fail("unresolved DIMENSION DIMSTYLE target was written");
        std::ifstream preserved(outputPath, std::ios::binary);
        const std::string actual((std::istreambuf_iterator<char>(preserved)),
                                 std::istreambuf_iterator<char>());
        if (actual != sentinel)
            return fail("unresolved DIMENSION failure modified the destination");
        ++refusals;

        missingDimension->setStyle(missingStyle->name);
        if (!retryExporter.fileExport(outputPath.string(), DRW::AC1024, binary,
                                      &missingData, false, true))
            return fail("corrected DIMENSION DIMSTYLE did not retry on the same adapter");
        dx_data readback;
        dx_iface dxfReader;
        if (!dxfReader.fileImport(outputPath.string(), &readback, false))
            return fail("corrected DIMENSION retry produced unreadable DXF");
        DRW_Dimension* actualDimension = dimensionIn(readback);
        DRW_Dimstyle* actualStyle = styleIn(readback);
        if (actualDimension == nullptr || actualStyle == nullptr
            || actualDimension->getStyle() != "ANSI-25")
            return fail("corrected DIMENSION retry lost its group-3 style name or DIMSTYLE target");
        ++retries;

        missingDimension->setStyle("");
    }

    std::cout << "DIMENSION DIMSTYLE handle/name binding: exact custom mapping, "
              << outputReadbacks << " ASCII/Binary readbacks, " << refusals
              << " atomic unresolved-target refusals, " << retries
              << " same-adapter retries; generated drawing only\n";
    return outputReadbacks == 2u && refusals == 2u && retries == 2u;
}

bool leaderDimstyleReferenceBinding() {
    const auto nonce = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-leader-dimstyle-" + std::to_string(nonce));
    std::error_code filesystemError;
    std::filesystem::create_directories(directory, filesystemError);
    if (filesystemError)
        return fail("could not create the LEADER DIMSTYLE scratch directory");
    struct Cleanup final {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{directory};

    class Author final : public dx_iface {
    public:
        Author(dwgRW& output, bool missingTarget) : output(output) {
            cData = &storage;
            currentBlock = storage.mBlock;
            style.name = "ANSI-25";
            leader.handle = 0xA240u;
            leader.style = style.name;
            leader.flag = 3;
            leader.vertnum = 2;
            leader.vertexlist.push_back(
                std::make_shared<DRW_Coord>(1.0, 2.0, 0.0));
            leader.vertexlist.push_back(
                std::make_shared<DRW_Coord>(5.0, 4.0, 0.0));
            wrongTarget = missingTarget;
        }

        void writeHeader(DRW_Header& header) override { header.vars.clear(); }
        void writeLayers() override {
            DRW_Layer layer;
            layer.name = "0";
            layersWritten = output.addLayer(&layer) && layersWritten;
        }
        void writeDimstyles() override {
            stylesWritten = output.addDimstyle(&style) && stylesWritten;
        }
        void writeEntities() override {
            const std::uint32_t target = wrongTarget
                ? style.handle + 0x100u : style.handle;
            DxfLeaderDstyleTestAccess::setStyleHandle(leader, target);
            leaderWritten = output.writeLeader(&leader);
        }
        bool finalizeDwgWrite() override {
            return layersWritten && stylesWritten && leaderWritten;
        }

        dwgRW& output;
        dx_data storage;
        DRW_Dimstyle style;
        DRW_Leader leader;
        bool wrongTarget{false};
        bool layersWritten{true};
        bool stylesWritten{true};
        bool leaderWritten{false};
    };

    const auto authorSource = [&](const std::filesystem::path& path,
                                  bool missingTarget,
                                  DRW::Version version) {
        dwgRW sourceWriter(path.string().c_str());
        Author sourceAuthor(sourceWriter, missingTarget);
        return sourceWriter.write(&sourceAuthor, version, true);
    };
    const auto leaderIn = [](dx_data& data) -> DRW_Leader* {
        if (data.mBlock == nullptr)
            return nullptr;
        for (DRW_Entity* entity : data.mBlock->ent)
            if (auto* leader = dynamic_cast<DRW_Leader*>(entity))
                return leader;
        return nullptr;
    };
    const auto styleIn = [](dx_data& data) -> DRW_Dimstyle* {
        const auto style = std::find_if(data.dimStyles.begin(),
            data.dimStyles.end(), [](const DRW_Dimstyle& value) {
                return value.name == "ANSI-25";
            });
        return style == data.dimStyles.end() ? nullptr : &*style;
    };

    const std::array<DRW::Version, 6> writerVersions{
        DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032};
    dx_iface exporter;
    unsigned outputReadbacks = 0u;
    for (const DRW::Version version : writerVersions) {
        const std::string versionTag =
            std::to_string(static_cast<unsigned>(version));
        const auto sourcePath = directory
            / ("leader-source-" + versionTag + ".dwg");
        if (!authorSource(sourcePath, false, version))
            return fail("could not author custom-DIMSTYLE LEADER DWG version "
                        + versionTag);
        dx_data imported;
        dx_iface importer;
        if (!importer.fileImport(sourcePath.string(), &imported, false))
            return fail("could not read custom-DIMSTYLE LEADER DWG version "
                        + versionTag);
        DRW_Leader* leader = leaderIn(imported);
        DRW_Dimstyle* style = styleIn(imported);
        if (leader == nullptr || style == nullptr || leader->style != style->name)
            return fail("LEADER DIMSTYLE handle/name mapping failed for DWG version "
                        + versionTag);

        if (version == DRW::AC1024) {
            for (const bool binary : {false, true}) {
                const auto outputPath = directory
                    / ("leader-boundary-" + versionTag
                       + (binary ? "-binary.dxf" : "-ascii.dxf"));
                if (!exporter.fileExport(outputPath.string(), version, binary,
                                         &imported, false, true))
                    return fail("resolved AC1024 LEADER DIMSTYLE did not export");
                dx_data readback;
                dx_iface dxfReader;
                if (!dxfReader.fileImport(outputPath.string(), &readback, false))
                    return fail("custom-style LEADER DXF readback failed");
                DRW_Leader* actual = leaderIn(readback);
                DRW_Dimstyle* actualStyle = styleIn(readback);
                if (actual == nullptr || actual->style != "ANSI-25"
                    || actualStyle == nullptr || actual->vertexlist.size() != 2u)
                    return fail("LEADER group-3 style changed on DXF readback");
                ++outputReadbacks;
            }
        }
    }

    const auto missingSourcePath = directory / "leader-missing-target.dwg";
    if (!authorSource(missingSourcePath, true, DRW::AC1024))
        return fail("could not author the missing-DIMSTYLE-target LEADER DWG control");
    dx_data missingData;
    dx_iface missingReader;
    if (!missingReader.fileImport(missingSourcePath.string(), &missingData, false))
        return fail("could not read the missing-DIMSTYLE-target LEADER DWG control");
    DRW_Leader* missingLeader = leaderIn(missingData);
    DRW_Dimstyle* missingStyle = styleIn(missingData);
    if (missingLeader == nullptr || missingStyle == nullptr
        || !missingLeader->style.empty())
        return fail("missing LEADER DIMSTYLE target was not preserved as unresolved");

    dx_iface retryExporter;
    unsigned refusals = 0u;
    unsigned retries = 0u;
    for (const bool binary : {false, true}) {
        const auto outputPath = directory
            / (binary ? "leader-missing-target.dxf"
                      : "leader-missing-target-ascii.dxf");
        const std::string sentinel = "LEADER_DIMSTYLE_DESTINATION";
        {
            std::ofstream prior(outputPath, std::ios::binary);
            prior << sentinel;
        }
        if (retryExporter.fileExport(outputPath.string(), DRW::AC1024, binary,
                                     &missingData, false, true))
            return fail("unresolved LEADER DIMSTYLE target was written");
        std::ifstream preserved(outputPath, std::ios::binary);
        const std::string actual((std::istreambuf_iterator<char>(preserved)),
                                 std::istreambuf_iterator<char>());
        if (actual != sentinel)
            return fail("unresolved LEADER failure modified the destination");
        ++refusals;

        missingLeader->style = missingStyle->name;
        if (!retryExporter.fileExport(outputPath.string(), DRW::AC1024, binary,
                                      &missingData, false, true))
            return fail("corrected LEADER DIMSTYLE did not retry on the same adapter");
        dx_data readback;
        dx_iface dxfReader;
        if (!dxfReader.fileImport(outputPath.string(), &readback, false))
            return fail("corrected LEADER retry produced unreadable DXF");
        DRW_Leader* actualLeader = leaderIn(readback);
        DRW_Dimstyle* actualStyle = styleIn(readback);
        if (actualLeader == nullptr || actualStyle == nullptr
            || actualLeader->style != "ANSI-25")
            return fail("corrected LEADER retry lost its group-3 style name or DIMSTYLE target");
        ++retries;

        missingLeader->style.clear();
    }

    std::cout << "LEADER DIMSTYLE handle/name binding: "
              << writerVersions.size()
              << " DWG writer revisions resolve custom style, "
              << outputReadbacks << " ASCII/Binary readbacks, " << refusals
              << " atomic unresolved-target refusals, " << retries
              << " same-adapter retries; generated drawing only\n";
    return outputReadbacks == 2u && refusals == 2u && retries == 2u;
}

bool classFamilyRawFrameGuards() {
    {
        using Prepare = bool (*)(dx_iface&, dx_data&);
        struct Family {
            const char* className;
            const char* recordName;
            Prepare prepare;
        };
        const Family families[] = {
            {"acdbgeodata", "ACDBGEODATA", &DxIfaceExtensionGraphTestAccess::prepareGeoData},
            {"acdbRasterVariables", "ACDBRASTERVARIABLES", &DxIfaceExtensionGraphTestAccess::prepareRasterVariables},
            {"acdbWipeoutVariables", "ACDBWIPEOUTVARIABLES", &DxIfaceExtensionGraphTestAccess::prepareWipeoutVariables},
        };
        for (const Family& family : families) {
            dx_data data;
            dx_iface proof;
            data.sourceFormat = dx_source_format::DWG;
            data.importGeneration = 2u;
            DxIfaceExtensionGraphTestAccess::setOpaqueClassFrame(
                data, 1u, 0xF001u, 600, family.className, "OTHER");
            if (!family.prepare(proof, data))
                return fail("prior-generation class frame contaminated current preflight");
            DxIfaceExtensionGraphTestAccess::setOpaqueClassFrame(
                data, 2u, 0xF002u, 600, family.className, "OTHER");
            if (family.prepare(proof, data))
                return fail("named raw frame was ignored without complete CLASS evidence");
            DxIfaceExtensionGraphTestAccess::setOpaqueClassFrame(
                data, 2u, 0xF002u, 600, "OtherClass", family.recordName);
            if (family.prepare(proof, data))
                return fail("raw record alias was ignored without complete CLASS evidence");
            DxIfaceExtensionGraphTestAccess::eraseOpaqueClassFrame(data, 2u, 0xF002u);
            if (!family.prepare(proof, data))
                return fail("corrected empty class family did not retry");
        }
    }
    return true;
}

bool geodataDwgAdapterTransport(bool preflightOnly = false) {
    {
        dx_data captured;
        dx_iface sink;
        sink.cData = &captured;
        captured.sourceFormat = dx_source_format::DWG;
        captured.dwgReadOutcome.attempted = true;
        captured.importGeneration = 1u;
        DRW_GeoData geo;
        geo.handle = 0xBEEFu; geo.m_version = 2; geo.m_hostBlockHandle = 0x17u;
        sink.addGeoData(geo);
        geo.m_version = 3; geo.m_hostBlockHandle = 0x18u;
        if (captured.geoDataCaptureFailed
            || !DxIfaceStandardDwgCaptureTestAccess::geoDataSourceRoleMatches(
                captured, {1u, 0xBEEFu}, 2, 0x17u))
            return fail("GEODATA source role was not privately copied");
        captured.importGeneration = 2u;
        sink.addGeoData(geo);
        if (captured.geoDataCaptureFailed
            || !DxIfaceStandardDwgCaptureTestAccess::geoDataSourceRoleMatches(
                captured, {2u, 0xBEEFu}, 3, 0x18u)
            || DxIfaceStandardDwgCaptureTestAccess::geoDataSourceRoleCount(captured) != 2u)
            return fail("GEODATA source roles did not isolate import generations");
        sink.addGeoData(geo);
        if (!captured.geoDataCaptureFailed || captured.geoDataObjects.size() != 2u
            || DxIfaceStandardDwgCaptureTestAccess::geoDataSourceRoleCount(captured) != 2u)
            return fail("duplicate GEODATA source role did not fail closed");
        dx_data limited;
        limited.sourceFormat = dx_source_format::DWG;
        limited.dwgReadOutcome.attempted = true;
        limited.importGeneration = 1u;
        limited.geoDataRetainedBytes = (std::numeric_limits<std::size_t>::max)();
        sink.cData = &limited;
        sink.addGeoData(geo);
        if (!limited.geoDataCaptureFailed || !limited.geoDataObjects.empty()
            || DxIfaceStandardDwgCaptureTestAccess::geoDataSourceRoleCount(limited) != 0u)
            return fail("GEODATA source role budget failure retained partial data");
        dx_data fresh;
        fresh.sourceFormat = dx_source_format::DWG;
        fresh.dwgReadOutcome.attempted = true;
        fresh.importGeneration = 1u;
        sink.cData = &fresh;
        sink.addGeoData(geo);
        if (fresh.geoDataCaptureFailed
            || !DxIfaceStandardDwgCaptureTestAccess::geoDataSourceRoleMatches(
                fresh, {1u, 0xBEEFu}, 3, 0x18u))
            return fail("fresh data did not recover after GEODATA capture failure");
    }
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path base =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-geodata-adapter-" + std::to_string(nonce));
    const std::filesystem::path sourcePath = base.string() + ".dwg";
    const std::filesystem::path asciiPath = base.string() + "-ascii.dxf";
    const std::filesystem::path binaryPath = base.string() + "-binary.dxf";
    struct Cleanup {
        std::array<std::filesystem::path, 3> paths;
        ~Cleanup() {
            for (const auto& path : paths) {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        }
    } cleanup{{sourcePath, asciiPath, binaryPath}};
    if (std::filesystem::exists(sourcePath)
        || std::filesystem::exists(asciiPath)
        || std::filesystem::exists(binaryPath))
        return fail("GEODATA adapter scratch path unexpectedly exists");

    class Author final : public dx_iface {
    public:
        explicit Author(dwgRW& output) : output(output) {
            cData = &storage;
            currentBlock = storage.mBlock;
        }
        void writeHeader(DRW_Header& header) override {
            header.vars.clear();
        }
        void writeDwgClasses() override {
            DRW_GeoData classRecord;
            classRecord.handle = geo.handle;
            registered = output.registerGeoDataObjectClass(&classRecord);
        }
        void writeObjects() override {
            wrote = output.writeGeoData(&geo);
        }
        bool finalizeDwgWrite() override {
            return registered && wrote;
        }
        bool finalizeDwgWriteStructure() override { return true; }

        dwgRW& output;
        dx_data storage;
        DRW_GeoData geo;
        bool registered{false};
        bool wrote{false};
    };

    dwgRW sourceWriter(sourcePath.string().c_str());
    Author author(sourceWriter);
    author.geo.handle = 0xD7A0u;
    author.geo.parentHandle = DRW::DwgModelSpaceBlockRecordHandle;
    author.geo.m_hostBlockHandle = DRW::DwgModelSpaceBlockRecordHandle;
    author.geo.m_version = 2;
    author.geo.m_designPoint = DRW_Coord{100.0, 200.0, 0.0};
    author.geo.m_referencePoint = DRW_Coord{10.0, 20.0, 0.0};
    author.geo.m_coordinateSystemDefinition = "LOCAL_GRID_PROFILE";
    author.geo.m_geoRssTag = "LOCAL_GEODATA_TAG";
    if (!sourceWriter.write(&author, DRW::AC1027, true))
        return fail("generated GEODATA DWG source failed to write");

    dx_data imported;
    dx_iface importer;
    const bool importedOkay =
        importer.fileImport(sourcePath.string(), &imported, false);
    if (!importedOkay || imported.sourceFormat != dx_source_format::DWG
        || imported.geoDataObjects.size() != 1u
        || imported.geoDataRetainedRecords != 1u
        || imported.geoDataCaptureFailed
        || !imported.hasCompleteOpaqueDwgSourceCapture()
        || imported.dwgReadOutcome.opaqueViewCallbacks < 1u
        || imported.dwgReadOutcome.opaqueSourceFramesCaptured
            != imported.dwgReadOutcome.opaqueViewCallbacks) {
        std::cerr << "GEODATA source diagnostics: imported=" << importedOkay
                  << " format=" << static_cast<unsigned>(imported.sourceFormat)
                  << " generation=" << imported.importGeneration
                  << " typed=" << imported.geoDataObjects.size()
                  << " typedCount=" << imported.geoDataRetainedRecords
                  << " captureFailed=" << imported.geoDataCaptureFailed
                  << " opaqueCallbacks="
                  << imported.dwgReadOutcome.opaqueViewCallbacks
                  << " opaqueCaptured="
                  << imported.dwgReadOutcome.opaqueSourceFramesCaptured
                  << " classStatus="
                  << static_cast<unsigned>(imported.dwgClassCoverage.m_status)
                  << " classComplete="
                  << imported.dwgClassCoverage.m_complete
                  << " classEvidence="
                  << imported.hasUnchangedDwgClassEvidence()
                  << " firstError="
                  << static_cast<unsigned>(imported.dwgReadOutcome.error)
                  << '\n';
        DxIfaceStandardDwgCaptureTestAccess::printOpaqueSourceFrames(
            imported, imported.importGeneration);
        return fail("generated GEODATA DWG callback lacked bounded typed/raw capture");
    }

    const dx_data::GeoDataKey key{
        imported.importGeneration, author.geo.handle};
    const auto source = imported.geoDataObjects.find(key);
    if (source == imported.geoDataObjects.end()
        || source->second.m_hostBlockHandle
            != DRW::DwgModelSpaceBlockRecordHandle
        || source->second.parentHandle
            != DRW::DwgModelSpaceBlockRecordHandle
        || source->second.m_coordinateSystemDefinition
            != "LOCAL_GRID_PROFILE")
        return fail("generated GEODATA typed source/owner fields changed on read");
    {
        dx_iface proof;
        if (!DxIfaceExtensionGraphTestAccess::prepareGeoData(proof, imported)
            || !DxIfaceExtensionGraphTestAccess::unchangedGeoData(proof))
            return fail("generated direct-owner source binding did not prepare");
        const auto classRow = std::find_if(imported.dwgClassCoverage.m_entries.begin(),
            imported.dwgClassCoverage.m_entries.end(), [](const auto& entry) {
                return entry.m_recordName == "GEODATA";
            });
        if (classRow == imported.dwgClassCoverage.m_entries.end())
            return fail("generated GEODATA CLASS row missing");
        DxIfaceExtensionGraphTestAccess::setOpaqueClassFrame(
            imported, imported.importGeneration, 0xF003u,
            classRow->m_classNumber, "OtherClass", "OTHER");
        const bool rejectedSameClassNumber =
            !DxIfaceExtensionGraphTestAccess::prepareGeoData(proof, imported);
        DxIfaceExtensionGraphTestAccess::eraseOpaqueClassFrame(
            imported, imported.importGeneration, 0xF003u);
        if (!rejectedSameClassNumber
            || !DxIfaceExtensionGraphTestAccess::prepareGeoData(proof, imported))
            return fail("class-number collision was ignored or did not retry");
        DRW_GeoData& current = imported.geoDataObjects.find(key)->second;
        const DRW_GeoData saved = current;
        current.m_version = 1;
        const bool rejectedVersion =
            !DxIfaceExtensionGraphTestAccess::unchangedGeoData(proof);
        current = saved;
        current.setDwgCommonObjectState(1, 0, false);
        const bool rejectedReactorCount =
            !DxIfaceExtensionGraphTestAccess::unchangedGeoData(proof);
        current = saved;
        if (!rejectedVersion || !rejectedReactorCount
            || !DxIfaceExtensionGraphTestAccess::unchangedGeoData(proof))
            return fail("direct-owner version or common source binding changed after preparation");
    }
    if (preflightOnly)
        return true;

    class Readback final : public dx_iface {
    public:
        void addGeoData(const DRW_GeoData& data) override {
            records.push_back(data);
        }
        std::vector<DRW_GeoData> records;
    } readback;
    dx_iface exporter;
    for (const auto& target : {
             std::make_pair(asciiPath, false),
             std::make_pair(binaryPath, true)}) {
        const std::string sentinel = "GEODATA_ATOMIC_DESTINATION";
        // AC1027 strict export is intentionally gated until source references
        // are qualified. Exercise that contract separately so it cannot mask
        // the GEODATA-specific refusal and retry controls below.
        {
            {
                std::ofstream previous(target.first, std::ios::binary);
                if (!(previous << sentinel))
                    return fail("could not create strict AC1027 destination");
            }
            std::ostringstream diagnostics;
            bool strictWrite = false;
            {
                struct Redirect {
                    std::streambuf* old;
                    ~Redirect() { std::cerr.rdbuf(old); }
                } redirect{std::cerr.rdbuf(diagnostics.rdbuf())};
                strictWrite = exporter.fileExport(
                    target.first.string(), DRW::AC1027, target.second, &imported,
                    false, true);
            }
            std::ifstream previous(target.first, std::ios::binary);
            const std::string previousBytes{
                std::istreambuf_iterator<char>{previous},
                std::istreambuf_iterator<char>{}};
            if (strictWrite || previousBytes != sentinel
                || diagnostics.str().find("AC1027 DWG source references are not fully qualified")
                    == std::string::npos)
                return fail("strict AC1027 GEODATA export was not refused atomically");
        }
        const auto refusesMutation = [&](auto corrupt, auto repair) {
            {
                std::ofstream previous(target.first, std::ios::binary);
                if (!previous)
                    return false;
                previous << sentinel;
                if (!previous)
                    return false;
            }
            corrupt();
            const bool invalidWrite = exporter.fileExport(
                target.first.string(), DRW::AC1027, target.second, &imported,
                false, false);
            std::ifstream previous(target.first, std::ios::binary);
            const std::string previousBytes{
                std::istreambuf_iterator<char>{previous},
                std::istreambuf_iterator<char>{}};
            repair();
            return !invalidWrite && previousBytes == sentinel;
        };
        DRW_GeoData& mutableSource = imported.geoDataObjects.find(key)->second;
        if (!refusesMutation(
                [&]() { mutableSource.m_hostBlockHandle = 0xFFFFu; },
                [&]() {
                    mutableSource.m_hostBlockHandle =
                        DRW::DwgModelSpaceBlockRecordHandle;
                }))
            return fail("invalid GEODATA host-block target was not refused atomically");

        if (!exporter.fileExport(target.first.string(), DRW::AC1027,
                                 target.second, &imported, false, false))
            return fail("corrected GEODATA host-block profile failed same-adapter retry");
        if (!DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                imported, imported.importGeneration, author.geo.handle))
            return fail("corrected GEODATA retry did not bind output to the source frame");
        readback.records.clear();
        dx_data outputData;
        const bool readbackOkay =
            readback.fileImport(target.first.string(), &outputData, false);
        const auto outputModelSpace = std::find_if(
            outputData.blockRecords.begin(), outputData.blockRecords.end(),
            [](const DRW_Block_Record& block) {
                return block.name == "*Model_Space";
            });
        if (!readbackOkay || readback.records.size() != 1u
            || outputModelSpace == outputData.blockRecords.end()
            || readback.records.front().handle != author.geo.handle
            || readback.records.front().parentHandle
                != outputModelSpace->handle
            || readback.records.front().m_hostBlockHandle
                != outputModelSpace->handle
            || readback.records.front().m_version != 2
            || readback.records.front().m_designPoint.x != 100.0
            || readback.records.front().m_designPoint.y != 200.0
            || readback.records.front().m_coordinateSystemDefinition
                != "LOCAL_GRID_PROFILE"
            || readback.records.front().m_geoRssTag
                != "LOCAL_GEODATA_TAG") {
            std::cerr << "GEODATA readback diagnostics: imported="
                      << readbackOkay << " count=" << readback.records.size();
            if (!readback.records.empty()) {
                const DRW_GeoData& actual = readback.records.front();
                std::cerr << " handle=" << actual.handle
                          << " parent=" << actual.parentHandle
                          << " host=" << actual.m_hostBlockHandle
                          << " outputModelSpace="
                          << (outputModelSpace == outputData.blockRecords.end()
                                  ? 0u : outputModelSpace->handle)
                          << " version=" << actual.m_version
                          << " design=(" << actual.m_designPoint.x << ','
                          << actual.m_designPoint.y << ','
                          << actual.m_designPoint.z << ") coord="
                          << actual.m_coordinateSystemDefinition
                          << " rss=" << actual.m_geoRssTag;
            }
            std::cerr << '\n';
            return fail("generated GEODATA ASCII/Binary output did not type-read back exact fields");
        }
    }
    return true;
}

bool physicalGeoDataDictionaryGraph(const std::filesystem::path& sourcePath,
                                    const std::filesystem::path& outputDirectory = {}) {
    const auto fail = [](const char* message) {
        std::cerr << "physical GEODATA graph: " << message << '\n';
        return false;
    };
    dx_data data;
    dx_iface importer;
    if (!importer.fileImport(sourcePath.string(), &data, false)
        || data.sourceVersion != DRW::AC1027 || data.geoDataObjects.size() != 1u)
        return fail("source import or callback failed");
    const DRW_GeoData original = data.geoDataObjects.begin()->second;
    if (original.handle != 0x30u || original.parentHandle != 0x2Fu
        || original.m_hostBlockHandle != 0x17u || original.m_version != 3
        || original.reactorHandles != std::vector<std::uint32_t>{0x2Fu})
        return fail("source owner, reactor, host, or version differs from witness");
    if (!DxIfaceStandardDwgCaptureTestAccess::selectPhysicalGeoDataGraph(
            data, 0x2Fu, 0x30u))
        return fail("source-bound selected graph projection failed");
    auto host = std::find_if(data.blockRecords.begin(), data.blockRecords.end(),
        [](const DRW_Block_Record& row) { return row.handle == 0x17u; });
    if (host == data.blockRecords.end() || data.dictionaries.size() != 1u)
        return fail("source graph rows missing");
    DRW_GeoData& geo = data.geoDataObjects.begin()->second;
    DRW_Dictionary& dictionary = data.dictionaries.front();
    const DRW_Dictionary originalDictionary = dictionary;
    const DRW_Block_Record originalHost = *host;
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    if (!outputDirectory.empty() && !std::filesystem::is_directory(outputDirectory))
        return fail("requested output directory does not exist");
    const auto base = outputDirectory.empty()
        ? std::filesystem::temp_directory_path()
            / ("libdxfrw-physical-geodata-graph-" + std::to_string(nonce))
        : outputDirectory / "geodata-selected";
    const std::array<std::filesystem::path, 2> paths{
        base.string() + "-ascii.dxf", base.string() + "-binary.dxf"};
    if (std::filesystem::exists(paths[0]) || std::filesystem::exists(paths[1]))
        return fail("selected output already exists");
    struct Cleanup { const std::array<std::filesystem::path, 2>& paths; bool keep{false};
        ~Cleanup() { if (keep) return; for (const auto& path : paths) {
            std::error_code ignored; std::filesystem::remove(path, ignored);
        } }
    } cleanup{paths};
    class Readback final : public dx_iface {
    public:
        void addGeoData(const DRW_GeoData& value) override { rows.push_back(value); }
        std::vector<DRW_GeoData> rows;
    } readback;
    class MutatingExporter final : public dx_iface {
    public:
        bool mutate{true};
        void writeObjects() override {
            if (mutate && cData != nullptr && !cData->geoDataObjects.empty())
                cData->geoDataObjects.begin()->second.m_version = 2;
            dx_iface::writeObjects();
        }
    } mutatingExporter;
    dx_iface exporter;
    for (std::size_t index = 0u; index < paths.size(); ++index) {
        const bool binary = index != 0u;
        const std::string sentinel = "GEODATA_GRAPH_ATOMIC_DESTINATION";
        const auto refuses = [&](const std::function<void()>& corrupt,
                                 DRW::Version version = DRW::AC1027) {
            { std::ofstream out(paths[index], std::ios::binary); out << sentinel; }
            corrupt();
            const bool wrote = exporter.fileExport(paths[index].string(), version,
                binary, &data, false, false);
            std::ifstream in(paths[index], std::ios::binary);
            const std::string after{std::istreambuf_iterator<char>{in}, {}};
            geo = original; dictionary = originalDictionary; *host = originalHost;
            return !wrote && after == sentinel;
        };
        if (!refuses([&] { host->xDictHandle = 0u; })
            || !refuses([&] { host->insUnits = 1; })
            || !refuses([&] { host->previewData.push_back(0x12u); })
            || !refuses([&] { host->reactorHandles.push_back(0xFFFFu); })
            || !refuses([&] { host->canExplode = false; })
            || !refuses([&] { geo.m_hostBlockHandle = 0xFFFFu; })
            || !refuses([&] { geo.m_northDirection.z = 1.0; })
            || !refuses([&] { geo.parentHandle = 0xFFFFu; })
            || !refuses([&] { geo.reactorHandles[0] = 0xFFFFu; })
            || !refuses([&] { dictionary.m_entries.front().m_name = "OTHER"; })
            || !refuses([&] { dictionary.m_entries.push_back({"EXTRA", 0xFFFFu}); })
            || !refuses([&] { geo.m_version = 4; })
            || !refuses([] {}, DRW::AC1024))
            return fail("invalid graph or target was not refused atomically");
        bool bypassedPrepare = false;
        if (!refuses([&] {
                host->handle = static_cast<std::uint32_t>(geo.parentHandle);
                geo.m_hostBlockHandle = static_cast<std::uint32_t>(geo.parentHandle);
                geo.m_version = 2;
                geo.reactorHandles.clear();
                geo.setDwgCommonObjectState(0, 0, false);
                bypassedPrepare = DxIfaceExtensionGraphTestAccess::prepareGeoData(exporter, data);
            }) || bypassedPrepare)
            return fail("mutated v3 source bypassed direct-owner preflight or rollback");
        DxIfaceStandardDwgCaptureTestAccess::setGeoHostSourceProfile(data, false);
        const bool rejectedMissingSourceProfile = refuses([] {});
        DxIfaceStandardDwgCaptureTestAccess::setGeoHostSourceProfile(data, true);
        if (!rejectedMissingSourceProfile)
            return fail("unsupported original block metadata could be edited into admission");
        { std::ofstream out(paths[index], std::ios::binary); out << sentinel; }
        mutatingExporter.mutate = true;
        const bool mutatedWrite = mutatingExporter.fileExport(
            paths[index].string(), DRW::AC1027, binary, &data, false, false);
        std::ifstream mutationOutput(paths[index], std::ios::binary);
        const std::string mutationBytes{std::istreambuf_iterator<char>{mutationOutput}, {}};
        geo = original;
        mutatingExporter.mutate = false;
        if (mutatedWrite || mutationBytes != sentinel
            || !mutatingExporter.fileExport(paths[index].string(), DRW::AC1027,
                                            binary, &data, false, false))
            return fail("mid-write source mutation did not roll back and retry");
        if (!exporter.fileExport(paths[index].string(), DRW::AC1027,
                                 binary, &data, false, false))
            return fail("corrected selected graph failed same-adapter retry");
        dx_data decoded;
        readback.rows.clear();
        if (!readback.fileImport(paths[index].string(), &decoded, false)
            || readback.rows.size() != 1u)
            return fail("fresh DXF typed readback failed");
        const auto model = std::find_if(decoded.blockRecords.begin(),
            decoded.blockRecords.end(), [](const DRW_Block_Record& value) {
                return value.name == "*Model_Space";
            });
        const DRW_GeoData& actual = readback.rows.front();
        const auto owner = std::find_if(decoded.dictionaries.begin(),
            decoded.dictionaries.end(), [&actual](const DRW_Dictionary& value) {
                return value.handle == actual.parentHandle;
            });
        if (model == decoded.blockRecords.end() || owner == decoded.dictionaries.end()
            || model->xDictHandle != owner->handle || owner->parentHandle != model->handle
            || owner->m_entries.size() != 1u
            || owner->m_entries.front().m_name != "ACAD_GEOGRAPHICDATA"
            || owner->m_entries.front().m_handle != actual.handle
            || actual.m_hostBlockHandle != model->handle
            || actual.reactorHandles != std::vector<std::uint32_t>{owner->handle}
            || actual.m_version != original.m_version
            || actual.m_designPoint.x != original.m_designPoint.x
            || actual.m_designPoint.y != original.m_designPoint.y
            || actual.m_referencePoint.x != original.m_referencePoint.x
            || actual.m_referencePoint.y != original.m_referencePoint.y
            || actual.m_coordinateSystemDefinition != original.m_coordinateSystemDefinition)
            return fail("selected BLOCK_RECORD/dictionary/GEODATA graph changed on readback");
    }
    cleanup.keep = !outputDirectory.empty();
    return true;
}

bool physicalGeoDataNorthSpan(const std::filesystem::path& path) {
    dx_data data;
    dx_iface importer;
    if (!std::numeric_limits<double>::is_iec559 || sizeof(double) != 8u
        || !importer.fileImport(path.string(), &data, false)
        || data.sourceVersion != DRW::AC1027 || data.geoDataObjects.size() != 1u)
        return false;
    const auto& row = *data.geoDataObjects.begin();
    const DRW_GeoData& geo = row.second;
    const auto* frame = DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
        data, row.first.first, row.first.second);
    if (geo.m_version != 3 || geo.m_northDirection.x != 0.6
        || geo.m_northDirection.y != 0.8 || geo.m_northDirection.z != 0.0
        || geo.m_scaleEstimationMethod != 2
        || geo.m_userSpecifiedScaleFactor != 1.23456789
        || !geo.m_enableSeaLevelCorrection || geo.m_seaLevelElevation != 42.75
        || geo.m_coordinateProjectionRadius != 6371000.0 || frame == nullptr
        || frame->m_version != DRW::AC1027 || frame->m_recordName != "GEODATA"
        || frame->m_rawBytes.size() > 1024u * 1024u)
        return false;
    std::vector<std::uint8_t> bits;
    bits.reserve(frame->m_rawBytes.size() * 8u);
    for (std::uint8_t byte : frame->m_rawBytes)
        for (int bit = 7; bit >= 0; --bit)
            bits.push_back(static_cast<std::uint8_t>((byte >> bit) & 1u));
    std::vector<std::uint8_t> expected;
    const auto appendBits = [&expected](std::uint64_t value, int width) {
        for (int bit = width - 1; bit >= 0; --bit)
            expected.push_back(static_cast<std::uint8_t>((value >> bit) & 1u));
    };
    const auto appendRawDouble = [&appendBits](double value) {
        std::uint64_t raw = 0u;
        std::memcpy(&raw, &value, sizeof(raw));
        for (unsigned byte = 0u; byte < 8u; ++byte)
            appendBits((raw >> (byte * 8u)) & 0xffu, 8);
    };
    appendRawDouble(0.6); appendRawDouble(0.8);
    const std::size_t northBits = expected.size();
    appendBits(1u, 2); appendBits(2u, 8); // BL scale method = 2.
    appendBits(0u, 2); appendRawDouble(1.23456789);
    appendBits(1u, 1); // Sea-level correction.
    appendBits(0u, 2); appendRawDouble(42.75);
    appendBits(0u, 2); appendRawDouble(6371000.0);
    const auto first = std::search(bits.begin(), bits.end(),
                                   expected.begin(), expected.end());
    if (first == bits.end()
        || std::search(first + 1, bits.end(), expected.begin(), expected.end())
            != bits.end())
        return false;
    const auto offset = static_cast<std::size_t>(first - bits.begin());
    std::cout << "GEODATA physical north pair bits " << offset << ".."
              << offset + northBits << "; following fields through bit "
              << offset + expected.size() << " match\n";
    return true;
}
