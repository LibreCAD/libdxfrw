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
bool plotSettingsVisualStyleShadeReferenceRoundTrip() {
    struct OutputCleanup {
        std::filesystem::path path;
        ~OutputCleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    };
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    for (const bool binary : {false, true}) {
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-plotsettings-visualstyle-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        OutputCleanup cleanup{output};
        dx_data data;
        populateVisualStyleGraph(data);
        data.sourceFormat = dx_source_format::DXF;

        DRW_Dictionary plotDictionary;
        plotDictionary.handle = 0x710u;
        plotDictionary.parentHandle = data.namedObjectDictionary.handle;
        plotDictionary.m_entries.push_back({"STYLE_PAGE_SETUP", 0x720u});
        data.dictionaries.push_back(plotDictionary);
        data.namedObjectDictionary.m_entries.push_back(
            {"ACAD_PLOTSETTINGS", plotDictionary.handle});

        DRW_PlotSettings settings;
        settings.handle = 0x720u;
        settings.parentHandle = plotDictionary.handle;
        settings.pageSetupName = "STYLE_PAGE_SETUP";
        settings.printerConfig = "DWG To PDF.pc3";
        settings.paperSize = "ISO_A4";
        settings.shadePlotMode = 4;
        settings.shadePlotHandle.ref = 0x1Cu;
        data.plotSettings.push_back(settings);

        dx_iface writer;
        const auto exportAndVerify = [&]() {
            if (!writer.fileExport(output.string(), DRW::AC1027, binary,
                                   &data, false, true))
                return fail("mode-4 PLOTSETTINGS/VISUALSTYLE graph did not export");
            dx_data readback;
            dx_iface reader;
            if (!reader.fileImport(output.string(), &readback, false)
                || readback.plotSettings.size() != 1u
                || readback.visualStyles.size() != 2u
                || readback.rawVisualStyleObjects.size() != 2u)
                return fail("mode-4 shade-plot graph did not reopen with typed/raw styles");
            const DRW_PlotSettings& emitted = readback.plotSettings.front();
            if (emitted.shadePlotMode != 4
                || emitted.shadePlotHandle.ref == 0
                || emitted.shadePlotHandle.ref == 0x1Cu)
                return fail("mode-4 shade handle was not remapped with the visual style");
            const auto style = std::find_if(
                readback.visualStyles.begin(), readback.visualStyles.end(),
                [&emitted](const DRW_VisualStyle& value) {
                    return value.handle == emitted.shadePlotHandle.ref;
                });
            const auto raw = std::find_if(
                readback.rawVisualStyleObjects.begin(),
                readback.rawVisualStyleObjects.end(),
                [&emitted](const DRW_RawDxfObject& value) {
                    return value.handle == emitted.shadePlotHandle.ref
                        && value.name == "VISUALSTYLE";
                });
            if (style == readback.visualStyles.end()
                || raw == readback.rawVisualStyleObjects.end()
                || style->parentHandle != raw->parentHandle
                || emitted.parentHandle == 0)
                return fail("mode-4 shade target is not one rooted typed/raw VISUALSTYLE");

            const auto plotRootEntry = std::find_if(
                readback.namedObjectDictionary.m_entries.begin(),
                readback.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_PLOTSETTINGS";
                });
            const std::size_t plotRootEntryCount =
                static_cast<std::size_t>(std::count_if(
                    readback.namedObjectDictionary.m_entries.begin(),
                    readback.namedObjectDictionary.m_entries.end(),
                    [](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == "ACAD_PLOTSETTINGS";
                    }));
            const auto plotDictionary = plotRootEntry
                    == readback.namedObjectDictionary.m_entries.end()
                ? readback.dictionaries.end()
                : std::find_if(readback.dictionaries.begin(),
                    readback.dictionaries.end(), [&readback, &plotRootEntry](
                        const DRW_Dictionary& dictionary) {
                        return dictionary.handle == plotRootEntry->m_handle
                            && dictionary.parentHandle
                                == readback.namedObjectDictionary.handle;
                    });
            if (!readback.hasNamedObjectDictionary
                || readback.namedObjectDictionary.parentHandle != 0u
                || plotRootEntryCount != 1u
                || plotRootEntry == readback.namedObjectDictionary.m_entries.end()
                || plotDictionary == readback.dictionaries.end()
                || emitted.parentHandle != plotDictionary->handle
                || std::none_of(plotDictionary->m_entries.begin(),
                    plotDictionary->m_entries.end(), [&emitted](
                        const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == emitted.pageSetupName
                            && entry.m_handle == emitted.handle;
                    }))
                return fail("PLOTSETTINGS root/key/owner identity did not resolve");

            std::vector<std::pair<std::string, std::string>> objectRecordOrder;
            if (!readDxfObjectsRecordOrder(output, binary, objectRecordOrder)
                || objectRecordOrder.empty()
                || objectRecordOrder.front().first != "DICTIONARY"
                || objectRecordOrder.front().second
                    != std::to_string(readback.namedObjectDictionary.handle))
                return fail("PLOTSETTINGS output did not emit the actual NOD first");
            const auto recordIndex = [&objectRecordOrder](
                    const char* recordName, std::uint32_t handle) {
                const std::string handleText = std::to_string(handle);
                const auto found = std::find_if(objectRecordOrder.begin(),
                    objectRecordOrder.end(), [&recordName, &handleText](
                        const auto& record) {
                        return record.first == recordName
                            && record.second == handleText;
                    });
                return found == objectRecordOrder.end()
                    ? objectRecordOrder.size()
                    : static_cast<std::size_t>(found - objectRecordOrder.begin());
            };
            const std::size_t plotDictionaryIndex = recordIndex(
                "DICTIONARY", plotDictionary->handle);
            const std::size_t plotSettingsIndex = recordIndex(
                "PLOTSETTINGS", emitted.handle);
            if (plotDictionaryIndex == objectRecordOrder.size()
                || plotSettingsIndex == objectRecordOrder.size()
                || plotDictionaryIndex >= plotSettingsIndex)
                return fail("PLOTSETTINGS was emitted before its owning root dictionary");
            return true;
        };

        if (!exportAndVerify())
            return false;
        const std::string sentinel = "shade-reference rejection sentinel\n";
        {
            {
                std::ofstream existing(output, std::ios::binary | std::ios::trunc);
                existing << sentinel;
                if (!existing)
                    return fail("could not create duplicate PLOTSETTINGS root sentinel");
            }
            data.namedObjectDictionary.m_entries.push_back(
                {"ACAD_PLOTSETTINGS", plotDictionary.handle});
            const bool duplicateRootRejected = !writer.fileExport(
                output.string(), DRW::AC1027, binary, &data, false, true);
            data.namedObjectDictionary.m_entries.pop_back();
            std::ifstream preservedInput(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>{preservedInput},
                std::istreambuf_iterator<char>()};
            if (!duplicateRootRejected
                || preserved != sentinel)
                return fail("duplicate PLOTSETTINGS root edge was not refused atomically");
            if (!exportAndVerify())
                return fail("corrected PLOTSETTINGS root retry failed");
        }
        {
            {
                std::ofstream existing(output, std::ios::binary | std::ios::trunc);
                existing << sentinel;
                if (!existing)
                    return fail("could not create aliased PLOTSETTINGS dictionary sentinel");
            }
            data.namedObjectDictionary.m_entries.push_back(
                {"PLOTSETTINGS_ALIAS", plotDictionary.handle});
            const bool aliasedDictionaryRejected = !writer.fileExport(
                output.string(), DRW::AC1027, binary, &data, false, true);
            data.namedObjectDictionary.m_entries.pop_back();
            std::ifstream preservedInput(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>{preservedInput},
                std::istreambuf_iterator<char>()};
            if (!aliasedDictionaryRejected || preserved != sentinel)
                return fail("aliased PLOTSETTINGS dictionary was not refused atomically");
            if (!exportAndVerify())
                return fail("corrected PLOTSETTINGS alias retry failed");
        }
        const auto rejectedAndRetried = [&](const char* label) {
            {
                std::ofstream existing(output, std::ios::binary | std::ios::trunc);
                existing << sentinel;
                if (!existing)
                    return fail("could not create shade-reference destination sentinel");
            }
            if (writer.fileExport(output.string(), DRW::AC1027, binary,
                                  &data, false, true))
                return fail(std::string("unsupported shade-reference target accepted: ")
                            + label);
            {
                std::ifstream preservedInput(output, std::ios::binary);
                const std::string preserved{
                    std::istreambuf_iterator<char>(preservedInput),
                    std::istreambuf_iterator<char>()};
                if (preserved != sentinel)
                    return fail(std::string("shade-reference rejection replaced destination: ")
                                + label);
            }
            data.plotSettings.front() = settings;
            return exportAndVerify();
        };

        data.plotSettings.front().shadePlotHandle.ref = 0x700u;
        if (!rejectedAndRetried("dictionary-is-not-a-style"))
            return false;
        data.plotSettings.front().shadePlotMode = 5;
        data.plotSettings.front().shadePlotHandle.ref = 0x1Cu;
        if (!rejectedAndRetried("render-preset-route-not-implemented"))
            return false;
    }
    return true;
}

bool visualStyleImportEvidence(const std::filesystem::path& directory) {
    for (const bool binary : {false, true}) {
        const auto path = directory / (binary ? "visual-style-evidence-bin.dxf"
                                              : "visual-style-evidence-ascii.dxf");
        dx_data authored;
        populateVisualStyleGraph(authored);
        dx_iface writer;
        if (!writer.fileExport(path.string(), DRW::AC1027, binary, &authored,
                               false, true))
            return fail("could not write VisualStyle provenance control");

        dx_data imported;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &imported, false)
            || !imported.hasSingleSuccessfulVisualStyleImport()
            || imported.visualStyleImport.generation != 1
            || imported.visualStyleImport.sourceFormat != dx_source_format::DXF
            || imported.visualStyleImport.sourceVersion != DRW::AC1027
            || imported.visualStyleImport.visualStyleBegin != 0
            || imported.visualStyleImport.visualStyleEnd != 2
            || imported.visualStyleImport.rawVisualStyleBegin != 0
            || imported.visualStyleImport.rawVisualStyleEnd != 2)
            return fail("successful DXF VisualStyle import was not bound to its exact range");

        dx_data authoredOnly;
        populateVisualStyleGraph(authoredOnly);
        if (authoredOnly.hasSingleSuccessfulVisualStyleImport())
            return fail("authored VisualStyles incorrectly gained import provenance");

        if (!reader.fileImport(path.string(), &imported, false)
            || imported.hasSingleSuccessfulVisualStyleImport()
            || imported.visualStyleImport.generation != 2
            || imported.visualStyleImport.visualStyleBegin != 2
            || imported.visualStyleImport.rawVisualStyleBegin != 2)
            return fail("reused container mixed VisualStyle ranges across imports");

        const std::size_t retainedRawCount = imported.rawVisualStyleObjects.size();
        const auto badPath = directory / (binary ? "invalid-style-evidence-bin.dxf"
                                                 : "invalid-style-evidence-ascii.dxf");
        { std::ofstream invalid(badPath); invalid << "not a DXF drawing\n"; }
        if (reader.fileImport(badPath.string(), &imported, false)
            || imported.hasSingleSuccessfulVisualStyleImport()
            || imported.sourceVersion != DRW::UNKNOWNV
            || imported.rawVisualStyleObjects.size() != retainedRawCount)
            return fail("failed retry retained stale source evidence or erased raw style data");
        if (!reader.fileImport(path.string(), &imported, false)
            || imported.hasSingleSuccessfulVisualStyleImport()
            || imported.visualStyleImport.generation != 4)
            return fail("corrected same-container retry admitted stale style staging");

        dx_data missingCompanion;
        if (!reader.fileImport(path.string(), &missingCompanion, false)
            || !missingCompanion.hasSingleSuccessfulVisualStyleImport())
            return fail("fresh VisualStyle retry did not recover valid provenance");
        missingCompanion.rawVisualStyleObjects.pop_back();
        if (missingCompanion.hasSingleSuccessfulVisualStyleImport())
            return fail("DXF style range without all raw companions was admitted");

        dx_data falseDwg;
        if (!reader.fileImport(path.string(), &falseDwg, false))
            return fail("could not make DWG-origin mismatch control");
        falseDwg.sourceFormat = dx_source_format::DWG;
        falseDwg.visualStyleImport.sourceFormat = dx_source_format::DWG;
        falseDwg.dwgReadOutcome.attempted = true;
        falseDwg.dwgReadOutcome.operationSucceeded = true;
        falseDwg.dwgReadOutcome.sourceVersion = DRW::AC1027;
        if (falseDwg.hasSingleSuccessfulVisualStyleImport())
            return fail("DWG-origin VisualStyle evidence admitted DXF raw carriers");
    }
    return true;
}

bool readbackPhysicalVisualStyleOutput(const std::filesystem::path& path) {
    static const std::array<std::uint32_t, 19> expectedHandles{{
        0x9Au, 0x9Bu, 0x9Cu, 0x9Du, 0x9Eu, 0x9Fu, 0xA0u, 0xA1u,
        0xA2u, 0xA3u, 0xA4u, 0xA5u, 0xA6u, 0xA7u, 0xA8u, 0xA9u,
        0x337u, 0x338u, 0x339u}};
    dx_data readback;
    dx_iface reader;
    if (!reader.fileImport(path.string(), &readback, false)
        || !readback.hasSingleSuccessfulVisualStyleImport()
        || readback.sourceFormat != dx_source_format::DXF
        || readback.sourceVersion != DRW::AC1024
        || readback.visualStyles.size() != expectedHandles.size()
        || readback.rawVisualStyleObjects.size() != expectedHandles.size())
        return fail("physical VISUALSTYLE DXF did not reimport as 19 typed/raw records");

    const DRW_Dictionary* styleDictionary = nullptr;
    for (const DRW_Dictionary& dictionary : readback.dictionaries)
        if (dictionary.handle == 0x99u) {
            if (styleDictionary != nullptr)
                return fail("physical VISUALSTYLE owner dictionary is ambiguous");
            styleDictionary = &dictionary;
        }
    if (styleDictionary == nullptr || styleDictionary->parentHandle != 0xCu
        || styleDictionary->m_entries.size() != expectedHandles.size())
        return fail("physical ACAD_VISUALSTYLE dictionary did not reimport completely");

    std::set<std::uint32_t> typedHandles;
    for (const DRW_VisualStyle& style : readback.visualStyles) {
        if (!typedHandles.insert(style.handle).second
            || std::find(expectedHandles.begin(), expectedHandles.end(),
                         style.handle) == expectedHandles.end()
            || style.parentHandle != styleDictionary->handle
            || style.reactorHandles.size() != 1u
            || style.reactorHandles.front() != styleDictionary->handle)
            return fail("physical VISUALSTYLE typed handle or owner/reactor changed on reimport");

        const DRW_RawDxfObject* raw = nullptr;
        for (const DRW_RawDxfObject& candidate : readback.rawVisualStyleObjects) {
            if (candidate.handle != style.handle)
                continue;
            if (raw != nullptr)
                return fail("physical VISUALSTYLE raw record handle is duplicated");
            raw = &candidate;
        }
        if (raw == nullptr || raw->name != "VISUALSTYLE"
            || raw->parentHandle != styleDictionary->handle
            || raw->m_version != DRW::AC1024)
            return fail("physical VISUALSTYLE raw identity or version changed on reimport");

        const auto description = std::find_if(
            raw->groups.begin(), raw->groups.end(), [](const DRW_Variant& group) {
                return group.code() == 2
                    && group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr;
            });
        const auto companionCount = static_cast<std::size_t>(std::count_if(
            raw->groups.begin(), raw->groups.end(), [](const DRW_Variant& group) {
                return group.code() == 176;
            }));
        const auto packedColorCount = static_cast<std::size_t>(std::count_if(
            raw->groups.begin(), raw->groups.end(), [](const DRW_Variant& group) {
                return group.code() >= 421 && group.code() <= 425;
            }));
        if (description == raw->groups.end()
            || std::string_view(description->c_str()) != style.desc
            || companionCount != 28u
            || (packedColorCount != 1u && packedColorCount != 2u))
            return fail("physical VISUALSTYLE fields, companion span, or CMC payload changed on reimport");

        const auto membershipCount = static_cast<std::size_t>(std::count_if(
            styleDictionary->m_entries.begin(), styleDictionary->m_entries.end(),
            [&style](const DRW_Dictionary::Entry& entry) {
                return entry.m_handle == style.handle;
            }));
        if (membershipCount != 1u)
            return fail("physical VISUALSTYLE owner dictionary membership changed on reimport");
    }
    std::cerr << "Physical VISUALSTYLE file readback passed: 19 identities, "
                 "owner/reactor links, 28 companions per style, CMC payloads.\n";
    return true;
}

bool readbackPhysicalScaleOutput(const std::filesystem::path& sourcePath,
                                 const std::filesystem::path& outputPath) {
    class LateScaleMutation final : public dx_iface {
    public:
        bool mutateAfterObjects{false};
        std::uint32_t targetHandle{0u};
        void writeObjects() override {
            dx_iface::writeObjects();
            if (!mutateAfterObjects || cData == nullptr)
                return;
            const auto scale = std::find_if(
                cData->scales.begin(), cData->scales.end(),
                [this](const DRW_Scale& value) {
                    return value.handle == targetHandle;
                });
            if (scale != cData->scales.end())
                scale->paperUnits += 0.125;
        }
    };
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024
        || !source.hasSingleSuccessfulNamedResourceImport()
        || !source.hasNamedObjectDictionary
        || source.scales.size() != 17u)
        return fail("physical SCALE source did not import as 17 AC1024 records");

    const auto findRootedDictionary = [](const dx_data& data) {
        const DRW_Dictionary::Entry* root = nullptr;
        for (const DRW_Dictionary::Entry& entry :
             data.namedObjectDictionary.m_entries) {
            if (entry.m_name != "ACAD_SCALELIST")
                continue;
            if (root != nullptr)
                return static_cast<const DRW_Dictionary*>(nullptr);
            root = &entry;
        }
        if (root == nullptr)
            return static_cast<const DRW_Dictionary*>(nullptr);
        const DRW_Dictionary* found = nullptr;
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle != root->m_handle)
                continue;
            if (found != nullptr)
                return static_cast<const DRW_Dictionary*>(nullptr);
            found = &dictionary;
        }
        return found;
    };
    const DRW_Dictionary* sourceDictionary = findRootedDictionary(source);
    if (sourceDictionary == nullptr
        || sourceDictionary->parentHandle
            != source.namedObjectDictionary.handle
        || sourceDictionary->m_entries.size() != source.scales.size())
        return fail("physical source ACAD_SCALELIST dictionary is incomplete");

    dx_data selected;
    selected.sourceFormat = source.sourceFormat;
    selected.sourceVersion = source.sourceVersion;
    selected.importGeneration = source.importGeneration;
    selected.dwgReadOutcome = source.dwgReadOutcome;
    selected.namedObjectDictionary = source.namedObjectDictionary;
    selected.namedObjectDictionary.m_entries.erase(
        std::remove_if(selected.namedObjectDictionary.m_entries.begin(),
            selected.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name != "ACAD_SCALELIST";
            }), selected.namedObjectDictionary.m_entries.end());
    selected.hasNamedObjectDictionary = true;
    selected.dictionaries.push_back(*sourceDictionary);
    selected.scales = source.scales;
    selected.namedResourceImport = source.namedResourceImport;
    selected.namedResourceImport.scaleRange = {0u, selected.scales.size()};
    selected.namedResourceImport.dictionaryVarRange = {0u, 0u};
    selected.namedResourceImport.mLineStyleRange = {0u, 0u};
    selected.namedResourceImport.mLeaderStyleRange = {0u, 0u};
    selected.namedResourceImport.rawRange = {0u, 0u};
    selected.namedResourceTypedRetainedRecords = selected.scales.size();
    selected.namedResourceTypedRetainedBytes =
        source.namedResourceTypedRetainedBytes;
    selected.namedResourceImport.typedRetainedRecords =
        selected.namedResourceTypedRetainedRecords;
    selected.namedResourceImport.typedRetainedBytes =
        selected.namedResourceTypedRetainedBytes;
    if (!selected.hasSingleSuccessfulNamedResourceImport())
        return fail("selected physical SCALE graph lost its source import profile");

    const auto verifyOutput = [&](const std::filesystem::path& path) {
        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(path.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1024
            || output.scales.size() != source.scales.size())
            return fail("physical SCALE DXF did not reimport as 17 typed records");
        const DRW_Dictionary* outputDictionary = findRootedDictionary(output);
        if (outputDictionary == nullptr
            || outputDictionary->parentHandle
                != output.namedObjectDictionary.handle
            || outputDictionary->m_entries.size()
                != sourceDictionary->m_entries.size())
            return fail("physical DXF ACAD_SCALELIST dictionary is incomplete");
        for (std::size_t index = 0;
             index < sourceDictionary->m_entries.size(); ++index) {
            const auto& expected = sourceDictionary->m_entries[index];
            const auto& actual = outputDictionary->m_entries[index];
            const auto expectedCode =
                expected.m_dxfHandleCode
                    == DRW_Dictionary::Entry::DxfHandleCode::Unspecified
                ? (sourceDictionary->hardOwner
                    ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                    : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner)
                : expected.m_dxfHandleCode;
            if (expected.m_name != actual.m_name
                || expected.m_handle != actual.m_handle
                || expectedCode != actual.m_dxfHandleCode)
                return fail("physical ACAD_SCALELIST membership/order changed on readback");
        }

        std::set<std::uint32_t> observed;
        for (const DRW_Scale& expected : source.scales) {
            if (!observed.insert(expected.handle).second)
                return fail("physical source SCALE handles are duplicated");
            const auto actual = std::find_if(
                output.scales.begin(), output.scales.end(),
                [&expected](const DRW_Scale& candidate) {
                    return candidate.handle == expected.handle;
                });
            if (actual == output.scales.end()
                || actual->parentHandle != outputDictionary->handle
                || actual->reactorHandles.size() != 1u
                || actual->reactorHandles.front() != outputDictionary->handle
                || actual->flag != expected.flag
                || actual->name != expected.name
                || std::memcmp(&actual->paperUnits, &expected.paperUnits,
                               sizeof(double)) != 0
                || std::memcmp(&actual->drawingUnits,
                               &expected.drawingUnits, sizeof(double)) != 0
                || actual->isUnitScale != expected.isUnitScale)
                return fail("physical SCALE identity, owner/reactor, or typed fields changed on readback");

            const DRW_RawDxfObject* raw = nullptr;
            for (const DRW_RawDxfObject& candidate :
                 output.rawNamedResourceObjects) {
                if (candidate.handle != expected.handle
                    || candidate.name != "SCALE")
                    continue;
                if (raw != nullptr)
                    return fail("physical SCALE raw output handle is duplicated");
                raw = &candidate;
            }
            if (raw == nullptr || raw->parentHandle != outputDictionary->handle
                || raw->m_version != DRW::AC1024)
                return fail("physical SCALE raw output identity/owner is missing");
            const auto findGroup = [raw](int code) {
                return std::find_if(raw->groups.begin(), raw->groups.end(),
                    [code](const DRW_Variant& group) {
                        return group.code() == code;
                    });
            };
            const auto flag = findGroup(70);
            const auto name = findGroup(300);
            const auto paper = findGroup(140);
            const auto drawing = findGroup(141);
            const auto unitScale = findGroup(290);
            if (flag == raw->groups.end() || flag->type() != DRW_Variant::INTEGER
                || flag->i_val() != expected.flag
                || name == raw->groups.end() || name->type() != DRW_Variant::STRING
                || name->c_str() == nullptr
                || std::string_view(name->c_str()) != expected.name
                || paper == raw->groups.end() || paper->type() != DRW_Variant::DOUBLE
                || std::memcmp(&paper->content.d, &expected.paperUnits,
                               sizeof(double)) != 0
                || drawing == raw->groups.end()
                || drawing->type() != DRW_Variant::DOUBLE
                || std::memcmp(&drawing->content.d, &expected.drawingUnits,
                               sizeof(double)) != 0
                || unitScale == raw->groups.end()
                || unitScale->type() != DRW_Variant::INTEGER
                || unitScale->i_val() != (expected.isUnitScale ? 1 : 0))
                return fail("physical SCALE raw field carriers changed on readback");
        }
        return true;
    };

    if (!verifyOutput(outputPath))
        return false;

    const std::filesystem::path retryPath = outputPath.string() + ".retry.dxf";
    const std::string sentinel = "SCALE destination sentinel\n";
    { std::ofstream existing(retryPath, std::ios::binary | std::ios::trunc);
      existing << sentinel; }
    const DRW_Scale sourceScale = selected.scales.front();
    std::vector<std::uint32_t> scaleHandles;
    for (const DRW_Scale& scale : selected.scales)
        scaleHandles.push_back(scale.handle);
    LateScaleMutation writer;
    writer.targetHandle = sourceScale.handle;
    DxIfaceStandardDwgCaptureTestAccess::setScaleExtensionHandles(
        writer, scaleHandles);
    writer.mutateAfterObjects = true;
    const auto exportSelected = [&writer, &selected, &retryPath]() {
        return writer.fileExport(
            retryPath.string(), DRW::AC1024, false, &selected, true, false,
            dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::Compatible,
            dx_dwgReadCompletenessPolicy::Legacy);
    };
    if (exportSelected())
        return fail("late physical SCALE source mutation was accepted");
    { std::ifstream preserved(retryPath, std::ios::binary);
      const std::string bytes{std::istreambuf_iterator<char>(preserved), {}};
      if (bytes != sentinel)
          return fail("rejected physical SCALE mutation replaced the destination"); }
    const auto restored = std::find_if(
        selected.scales.begin(), selected.scales.end(),
        [&sourceScale](const DRW_Scale& value) {
            return value.handle == sourceScale.handle;
        });
    if (restored == selected.scales.end())
        return fail("physical SCALE mutation target disappeared");
    *restored = sourceScale;
    writer.mutateAfterObjects = false;
    if (!exportSelected() || !verifyOutput(retryPath))
        return fail("restored physical SCALE source could not retry and read back");

    std::cerr << "Physical SCALE file proof passed: 17 identities, rooted "
                 "ACAD_SCALELIST membership, owner/reactors, exact typed/raw "
                 "fields, rollback and retry.\n";
    return true;
}

bool physicalAc1021ScaleSelectedGraphOutput(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& directory) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1021
        || !source.hasSingleSuccessfulNamedResourceImport()
        || source.scales.size() != 17u || !source.hasNamedObjectDictionary)
        return fail("physical AC1021 SCALE source did not import as 17 witnessed records");

    const DRW_Dictionary::Entry* root = nullptr;
    for (const DRW_Dictionary::Entry& entry :
         source.namedObjectDictionary.m_entries) {
        if (entry.m_name != "ACAD_SCALELIST")
            continue;
        if (root != nullptr)
            return fail("physical AC1021 SCALE NOD root is ambiguous");
        root = &entry;
    }
    const DRW_Dictionary* sourceDictionary = nullptr;
    if (root != nullptr) {
        for (const DRW_Dictionary& dictionary : source.dictionaries) {
            if (dictionary.handle != root->m_handle)
                continue;
            if (sourceDictionary != nullptr)
                return fail("physical AC1021 ACAD_SCALELIST target is ambiguous");
            sourceDictionary = &dictionary;
        }
    }
    if (root == nullptr || sourceDictionary == nullptr
        || sourceDictionary->parentHandle != source.namedObjectDictionary.handle
        || !sourceDictionary->hasCompleteDwgEntries()
        || sourceDictionary->m_entries.size() != source.scales.size())
        return fail("physical AC1021 ACAD_SCALELIST graph is incomplete");
    for (const DRW_Scale& scale : source.scales) {
        if (scale.parentHandle != sourceDictionary->handle
            || scale.reactorHandles.size() != 1u
            || scale.reactorHandles.front() != sourceDictionary->handle
            || scale.xDictHandle != 0u || scale.flags != 0
            || scale.extensionDictionaryFlag() != 1u
            || scale.hasDataStorageBinaryData() || scale.hasDwgCommonLinkTail()
            || !scale.appData.empty() || !scale.extData.empty()
            || scale.name.empty() || !std::isfinite(scale.paperUnits)
            || !std::isfinite(scale.drawingUnits)
            || scale.paperUnits <= 0.0 || scale.drawingUnits <= 0.0)
            return fail("physical AC1021 SCALE record is outside the bounded source profile");
    }

    // Keep the authentic import receipt and selected SCALE values. The test
    // projection narrows only the named-resource ranges and NOD membership;
    // no drawing fixture or synthesized record is used.
    dx_data selected;
    selected.sourceFormat = source.sourceFormat;
    selected.sourceVersion = source.sourceVersion;
    selected.importGeneration = source.importGeneration;
    selected.dwgReadOutcome = source.dwgReadOutcome;
    selected.namedObjectDictionary = source.namedObjectDictionary;
    selected.namedObjectDictionary.m_entries.erase(
        std::remove_if(selected.namedObjectDictionary.m_entries.begin(),
            selected.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name != "ACAD_SCALELIST";
            }), selected.namedObjectDictionary.m_entries.end());
    selected.hasNamedObjectDictionary = true;
    selected.dictionaries.push_back(*sourceDictionary);
    selected.scales = source.scales;
    selected.namedResourceImport = source.namedResourceImport;
    selected.namedResourceImport.scaleRange = {0u, selected.scales.size()};
    selected.namedResourceImport.dictionaryVarRange = {0u, 0u};
    selected.namedResourceImport.mLineStyleRange = {0u, 0u};
    selected.namedResourceImport.mLeaderStyleRange = {0u, 0u};
    selected.namedResourceImport.rawRange = {0u, 0u};
    selected.namedResourceTypedRetainedRecords = selected.scales.size();
    selected.namedResourceTypedRetainedBytes =
        source.namedResourceTypedRetainedBytes;
    selected.namedResourceImport.typedRetainedRecords =
        selected.namedResourceTypedRetainedRecords;
    selected.namedResourceImport.typedRetainedBytes =
        selected.namedResourceTypedRetainedBytes;
    if (!selected.hasSingleSuccessfulNamedResourceImport())
        return fail("selected AC1021 SCALE projection lost its import profile");

    const auto verifyOutput = [&selected, &sourceDictionary](
            const std::filesystem::path& path, bool binary) {
        dx_iface reader;
        dx_data output;
        if (!reader.fileImport(path.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1021
            || output.scales.size() != selected.scales.size())
            return fail("AC1021 SCALE output did not reimport as 17 typed records");
        const DRW_Dictionary::Entry* outputRoot = nullptr;
        for (const DRW_Dictionary::Entry& entry :
             output.namedObjectDictionary.m_entries) {
            if (entry.m_name != "ACAD_SCALELIST")
                continue;
            if (outputRoot != nullptr)
                return fail("AC1021 SCALE output NOD root is ambiguous");
            outputRoot = &entry;
        }
        const DRW_Dictionary* outputDictionary = nullptr;
        if (outputRoot != nullptr)
            for (const DRW_Dictionary& dictionary : output.dictionaries) {
                if (dictionary.handle != outputRoot->m_handle)
                    continue;
                if (outputDictionary != nullptr)
                    return fail("AC1021 SCALE output dictionary is ambiguous");
                outputDictionary = &dictionary;
            }
        if (outputDictionary == nullptr
            || outputDictionary->m_entries.size()
                != sourceDictionary->m_entries.size())
            return fail("AC1021 SCALE output root dictionary is incomplete");
        for (std::size_t index = 0u;
             index < sourceDictionary->m_entries.size(); ++index) {
            const auto& expected = sourceDictionary->m_entries[index];
            const auto& actual = outputDictionary->m_entries[index];
            if (actual.m_name != expected.m_name
                || actual.m_handle != expected.m_handle)
                return fail("AC1021 ACAD_SCALELIST order or membership changed");
        }
        for (const DRW_Scale& expected : selected.scales) {
            const auto actual = std::find_if(output.scales.begin(),
                output.scales.end(), [&expected](const DRW_Scale& candidate) {
                    return candidate.handle == expected.handle;
                });
            if (actual == output.scales.end()
                || actual->parentHandle != outputDictionary->handle
                || actual->reactorHandles.size() != 1u
                || actual->reactorHandles.front() != outputDictionary->handle
                || actual->flag != expected.flag || actual->name != expected.name
                || std::memcmp(&actual->paperUnits, &expected.paperUnits,
                               sizeof(double)) != 0
                || std::memcmp(&actual->drawingUnits, &expected.drawingUnits,
                               sizeof(double)) != 0
                || actual->isUnitScale != expected.isUnitScale)
                return fail("AC1021 SCALE identity, owner/reactor, or field changed");
            const auto raw = std::find_if(
                output.rawNamedResourceObjects.begin(),
                output.rawNamedResourceObjects.end(),
                [&expected](const DRW_RawDxfObject& object) {
                    return object.name == "SCALE"
                        && object.handle == expected.handle;
                });
            if (raw == output.rawNamedResourceObjects.end()
                || raw->m_version != DRW::AC1021
                || raw->parentHandle != outputDictionary->handle)
                return fail("AC1021 SCALE raw output identity or owner is missing");
            const auto check = [&raw](int code) {
                const auto value = std::find_if(raw->groups.begin(),
                    raw->groups.end(), [code](const DRW_Variant& group) {
                        return group.code() == code;
                    });
                return value;
            };
            const auto flag = check(70);
            const auto name = check(300);
            const auto paper = check(140);
            const auto drawing = check(141);
            const auto unitScale = check(290);
            if (flag == raw->groups.end() || flag->type() != DRW_Variant::INTEGER
                || flag->i_val() != expected.flag
                || name == raw->groups.end() || name->type() != DRW_Variant::STRING
                || std::string(name->c_str()) != expected.name
                || paper == raw->groups.end() || paper->type() != DRW_Variant::DOUBLE
                || std::memcmp(&paper->content.d, &expected.paperUnits,
                               sizeof(double)) != 0
                || drawing == raw->groups.end()
                || drawing->type() != DRW_Variant::DOUBLE
                || std::memcmp(&drawing->content.d, &expected.drawingUnits,
                               sizeof(double)) != 0
                || unitScale == raw->groups.end()
                || unitScale->type() != DRW_Variant::INTEGER
                || unitScale->i_val() != (expected.isUnitScale ? 1 : 0))
                return fail("AC1021 SCALE raw scalar fields changed");
        }
        (void)binary;
        return true;
    };

    std::filesystem::create_directories(directory);
    for (const bool binary : {false, true}) {
        const auto output = directory / (binary
            ? "physical-scale-ac1021-binary.dxf"
            : "physical-scale-ac1021-ascii.dxf");
        class LateScaleMutation final : public dx_iface {
        public:
            bool mutateAfterObjects{false};
            std::uint32_t targetHandle{0u};

            void writeObjects() override {
                dx_iface::writeObjects();
                if (!mutateAfterObjects || cData == nullptr)
                    return;
                const auto scale = std::find_if(
                    cData->scales.begin(), cData->scales.end(),
                    [this](const DRW_Scale& value) {
                        return value.handle == targetHandle;
                    });
                if (scale != cData->scales.end())
                    scale->paperUnits += 0.125;
            }
        } writer;
        std::vector<std::uint32_t> scaleHandles;
        for (const DRW_Scale& scale : selected.scales)
            scaleHandles.push_back(scale.handle);
        writer.targetHandle = selected.scales.front().handle;
        DxIfaceStandardDwgCaptureTestAccess::setScaleExtensionHandles(
            writer, scaleHandles);
        const auto exportSelected = [&]() {
            return writer.fileExport(output.string(), DRW::AC1021, binary,
                &selected, true, false,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::Legacy);
        };
        if (!exportSelected() || !verifyOutput(output, binary))
            return fail("selected physical AC1021 SCALE graph output/readback failed: "
                + writer.extensionGraphFailureDetail());
        const std::string sentinel = "preserve rejected AC1021 SCALE graph\n";
        { std::ofstream existing(output, std::ios::binary | std::ios::trunc);
          existing << sentinel; }
        const DRW_Scale saved = selected.scales.front();
        writer.mutateAfterObjects = true;
        if (exportSelected())
            return fail("late-mutated AC1021 SCALE source snapshot was emitted");
        std::ifstream sentinelInput(output, std::ios::binary);
        const std::string retained{
            std::istreambuf_iterator<char>(sentinelInput),
            std::istreambuf_iterator<char>()};
        if (retained != sentinel)
            return fail("rejected AC1021 SCALE graph replaced the destination");
        selected.scales.front() = saved;
        writer.mutateAfterObjects = false;
        if (!exportSelected() || !verifyOutput(output, binary))
            return fail("corrected AC1021 SCALE graph same-writer retry failed");
    }
    std::cout << "physicalAc1021ScaleSelectedGraphOutput PASS"
              << " encodings=ASCII,Binary scales=17 rooted=ACAD_SCALELIST"
              << " fields=flag,name,paper,drawing,unitScale"
              << " rollback=pass sameWriterRetry=pass\n";
    return true;
}

bool generatedAc1024MixedDictionaryVarGraph(
        const std::filesystem::path& directory) {
    dx_data data;
    data.sourceFormat = dx_source_format::DWG;
    data.sourceVersion = DRW::AC1024;
    data.importGeneration = 1u;
    data.dwgReadOutcome.attempted = true;
    data.dwgReadOutcome.operationSucceeded = true;
    data.dwgReadOutcome.sourceVersion = DRW::AC1024;
    data.namedObjectDictionary.reset();
    data.namedObjectDictionary.handle = 0xA00u;
    data.namedObjectDictionary.m_entries.push_back({"AcDbVariableDictionary", 0xA10u});
    data.namedObjectDictionary.m_entries.push_back({"EZDXF_META", 0xA20u});
    data.hasNamedObjectDictionary = true;
    DRW_Dictionary system;
    system.reset(); system.handle = 0xA10u; system.parentHandle = 0xA00u;
    system.cloning = 1; system.m_entries.push_back({"SYSTEM", 0xA11u});
    DRW_Dictionary custom;
    custom.reset(); custom.handle = 0xA20u; custom.parentHandle = 0xA00u;
    custom.cloning = 1; custom.hardOwner = 1;
    custom.m_entries.push_back({"CREATED_BY_EZDXF", 0xA21u});
    custom.m_entries.push_back({"WRITTEN_BY_EZDXF", 0xA22u});
    data.dictionaries.push_back(system);
    data.dictionaries.push_back(custom);
    dx_iface capture;
    capture.cData = &data;
    for (const auto& item : std::array<std::pair<std::uint32_t, std::uint32_t>, 3>{{
            {0xA11u, 0xA10u}, {0xA21u, 0xA20u}, {0xA22u, 0xA20u}}}) {
        DRW_DictionaryVar variable;
        variable.handle = item.first; variable.parentHandle = item.second;
        variable.m_schema = 0; variable.m_value = "generated value";
        const bool isSystem = item.second == system.handle;
        variable.setDwgCommonObjectState(isSystem ? 1 : 0, 1u, false);
        variable.setDwgCommonLinkTailValidated(true);
        if (isSystem) variable.reactorHandles.push_back(system.handle);
        capture.addDictionaryVar(variable);
    }
    auto& receipt = data.namedResourceImport;
    receipt.generation = 1u;
    receipt.sourceFormat = dx_source_format::DWG;
    receipt.sourceVersion = DRW::AC1024;
    receipt.dictionaryVarRange = {0u, data.dictionaryVars.size()};
    receipt.typedRetainedRecords = data.namedResourceTypedRetainedRecords;
    receipt.typedRetainedBytes = data.namedResourceTypedRetainedBytes;
    receipt.successful = true;
    if (!data.hasSingleSuccessfulNamedResourceImport())
        return fail("generated mixed DICTIONARYVAR import receipt invalid");
    std::filesystem::create_directories(directory);
    for (const bool binary : {false, true}) {
        const auto output = directory / (binary ? "generated-mixed-binary.dxf"
                                                : "generated-mixed-ascii.dxf");
        dx_iface writer;
        DxIfaceStandardDwgCaptureTestAccess::setDictionaryVarExtensionHandles(
            writer, {0xA11u, 0xA21u, 0xA22u});
        const auto run = [&]() {
            return writer.fileExport(output.string(), DRW::AC1024, binary, &data,
                false, false, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible, dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::Legacy);
        };
        if (!run()) return fail("generated mixed DICTIONARYVAR output refused: "
                                + writer.extensionGraphFailureDetail());
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(output.string(), &readback, false)
            || readback.dictionaryVars.size() != 3u)
            return fail("generated mixed DICTIONARYVAR readback failed");
        const std::string sentinel = "preserve generated mixed destination\n";
        auto verifyFailure = [&]() {
            { std::ofstream out(output, std::ios::binary | std::ios::trunc); out << sentinel; }
            if (run()) return false;
            std::ifstream in(output, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(in), {}) == sentinel;
        };
        data.dictionaries.back().m_entries.front().m_name = "WRONG_KEY";
        if (!verifyFailure()) return fail("wrong custom key did not refuse atomically");
        data.dictionaries.back().m_entries.front().m_name = "CREATED_BY_EZDXF";
        auto variable = std::find_if(data.dictionaryVars.begin(), data.dictionaryVars.end(),
            [](const auto& value) { return value.handle == 0xA21u; });
        if (variable == data.dictionaryVars.end()) return fail("generated custom variable missing");
        variable->parentHandle = system.handle;
        if (!verifyFailure()) return fail("wrong custom owner did not refuse atomically");
        variable->parentHandle = custom.handle;
        variable->reactorHandles.push_back(custom.handle);
        if (!verifyFailure()) return fail("unexpected custom reactor did not refuse atomically");
        variable->reactorHandles.clear();
        data.namedObjectDictionary.m_entries.push_back({"ALIAS", custom.handle});
        if (!verifyFailure()) return fail("aliased custom owner did not refuse atomically");
        data.namedObjectDictionary.m_entries.pop_back();
        if (!run()) return fail("restored generated mixed graph did not retry");
    }
    return true;
}

bool physicalAc1024MixedDictionaryVarGraphOutput(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& directory) {
    dx_data source;
    dx_iface sourceReader;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024
        || !source.hasSingleSuccessfulNamedResourceImport()
        || !source.hasNamedObjectDictionary || source.dictionaryVars.size() != 8u)
        return fail("AC1024 mixed DICTIONARYVAR source profile is incomplete");
    const auto ownerFor = [](const dx_data& data, const std::string& key)
            -> const DRW_Dictionary* {
        const DRW_Dictionary::Entry* root = nullptr;
        for (const auto& entry : data.namedObjectDictionary.m_entries)
            if (entry.m_name == key) {
                if (root != nullptr) return nullptr;
                root = &entry;
            }
        if (root == nullptr) return nullptr;
        const DRW_Dictionary* owner = nullptr;
        for (const auto& dictionary : data.dictionaries)
            if (dictionary.handle == root->m_handle) {
                if (owner != nullptr) return nullptr;
                owner = &dictionary;
            }
        return owner;
    };
    const auto* system = ownerFor(source, "AcDbVariableDictionary");
    const auto* custom = ownerFor(source, "EZDXF_META");
    if (system == nullptr || custom == nullptr || system->m_entries.size() != 6u
        || custom->m_entries.size() != 2u)
        return fail("AC1024 mixed variable owner dictionaries are incomplete");
    dx_data selected;
    selected.sourceFormat = source.sourceFormat;
    selected.sourceVersion = source.sourceVersion;
    selected.importGeneration = source.importGeneration;
    selected.dwgReadOutcome = source.dwgReadOutcome;
    selected.namedObjectDictionary = source.namedObjectDictionary;
    selected.namedObjectDictionary.m_entries.erase(
        std::remove_if(selected.namedObjectDictionary.m_entries.begin(),
            selected.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name != "AcDbVariableDictionary"
                    && entry.m_name != "EZDXF_META";
            }), selected.namedObjectDictionary.m_entries.end());
    selected.hasNamedObjectDictionary = true;
    selected.dictionaries.push_back(*system);
    selected.dictionaries.push_back(*custom);
    selected.dictionaryVars = source.dictionaryVars;
    selected.namedResourceImport = source.namedResourceImport;
    selected.namedResourceImport.dictionaryVarRange = {0u, selected.dictionaryVars.size()};
    selected.namedResourceImport.scaleRange = {0u, 0u};
    selected.namedResourceImport.mLineStyleRange = {0u, 0u};
    selected.namedResourceImport.mLeaderStyleRange = {0u, 0u};
    selected.namedResourceImport.rawRange = {0u, 0u};
    selected.namedResourceTypedRetainedRecords = selected.dictionaryVars.size();
    selected.namedResourceTypedRetainedBytes = source.namedResourceTypedRetainedBytes;
    selected.namedResourceImport.typedRetainedRecords = selected.namedResourceTypedRetainedRecords;
    selected.namedResourceImport.typedRetainedBytes = selected.namedResourceTypedRetainedBytes;
    if (!selected.hasSingleSuccessfulNamedResourceImport())
        return fail("AC1024 mixed variable source receipt is incomplete");
    const auto verify = [&selected, &ownerFor](const std::filesystem::path& path) {
        dx_data output;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &output, false)
            || output.dictionaryVars.size() != selected.dictionaryVars.size())
            return false;
        for (const std::string key : {"AcDbVariableDictionary", "EZDXF_META"}) {
            const auto* expectedOwner = ownerFor(selected, key);
            const auto* actualOwner = ownerFor(output, key);
            if (expectedOwner == nullptr || actualOwner == nullptr
                || expectedOwner->m_entries.size() != actualOwner->m_entries.size()
                || actualOwner->parentHandle != output.namedObjectDictionary.handle
                || expectedOwner->hardOwner != actualOwner->hardOwner)
                return false;
            for (const auto& edge : expectedOwner->m_entries) {
                const auto actualEdge = std::find_if(actualOwner->m_entries.begin(),
                    actualOwner->m_entries.end(), [&edge](const auto& candidate) {
                        return candidate.m_name == edge.m_name;
                    });
                const auto expected = std::find_if(selected.dictionaryVars.begin(),
                    selected.dictionaryVars.end(), [&edge](const auto& variable) {
                        return variable.handle == edge.m_handle;
                    });
                if (actualEdge == actualOwner->m_entries.end()
                    || expected == selected.dictionaryVars.end()) return false;
                const auto actual = std::find_if(output.dictionaryVars.begin(),
                    output.dictionaryVars.end(), [&actualEdge](const auto& variable) {
                        return variable.handle == actualEdge->m_handle;
                    });
                if (actual == output.dictionaryVars.end()
                    || actual->parentHandle != actualOwner->handle
                    || actual->m_schema != expected->m_schema
                    || actual->m_value != expected->m_value
                    || actual->reactorHandles.size() != expected->reactorHandles.size()
                    || (!actual->reactorHandles.empty()
                        && actual->reactorHandles.front() != actualOwner->handle))
                    return false;
            }
        }
        return true;
    };
    std::filesystem::create_directories(directory);
    for (const bool binary : {false, true}) {
        const auto output = directory / (binary ? "mixed-binary.dxf" : "mixed-ascii.dxf");
        class LateMutation final : public dx_iface {
        public:
            bool mutate = false;
            std::uint32_t handle = 0u;
            void writeObjects() override {
                dx_iface::writeObjects();
                if (mutate && cData != nullptr)
                    for (auto& value : cData->dictionaryVars)
                        if (value.handle == handle) value.m_value += "-mutated";
            }
        } writer;
        std::vector<std::uint32_t> handles;
        for (const auto& value : selected.dictionaryVars) {
            handles.push_back(value.handle);
            if (value.parentHandle == custom->handle) writer.handle = value.handle;
        }
        DxIfaceStandardDwgCaptureTestAccess::setDictionaryVarExtensionHandles(writer, handles);
        const auto exportSelected = [&]() {
            return writer.fileExport(output.string(), DRW::AC1024, binary, &selected,
                true, false, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible, dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::Legacy);
        };
        if (!exportSelected() || !verify(output))
            return fail("AC1024 mixed variable graph export/readback failed: "
                + writer.extensionGraphFailureDetail());
        const std::string sentinel = "preserve mixed variable destination\n";
        { std::ofstream out(output, std::ios::binary | std::ios::trunc); out << sentinel; }
        auto variable = std::find_if(selected.dictionaryVars.begin(), selected.dictionaryVars.end(),
            [&writer](const auto& value) { return value.handle == writer.handle; });
        if (variable == selected.dictionaryVars.end()) return fail("custom mutation target missing");
        const UTF8STRING original = variable->m_value;
        writer.mutate = true;
        if (exportSelected()) return fail("late-mutated custom variable was emitted");
        std::ifstream in(output, std::ios::binary);
        if (std::string(std::istreambuf_iterator<char>(in), {}) != sentinel)
            return fail("rejected custom variable replaced destination");
        variable->m_value = original;
        writer.mutate = false;
        if (!exportSelected() || !verify(output))
            return fail("restored custom variable same-writer retry failed");
    }
    std::cout << "physicalAc1024MixedDictionaryVarGraphOutput PASS ASCII,Binary rollback,retry\n";
    return true;
}

bool physicalAc1021DictionaryVarBinding(const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data original;
    if (!reader.fileImport(sourcePath.string(), &original, false)
        || !DxIfaceStandardDwgCaptureTestAccess::ac1021DictionaryVarBindingControls(
            reader, original))
        return fail("AC1021 DICTIONARYVAR original-import binding controls failed");
    dx_data retry;
    if (!reader.fileImport(sourcePath.string(), &retry, false)
        || !DxIfaceStandardDwgCaptureTestAccess::ac1021DictionaryVarBinding(reader, retry)
        || DxIfaceStandardDwgCaptureTestAccess::ac1021DictionaryVarBinding(reader, original))
        return fail("AC1021 DICTIONARYVAR fresh-import retry or stale-owner refusal failed");
    dx_data next;
    dx_iface writer;
    if (!reader.fileImport(sourcePath.string(), &next, false)
        || !DxIfaceStandardDwgCaptureTestAccess::ac1021DictionaryVarBinding(writer, retry)
        || !DxIfaceStandardDwgCaptureTestAccess::ac1021DictionaryVarBinding(writer, next))
        return fail("AC1021 DICTIONARYVAR source receipt did not survive a different import or writer");
    dx_data surviving;
    {
        dx_iface temporaryReader;
        if (!temporaryReader.fileImport(sourcePath.string(), &surviving, false))
            return fail("AC1021 DICTIONARYVAR short-lived reader import failed");
    }
    if (!DxIfaceStandardDwgCaptureTestAccess::ac1021DictionaryVarBinding(writer, surviving))
        return fail("AC1021 DICTIONARYVAR source receipt did not survive its reader");
    if (reader.fileImport("/dev/null/libdxfrw-dictionaryvar-missing.dwg", &retry, false)
        || DxIfaceStandardDwgCaptureTestAccess::ac1021DictionaryVarBinding(writer, retry)
        || !DxIfaceStandardDwgCaptureTestAccess::ac1021DictionaryVarBinding(writer, surviving))
        return fail("AC1021 DICTIONARYVAR failed reimport left stale evidence or damaged another source");
    std::cout << "AC1021 DICTIONARYVAR same-import source binding controls PASS\n";
    return true;
}

bool physicalAc1021DictionaryVarSelectedGraphOutput(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& directory) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1021
        || !source.hasSingleSuccessfulNamedResourceImport()
        || source.dictionaryVars.empty()
        || !source.hasNamedObjectDictionary)
        return fail("physical AC1021 DICTIONARYVAR source did not import a witnessed variable graph");

    const DRW_Dictionary::Entry* root = nullptr;
    for (const DRW_Dictionary::Entry& entry :
         source.namedObjectDictionary.m_entries) {
        if (entry.m_name != "AcDbVariableDictionary")
            continue;
        if (root != nullptr)
            return fail("physical AC1021 DICTIONARYVAR NOD root is ambiguous");
        root = &entry;
    }
    const DRW_Dictionary* sourceDictionary = nullptr;
    if (root != nullptr)
        for (const DRW_Dictionary& dictionary : source.dictionaries) {
            if (dictionary.handle != root->m_handle)
                continue;
            if (sourceDictionary != nullptr)
                return fail("physical AC1021 DICTIONARYVAR owner is ambiguous");
            sourceDictionary = &dictionary;
        }
    if (root == nullptr || sourceDictionary == nullptr
        || sourceDictionary->parentHandle
            != source.namedObjectDictionary.handle
        || sourceDictionary->flags != 0
        || !sourceDictionary->hasCompleteDwgEntries()
        || sourceDictionary->m_entries.size() != source.dictionaryVars.size())
        return fail("physical AC1021 AcDbVariableDictionary graph is incomplete");

    for (const DRW_DictionaryVar& value : source.dictionaryVars) {
        if (value.parentHandle != sourceDictionary->handle
            || value.reactorHandles.size() != 1u
            || value.reactorHandles.front() != sourceDictionary->handle
            || !value.hasDwgCommonLinkTail()
            || value.xDictHandle != 0u
            || value.hasDataStorageBinaryData()
            || value.m_schema < 0 || value.m_schema > 255
            || value.m_value.empty() || !value.appData.empty()
            || !value.extData.empty())
            return fail("physical AC1021 DICTIONARYVAR is outside the bounded source profile");
        const auto entry = std::find_if(sourceDictionary->m_entries.begin(),
            sourceDictionary->m_entries.end(), [&value](
                const DRW_Dictionary::Entry& candidate) {
                return candidate.m_handle == value.handle;
            });
        if (entry == sourceDictionary->m_entries.end()
            || entry->m_name.empty())
            return fail("physical AC1021 DICTIONARYVAR owner key is missing");
    }

    // Retain the authentic import receipt and source values while narrowing
    // the selected graph to this rooted variable dictionary.
    dx_data selected;
    selected.sourceFormat = source.sourceFormat;
    selected.sourceVersion = source.sourceVersion;
    selected.importGeneration = source.importGeneration;
    selected.dwgReadOutcome = source.dwgReadOutcome;
    selected.namedObjectDictionary = source.namedObjectDictionary;
    selected.namedObjectDictionary.m_entries.erase(
        std::remove_if(selected.namedObjectDictionary.m_entries.begin(),
            selected.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name != "AcDbVariableDictionary";
            }), selected.namedObjectDictionary.m_entries.end());
    selected.hasNamedObjectDictionary = true;
    selected.dictionaries.push_back(*sourceDictionary);
    selected.dictionaryVars = source.dictionaryVars;
    selected.namedResourceImport = source.namedResourceImport;
    selected.namedResourceImport.dictionaryVarRange =
        {0u, selected.dictionaryVars.size()};
    selected.namedResourceImport.scaleRange = {0u, 0u};
    selected.namedResourceImport.mLineStyleRange = {0u, 0u};
    selected.namedResourceImport.mLeaderStyleRange = {0u, 0u};
    selected.namedResourceImport.rawRange = {0u, 0u};
    selected.namedResourceTypedRetainedRecords =
        selected.dictionaryVars.size();
    selected.namedResourceTypedRetainedBytes =
        source.namedResourceTypedRetainedBytes;
    selected.namedResourceImport.typedRetainedRecords =
        selected.namedResourceTypedRetainedRecords;
    selected.namedResourceImport.typedRetainedBytes =
        selected.namedResourceTypedRetainedBytes;
    if (!selected.hasSingleSuccessfulNamedResourceImport())
        return fail("selected AC1021 DICTIONARYVAR projection lost its import profile");

    const auto verifyOutput = [&selected, &sourceDictionary](
            const std::filesystem::path& path) {
        dx_iface reader;
        dx_data output;
        if (!reader.fileImport(path.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1021
            || output.dictionaryVars.size() != selected.dictionaryVars.size())
            return fail("AC1021 DICTIONARYVAR output did not reimport the selected typed records");
        const DRW_Dictionary::Entry* outputRoot = nullptr;
        for (const DRW_Dictionary::Entry& entry :
             output.namedObjectDictionary.m_entries) {
            if (entry.m_name != "AcDbVariableDictionary")
                continue;
            if (outputRoot != nullptr)
                return fail("AC1021 DICTIONARYVAR output NOD root is ambiguous");
            outputRoot = &entry;
        }
        const DRW_Dictionary* outputDictionary = nullptr;
        if (outputRoot != nullptr)
            for (const DRW_Dictionary& dictionary : output.dictionaries) {
                if (dictionary.handle != outputRoot->m_handle)
                    continue;
                if (outputDictionary != nullptr)
                    return fail("AC1021 DICTIONARYVAR output owner is ambiguous");
                outputDictionary = &dictionary;
            }
        if (outputDictionary == nullptr
            || outputDictionary->m_entries.size()
                != sourceDictionary->m_entries.size())
            return fail("AC1021 DICTIONARYVAR owner dictionary is incomplete");
        for (std::size_t index = 0u;
             index < sourceDictionary->m_entries.size(); ++index) {
            const auto& expected = sourceDictionary->m_entries[index];
            const auto& actual = outputDictionary->m_entries[index];
            if (actual.m_name != expected.m_name
                || actual.m_handle != expected.m_handle)
                return fail("AC1021 DICTIONARYVAR owner order or membership changed");
        }
        for (const DRW_DictionaryVar& expected : selected.dictionaryVars) {
            const auto actual = std::find_if(output.dictionaryVars.begin(),
                output.dictionaryVars.end(), [&expected](
                    const DRW_DictionaryVar& candidate) {
                    return candidate.handle == expected.handle;
                });
            if (actual == output.dictionaryVars.end()
                || actual->parentHandle != outputDictionary->handle
                || actual->reactorHandles.size() != 1u
                || actual->reactorHandles.front() != outputDictionary->handle
                || actual->m_schema != expected.m_schema
                || actual->m_value != expected.m_value)
                return fail("AC1021 DICTIONARYVAR identity, owner/reactor, schema or value changed");
            const auto raw = std::find_if(
                output.rawNamedResourceObjects.begin(),
                output.rawNamedResourceObjects.end(),
                [&expected](const DRW_RawDxfObject& object) {
                    return object.name == "DICTIONARYVAR"
                        && object.handle == expected.handle;
                });
            if (raw == output.rawNamedResourceObjects.end()
                || raw->m_version != DRW::AC1021
                || raw->parentHandle != outputDictionary->handle)
                return fail("AC1021 DICTIONARYVAR raw identity or owner is missing");
            const auto schema = std::find_if(raw->groups.begin(),
                raw->groups.end(), [](const DRW_Variant& group) {
                    return group.code() == 280;
                });
            const auto value = std::find_if(raw->groups.begin(),
                raw->groups.end(), [](const DRW_Variant& group) {
                    return group.code() == 1;
                });
            if (schema == raw->groups.end()
                || schema->type() != DRW_Variant::INTEGER
                || schema->i_val() != expected.m_schema
                || value == raw->groups.end()
                || value->type() != DRW_Variant::STRING
                || std::string(value->c_str()) != expected.m_value)
                return fail("AC1021 DICTIONARYVAR raw schema or value changed");
        }
        return true;
    };

    std::filesystem::create_directories(directory);
    for (const bool binary : {false, true}) {
        const auto output = directory / (binary
            ? "physical-dictionaryvar-ac1021-binary.dxf"
            : "physical-dictionaryvar-ac1021-ascii.dxf");
        class LateDictionaryVarMutation final : public dx_iface {
        public:
            bool mutateAfterObjects{false};
            std::uint32_t targetHandle{0u};
            UTF8STRING originalValue;

            void writeObjects() override {
                dx_iface::writeObjects();
                if (!mutateAfterObjects || cData == nullptr)
                    return;
                const auto variable = std::find_if(
                    cData->dictionaryVars.begin(), cData->dictionaryVars.end(),
                    [this](const DRW_DictionaryVar& value) {
                        return value.handle == targetHandle;
                    });
                if (variable != cData->dictionaryVars.end())
                    variable->m_value = originalValue + "-mutated";
            }
        } writer;
        std::vector<std::uint32_t> handles;
        for (const DRW_DictionaryVar& value : selected.dictionaryVars)
            handles.push_back(value.handle);
        writer.targetHandle = selected.dictionaryVars.front().handle;
        writer.originalValue = selected.dictionaryVars.front().m_value;
        DxIfaceStandardDwgCaptureTestAccess::setDictionaryVarExtensionHandles(
            writer, handles);
        const auto exportSelected = [&]() {
            return writer.fileExport(output.string(), DRW::AC1021, binary,
                &selected, true, false,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::Legacy);
        };
        if (!exportSelected() || !verifyOutput(output))
            return fail("selected physical AC1021 DICTIONARYVAR graph output/readback failed: "
                + writer.extensionGraphFailureDetail());
        const std::string sentinel =
            "preserve rejected AC1021 DICTIONARYVAR graph\n";
        { std::ofstream existing(output, std::ios::binary | std::ios::trunc);
          existing << sentinel; }
        writer.mutateAfterObjects = true;
        if (exportSelected())
            return fail("late-mutated AC1021 DICTIONARYVAR source was emitted");
        std::ifstream sentinelInput(output, std::ios::binary);
        const std::string retained{
            std::istreambuf_iterator<char>(sentinelInput),
            std::istreambuf_iterator<char>()};
        if (retained != sentinel)
            return fail("rejected AC1021 DICTIONARYVAR graph replaced the destination");
        const auto restored = std::find_if(selected.dictionaryVars.begin(),
            selected.dictionaryVars.end(), [&writer](
                const DRW_DictionaryVar& value) {
                return value.handle == writer.targetHandle;
            });
        if (restored == selected.dictionaryVars.end())
            return fail("AC1021 DICTIONARYVAR mutation target disappeared");
        restored->m_value = writer.originalValue;
        writer.mutateAfterObjects = false;
        if (!exportSelected() || !verifyOutput(output))
            return fail("restored AC1021 DICTIONARYVAR graph could not retry on the same writer");
    }
    std::cout << "physicalAc1021DictionaryVarSelectedGraphOutput PASS"
              << " encodings=ASCII,Binary variables="
              << selected.dictionaryVars.size()
              << " rooted=AcDbVariableDictionary"
              << " fields=schema,value rollback=pass sameWriterRetry=pass"
              << " qualifiedSourceFrames="
              << DxIfaceStandardDwgCaptureTestAccess::
                     opaqueOutputQualificationCount(selected)
              << '\n';
    return true;
}

bool physicalXRecordOutputReadback(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024
        || source.xRecords.size() != 8u)
        return fail("physical XRECORD source is not the eight-record AC1024 profile");

    using XRecordsByHandle = std::map<std::uint32_t, const DRW_XRecord*>;
    using DictionariesByHandle =
        std::map<std::uint32_t, const DRW_Dictionary*>;
    const auto indexXRecords = [](const dx_data& data,
                                 XRecordsByHandle& indexed) {
        for (const DRW_XRecord& record : data.xRecords)
            if (record.handle == 0u || record.handle == DRW::NoHandle
                || !indexed.emplace(record.handle, &record).second)
                return false;
        return true;
    };
    const auto indexDictionaries = [](const dx_data& data,
                                      DictionariesByHandle& indexed) {
        if (data.hasNamedObjectDictionary
            && (data.namedObjectDictionary.handle == 0u
                || data.namedObjectDictionary.handle == DRW::NoHandle
                || !indexed.emplace(data.namedObjectDictionary.handle,
                    &data.namedObjectDictionary).second))
            return false;
        for (const DRW_Dictionary& dictionary : data.dictionaries)
            if (dictionary.handle == 0u || dictionary.handle == DRW::NoHandle
                || !indexed.emplace(dictionary.handle, &dictionary).second)
                return false;
        return true;
    };
    XRecordsByHandle sourceByHandle;
    DictionariesByHandle sourceDictionaries;
    if (!indexXRecords(source, sourceByHandle)
        || !indexDictionaries(source, sourceDictionaries))
        return fail("physical XRECORD or dictionary handles are ambiguous");

    const auto isTranslatedHandleCode = [](int code) {
        return (code >= 330 && code <= 369)
            || (code >= 390 && code <= 399)
            || (code >= 480 && code <= 481) || code == 1005;
    };
    struct XRecordOwner {
        const DRW_XRecord* record{nullptr};
        const DRW_Dictionary* dictionary{nullptr};
        std::string key;
    };
    std::map<std::uint32_t, XRecordOwner> sourceOwners;
    for (const DRW_XRecord& record : source.xRecords) {
        const auto owner = sourceDictionaries.find(
            static_cast<std::uint32_t>(record.parentHandle));
        if (record.parentHandle == 0u
            || owner == sourceDictionaries.end()
            || !owner->second->hasCompleteDwgEntries()
            || record.m_rawDataValid || record.hasDwgRawDataSourceRecord()
            || !record.hasDwgCommonLinkTail()
            || std::any_of(record.m_handleValues.begin(),
                record.m_handleValues.end(), [](const auto& value) {
                    return value.first == 0;
                }))
            return fail("physical XRECORD has an opaque body, incomplete common tail, or missing owner: handle="
                + std::to_string(record.handle) + " parent="
                + std::to_string(record.parentHandle) + " owner="
                + std::to_string(owner != sourceDictionaries.end())
                + " raw=" + std::to_string(record.m_rawDataValid)
                + " raw-source="
                + std::to_string(record.hasDwgRawDataSourceRecord())
                + " common-tail="
                + std::to_string(record.hasDwgCommonLinkTail())
                + " unclassified-handles="
                + std::to_string(std::count_if(record.m_handleValues.begin(),
                    record.m_handleValues.end(), [](const auto& value) {
                        return value.first == 0;
                    })));

        const DRW_Dictionary::Entry* ownerEntry = nullptr;
        std::size_t allOwnerReferences = 0u;
        for (const DRW_Dictionary::Entry& entry : owner->second->m_entries) {
            if (entry.m_handle != record.handle)
                continue;
            if (ownerEntry != nullptr)
                return fail("physical XRECORD has duplicate keys in its owner dictionary");
            ownerEntry = &entry;
        }
        for (const auto& dictionary : sourceDictionaries)
            allOwnerReferences += static_cast<std::size_t>(std::count_if(
                dictionary.second->m_entries.begin(),
                dictionary.second->m_entries.end(), [&record](
                    const DRW_Dictionary::Entry& entry) {
                    return entry.m_handle == record.handle;
                }));
        if (ownerEntry == nullptr || ownerEntry->m_name.empty()
            || allOwnerReferences != 1u
            || !sourceOwners.emplace(record.handle, XRecordOwner{
                &record, owner->second, ownerEntry->m_name}).second)
            return fail("physical XRECORD is not bound to one unique owner/key role");
    }
    if (sourceOwners.size() != 8u)
        return fail("physical XRECORD owner census differs from eight records");

    const auto sameVariant = [&isTranslatedHandleCode](
            const DRW_Variant& expected, const DRW_Variant& actual,
            const std::function<bool(std::uint32_t, std::uint32_t&)>& mapHandle) {
        if (expected.code() != actual.code())
            return false;
        const int code = expected.code();
        const auto readHandle = [](const DRW_Variant& value,
                                   std::uint64_t& handle) {
            switch (value.type()) {
            case DRW_Variant::STRING: {
                if (value.c_str() == nullptr || *value.c_str() == '\0')
                    return false;
                const char* first = value.c_str();
                const char* last = first + std::char_traits<char>::length(first);
                const auto parsed = std::from_chars(first, last, handle, 16);
                return parsed.ec == std::errc{} && parsed.ptr == last;
            }
            case DRW_Variant::INTEGER:
                if (value.i_val() < 0)
                    return false;
                handle = static_cast<std::uint64_t>(value.i_val());
                return true;
            case DRW_Variant::INTEGER64:
                if (value.i64_val() < 0)
                    return false;
                handle = static_cast<std::uint64_t>(value.i64_val());
                return true;
            default:
                return false;
            }
        };
        if (isTranslatedHandleCode(code)) {
            std::uint64_t sourceReference = 0u;
            std::uint64_t actualReference = 0u;
            std::uint32_t expectedReference = 0u;
            return readHandle(expected, sourceReference)
                && sourceReference <= (std::numeric_limits<std::uint32_t>::max)()
                && mapHandle(static_cast<std::uint32_t>(sourceReference),
                             expectedReference)
                && readHandle(actual, actualReference)
                && actualReference == expectedReference;
        }
        if (expected.type() != actual.type())
            return false;
        switch (expected.type()) {
        case DRW_Variant::STRING:
            return expected.c_str() != nullptr && actual.c_str() != nullptr
                && std::string(expected.c_str()) == actual.c_str();
        case DRW_Variant::INTEGER:
            return expected.i_val() == actual.i_val();
        case DRW_Variant::INTEGER64:
            return expected.i64_val() == actual.i64_val();
        case DRW_Variant::DOUBLE:
            return expected.d_val() == actual.d_val();
        case DRW_Variant::COORD: {
            const DRW_Coord* left = expected.coord();
            const DRW_Coord* right = actual.coord();
            return left != nullptr && right != nullptr
                && left->x == right->x && left->y == right->y
                && left->z == right->z;
        }
        case DRW_Variant::BINARY:
            return expected.binary() != nullptr && actual.binary() != nullptr
                && *expected.binary() == *actual.binary();
        case DRW_Variant::INVALID:
            return false;
        }
        return false;
    };

    const auto outputEncoding = [&](bool binary) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-physical-xrecords-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel = "physical XRECORD destination sentinel\n";
        const auto destinationEquals = [&outputPath](
                const std::string& expected) {
            std::ifstream input(outputPath, std::ios::binary);
            if (!input)
                return false;
            return std::string{std::istreambuf_iterator<char>(input), {}}
                == expected;
        };
        {
            std::ofstream existing(outputPath,
                                   std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not seed physical XRECORD destination sentinel");
        }
        class LateXRecordMutation final : public dx_iface {
        public:
            bool mutateAfterObjects{false};
            std::uint32_t targetHandle{0u};
            std::map<std::uint32_t, std::uint32_t> objectBindings;
            std::map<std::uint32_t, std::uint32_t> tableBindings;
            std::map<std::uint32_t, std::uint32_t> entityBindings;
            std::set<std::uint32_t> ambiguousHandles;

            void writeObjects() override {
                dx_iface::writeObjects();
                if (dxfW != nullptr) {
                    const DRW_WritingContext* context =
                        dxfW->getWritingContext();
                    if (context != nullptr) {
                        objectBindings =
                            context->sourceHandleToWrittenObjectMap;
                        tableBindings =
                            context->sourceHandleToWrittenTableMap;
                        entityBindings = context->sourceHandleToMintedMap;
                        ambiguousHandles = context->ambiguousSourceHandles;
                    }
                }
                if (!mutateAfterObjects || cData == nullptr)
                    return;
                for (DRW_XRecord& record : cData->xRecords) {
                    if (record.handle != targetHandle)
                        continue;
                    record.m_cloning = record.m_cloning == 0 ? 1 : 0;
                    return;
                }
            }
        } writer;
        const DRW_XRecord& first = *sourceOwners.begin()->second.record;
        const int originalCloning = first.m_cloning;
        writer.targetHandle = first.handle;
        writer.mutateAfterObjects = true;
        const auto exportPartial = [&]() {
            return writer.fileExport(
                outputPath.string(), DRW::AC1024, binary, &source,
                false, true, dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        if (exportPartial() || !destinationEquals(sentinel))
            return fail("late XRECORD mutation did not refuse atomically");
        auto mutableRecord = std::find_if(
            source.xRecords.begin(), source.xRecords.end(),
            [&first](const DRW_XRecord& record) {
                return record.handle == first.handle;
            });
        if (mutableRecord == source.xRecords.end())
            return fail("physical XRECORD mutation target disappeared");
        mutableRecord->m_cloning = originalCloning;
        writer.mutateAfterObjects = false;
        if (!exportPartial())
            return fail("corrected physical XRECORD set could not retry on the same adapter");

        const auto mapHandle = [&writer](std::uint32_t sourceHandle,
                                         std::uint32_t& outputHandle) {
            outputHandle = 0u;
            if (sourceHandle == 0u) {
                outputHandle = 0u;
                return true;
            }
            if (sourceHandle == DRW::NoHandle
                || writer.ambiguousHandles.count(sourceHandle) != 0u)
                return false;
            bool mapped = false;
            const auto merge = [&outputHandle, &mapped, sourceHandle](
                    const std::map<std::uint32_t, std::uint32_t>& bindings) {
                const auto found = bindings.find(sourceHandle);
                if (found == bindings.end())
                    return true;
                if (found->second == 0u || found->second == DRW::NoHandle
                    || (mapped && outputHandle != found->second))
                    return false;
                outputHandle = found->second;
                mapped = true;
                return true;
            };
            if (!merge(writer.objectBindings) || !merge(writer.tableBindings)
                || !merge(writer.entityBindings))
                return false;
            if (!mapped)
                outputHandle = sourceHandle;
            return outputHandle != 0u && outputHandle != DRW::NoHandle;
        };
        for (const auto& sourceEntry : sourceOwners) {
            const auto written = writer.objectBindings.find(sourceEntry.first);
            if (written == writer.objectBindings.end()
                || written->second == 0u || written->second == DRW::NoHandle)
                return fail("physical XRECORD source has no unique staged object identity");
        }

        dx_iface outputReader;
        dx_data output;
        XRecordsByHandle outputByHandle;
        DictionariesByHandle outputDictionaries;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1024
            || output.xRecords.size() != sourceOwners.size()
            || !indexXRecords(output, outputByHandle)
            || !indexDictionaries(output, outputDictionaries))
            return fail("physical XRECORD output did not reimport with eight unique records and dictionaries");

        const auto sameValues = [&sameVariant, &mapHandle](
                const std::vector<DRW_Variant>& expected,
                const std::vector<DRW_Variant>& actual) {
            if (expected.size() != actual.size())
                return false;
            const std::function<bool(std::uint32_t, std::uint32_t&)> mapper =
                mapHandle;
            for (std::size_t index = 0; index < expected.size(); ++index)
                if (!sameVariant(expected[index], actual[index], mapper))
                    return false;
            return true;
        };
        const auto sameCommon = [&sameVariant, &mapHandle](
                const DRW_XRecord& expected, const DRW_XRecord& actual,
                std::uint32_t outputOwner) {
            std::uint32_t expectedParent = 0u;
            std::uint32_t expectedXdict = 0u;
            if (!mapHandle(expected.parentHandle, expectedParent)
                || !mapHandle(expected.xDictHandle, expectedXdict)
                || actual.parentHandle != outputOwner
                || outputOwner != expectedParent
                || actual.name != expected.name
                || actual.flags != expected.flags
                || actual.xDictHandle != expectedXdict
                || actual.hasDataStorageBinaryData()
                    != expected.hasDataStorageBinaryData()
                || expected.reactorCount()
                    != static_cast<std::int32_t>(expected.reactorHandles.size())
                || actual.reactorHandles.size()
                    != expected.reactorHandles.size())
                return false;
            for (std::size_t index = 0;
                 index < expected.reactorHandles.size(); ++index) {
                std::uint32_t mapped = 0u;
                if (!mapHandle(expected.reactorHandles[index], mapped)
                    || actual.reactorHandles[index] != mapped)
                    return false;
            }
            const std::function<bool(std::uint32_t, std::uint32_t&)> mapper =
                mapHandle;
            using AppGroup = std::list<DRW_Variant>;
            const auto groupNamed = [](const AppGroup& group,
                                       std::string_view name) {
                if (group.empty() || group.front().code() != 102
                    || group.front().type() != DRW_Variant::STRING
                    || group.front().c_str() == nullptr)
                    return false;
                std::string_view marker(group.front().c_str());
                if (!marker.empty() && marker.front() == '{')
                    marker.remove_prefix(1u);
                return marker == name;
            };
            std::vector<const AppGroup*> expectedOther;
            std::vector<const AppGroup*> actualOther;
            std::vector<const AppGroup*> expectedReactors;
            std::vector<const AppGroup*> actualReactors;
            std::vector<const AppGroup*> expectedXdicts;
            std::vector<const AppGroup*> actualXdicts;
            const auto partitionAppData = [&](
                    const std::list<AppGroup>& groups,
                    std::vector<const AppGroup*>& other,
                    std::vector<const AppGroup*>& reactors,
                    std::vector<const AppGroup*>& xdicts) {
                for (const AppGroup& group : groups) {
                    if (groupNamed(group, "ACAD_REACTORS"))
                        reactors.push_back(&group);
                    else if (groupNamed(group, "ACAD_XDICTIONARY"))
                        xdicts.push_back(&group);
                    else
                        other.push_back(&group);
                }
            };
            partitionAppData(expected.appData, expectedOther,
                             expectedReactors, expectedXdicts);
            partitionAppData(actual.appData, actualOther,
                             actualReactors, actualXdicts);
            if (expectedOther.size() != actualOther.size()
                || expectedReactors.size() > 1u || actualReactors.size() > 1u
                || expectedXdicts.size() > 1u || actualXdicts.size() > 1u)
                return false;
            const auto sameAppGroup = [&sameVariant, &mapper](
                    const AppGroup& left, const AppGroup& right) {
                if (left.size() != right.size())
                    return false;
                auto a = left.begin();
                auto b = right.begin();
                for (; a != left.end(); ++a, ++b)
                    if (!sameVariant(*a, *b, mapper))
                        return false;
                return true;
            };
            for (std::size_t index = 0; index < expectedOther.size(); ++index)
                if (!sameAppGroup(*expectedOther[index], *actualOther[index]))
                    return false;
            const auto parseHandleText = [](const DRW_Variant& value,
                                            std::uint32_t& handle) {
                if (value.type() != DRW_Variant::STRING
                    || value.c_str() == nullptr || *value.c_str() == '\0')
                    return false;
                const char* first = value.c_str();
                const char* last = first + std::char_traits<char>::length(first);
                std::uint64_t parsedHandle = 0u;
                const auto parsed = std::from_chars(first, last, parsedHandle, 16);
                if (parsed.ec != std::errc{} || parsed.ptr != last
                    || parsedHandle > (std::numeric_limits<std::uint32_t>::max)())
                    return false;
                handle = static_cast<std::uint32_t>(parsedHandle);
                return true;
            };
            const auto generatedReactorsMatch = [&expected, &actual,
                    &expectedReactors, &actualReactors, &parseHandleText,
                    &mapHandle]() {
                if (!expectedReactors.empty()
                    || expected.reactorHandles.empty())
                    return false;
                if (actualReactors.size() != 1u)
                    return false;
                const AppGroup& group = *actualReactors.front();
                if (group.size() != actual.reactorHandles.size() + 2u
                    || group.front().code() != 102
                    || group.front().type() != DRW_Variant::STRING
                    || group.front().c_str() == nullptr
                    || std::string_view(group.front().c_str())
                        != "ACAD_REACTORS"
                    || group.back().code() != 102
                    || group.back().type() != DRW_Variant::STRING
                    || group.back().c_str() == nullptr
                    || std::string_view(group.back().c_str()) != "}")
                    return false;
                auto item = std::next(group.begin());
                for (std::size_t index = 0;
                     index < expected.reactorHandles.size(); ++index, ++item) {
                    std::uint32_t mapped = 0u;
                    std::uint32_t emitted = 0u;
                    if (item->code() != 330
                        || !mapHandle(expected.reactorHandles[index], mapped)
                        || !parseHandleText(*item, emitted)
                        || emitted != mapped)
                        return false;
                }
                return actual.reactorHandles.size()
                    == expected.reactorHandles.size();
            };
            const auto generatedXdictMatches = [&expected, &actual,
                    &expectedXdicts, &actualXdicts, &parseHandleText,
                    expectedXdict]() {
                if (!expectedXdicts.empty()
                    || expected.xDictHandle == 0u)
                    return false;
                if (actualXdicts.size() != 1u)
                    return false;
                const AppGroup& group = *actualXdicts.front();
                if (group.size() != 3u || group.front().code() != 102
                    || group.front().type() != DRW_Variant::STRING
                    || group.front().c_str() == nullptr
                    || std::string_view(group.front().c_str())
                        != "ACAD_XDICTIONARY")
                    return false;
                auto handleValue = std::next(group.begin());
                auto close = std::next(handleValue);
                std::uint32_t emitted = 0u;
                return handleValue->code() == 360
                    && parseHandleText(*handleValue, emitted)
                    && emitted == expectedXdict
                    && close->code() == 102
                    && close->type() == DRW_Variant::STRING
                    && close->c_str() != nullptr
                    && std::string_view(close->c_str()) == "}"
                    && actual.xDictHandle == expectedXdict;
            };
            const auto sourceHasReactorsGroup =
                !expectedReactors.empty();
            const auto sourceHasXdictGroup = !expectedXdicts.empty();
            if (sourceHasReactorsGroup) {
                if (actualReactors.size() != 1u
                    || !sameAppGroup(*expectedReactors.front(),
                                     *actualReactors.front()))
                    return false;
            } else if (!expected.reactorHandles.empty()) {
                if (!generatedReactorsMatch())
                    return false;
            } else if (!actualReactors.empty()) {
                return false;
            }
            if (sourceHasXdictGroup) {
                if (actualXdicts.size() != 1u
                    || !sameAppGroup(*expectedXdicts.front(),
                                     *actualXdicts.front()))
                    return false;
            } else if (expected.xDictHandle != 0u) {
                if (!generatedXdictMatches())
                    return false;
            } else if (!actualXdicts.empty()) {
                return false;
            }
            if (expected.extData.size() != actual.extData.size())
                return false;
            for (std::size_t index = 0; index < expected.extData.size(); ++index)
                if (expected.extData[index] == nullptr
                    || actual.extData[index] == nullptr
                    || !sameVariant(*expected.extData[index],
                                    *actual.extData[index], mapper))
                    return false;
            return expected.extData.size() == actual.extData.size();
        };
        const auto samePayload = [&sameValues, &mapHandle](
                const DRW_XRecord& expected, const DRW_XRecord& actual) {
            if (expected.m_rawDataValid || actual.m_rawDataValid
                || expected.hasDwgRawDataSourceRecord()
                || actual.hasDwgRawDataSourceRecord()
                || expected.m_rawData != actual.m_rawData
                || expected.dwgRawDataVersion() != actual.dwgRawDataVersion()
                || expected.m_cloning != actual.m_cloning
                || expected.m_handleValues.size()
                    != actual.m_handleValues.size())
                return false;
            for (std::size_t index = 0;
                 index < expected.m_handleValues.size(); ++index) {
                const auto& left = expected.m_handleValues[index];
                const auto& right = actual.m_handleValues[index];
                std::uint32_t mapped = 0u;
                if (left.first != right.first
                    || !mapHandle(left.second, mapped)
                    || right.second != mapped)
                    return false;
            }
            return sameValues(expected.m_values, actual.m_values)
                && sameValues(expected.m_dataEntries, actual.m_dataEntries)
                && expected.hasExactDxfCoordinateTuples()
                    == actual.hasExactDxfCoordinateTuples();
        };

        std::set<std::uint32_t> emittedXRecords;
        std::size_t verified = 0u;
        for (const auto& sourceEntry : sourceOwners) {
            const std::uint32_t sourceHandle = sourceEntry.first;
            const XRecordOwner& expected = sourceEntry.second;
            std::uint32_t outputOwnerHandle = 0u;
            if (!mapHandle(expected.dictionary->handle, outputOwnerHandle))
                return fail("physical XRECORD owner dictionary has no output binding");
            const auto outputOwner = outputDictionaries.find(outputOwnerHandle);
            const auto mappedRecord = writer.objectBindings.find(sourceHandle);
            if (outputOwner == outputDictionaries.end()
                || mappedRecord == writer.objectBindings.end()
                || !emittedXRecords.insert(mappedRecord->second).second)
                return fail("physical XRECORD source-to-output identity or owner is ambiguous");
            const auto outputEntry = std::find_if(
                outputOwner->second->m_entries.begin(),
                outputOwner->second->m_entries.end(), [&expected](
                    const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == expected.key;
                });
            if (outputEntry == outputOwner->second->m_entries.end()
                || std::count_if(outputOwner->second->m_entries.begin(),
                    outputOwner->second->m_entries.end(), [&expected](
                        const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == expected.key;
                    }) != 1
                || outputEntry->m_handle != mappedRecord->second)
                return fail("physical XRECORD owner key does not bind the staged output identity");
            const auto actualRecord = outputByHandle.find(mappedRecord->second);
            if (actualRecord == outputByHandle.end())
                return fail("physical XRECORD staged identity is absent from readback");
            const DRW_XRecord& actual = *actualRecord->second;
            const bool commonEqual = sameCommon(
                *expected.record, actual, outputOwnerHandle);
            const bool payloadEqual = samePayload(*expected.record, actual);
            if (actual.parentHandle != outputOwnerHandle || !commonEqual
                || !payloadEqual)
                return fail("physical XRECORD common fields or ordered payload changed on readback: source="
                    + std::to_string(sourceHandle) + " output="
                    + std::to_string(actual.handle) + " common="
                    + std::to_string(commonEqual) + " payload="
                    + std::to_string(payloadEqual) + " owner="
                    + std::to_string(actual.parentHandle) + "/"
                    + std::to_string(outputOwnerHandle) + " cloning="
                    + std::to_string(expected.record->m_cloning) + "/"
                    + std::to_string(actual.m_cloning) + " values="
                    + std::to_string(expected.record->m_values.size()) + "/"
                    + std::to_string(actual.m_values.size()) + " ordered="
                    + std::to_string(expected.record->m_dataEntries.size()) + "/"
                    + std::to_string(actual.m_dataEntries.size()) + " handles="
                    + std::to_string(expected.record->m_handleValues.size()) + "/"
                    + std::to_string(actual.m_handleValues.size()) + " name="
                    + expected.record->name + "/" + actual.name + " flags="
                    + std::to_string(expected.record->flags) + "/"
                    + std::to_string(actual.flags) + " reactors="
                    + std::to_string(expected.record->reactorCount()) + "/"
                    + std::to_string(actual.reactorCount()) + " reactor-vectors="
                    + std::to_string(expected.record->reactorHandles.size()) + "/"
                    + std::to_string(actual.reactorHandles.size()) + " xdict="
                    + std::to_string(expected.record->xDictHandle) + "/"
                    + std::to_string(actual.xDictHandle) + " appdata="
                    + std::to_string(expected.record->appData.size()) + "/"
                    + std::to_string(actual.appData.size()) + " extdata="
                    + std::to_string(expected.record->extData.size()) + "/"
                    + std::to_string(actual.extData.size()) + " ds="
                    + std::to_string(expected.record->hasDataStorageBinaryData())
                    + "/" + std::to_string(actual.hasDataStorageBinaryData()));
            ++verified;
        }
        if (verified != 8u || emittedXRecords.size() != outputByHandle.size())
            return fail("physical XRECORD identity/readback did not close all eight records");
        const std::size_t customXrecordClasses = static_cast<std::size_t>(
            std::count_if(output.dxfClasses.begin(), output.dxfClasses.end(),
                [](const DRW_Class& cls) { return cls.recName == "XRECORD"; }));
        if (customXrecordClasses != 0u)
            return fail("fixed XRECORD output unexpectedly registered a custom CLASS row");
        std::cerr << "Physical XRECORD " << (binary ? "binary" : "ASCII")
                  << " readback passed: 8 source identities, owner keys, "
                     "reference roles, ordered payloads, atomic refusal and "
                     "same-adapter retry.\n";
        return true;
    };
    return outputEncoding(false) && outputEncoding(true);
}
}
