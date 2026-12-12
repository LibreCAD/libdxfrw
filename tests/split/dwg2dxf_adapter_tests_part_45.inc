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
bool rasterVariablesDwgAdapterTransport(
        const std::filesystem::path& physicalSourcePath = {},
        bool directNodOwner = false,
        DRW::Version revision = DRW::AC1027,
        bool frameOne = false,
        const std::filesystem::path& outputDirectory = {}) {
    const bool generatedSource = physicalSourcePath.empty();
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const bool removeDxfOutputs = outputDirectory.empty();
    const std::filesystem::path selectedOutputDirectory = removeDxfOutputs
        ? std::filesystem::temp_directory_path() : outputDirectory;
    std::error_code directoryError;
    std::filesystem::create_directories(selectedOutputDirectory,
                                        directoryError);
    if (directoryError)
        return fail("could not create RASTERVARIABLES output directory");
    const std::filesystem::path base = selectedOutputDirectory
        / ("libdxfrw-rastervariables-adapter-" + std::to_string(nonce));
    const std::filesystem::path sourcePath = generatedSource
        ? std::filesystem::path(base.string() + ".dwg")
        : physicalSourcePath;
    const std::filesystem::path physicalProjectionPath =
        base.string() + "-physical-projection.dwg";
    const std::filesystem::path asciiPath = base.string() + "-ascii.dxf";
    const std::filesystem::path binaryPath = base.string() + "-binary.dxf";
    struct Cleanup {
        std::filesystem::path source;
        std::array<std::filesystem::path, 3> outputs;
        bool removeSource;
        bool removeDxfOutputs;
        ~Cleanup() {
            if (removeSource) {
                std::error_code ignored;
                std::filesystem::remove(source, ignored);
            }
            for (std::size_t i = 0; i < outputs.size(); ++i) {
                if (i < 2u && !removeDxfOutputs)
                    continue;
                std::error_code ignored;
                std::filesystem::remove(outputs[i], ignored);
            }
        }
    } cleanup{sourcePath, {asciiPath, binaryPath, physicalProjectionPath},
              generatedSource, removeDxfOutputs};
    if ((generatedSource && std::filesystem::exists(sourcePath))
        || (!generatedSource && !std::filesystem::is_regular_file(sourcePath))
        || std::filesystem::exists(physicalProjectionPath)
        || std::filesystem::exists(asciiPath)
        || std::filesystem::exists(binaryPath))
        return fail("RASTERVARIABLES adapter scratch path unexpectedly exists");

    class Author final : public dx_iface {
    public:
        explicit Author(dwgRW& output, bool directNodOwner,
                        DRW::Version revision, bool frameOne,
                        const DRW_RasterVariables* witness = nullptr)
            : output(output), directNodOwner(directNodOwner) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dictionary.handle = 0xA601u;
            dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
            dictionary.cloning = 1;
            dictionary.hardOwner = 1;
            variables.handle = 0xB500u;
            variables.parentHandle = directNodOwner
                ? DRW::DwgNamedObjectsDictionaryHandle : dictionary.handle;
            variables.m_classVersion = 0;
            variables.m_imageFrame = directNodOwner
                ? (revision == DRW::AC1021 || frameOne ? 1 : 0) : 1;
            variables.m_imageQuality = 1;
            variables.m_units = directNodOwner && revision != DRW::AC1018 && revision != DRW::AC1024 && revision != DRW::AC1032 ? 1 : 3;
            if (witness != nullptr) {
                variables.m_classVersion = witness->m_classVersion;
                variables.m_imageFrame = witness->m_imageFrame;
                variables.m_imageQuality = witness->m_imageQuality;
                variables.m_units = witness->m_units;
                variables.appData = witness->appData;
                variables.extData = witness->extData;
                variables.reactorHandles = witness->reactorHandles;
                variables.setDwgCommonObjectState(
                    witness->reactorCount(),
                    witness->extensionDictionaryFlag(),
                    witness->hasDataStorageBinaryData());
            }
            if (directNodOwner
                && (revision == DRW::AC1018 || revision == DRW::AC1021
                    || revision == DRW::AC1024
                    || revision == DRW::AC1027
                    || revision == DRW::AC1032)) {
                variables.reactorHandles = {
                    DRW::DwgNamedObjectsDictionaryHandle};
                variables.setDwgCommonObjectState(1, 1, false);
            }
            if (!directNodOwner)
                dictionary.m_entries = {{"RASTERVARIABLES", variables.handle}};
        }
        void writeHeader(DRW_Header& header) override {
            header.vars.clear();
        }
        void writeDwgClasses() override {
            DRW_RasterVariables registration;
            registration.handle = variables.handle;
            rootRegistered = output.registerDwgNamedObjectDictionaryEntry(
                directNodOwner ? "ACAD_IMAGE_VARS"
                               : "LOCAL_RASTER_SETTINGS",
                directNodOwner ? variables.handle : dictionary.handle);
            classRegistered = output.registerRasterVariablesObjectClass(
                &registration);
        }
        void writeObjects() override {
            dictionaryWritten = directNodOwner
                || output.writeDictionary(&dictionary);
            variablesWritten = output.writeRasterVariables(&variables);
        }
        bool finalizeDwgWrite() override {
            return rootRegistered && classRegistered && dictionaryWritten
                && variablesWritten;
        }
        bool finalizeDwgWriteStructure() override { return true; }

        dwgRW& output;
        dx_data storage;
        DRW_Dictionary dictionary;
        DRW_RasterVariables variables;
        bool directNodOwner;
        bool rootRegistered{false};
        bool classRegistered{false};
        bool dictionaryWritten{false};
        bool variablesWritten{false};
    };

    std::uint32_t expectedHandle = 0xB500u;
    std::uint32_t expectedParent = directNodOwner
        ? DRW::DwgNamedObjectsDictionaryHandle : 0xA601u;
    std::string expectedRootKey = directNodOwner
        ? "ACAD_IMAGE_VARS" : "LOCAL_RASTER_SETTINGS";
    std::int32_t expectedClassVersion = 0;
    std::int32_t expectedFrame = directNodOwner
        ? (revision == DRW::AC1021 || frameOne ? 1 : 0) : 1;
    std::int32_t expectedQuality = 1;
    std::int32_t expectedUnits = directNodOwner && revision != DRW::AC1018 && revision != DRW::AC1024 && revision != DRW::AC1032 ? 1 : 3;
    const bool expectedNodReactor = directNodOwner
        && (revision == DRW::AC1018 || revision == DRW::AC1021 || revision == DRW::AC1024 || revision == DRW::AC1027 || revision == DRW::AC1032);
    std::uint8_t expectedXDictFlag = expectedNodReactor ? 1u : 0u;
    if (generatedSource) {
        dwgRW sourceWriter(sourcePath.string().c_str());
        Author author(sourceWriter, directNodOwner, revision, frameOne);
        if (!sourceWriter.write(&author, revision, true))
            return fail("generated RASTERVARIABLES DWG source failed to write");
    } else {
        expectedRootKey = "ACAD_IMAGE_VARS";
        expectedFrame = revision == DRW::AC1021 || frameOne ? 1 : 0;
        expectedQuality = 1;
        expectedUnits = (revision == DRW::AC1018 || revision == DRW::AC1024
                         || revision == DRW::AC1032) ? 3 : 1;
    }

    dx_data imported;
    dx_data projected;
    dx_data* outputSourceData = &imported;
    dx_iface importer;
    if (!importer.fileImport(sourcePath.string(), &imported, false)
        || imported.sourceFormat != dx_source_format::DWG
        || imported.sourceVersion != revision
        || imported.dwgReadOutcome.opaqueViewCallbacks < 1u
        || !imported.hasCompleteOpaqueDwgSourceCapture()
        || !imported.dwgClassCoverage.m_complete
        || !imported.hasUnchangedDwgClassEvidence()
        || imported.rasterVariablesCaptureFailed
        || imported.dwgRasterVariables.size() != 1u
        || imported.rasterVariablesRetainedRecords != 1u)
        return fail("generated RASTERVARIABLES source lacked bounded typed/raw capture");

    if (!generatedSource) {
        const auto rootEntry = std::find_if(
            imported.namedObjectDictionary.m_entries.begin(),
            imported.namedObjectDictionary.m_entries.end(),
            [&expectedRootKey](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == expectedRootKey;
            });
        const std::size_t directRootEntryCount = static_cast<std::size_t>(
            std::count_if(
                imported.namedObjectDictionary.m_entries.begin(),
                imported.namedObjectDictionary.m_entries.end(),
                [&expectedRootKey](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == expectedRootKey;
                }));
        const std::size_t directRootTargetCount =
            rootEntry == imported.namedObjectDictionary.m_entries.end()
                ? 0u
                : static_cast<std::size_t>(std::count_if(
                    imported.namedObjectDictionary.m_entries.begin(),
                    imported.namedObjectDictionary.m_entries.end(),
                    [&rootEntry](const DRW_Dictionary::Entry& entry) {
                        return entry.m_handle == rootEntry->m_handle;
                    }));
        if (imported.sourceVersion != revision
            || rootEntry == imported.namedObjectDictionary.m_entries.end()
            || rootEntry->m_handle == 0u
            || rootEntry->m_handle == DRW::NoHandle
            || directRootEntryCount != 1u
            || directRootTargetCount != 1u
            || (revision != DRW::AC1018 && revision != DRW::AC1024
                && revision != DRW::AC1032
                && imported.namedObjectDictionary.handle != 0xCu))
            return fail("physical source lacks its ACAD_IMAGE_VARS NOD entry");
        expectedHandle = rootEntry->m_handle;
        expectedParent = imported.namedObjectDictionary.handle;
    }
    dx_data::RasterVariablesKey key{
        imported.importGeneration, expectedHandle};
    auto source = imported.dwgRasterVariables.find(key);
    if (source == imported.dwgRasterVariables.end()
        || source->second.parentHandle != expectedParent
        || source->second.m_classVersion != expectedClassVersion
        || source->second.m_imageFrame != expectedFrame
        || source->second.m_imageQuality != expectedQuality
        || source->second.m_units != expectedUnits
        || source->second.extensionDictionaryFlag() != expectedXDictFlag
        || (expectedNodReactor
            ? source->second.reactorCount() != 1
                || source->second.reactorHandles.size() != 1u
                || source->second.reactorHandles.front()
                    != expectedParent
            : source->second.reactorCount() != 0
                || !source->second.reactorHandles.empty())) {
        if (source != imported.dwgRasterVariables.end())
            std::cerr << "RASTERVARIABLES witness handle=" << expectedHandle
                      << " owner=" << source->second.parentHandle
                      << " class-version=" << source->second.m_classVersion
                      << " frame=" << source->second.m_imageFrame
                      << " quality=" << source->second.m_imageQuality
                      << " units=" << source->second.m_units << '\n';
        return fail("RASTERVARIABLES typed owner/field values changed on read");
    }
    if (!generatedSource) {
        if (revision == DRW::AC1018
            && !DxIfaceStandardDwgCaptureTestAccess::physicalDirectRaster1018Wire(
                imported, expectedFrame))
            return fail("physical AC1018 RASTERVARIABLES field/role span mismatch");
        if (revision == DRW::AC1024
            && !DxIfaceStandardDwgCaptureTestAccess::physicalDirectRaster1024Wire(
                imported, expectedFrame))
            return fail("physical AC1024 RASTERVARIABLES field/role span mismatch");
        if (revision == DRW::AC1032
            && !DxIfaceStandardDwgCaptureTestAccess::physicalDirectRaster1032Wire(
                imported, expectedFrame))
            return fail("physical AC1032 RASTERVARIABLES field/role span mismatch");
        if (revision == DRW::AC1024 && !frameOne) {
            using Access = DxIfaceStandardDwgCaptureTestAccess;
            if (!Access::physicalRasterParentBackReference(imported)
                || Access::rasterUnchanged(importer))
                return fail("physical IMAGEDEF soft-pointer owner back-reference did not remain separately gated");
            for (bool changeEed : {false, true}) {
                dx_data mutated;
                dx_iface retryReader;
                if (!retryReader.fileImport(sourcePath.string(), &mutated, false)
                    || !Access::physicalRasterParentBackReference(mutated)
                    || !Access::rejectPhysicalRasterMutation(mutated, retryReader, changeEed))
                    return fail("physical IMAGEDEF typed mutation escaped source correlation");
                dx_data retried;
                if (!retryReader.fileImport(sourcePath.string(), &retried, false)
                    || !Access::physicalRasterParentBackReference(retried)
                    || Access::rasterUnchanged(retryReader))
                    return fail("physical IMAGEDEF same-reader re-import failed");
            }
            dx_iface exporter;
            const std::string sentinel = "IMAGEDEF_BACK_REFERENCE_OUTPUT_GATE";
            for (const auto& target : {std::make_pair(asciiPath, false), std::make_pair(binaryPath, true)}) {
                for (const auto policy : {dx_dwgReadCompletenessPolicy::Legacy,
                                          dx_dwgReadCompletenessPolicy::RequireComplete,
                                          dx_dwgReadCompletenessPolicy::AllowPartial}) {
                    for (bool requireOwners : {false, true}) {
                        {
                            std::ofstream output(target.first,
                                std::ios::binary | std::ios::trunc);
                            output << sentinel;
                        }
                        for (unsigned attempt = 0u; attempt != 2u; ++attempt) {
                            std::ostringstream diagnostic;
                            bool exported = false;
                            {
                                struct Redirect {
                                    std::streambuf* old;
                                    ~Redirect() { std::cerr.rdbuf(old); }
                                } redirect{std::cerr.rdbuf(diagnostic.rdbuf())};
                                exported = exporter.fileExport(target.first.string(),
                                    revision, target.second, &imported, true,
                                    requireOwners,
                                    dx_dxfSourceTextPolicy::Compatible,
                                    DRW::DxfTextWritePolicy::Compatible,
                                    dx_dxfProxyGraphicsPolicy::Compatible, policy);
                            }
                            if (exported || diagnostic.str().find(
                                    "DWG IMAGEDEF owner back-reference output behavior is not qualified")
                                    == std::string::npos) {
                                std::cerr << "policy=" << static_cast<int>(policy)
                                          << " owners=" << requireOwners
                                          << " binary=" << target.second << ": "
                                          << diagnostic.str();
                                return fail("unqualified IMAGEDEF output behavior was promoted");
                            }
                            std::ifstream input(target.first, std::ios::binary);
                            if (std::string((std::istreambuf_iterator<char>(input)), {})
                                != sentinel)
                                return fail("IMAGEDEF output refusal changed destination");
                        }
                    }
                }
            }
        }
        std::cerr << "RASTERVARIABLES common metadata: reactor-vector="
                  << source->second.reactorHandles.size()
                  << " reactor-count=" << source->second.reactorCount()
                  << " xdict=" << source->second.xDictHandle
                  << " extdict-flag="
                  << static_cast<int>(
                      source->second.extensionDictionaryFlag())
                  << " data-storage="
                  << source->second.hasDataStorageBinaryData()
                  << " app-data=" << source->second.appData.size()
                  << " ext-data=" << source->second.extData.size() << '\n';
        for (const std::uint32_t reactor :
             source->second.reactorHandles)
            std::cerr << "RASTERVARIABLES reactor handle=" << reactor << '\n';
        if (revision != DRW::AC1021 && revision != DRW::AC1027
            && revision != DRW::AC1032
            && !(revision == DRW::AC1018
                || revision == DRW::AC1024))
            return true;

        if (!source->second.appData.empty() || !source->second.extData.empty()
            || source->second.hasDataStorageBinaryData()
            || source->second.xDictHandle != 0u
            || source->second.extensionDictionaryFlag() != 1u
            || source->second.reactorHandles
                != std::vector<std::uint32_t>{expectedParent})
            return fail("physical RASTERVARIABLES exceeds the selected wrapper profile");
        if (revision == DRW::AC1021) {
            if (!DxIfaceStandardDwgCaptureTestAccess::
                    selectPhysicalAc1021RasterVariablesGraph(
                        imported, projected, expectedHandle))
                return fail("physical AC1021 RASTERVARIABLES source-frame projection failed");
            outputSourceData = &projected;
            key = {projected.importGeneration, expectedHandle};
            source = projected.dwgRasterVariables.find(key);
            if (source == projected.dwgRasterVariables.end())
                return fail("physical AC1021 RASTERVARIABLES disappeared from selected source projection");
        } else {
        // Other physical revisions still use a locally authored dependency-
        // closed wrapper. AC1021 now exercises the original source frame.
        expectedHandle = 0xB500u;
        expectedParent = DRW::DwgNamedObjectsDictionaryHandle;
        expectedRootKey = "ACAD_IMAGE_VARS";
        expectedXDictFlag = 1u;
        {
            dwgRW projectionWriter(physicalProjectionPath.string().c_str());
            Author author(projectionWriter, true, revision, false,
                          &source->second);
            if (!projectionWriter.write(&author, revision, true))
                return fail("physical RASTERVARIABLES wrapper DWG failed to write");
        }
        dx_iface projectionImporter;
        if (!projectionImporter.fileImport(
                physicalProjectionPath.string(), &projected, false)
            || projected.sourceFormat != dx_source_format::DWG
            || projected.sourceVersion != revision
            || projected.dwgRasterVariables.size() != 1u
            || projected.rasterVariablesCaptureFailed)
            return fail("physical RASTERVARIABLES wrapper did not re-import");
        const dx_data::RasterVariablesKey projectedKey{
            projected.importGeneration, expectedHandle};
        const auto projectedRecord = projected.dwgRasterVariables.find(
            projectedKey);
        if (projectedRecord == projected.dwgRasterVariables.end()
            || projectedRecord->second.m_classVersion
                != source->second.m_classVersion
            || projectedRecord->second.m_imageFrame
                != source->second.m_imageFrame
            || projectedRecord->second.m_imageQuality
                != source->second.m_imageQuality
            || projectedRecord->second.m_units != source->second.m_units
            || projectedRecord->second.reactorHandles
                != std::vector<std::uint32_t>{expectedParent}
            || projectedRecord->second.extensionDictionaryFlag()
                != source->second.extensionDictionaryFlag())
            return fail("physical RASTERVARIABLES fields or remapped handle roles changed in wrapper DWG readback");
        outputSourceData = &projected;
        key = projectedKey;
        source = projected.dwgRasterVariables.find(key);
        }
    }

    class Readback final : public dx_iface {
    public:
        void addRasterVariables(const DRW_RasterVariables& data) override {
            records.push_back(data);
        }
        std::vector<DRW_RasterVariables> records;
    } readback;
    dx_iface exporter;
    for (const auto& target : {
             std::make_pair(asciiPath, false),
             std::make_pair(binaryPath, true)}) {
        // This control qualifies the selected RASTERVARIABLES graph. Its
        // generated DWG intentionally omits unrelated source-reference
        // closure, so whole-source owner qualification would test a different
        // gate (and make ASCII/Binary coverage asymmetric).
        const bool requireResolvedOwners =
            revision == DRW::AC1018 || revision == DRW::AC1024
            || revision == DRW::AC1032 || frameOne;
        const std::string sentinel = "RASTERVARIABLES_ATOMIC_DESTINATION";
        {
            std::ofstream previous(target.first, std::ios::binary);
            if (!previous)
                return fail("failed to create RASTERVARIABLES destination sentinel");
            previous << sentinel;
            if (!previous)
                return fail("failed to write RASTERVARIABLES destination sentinel");
        }
        DRW_RasterVariables& mutableSource =
            outputSourceData->dwgRasterVariables.find(key)->second;
        const bool debugExport = directNodOwner;
        const auto exportProfile = [&](DRW::Version targetRevision) {
            return exporter.fileExport(target.first.string(), targetRevision, target.second,
                outputSourceData, debugExport, requireResolvedOwners,
                dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                revision == DRW::AC1018 || revision == DRW::AC1024
                    || revision == DRW::AC1032 || frameOne
                    ? dx_dwgReadCompletenessPolicy::RequireComplete
                                        : dx_dwgReadCompletenessPolicy::Legacy);
        };
        if (revision == DRW::AC1018 || revision == DRW::AC1024 || revision == DRW::AC1032) {
            const auto refusedWithSentinel = [&](DRW::Version targetRevision) {
                if (exportProfile(targetRevision))
                    return false;
                std::ifstream file(target.first, std::ios::binary);
                return std::string(std::istreambuf_iterator<char>(file), {}) == sentinel;
            };
            if (revision == DRW::AC1018) {
                using Access = DxIfaceStandardDwgCaptureTestAccess;
                const auto root = outputSourceData->namedObjectDictionary.handle;
                std::uint32_t owner = DRW::NoHandle;
                if (!outputSourceData->getCompleteDwgDictionaryOwner(root, owner) || owner != 0u)
                    return fail("AC1018 raster root source proof missing");
                outputSourceData->dwgReadOutcome.opaqueSourceCaptureFailed = true;
                const bool rejectedCapture = !outputSourceData->getCompleteDwgDictionaryOwner(root, owner)
                    && refusedWithSentinel(revision);
                outputSourceData->dwgReadOutcome.opaqueSourceCaptureFailed = false;
                if (!rejectedCapture || !outputSourceData->getCompleteDwgDictionaryOwner(root, owner))
                    return fail("failed raster capture retained root proof");
                const auto savedCoverage = outputSourceData->dwgClassCoverage;
                auto classRow = std::find_if(outputSourceData->dwgClassCoverage.m_entries.begin(),
                    outputSourceData->dwgClassCoverage.m_entries.end(), [](const auto& value) {
                        return value.m_recordName == "RASTERVARIABLES";
                    });
                if (classRow == outputSourceData->dwgClassCoverage.m_entries.end()) return fail("raster class missing");
                ++classRow->m_instanceCount;
                const bool rejectedClass = !outputSourceData->getCompleteDwgDictionaryOwner(root, owner)
                    && refusedWithSentinel(revision);
                outputSourceData->dwgClassCoverage = savedCoverage;
                if (!rejectedClass || !outputSourceData->getCompleteDwgDictionaryOwner(root, owner))
                    return fail("changed raster class retained root proof");
                auto& opaque = Access::mutableOpaqueRaw(*outputSourceData, expectedHandle);
                const auto originalRaw = opaque.m_rawBytes;
                const auto total = static_cast<std::uint32_t>(originalRaw.size() * 8u);
                dx_raster_wire::detail::Bits body{originalRaw.data(), 0u, total};
                (void)body.shortValue(); const auto boundary = static_cast<std::uint32_t>(body.little(4u));
                if (!body.good || boundary == 0u || boundary >= total)
                    return fail("invalid raster witness boundary");
                for (const auto bit : {2u, boundary - 1u, total - 1u}) {
                    opaque.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
                    const bool rejected = !outputSourceData->getCompleteDwgDictionaryOwner(root, owner)
                        && refusedWithSentinel(revision);
                    opaque.m_rawBytes = originalRaw;
                    if (!rejected || !outputSourceData->getCompleteDwgDictionaryOwner(root, owner)
                        || !exportProfile(revision))
                        return fail("mutated raster source escaped proof or retry failed");
                    std::ofstream previous(target.first, std::ios::binary | std::ios::trunc);
                    previous << sentinel;
                }
                if (frameOne) {
                    if (!Access::toggleAc1018RasterFrameBit(*outputSourceData, expectedHandle))
                        return fail("could not mutate AC1018 raster wire frame");
                    const bool rejectedWireFrame = !outputSourceData->getCompleteDwgDictionaryOwner(root, owner)
                        && refusedWithSentinel(revision);
                    if (!Access::toggleAc1018RasterFrameBit(*outputSourceData, expectedHandle)
                        || !rejectedWireFrame || !outputSourceData->getCompleteDwgDictionaryOwner(root, owner))
                        return fail("altered AC1018 raster wire frame retained source proof");
                    if (!Access::makeRasterFrameOneLongBitShort(*outputSourceData, expectedHandle))
                        return fail("could not construct noncanonical raster frame BS");
                    const bool rejected = !outputSourceData->getCompleteDwgDictionaryOwner(root, owner)
                        && refusedWithSentinel(revision);
                    opaque.m_rawBytes = originalRaw;
                    if (!rejected || !outputSourceData->getCompleteDwgDictionaryOwner(root, owner))
                        return fail("noncanonical raster frame retained source proof");
                }

            }
            mutableSource.m_imageFrame = expectedFrame == 0 ? 1 : 0;
            if (!refusedWithSentinel(revision))
                return fail("changed RASTERVARIABLES source frame was not refused atomically");
            mutableSource.m_imageFrame = expectedFrame;
            mutableSource.m_imageFrame = 2;
            if (!refusedWithSentinel(revision))
                return fail("unsupported RASTERVARIABLES frame was not refused atomically");
            mutableSource.m_imageFrame = expectedFrame;
            mutableSource.m_imageQuality = 0;
            if (!refusedWithSentinel(revision))
                return fail("AC1024 unobserved quality value was not refused atomically");
            mutableSource.m_imageQuality = expectedQuality;
            mutableSource.m_units = 1;
            if (!refusedWithSentinel(revision))
                return fail("AC1024 unobserved units were not refused atomically");
            mutableSource.m_units = expectedUnits;
            mutableSource.reactorHandles.clear();
            mutableSource.setDwgCommonObjectState(0, 1, false);
            if (!refusedWithSentinel(revision))
                return fail("AC1024 missing NOD reactor was not refused atomically");
            mutableSource.reactorHandles = {expectedParent};
            mutableSource.setDwgCommonObjectState(1, 0, false);
            if (!refusedWithSentinel(revision))
                return fail("AC1024 unobserved XDictionary state was not refused atomically");
            mutableSource.setDwgCommonObjectState(1, 1, false);
            outputSourceData->namedObjectDictionary.m_entries.push_back({"ALIASED_RASTER", expectedHandle});
            const bool aliasRefused = refusedWithSentinel(revision);
            outputSourceData->namedObjectDictionary.m_entries.pop_back();
            if (!aliasRefused)
                return fail("AC1024 duplicate NOD target was not refused atomically");
            if (revision == DRW::AC1018 || revision == DRW::AC1032 || frameOne) {
                const auto originalEntries = outputSourceData->namedObjectDictionary.m_entries;
                if (originalEntries.empty()) return fail("AC1032 raster root is empty");
                outputSourceData->namedObjectDictionary.m_entries.push_back(
                    {"acad_image_vars", originalEntries.front().m_handle});
                const bool duplicateRefused = refusedWithSentinel(revision);
                outputSourceData->namedObjectDictionary.m_entries = originalEntries;
                if (!duplicateRefused) return fail("AC1032 duplicate raster root key was accepted");
                auto& rootEntries = outputSourceData->namedObjectDictionary.m_entries;
                rootEntries.erase(std::remove_if(rootEntries.begin(), rootEntries.end(),
                    [expectedHandle](const DRW_Dictionary::Entry& entry) {
                        return entry.m_handle == expectedHandle;
                    }), rootEntries.end());
                const bool missingRootRefused = refusedWithSentinel(revision);
                rootEntries = originalEntries;
                if (!missingRootRefused) return fail("AC1032 missing raster root was accepted");
                using Access = DxIfaceStandardDwgCaptureTestAccess;
                if (!Access::toggleRetainedOwnerRole(*outputSourceData, expectedHandle))
                    return fail("could not mutate AC1032 raster owner role");
                const bool roleRefused = refusedWithSentinel(revision);
                if (!Access::toggleRetainedOwnerRole(*outputSourceData, expectedHandle) || !roleRefused)
                    return fail("AC1032 altered raster owner role was accepted");
                if (!Access::toggleRetainedReactorRole(*outputSourceData, expectedHandle))
                    return fail("could not mutate AC1032 raster reactor role");
                const bool reactorRoleRefused = refusedWithSentinel(revision);
                if (!Access::toggleRetainedReactorRole(*outputSourceData, expectedHandle) || !reactorRoleRefused)
                    return fail("AC1032 altered raster reactor role was accepted");
                if (frameOne && (revision == DRW::AC1024 || revision == DRW::AC1032)) {
                    if (!Access::toggleRetainedModernRasterFrame(*outputSourceData, expectedHandle))
                        return fail("could not mutate AC1024 raster wire frame");
                    const bool frameRefused = refusedWithSentinel(revision);
                    if (!Access::toggleRetainedModernRasterFrame(*outputSourceData, expectedHandle)
                        || !frameRefused)
                        return fail("changed AC1024 raster wire frame was accepted");
                    if (revision == DRW::AC1032) {
                        auto& raw = Access::mutableOpaqueRaw(*outputSourceData, expectedHandle);
                        const auto originalRaw = raw.m_rawBytes;
                        if (!Access::makeRasterFrameOneLongBitShort(*outputSourceData, expectedHandle))
                            return fail("could not construct noncanonical raster frame BS");
                        const bool refused = refusedWithSentinel(revision);
                        raw.m_rawBytes = originalRaw;
                        if (!refused) return fail("noncanonical AC1032 raster frame was accepted");
                    }
                    if (!Access::setRetainedFrameVersion(*outputSourceData, expectedHandle,
                            revision == DRW::AC1032 ? DRW::AC1024 : DRW::AC1032))
                        return fail("could not mutate raster wire revision");
                    const bool revisionRefused = refusedWithSentinel(revision);
                    if (!Access::setRetainedFrameVersion(*outputSourceData, expectedHandle, revision)
                        || !revisionRefused)
                        return fail("changed AC1024 raster wire revision was accepted");
                }
            }
            if (!refusedWithSentinel(DRW::AC1027))
                return fail("AC1024 cross-revision output was not refused atomically");
        }
        mutableSource.m_classVersion = 1;
        const bool invalidClassVersionWrite = exportProfile(revision);
        std::ifstream classVersionDestination(
            target.first, std::ios::binary);
        const std::string classVersionBytes{
            std::istreambuf_iterator<char>{classVersionDestination},
            std::istreambuf_iterator<char>{}};
        classVersionDestination.close();
        if (invalidClassVersionWrite || classVersionBytes != sentinel)
            return fail("unsupported RASTERVARIABLES class version was not refused atomically");
        mutableSource.m_classVersion = expectedClassVersion;
        if (expectedNodReactor) {
            mutableSource.reactorHandles.front() = expectedHandle;
            const bool invalidReactorWrite = exportProfile(revision);
            std::ifstream reactorDestination(target.first, std::ios::binary);
            const std::string reactorBytes{
                std::istreambuf_iterator<char>{reactorDestination},
                std::istreambuf_iterator<char>{}};
            reactorDestination.close();
            if (invalidReactorWrite || reactorBytes != sentinel)
                return fail("non-NOD RASTERVARIABLES reactor was not refused atomically");
            mutableSource.reactorHandles.front() =
                DRW::DwgNamedObjectsDictionaryHandle;
        }
        mutableSource.m_units = std::numeric_limits<std::int16_t>::max() + 1;
        const bool invalidWrite = exportProfile(revision);
        std::ifstream previous(target.first, std::ios::binary);
        const std::string previousBytes{
            std::istreambuf_iterator<char>{previous},
            std::istreambuf_iterator<char>{}};
        previous.close();
        if (invalidWrite || previousBytes != sentinel)
            return fail("unrepresentable RASTERVARIABLES field was not refused atomically");
        mutableSource.m_units = expectedUnits;

        if (!exportProfile(revision))
            return fail("corrected RASTERVARIABLES profile failed same-adapter retry");
        if (!DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                *outputSourceData, outputSourceData->importGeneration, expectedHandle))
            return fail("corrected RASTERVARIABLES retry did not bind output to the source frame");

        readback.records.clear();
        dx_data outputData;
        if (!readback.fileImport(target.first.string(), &outputData, false)
            || readback.records.size() != 1u)
            return fail("RASTERVARIABLES ASCII/Binary DXF readback did not restore one typed object");
        const DRW_RasterVariables& actual = readback.records.front();
        const auto owner = std::find_if(
            outputData.dictionaries.begin(), outputData.dictionaries.end(),
            [&actual](const DRW_Dictionary& dictionary) {
                return dictionary.handle == actual.parentHandle;
            });
        const bool directNodOwner = expectedParent
            == outputSourceData->namedObjectDictionary.handle;
        const std::size_t rootOwnerEntries = directNodOwner
            ? static_cast<std::size_t>(std::count_if(
                outputData.namedObjectDictionary.m_entries.begin(),
                outputData.namedObjectDictionary.m_entries.end(),
                [&actual, &expectedRootKey](
                        const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == expectedRootKey
                        && entry.m_handle == actual.handle;
                }))
            : owner == outputData.dictionaries.end() ? 0u
                : static_cast<std::size_t>(std::count_if(
                    outputData.namedObjectDictionary.m_entries.begin(),
                    outputData.namedObjectDictionary.m_entries.end(),
                    [&owner, &expectedRootKey](
                            const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == expectedRootKey
                            && entry.m_handle == owner->handle;
                    }));
        const bool outputMismatch = actual.handle != expectedHandle
            || actual.parentHandle == 0u
            || actual.parentHandle == DRW::NoHandle
            || (directNodOwner
                ? actual.parentHandle
                    != outputData.namedObjectDictionary.handle
                : owner == outputData.dictionaries.end()
                    || !owner->hasCompleteDxfEntries()
                    || owner->parentHandle
                        != outputData.namedObjectDictionary.handle)
            || rootOwnerEntries != 1u
            || (!directNodOwner
                && std::count_if(owner->m_entries.begin(),
                    owner->m_entries.end(),
                    [&actual](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == "RASTERVARIABLES"
                            && entry.m_handle == actual.handle;
                    }) != 1)
            || (expectedNodReactor
                ? actual.reactorHandles.size() != 1u
                    || actual.reactorHandles.front()
                        != outputData.namedObjectDictionary.handle
                : !actual.reactorHandles.empty())
            || actual.m_classVersion != expectedClassVersion
            || actual.m_imageFrame != expectedFrame
            || actual.m_imageQuality != expectedQuality
            || actual.m_units != expectedUnits;
        if (outputMismatch) {
            std::cerr << "RASTERVARIABLES output: handle=" << actual.handle
                      << " parent=" << actual.parentHandle
                      << " class-version=" << actual.m_classVersion
                      << " frame=" << actual.m_imageFrame
                      << " quality=" << actual.m_imageQuality
                      << " units=" << actual.m_units
                      << " reactors=" << actual.reactorHandles.size()
                      << " reactor-count=" << actual.reactorCount()
                      << " expected-handle=" << expectedHandle
                      << " expected-parent=" << expectedParent
                      << " direct-nod=" << directNodOwner
                      << " root-entries=" << rootOwnerEntries << '\n';
            return fail(
                "RASTERVARIABLES output fields or dictionary graph changed "
                "on typed readback");
        }
    }
    return true;
}

bool wipeoutVariablesEmptyClassGate() {
    dx_data unusedClassData;
    dx_iface unusedClassAdapter;
    unusedClassAdapter.cData = &unusedClassData;
    if (!DxIfaceStandardDwgCaptureTestAccess::
            prepareEmptyWipeoutVariablesClass(
                unusedClassAdapter,
                "WipeOut|AutoCAD Express Tool|expresstools@autodesk.com",
                0))
        return fail("unused WIPEOUTVARIABLES class with a complete zero-instance source row was refused");

    dx_data populatedClassData;
    dx_iface populatedClassAdapter;
    populatedClassAdapter.cData = &populatedClassData;
    if (DxIfaceStandardDwgCaptureTestAccess::
            prepareEmptyWipeoutVariablesClass(
                populatedClassAdapter,
                "WipeOut|AutoCAD Express Tool|expresstools@autodesk.com",
                1))
        return fail("noncanonical populated WIPEOUTVARIABLES class bypassed source-frame reconciliation");
    return true;
}

bool wipeoutVariablesDwgAdapterTransport(bool directNod = false,
                                         DRW::Version revision = DRW::AC1027,
                                         bool frameOne = false,
                                         const std::filesystem::path& physicalSourcePath = {}) {
    const bool generatedSource = physicalSourcePath.empty();
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path base =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-wipeoutvariables-adapter-" + std::to_string(nonce));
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
        || std::filesystem::exists(binaryPath)
        || (!generatedSource
            && !std::filesystem::is_regular_file(physicalSourcePath)))
        return fail("WIPEOUTVARIABLES adapter scratch path unexpectedly exists");

    class Author final : public dx_iface {
    public:
        explicit Author(dwgRW& output, bool directNod, bool frameOne,
                        const DRW_WipeoutVariables* witness = nullptr)
            : output(output), directNod(directNod) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dictionary.handle = 0xA602u;
            dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
            dictionary.cloning = 1;
            dictionary.hardOwner = 1;
            variables.handle = 0xB600u;
            variables.parentHandle = directNod ? DRW::DwgNamedObjectsDictionaryHandle : dictionary.handle;
            variables.m_displayFrame = directNod
                ? (frameOne ? 1u : 0u) : 1u;
            if (witness != nullptr) {
                variables.m_displayFrame = witness->m_displayFrame;
                variables.appData = witness->appData;
                variables.extData = witness->extData;
                variables.reactorHandles = witness->reactorHandles;
                variables.xDictHandle = witness->xDictHandle;
                variables.setDwgCommonObjectState(
                    witness->reactorCount(),
                    witness->extensionDictionaryFlag(),
                    witness->hasDataStorageBinaryData());
            }
            if (directNod) {
                variables.reactorHandles = {DRW::DwgNamedObjectsDictionaryHandle};
                variables.setDwgCommonObjectState(1, 1, false);
            }
            dictionary.m_entries = {
                {"WIPEOUTVARIABLES", variables.handle}};
        }
        void writeHeader(DRW_Header& header) override {
            header.vars.clear();
        }
        void writeDwgClasses() override {
            DRW_WipeoutVariables registration;
            registration.handle = variables.handle;
            rootRegistered = output.registerDwgNamedObjectDictionaryEntry(
                directNod ? "ACAD_WIPEOUT_VARS" : "ACAD_IMAGE_VARS",
                directNod ? variables.handle : dictionary.handle);
            classRegistered = output.registerWipeoutVariablesObjectClass(
                &registration);
        }
        void writeObjects() override {
            dictionaryWritten = directNod || output.writeDictionary(&dictionary);
            variablesWritten = output.writeWipeoutVariables(&variables);
        }
        bool finalizeDwgWrite() override {
            return rootRegistered && classRegistered && dictionaryWritten
                && variablesWritten;
        }
        bool finalizeDwgWriteStructure() override { return true; }

        dwgRW& output;
        bool directNod;
        dx_data storage;
        DRW_Dictionary dictionary;
        DRW_WipeoutVariables variables;
        bool rootRegistered{false};
        bool classRegistered{false};
        bool dictionaryWritten{false};
        bool variablesWritten{false};
    };

    dx_data physicalData;
    dx_iface physicalReader;
    const DRW_WipeoutVariables* physicalWitness = nullptr;
    if (!generatedSource) {
        const bool importedPhysical = physicalReader.fileImport(
            physicalSourcePath.string(), &physicalData, false);
        const bool sourceWireMatches = importedPhysical
            && DxIfaceStandardDwgCaptureTestAccess::physicalDirectWipeoutWire(
                physicalData, frameOne ? 1u : 0u);
        if ((revision != DRW::AC1018 && revision != DRW::AC1024
                && revision != DRW::AC1027
                && revision != DRW::AC1032)
            || !directNod
            || !importedPhysical
            || physicalData.sourceFormat != dx_source_format::DWG
            || physicalData.sourceVersion != revision
            || !sourceWireMatches) {
            const auto* raw = DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
                physicalData, physicalData.importGeneration, 0x30u);
            if (raw != nullptr) {
                std::cerr << "physical WIPEOUT source diagnostic: revision="
                          << static_cast<int>(physicalData.sourceVersion)
                          << " helper=" << sourceWireMatches
                          << " frame=" << frameOne
                          << " raw-size=" << raw->m_rawBytes.size()
                          << " body-bits=" << raw->m_bodyBitSize
                          << " object-type=" << raw->m_objectType
                          << " handle=" << raw->m_handle
                          << " custom=" << raw->m_isCustomClass
                          << " storage=" << raw->m_hasDataStorage
                          << " bytes=";
                for (const auto byte : raw->m_rawBytes)
                    std::cerr << std::hex << static_cast<unsigned>(byte) << ' ';
                std::cerr << std::dec << '\n';
            }
            return fail("physical WIPEOUTVARIABLES source is outside its evidenced direct-NOD profile");
        }
        const auto found = physicalData.dwgWipeoutVariables.find(
            {physicalData.importGeneration, 0x30u});
        if (found == physicalData.dwgWipeoutVariables.end()
            || found->second.parentHandle
                != physicalData.namedObjectDictionary.handle
            || found->second.m_displayFrame != (frameOne ? 1u : 0u)
            || found->second.reactorHandles
                != std::vector<std::uint32_t>{
                    physicalData.namedObjectDictionary.handle}
            || found->second.reactorCount() != 1
            || found->second.extensionDictionaryFlag() != 1u
            || found->second.xDictHandle != 0u
            || found->second.hasDataStorageBinaryData()
            || !found->second.appData.empty()
            || !found->second.extData.empty()) {
            if (found != physicalData.dwgWipeoutVariables.end())
                std::cerr << "physical WIPEOUTVARIABLES metadata: parent="
                          << found->second.parentHandle << " frame="
                          << found->second.m_displayFrame << " reactors="
                          << found->second.reactorHandles.size() << '/'
                          << found->second.reactorCount() << " xdict-flag="
                          << static_cast<unsigned>(
                                 found->second.extensionDictionaryFlag())
                          << " xdict=" << found->second.xDictHandle
                          << " storage="
                          << found->second.hasDataStorageBinaryData()
                          << " app-data=" << found->second.appData.size()
                          << " ext-data=" << found->second.extData.size()
                          << '\n';
            return fail("physical WIPEOUTVARIABLES typed record exceeds the wrapper profile");
        }
        physicalWitness = &found->second;
    }
    dwgRW sourceWriter(sourcePath.string().c_str());
    Author author(sourceWriter, directNod, frameOne, physicalWitness);
    if (!sourceWriter.write(&author, revision, true)) {
        std::cerr << "WIPEOUTVARIABLES source writer state: generated="
                  << generatedSource << " root=" << author.rootRegistered
                  << " class=" << author.classRegistered << " dictionary="
                  << author.dictionaryWritten << " object="
                  << author.variablesWritten << " finalize="
                  << author.finalizeDwgWrite() << '\n';
        return fail(generatedSource
            ? "generated WIPEOUTVARIABLES DWG source failed to write"
            : "physical WIPEOUTVARIABLES wrapper DWG failed to write");
    }

    dx_data imported;
    dx_iface importer;
    if (!importer.fileImport(sourcePath.string(), &imported, false)
        || imported.sourceFormat != dx_source_format::DWG
        || imported.dwgReadOutcome.opaqueViewCallbacks < 1u
        || !imported.hasCompleteOpaqueDwgSourceCapture()
        || !imported.dwgClassCoverage.m_complete
        || !imported.hasUnchangedDwgClassEvidence()
        || imported.wipeoutVariablesCaptureFailed
        || imported.dwgWipeoutVariables.size() != 1u
        || imported.wipeoutVariablesRetainedRecords != 1u)
        return fail("generated WIPEOUTVARIABLES source lacked bounded typed/raw capture");

    const dx_data::WipeoutVariablesKey key{
        imported.importGeneration, author.variables.handle};
    const auto source = imported.dwgWipeoutVariables.find(key);
    if (source == imported.dwgWipeoutVariables.end()
        || source->second.parentHandle != (directNod ? DRW::DwgNamedObjectsDictionaryHandle : author.dictionary.handle)
        || source->second.m_displayFrame
            != (directNod ? (frameOne ? 1u : 0u) : 1u))
        return fail("generated WIPEOUTVARIABLES typed owner/field changed on read");

    if (!directNod && revision != DRW::AC1027) {
        const std::string sentinel = "NESTED_WIPEOUT_REFUSAL";
        { std::ofstream out(asciiPath, std::ios::binary); out << sentinel; }
        dx_iface exporter;
        const bool wrote = exporter.fileExport(asciiPath.string(), revision, false,
                                                &imported, false, true);
        std::ifstream input(asciiPath, std::ios::binary);
        return !wrote && std::string((std::istreambuf_iterator<char>(input)), {}) == sentinel;
    }

    class Readback final : public dx_iface {
    public:
        void addWipeoutVariables(
                const DRW_WipeoutVariables& data) override {
            records.push_back(data);
        }
        std::vector<DRW_WipeoutVariables> records;
    } readback;
    dx_iface exporter;
    for (const auto& target : {
             std::make_pair(asciiPath, false),
             std::make_pair(binaryPath, true)}) {
        // AC1027's global strict-source gate intentionally remains closed for
        // this generated selected-object profile. The direct NOD owner graph
        // is checked below by its own exact binding and typed readback.
        const bool requireResolvedOwners = revision != DRW::AC1027
            && (target.second || revision == DRW::AC1018 || frameOne);
        const std::string sentinel = "WIPEOUTVARIABLES_ATOMIC_DESTINATION";
        {
            std::ofstream previous(target.first, std::ios::binary);
            if (!previous)
                return fail("failed to create WIPEOUTVARIABLES destination sentinel");
            previous << sentinel;
            if (!previous)
                return fail("failed to write WIPEOUTVARIABLES destination sentinel");
        }
        DRW_WipeoutVariables& mutableSource =
            imported.dwgWipeoutVariables.find(key)->second;
        if (directNod) {
            const auto saved = mutableSource;
            const auto savedEntries = imported.namedObjectDictionary.m_entries;
            const auto rejectsWithoutPublication = [&]() {
                if (exporter.fileExport(target.first.string(), revision,
                        target.second, &imported, false, requireResolvedOwners)) return false;
                std::ifstream file(target.first, std::ios::binary);
                return std::string((std::istreambuf_iterator<char>(file)), {}) == sentinel;
            };
            if (revision == DRW::AC1018) {
                const auto root = imported.namedObjectDictionary.handle;
                std::uint32_t owner = DRW::NoHandle;
                if (!imported.getCompleteDwgDictionaryOwner(root, owner) || owner != 0u)
                    return fail("AC1018 source-specific root proof unavailable");
                imported.dwgReadOutcome.opaqueSourceCaptureFailed = true;
                const bool rejectedCapture = !imported.getCompleteDwgDictionaryOwner(root, owner)
                    && rejectsWithoutPublication();
                imported.dwgReadOutcome.opaqueSourceCaptureFailed = false;
                if (!rejectedCapture || !imported.getCompleteDwgDictionaryOwner(root, owner))
                    return fail("failed WIPEOUT source capture falsely retained root proof");
                const auto savedCoverage = imported.dwgClassCoverage;
                auto classRow = std::find_if(imported.dwgClassCoverage.m_entries.begin(),
                    imported.dwgClassCoverage.m_entries.end(), [](const auto& value) {
                        return value.m_recordName == "WIPEOUTVARIABLES";
                    });
                if (classRow == imported.dwgClassCoverage.m_entries.end()) return fail("wipeout class missing");
                ++classRow->m_instanceCount;
                const bool rejectedClass = !imported.getCompleteDwgDictionaryOwner(root, owner)
                    && rejectsWithoutPublication();
                imported.dwgClassCoverage = savedCoverage;
                if (!rejectedClass || !imported.getCompleteDwgDictionaryOwner(root, owner))
                    return fail("changed WIPEOUT class falsely retained root proof");
                auto& opaque = DxIfaceStandardDwgCaptureTestAccess::mutableOpaqueRaw(imported, saved.handle);
                opaque.m_classProxyFlag ^= 1u;
                const bool rejectedFrameClass = !imported.getCompleteDwgDictionaryOwner(root, owner)
                    && rejectsWithoutPublication();
                opaque.m_classProxyFlag ^= 1u;
                if (!rejectedFrameClass || !imported.getCompleteDwgDictionaryOwner(root, owner))
                    return fail("changed WIPEOUT frame class falsely retained root proof");
                auto& rootRaw = DxIfaceStandardDwgCaptureTestAccess::mutableStandardRaw(imported, root);
                if (rootRaw.m_rawBytes.empty()) return fail("AC1018 root frame missing");
                rootRaw.m_rawBytes[0] ^= 1u;
                const bool rejectedRoot = !imported.getCompleteDwgDictionaryOwner(root, owner)
                    && rejectsWithoutPublication();
                rootRaw.m_rawBytes[0] ^= 1u;
                if (!rejectedRoot || !imported.getCompleteDwgDictionaryOwner(root, owner))
                    return fail("changed AC1018 root frame falsely retained root proof");
            }
            mutableSource.reactorHandles.clear();
            if (!rejectsWithoutPublication()) return fail("missing wipeout reactor was accepted");
            mutableSource = saved;
            mutableSource.reactorHandles.front() ^= 1u;
            if (!rejectsWithoutPublication()) return fail("wrong wipeout reactor was accepted");
            mutableSource = saved;
            mutableSource.parentHandle ^= 1u;
            if (!rejectsWithoutPublication()) return fail("wrong wipeout owner was accepted");
            mutableSource = saved;
            mutableSource.setDwgCommonObjectState(1, 0, false);
            if (!rejectsWithoutPublication()) return fail("wrong wipeout extension flag was accepted");
            mutableSource = saved;
            mutableSource.m_displayFrame = saved.m_displayFrame == 0u ? 1u : 0u;
            if (!rejectsWithoutPublication()) return fail("typed/wire wipeout display mismatch was accepted");
            mutableSource = saved;
            if (frameOne) {
                using Access = DxIfaceStandardDwgCaptureTestAccess;
                if (!Access::toggleWipeoutFrameOneWireValue(imported, saved.handle))
                    return fail("could not mutate wipeout frame wire value");
                const bool rejected = rejectsWithoutPublication();
                if (!Access::toggleWipeoutFrameOneWireValue(imported, saved.handle) || !rejected)
                    return fail("changed wipeout frame wire value was accepted");
                auto& raw = Access::mutableOpaqueRaw(imported, saved.handle);
                const auto originalRaw = raw.m_rawBytes;
                if (!Access::makeWipeoutFrameOneLongBitShort(imported, saved.handle))
                    return fail("could not construct noncanonical wipeout frame BS");
                std::uint32_t owner = DRW::NoHandle;
                const bool rejectedLong = rejectsWithoutPublication()
                    && (revision != DRW::AC1018
                        || !imported.getCompleteDwgDictionaryOwner(imported.namedObjectDictionary.handle, owner));
                raw.m_rawBytes = originalRaw;
                if (!rejectedLong || (revision == DRW::AC1018
                    && !imported.getCompleteDwgDictionaryOwner(imported.namedObjectDictionary.handle, owner)))
                    return fail("unwitnessed long-form wipeout frame BS was accepted");
            }
            imported.namedObjectDictionary.m_entries.push_back({"DUPLICATE_WIPEOUT", saved.handle});
            if (!rejectsWithoutPublication()) return fail("aliased wipeout root target was accepted");
            imported.namedObjectDictionary.m_entries = savedEntries;
            if (savedEntries.empty()) return fail("direct wipeout test lacks another root target");
            imported.namedObjectDictionary.m_entries.push_back({"acad_wipeout_vars", savedEntries.front().m_handle});
            if (!rejectsWithoutPublication()) return fail("duplicate wipeout root key was accepted");
            imported.namedObjectDictionary.m_entries = savedEntries;
            for (auto& entry : imported.namedObjectDictionary.m_entries)
                if (entry.m_handle == saved.handle) entry.m_name = "WRONG_WIPEOUT_KEY";
            if (!rejectsWithoutPublication()) return fail("wrong wipeout root key was accepted");
            imported.namedObjectDictionary.m_entries = savedEntries;
            if (!DxIfaceStandardDwgCaptureTestAccess::toggleRetainedOwnerRole(imported, saved.handle))
                return fail("could not mutate retained wipeout source role");
            const bool rejectedWireRole = rejectsWithoutPublication();
            if (!DxIfaceStandardDwgCaptureTestAccess::toggleRetainedOwnerRole(imported, saved.handle)
                || !rejectedWireRole) return fail("wrong retained wipeout source role was accepted");
            if (!DxIfaceStandardDwgCaptureTestAccess::toggleRetainedReactorRole(imported, saved.handle))
                return fail("could not mutate retained wipeout reactor role");
            const bool rejectedReactorRole = rejectsWithoutPublication();
            if (!DxIfaceStandardDwgCaptureTestAccess::toggleRetainedReactorRole(imported, saved.handle)
                || !rejectedReactorRole) return fail("wrong retained wipeout reactor role was accepted");
            const auto otherVersion = revision == DRW::AC1024 ? DRW::AC1027 : DRW::AC1024;
            if (!DxIfaceStandardDwgCaptureTestAccess::setRetainedFrameVersion(imported, saved.handle, otherVersion))
                return fail("could not mutate retained wipeout source version");
            const bool rejectedSourceVersion = rejectsWithoutPublication();
            if (!DxIfaceStandardDwgCaptureTestAccess::setRetainedFrameVersion(imported, saved.handle, revision)
                || !rejectedSourceVersion) return fail("wrong retained wipeout source version was accepted");
            if (!DxIfaceStandardDwgCaptureTestAccess::toggleRetainedDataStorage(imported, saved.handle))
                return fail("could not mutate retained wipeout storage flag");
            const bool rejectedStorageFlag = rejectsWithoutPublication();
            if (!DxIfaceStandardDwgCaptureTestAccess::toggleRetainedDataStorage(imported, saved.handle)
                || !rejectedStorageFlag) return fail("wrong retained wipeout storage flag was accepted");
            if (revision >= DRW::AC1027) {
                if (!DxIfaceStandardDwgCaptureTestAccess::toggleWipeoutWireStorageBit(imported, saved.handle))
                    return fail("could not mutate wipeout wire storage bit");
                const bool rejectedStorageBit = rejectsWithoutPublication();
                if (!DxIfaceStandardDwgCaptureTestAccess::toggleWipeoutWireStorageBit(imported, saved.handle)
                    || !rejectedStorageBit) return fail("wrong wipeout wire storage bit was accepted");
            }
        }
        const bool wrongRevisionWrite = exporter.fileExport(
            target.first.string(), revision == DRW::AC1024 ? DRW::AC1027 : DRW::AC1024, target.second, &imported,
            false, requireResolvedOwners);
        std::ifstream afterWrongRevision(target.first, std::ios::binary);
        const std::string afterWrongRevisionBytes{
            std::istreambuf_iterator<char>{afterWrongRevision},
            std::istreambuf_iterator<char>{}};
        afterWrongRevision.close();
        if (wrongRevisionWrite || afterWrongRevisionBytes != sentinel)
            return fail("lower-revision WIPEOUTVARIABLES output was not refused atomically");

        for (const std::uint16_t unsupportedDisplayFrame :
             std::array<std::uint16_t, 2>{2u, 3u}) {
            mutableSource.m_displayFrame = unsupportedDisplayFrame;
            const bool invalidWrite = exporter.fileExport(
                target.first.string(), revision, target.second, &imported,
                false, requireResolvedOwners);
            std::ifstream previous(target.first, std::ios::binary);
            const std::string previousBytes{
                std::istreambuf_iterator<char>{previous},
                std::istreambuf_iterator<char>{}};
            previous.close();
            if (invalidWrite || previousBytes != sentinel)
                return fail("undocumented WIPEOUTVARIABLES display mode was not refused atomically");
        }
        for (const std::uint16_t displayFrame :
             std::array<std::uint16_t, 2>{static_cast<std::uint16_t>(directNod ? (frameOne ? 1u : 0u) : 1u), static_cast<std::uint16_t>(directNod && frameOne ? 1u : 0u)}) {
            mutableSource.m_displayFrame = displayFrame;
            if (!exporter.fileExport(target.first.string(), revision,
                                     target.second, &imported, directNod,
                                     requireResolvedOwners))
                return fail("corrected WIPEOUTVARIABLES profile failed same-adapter retry");
            if (frameOne && revision != DRW::AC1027
                && !exporter.fileExport(target.first.string(), revision,
                    target.second, &imported, false, true,
                    dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy::Compatible,
                    dx_dwgReadCompletenessPolicy::RequireComplete))
                return fail("frame-one strict WIPEOUTVARIABLES retry failed");
            if (!DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    imported, imported.importGeneration,
                    author.variables.handle))
                return fail("corrected WIPEOUTVARIABLES retry did not bind output to the source frame");

            readback.records.clear();
            dx_data outputData;
            if (!readback.fileImport(target.first.string(), &outputData, false)
                || readback.records.size() != 1u)
                return fail("WIPEOUTVARIABLES ASCII/Binary readback did not restore one typed object");
            const DRW_WipeoutVariables& actual = readback.records.front();
            if (directNod) {
                const auto& root = outputData.namedObjectDictionary;
                if (actual.handle != author.variables.handle
                    || actual.parentHandle != root.handle || actual.m_displayFrame != (frameOne ? 1u : 0u)
                    || actual.reactorHandles.size() != 1u || actual.reactorHandles.front() != root.handle
                    || std::count_if(root.m_entries.begin(), root.m_entries.end(),
                        [&actual](const DRW_Dictionary::Entry& e) {
                            return e.m_name == "ACAD_WIPEOUT_VARS" && e.m_handle == actual.handle;
                        }) != 1) {
                    std::cerr << "handle=" << actual.handle << " expected=" << author.variables.handle
                              << " parent=" << actual.parentHandle << " root=" << root.handle
                              << " frame=" << actual.m_displayFrame << " reactors=" << actual.reactorHandles.size()
                              << " root-entries=" << root.m_entries.size() << '\n';
                    return fail("direct-NOD WIPEOUTVARIABLES readback mismatch");
                }
                continue;
            }
            const auto owner = std::find_if(
                outputData.dictionaries.begin(), outputData.dictionaries.end(),
                [&actual](const DRW_Dictionary& dictionary) {
                    return dictionary.handle == actual.parentHandle;
                });
            const std::size_t rootOwnerEntries = owner
                    == outputData.dictionaries.end()
                ? 0u
                : static_cast<std::size_t>(std::count_if(
                    outputData.namedObjectDictionary.m_entries.begin(),
                    outputData.namedObjectDictionary.m_entries.end(),
                    [&owner](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == "ACAD_IMAGE_VARS"
                            && entry.m_handle == owner->handle;
                    }));
            if (actual.handle != author.variables.handle
                || actual.parentHandle == 0u
                || actual.parentHandle == DRW::NoHandle
                || owner == outputData.dictionaries.end()
                || !owner->hasCompleteDxfEntries()
                || owner->parentHandle
                    != outputData.namedObjectDictionary.handle
                || rootOwnerEntries != 1u
                || std::count_if(
                    owner->m_entries.begin(), owner->m_entries.end(),
                    [&actual](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == "WIPEOUTVARIABLES"
                            && entry.m_handle == actual.handle;
                    }) != 1
                || actual.m_displayFrame != displayFrame)
                return fail("WIPEOUTVARIABLES fields or ACAD_IMAGE_VARS path changed on readback");
        }
    }
    return true;
}

static bool dbColorLateCallbackBinding() {
    const auto fail = [](const char* message) {
        std::cerr << "DBCOLOR late-callback binding: " << message << '\n';
        return false;
    };
    dx_data data;
    dx_iface iface;
    iface.cData = &data;
    iface.currentBlock = data.mBlock;
    data.sourceFormat = dx_source_format::DWG;
    data.sourceVersion = DRW::AC1027;
    data.importGeneration = 17u;
    data.dwgReadOutcome.attempted = true;

    DRW_Line referenced;
    referenced.handle = 0x100u;
    referenced.setDwgAcDbColorHandle(true, 0xA001u);
    iface.addLine(referenced);

    DRW_Line inlineColor;
    inlineColor.handle = 0x101u;
    inlineColor.color24 = 0x234567;
    inlineColor.colorName = "ENTITY$OVERRIDE";
    inlineColor.setDwgAcDbColorHandle(true, 0xA001u);
    iface.addLine(inlineColor);

    if (data.mBlock->ent.size() != 2u
        || data.dwgDbColorReferenceRetainedRecords != 2u
        || data.hasCompleteDwgDbColorAppearanceBindings()
        || data.dwgDbColorCaptureFailed)
        return fail("entity reference callbacks were not retained");

    DRW_DbColor color;
    color.handle = 0xA001u;
    color.parentHandle = 0xA100u;
    color.rgb = 0x123456;
    color.colorMethod = 0xC2u;
    color.colorDwgFlags = 0x03u;
    color.colorDwgIndex = 0u;
    color.colorDwgMetadataPresent = true;
    color.reactorHandles = {0xA101u};
    color.xDictHandle = 0xA102u;
    color.bookName = "LOCAL";
    color.name = "ACCENT";
    iface.addDbColor(color);

    const auto retainedColor = data.dwgDbColorObjects.find({17u, 0xA001u});
    auto entity = data.mBlock->ent.begin();
    const auto* resolved = dynamic_cast<const DRW_Line*>(*entity++);
    const auto* overridden = dynamic_cast<const DRW_Line*>(*entity);
    if (retainedColor == data.dwgDbColorObjects.end()
        || retainedColor->second.parentHandle != color.parentHandle
        || retainedColor->second.colorDwgFlags != color.colorDwgFlags
        || retainedColor->second.colorDwgIndex != color.colorDwgIndex
        || retainedColor->second.colorDwgMetadataPresent
            != color.colorDwgMetadataPresent
        || retainedColor->second.reactorHandles != color.reactorHandles
        || retainedColor->second.xDictHandle != color.xDictHandle
        || retainedColor->second.bookName != color.bookName
        || retainedColor->second.name != color.name
        || resolved == nullptr || overridden == nullptr
        || resolved->color24 != 0x123456
        || resolved->colorName != "LOCAL$ACCENT"
        || overridden->color24 != 0x234567
        || overridden->colorName != "ENTITY$OVERRIDE"
        || data.dwgDbColors.size() != 1u
        || data.dwgDbColorObjectRetainedRecords != 1u
        || !data.hasCompleteDwgDbColorTypedCapture()
        || !data.hasCompleteDwgDbColorAppearanceBindings()
        || data.dwgDbColorCaptureFailed)
        return fail("late callback did not retain the typed source object, resolve appearance, or preserve overrides");

    // A later import reusing the same source handles must bind only to its
    // own generation's OBJECTS callback.
    data.importGeneration = 18u;
    DRW_Line nextImport;
    nextImport.handle = 0x100u;
    nextImport.setDwgAcDbColorHandle(true, 0xA001u);
    iface.addLine(nextImport);
    if (data.hasCompleteDwgDbColorAppearanceBindings())
        return fail("unresolved later-generation reference was accepted");
    DRW_DbColor nextColor = color;
    nextColor.rgb = 0x654321;
    nextColor.name = "SECOND";
    iface.addDbColor(nextColor);
    const auto* nextResolved = dynamic_cast<const DRW_Line*>(
        data.mBlock->ent.back());
    if (nextResolved == nullptr || nextResolved->color24 != 0x654321
        || nextResolved->colorName != "LOCAL$SECOND"
        || resolved->color24 != 0x123456
        || resolved->colorName != "LOCAL$ACCENT"
        || data.dwgDbColors.size() != 2u
        || data.dwgDbColorObjectRetainedRecords != 2u
        || !data.hasCompleteDwgDbColorTypedCapture()
        || !data.hasCompleteDwgDbColorAppearanceBindings()
        || data.dwgDbColorCaptureFailed)
        return fail("import generation did not isolate reused handles");

    // Conflicting definitions for one generation/handle are rejected and do
    // not overwrite the first accepted color.
    nextColor.rgb = 0xABCDEF;
    iface.addDbColor(nextColor);
    const bool rejectedConflict = data.dwgDbColorCaptureFailed
        && !data.hasCompleteDwgDbColorAppearanceBindings()
        && !data.hasCompleteDwgDbColorTypedCapture()
        && data.dwgDbColors.size() == 2u
        && data.dwgDbColorObjects.size() == 2u
        && data.typedEntityCaptureFailed
        && nextResolved->color24 == 0x654321
        && nextResolved->colorName == "LOCAL$SECOND";
    return rejectedConflict
        ? true : fail("conflicting definition was not rejected atomically");
}

static bool dbColorSelectedEedProjection(const DRW_Dictionary& sourceDictionary,
                                         const DRW_DbColor& sourceColor,
                                         DRW::Version version) {
    const auto projectionFail = [](const char* stage, bool binary) {
        std::cerr << "DBCOLOR selected projection "
                  << (binary ? "binary" : "ASCII") << ": " << stage << '\n';
        return false;
    };
    class SelectedWriter final : public dx_iface {
    public:
        SelectedWriter(dxfRW& writer, const DRW_DbColor& color)
            : color(color) {
            dxfW = &writer;
            cData = &storage;
            currentBlock = storage.mBlock;
        }
        void writeObjects() override {
            wrote = dxfW->writeDbColor(&color, "DBCOLOR");
        }
        bool finalizeDxfWrite() override { return wrote; }
        dx_data storage;
        DRW_DbColor color;
        bool wrote{false};
    };
    class ColorReadback final : public dx_iface {
    public:
        void addDbColor(const DRW_DbColor& value) override {
            dx_iface::addDbColor(value);
            color = value;
            ++count;
        }
        DRW_DbColor color;
        std::size_t count{0u};
    };
    const auto sameValue = [](const DRW_Variant* left, const DRW_Variant* right) {
        if (left == nullptr || right == nullptr || left->code() != right->code()
            || left->type() != right->type())
            return false;
        if (left->type() == DRW_Variant::STRING)
            return left->content.s != nullptr && right->content.s != nullptr
                && *left->content.s == *right->content.s;
        if (left->type() == DRW_Variant::INTEGER)
            return left->content.i == right->content.i;
        return false;
    };
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto output = std::filesystem::temp_directory_path()
            / ("libdxfrw-dbcolor-selected-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup { std::filesystem::path path; ~Cleanup() {
            std::error_code ignored; std::filesystem::remove(path, ignored);
        }} cleanup{output};
        const std::string sentinel = "DB_COLOR_PRIOR_DESTINATION";
        { std::ofstream file(output, std::ios::binary); file << sentinel; }
        dxfRW writer(output.string().c_str());
        std::ostringstream handle;
        handle << std::hex << std::uppercase << sourceDictionary.handle;
        writer.setRootDictEntries({{"ACAD_COLOR", handle.str()}});
        writer.setNamedDictObjects(std::vector<DRW_Dictionary>{sourceDictionary});
        SelectedWriter selected(writer, sourceColor);
        if (!selected.color.addExtData(std::make_unique<DRW_Variant>(1070, 65536)))
            return projectionFail("could not stage invalid value", binary);
        const bool failed = !writer.write(&selected, version, binary);
        std::ifstream prior(output, std::ios::binary);
        const std::string priorBytes{std::istreambuf_iterator<char>{prior},
                                     std::istreambuf_iterator<char>{}};
        if (!failed || priorBytes != sentinel || sourceColor.extData.empty()) {
            std::cerr << "failed=" << failed << " sentinel="
                      << (priorBytes == sentinel) << " sourceEed="
                      << sourceColor.extData.size() << '\n';
            return projectionFail("invalid output did not roll back", binary);
        }
        selected.color = sourceColor;
        selected.wrote = false;
        if (!writer.write(&selected, version, binary) || !selected.wrote)
            return projectionFail("same-writer corrected retry failed", binary);
        ColorReadback reader;
        dx_data result;
        if (!reader.fileImport(output.string(), &result, false)
            || reader.count != 1u || reader.color.handle != sourceColor.handle
            || reader.color.parentHandle != sourceDictionary.handle
            || reader.color.reactorHandles != sourceColor.reactorHandles
            || reader.color.rgb != sourceColor.rgb
            || reader.color.bookName != sourceColor.bookName
            || reader.color.name != sourceColor.name
            || reader.color.hasDxfColorIndex()
            || reader.color.extData.size() != sourceColor.extData.size())
            return projectionFail("typed color readback mismatch", binary);
        for (std::size_t index = 0u; index < sourceColor.extData.size(); ++index)
            if (!sameValue(sourceColor.extData[index], reader.color.extData[index]))
                return projectionFail("EED value mismatch", binary);
        const DRW_Dictionary* root = result.hasNamedObjectDictionary
            && result.namedObjectDictionary.handle == 0xCu
            ? &result.namedObjectDictionary : nullptr;
        const auto dictionary = std::find_if(result.dictionaries.begin(), result.dictionaries.end(),
            [&sourceDictionary](const DRW_Dictionary& value) {
                return value.handle == sourceDictionary.handle;
            });
        if (root == nullptr || dictionary == result.dictionaries.end()
            || dictionary->parentHandle != 0xCu
            || dictionary->reactorHandles != sourceDictionary.reactorHandles
            || std::count_if(root->m_entries.begin(), root->m_entries.end(),
                [&sourceDictionary](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_COLOR"
                        && entry.m_handle == sourceDictionary.handle;
                }) != 1
            || std::count_if(dictionary->m_entries.begin(), dictionary->m_entries.end(),
                [&sourceColor](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == sourceColor.bookName + "$" + sourceColor.name
                        && entry.m_handle == sourceColor.handle;
                }) != 1
            || std::count_if(result.appIds.begin(), result.appIds.end(),
                [](const DRW_AppId& value) { return value.name == "ACAD"; }) != 1) {
            std::cerr << "root=" << (root != nullptr)
                      << " dict=" << (dictionary != result.dictionaries.end())
                      << " appids=" << result.appIds.size()
                      << " source-dict=" << sourceDictionary.handle
                      << " source-color=" << sourceColor.handle << '\n';
            for (const auto& item : result.dictionaries) {
                std::cerr << " dict=" << item.handle << " parent="
                          << item.parentHandle << " reactors="
                          << item.reactorHandles.size() << " entries="
                          << item.m_entries.size() << '\n';
                for (const auto& entry : item.m_entries)
                    std::cerr << "   " << entry.m_name << " -> "
                              << entry.m_handle << '\n';
            }
            return projectionFail("root/dictionary/APPID readback mismatch", binary);
        }
        dx_iface graph;
        if (!DxIfaceExtensionGraphTestAccess::prepare(graph, result, true))
            return projectionFail(
                ("DXF-origin ACAD_COLOR graph admission failed: "
                    + DxIfaceExtensionGraphTestAccess::failureDetail(graph))
                    .c_str(), binary);
        const auto dictionaryEntry = std::find_if(
            dictionary->m_entries.begin(), dictionary->m_entries.end(),
            [&sourceColor](const DRW_Dictionary::Entry& entry) {
                return entry.m_name
                        == sourceColor.bookName + "$" + sourceColor.name
                    && entry.m_handle == sourceColor.handle;
            });
        if (dictionaryEntry == dictionary->m_entries.end())
            return projectionFail("DXF-origin DBCOLOR dictionary entry disappeared", binary);
        const auto goodTarget = dictionaryEntry->m_handle;
        dictionaryEntry->m_handle = 0xFFFFFFFEu;
        const std::string graphSentinel = "DXF_COLOR_GRAPH_PRIOR_DESTINATION";
        { std::ofstream file(output, std::ios::binary | std::ios::trunc); file << graphSentinel; }
        dx_iface exporter;
        if (exporter.fileExport(output.string(), version, binary, &result,
                                false, true))
            return projectionFail("wrong ACAD_COLOR target was accepted", binary);
        std::ifstream graphPrior(output, std::ios::binary);
        const std::string graphPriorBytes{
            std::istreambuf_iterator<char>{graphPrior},
            std::istreambuf_iterator<char>{}};
        if (graphPriorBytes != graphSentinel)
            return projectionFail("wrong-target graph failure changed the destination", binary);
        dictionaryEntry->m_handle = goodTarget;
        if (!DxIfaceExtensionGraphTestAccess::prepare(graph, result, true))
            return projectionFail(
                ("DXF-origin graph did not recover after correction: "
                    + DxIfaceExtensionGraphTestAccess::failureDetail(graph))
                    .c_str(), binary);
    }
    return true;
}

static bool dbColorPhysicalSelectedAdapterOutput(dx_data& projection,
        std::uint32_t colorHandle, std::uint32_t dictionaryHandle) {
    const dx_data::DwgDbColorKey colorKey{
        projection.importGeneration, colorHandle};
    const auto expectedColor = projection.dwgDbColorObjects.find(colorKey);
    if (expectedColor == projection.dwgDbColorObjects.end())
        return fail("selected DBCOLOR projection lost its retained object");
    const DRW_DbColor sourceColor = expectedColor->second;
    class LateColorMutation final : public dx_iface {
    public:
        bool mutateAfterObjects{false};
        bool mutateDictionaryAfterObjects{false};
        dx_data::DwgDbColorKey key{};
        std::uint32_t dictionaryHandle{0u};
        void writeObjects() override {
            dx_iface::writeObjects();
            if (cData == nullptr)
                return;
            if (mutateAfterObjects) {
                const auto found = cData->dwgDbColorObjects.find(key);
                if (found != cData->dwgDbColorObjects.end())
                    found->second.rgb ^= 1;
            }
            if (mutateDictionaryAfterObjects) {
                for (DRW_Dictionary& dictionary : cData->dictionaries) {
                    if (dictionary.handle == dictionaryHandle
                        && !dictionary.m_entries.empty()) {
                        dictionary.m_entries.front().m_name += "_LATE";
                        break;
                    }
                }
            }
        }
    } writer;
    writer.key = colorKey;
    writer.dictionaryHandle = dictionaryHandle;
    class ColorReadback final : public dx_iface {
    public:
        std::size_t count{0u};
        DRW_DbColor color;
        void addDbColor(const DRW_DbColor& value) override {
            color = value;
            ++count;
        }
    };
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto output = std::filesystem::temp_directory_path()
            / ("libdxfrw-dbcolor-adapter-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{output};
        const std::string sentinel = "DBCOLOR adapter destination sentinel";
        {
            std::ofstream file(output, std::ios::binary | std::ios::trunc);
            file << sentinel;
        }
        writer.mutateAfterObjects = true;
        const bool mutatedExport = writer.fileExport(output.string(),
            DRW::AC1021, binary, &projection, true, false,
            dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::Compatible,
            dx_dwgReadCompletenessPolicy::Legacy);
        const auto destinationEqualsSentinel = [&]() {
            std::ifstream file(output, std::ios::binary);
            return file && std::string{
                std::istreambuf_iterator<char>(file), {}} == sentinel;
        };
        if (mutatedExport || !destinationEqualsSentinel())
            return fail("late DBCOLOR mutation did not refuse atomically");
        projection.dwgDbColorObjects.at(colorKey).rgb = sourceColor.rgb;
        writer.mutateAfterObjects = false;
        auto selectedDictionary = std::find_if(
            projection.dictionaries.begin(), projection.dictionaries.end(),
            [dictionaryHandle](const DRW_Dictionary& value) {
                return value.handle == dictionaryHandle;
            });
        if (selectedDictionary == projection.dictionaries.end()
            || selectedDictionary->m_entries.size() != 1u)
            return fail("selected ACAD_COLOR dictionary disappeared");
        const std::string sourceKey =
            sourceColor.bookName + "$" + sourceColor.name;
        {
            std::ofstream file(output, std::ios::binary | std::ios::trunc);
            file << sentinel;
        }
        writer.mutateDictionaryAfterObjects = true;
        const bool lateDictionaryAccepted = writer.fileExport(
            output.string(), DRW::AC1021, binary, &projection, true, false,
            dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::Compatible,
            dx_dwgReadCompletenessPolicy::Legacy);
        writer.mutateDictionaryAfterObjects = false;
        selectedDictionary->m_entries.front().m_name = sourceKey;
        if (lateDictionaryAccepted || !destinationEqualsSentinel())
            return fail("late ACAD_COLOR dictionary mutation did not refuse atomically");
        selectedDictionary->m_entries.front().m_name += "_INVALID";
        if (!destinationEqualsSentinel()
            || writer.fileExport(output.string(), DRW::AC1021, binary,
                &projection, true, false,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::Legacy)
            || !destinationEqualsSentinel())
            return fail("invalid ACAD_COLOR key did not refuse atomically");
        selectedDictionary->m_entries.front().m_name = sourceKey;
        if (!writer.fileExport(output.string(), DRW::AC1021, binary,
                &projection, true, false,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::Legacy))
            return fail("corrected DBCOLOR graph did not retry on the same adapter");
        ColorReadback reader;
        dx_data readback;
        if (!reader.fileImport(output.string(), &readback, false)
            || reader.count != 1u || reader.color.handle == 0u
            || reader.color.parentHandle == 0u
            || reader.color.parentHandle != dictionaryHandle
            || reader.color.reactorHandles
                != std::vector<std::uint32_t>{dictionaryHandle})
            return fail("DBCOLOR typed graph did not read back exactly");
        if (reader.color.rgb != sourceColor.rgb
            || reader.color.hasDxfColorIndex()
                != sourceColor.hasDxfColorIndex()
            || reader.color.bookName != sourceColor.bookName
            || reader.color.name != sourceColor.name
            || reader.color.extData.size() != sourceColor.extData.size()) {
            return fail("DBCOLOR typed body fields changed on readback");
        }
        for (std::size_t index = 0u;
             index < sourceColor.extData.size(); ++index) {
            const DRW_Variant* expected = sourceColor.extData[index];
            const DRW_Variant* actual = reader.color.extData[index];
            if (expected == nullptr || actual == nullptr
                || expected->code() != actual->code()
                || expected->type() != actual->type())
                return fail("DBCOLOR EED tuple framing changed on readback");
            if (expected->type() == DRW_Variant::STRING
                && (!expected->content.s || !actual->content.s
                    || *expected->content.s != *actual->content.s))
                return fail("DBCOLOR EED string changed on readback");
            if (expected->type() == DRW_Variant::INTEGER
                && expected->i_val() != actual->i_val())
                return fail("DBCOLOR EED integer changed on readback");
        }
        const auto root = std::find_if(
            readback.namedObjectDictionary.m_entries.begin(),
            readback.namedObjectDictionary.m_entries.end(),
            [dictionaryHandle](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_COLOR"
                    && entry.m_handle == dictionaryHandle;
            });
        const auto dictionary = std::find_if(readback.dictionaries.begin(),
            readback.dictionaries.end(), [dictionaryHandle](
                const DRW_Dictionary& value) {
                return value.handle == dictionaryHandle;
            });
        const std::string key = sourceColor.bookName + "$" + sourceColor.name;
        if (!readback.hasNamedObjectDictionary
            || root == readback.namedObjectDictionary.m_entries.end()
            || dictionary == readback.dictionaries.end()
            || dictionary->parentHandle
                != readback.namedObjectDictionary.handle
            || dictionary->reactorHandles
                != std::vector<std::uint32_t>{
                    readback.namedObjectDictionary.handle}
            || std::count_if(dictionary->m_entries.begin(),
                dictionary->m_entries.end(), [&key, &reader](
                    const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == key
                        && entry.m_handle == reader.color.handle;
                }) != 1
            || std::count_if(readback.appIds.begin(), readback.appIds.end(),
                [](const DRW_AppId& value) {
                    return value.name == "ACAD";
                }) != 1)
            return fail("ACAD_COLOR root/key or ACAD APPID closure changed on readback");
    }
    return true;
}

static bool physicalModelDocStyleSourceProfile(
        const std::filesystem::path& path) {
    const auto failProfile = [](const std::string& message) {
        std::cerr << "ModelDocViewStyle AC1021 source profile: "
                  << message << '\n';
        return false;
    };
    dx_data data;
    dx_iface reader;
    if (!reader.fileImport(path.string(), &data, false))
        return failProfile("source import failed");
    if (data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1021
        || data.importGeneration == 0u
        || data.detailViewStyles.size() != 2u
        || data.sectionViewStyles.size() != 2u
        || !data.hasSingleSuccessfulModelDocViewStyleImport()
        || !data.hasClosedModelDocViewStyleResourceReferences())
        return failProfile("revision, typed import receipt, or resource closure mismatch");

    const auto countRoot = [&data](const char* name, std::uint32_t handle) {
        return std::count_if(data.namedObjectDictionary.m_entries.begin(),
            data.namedObjectDictionary.m_entries.end(),
            [name, handle](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == name && entry.m_handle == handle;
            });
    };
    if (!data.hasNamedObjectDictionary
        || countRoot("ACAD_DETAILVIEWSTYLE", 0x21Bu) != 1u
        || countRoot("ACAD_SECTIONVIEWSTYLE", 0x219u) != 1u)
        return failProfile("NOD roots do not uniquely bind the two style dictionaries");

    const auto checkDictionary = [&data](std::uint32_t handle,
            const std::vector<std::pair<std::string, std::uint32_t>>& expected) {
        const auto found = std::find_if(data.dictionaries.begin(),
            data.dictionaries.end(), [handle](const DRW_Dictionary& row) {
                return row.handle == handle;
            });
        if (found == data.dictionaries.end()
            || found->parentHandle != data.namedObjectDictionary.handle
            || found->reactorHandles
                != std::vector<std::uint32_t>{data.namedObjectDictionary.handle}
            || found->m_entries.size() != expected.size())
            return false;
        for (std::size_t index = 0u; index < expected.size(); ++index)
            if (found->m_entries[index].m_name != expected[index].first
                || found->m_entries[index].m_handle != expected[index].second)
                return false;
        const DRW_UnsupportedObject* raw =
            DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
                data, data.importGeneration, handle);
        return raw != nullptr && raw->m_handle == handle
            && raw->m_parentHandle == data.namedObjectDictionary.handle;
    };
    if (!checkDictionary(0x21Bu, {{"Imperial24", 0x18082u},
                                  {"Metric50", 0x21Cu}})
        || !checkDictionary(0x219u, {{"Imperial24", 0x18081u},
                                     {"Metric50", 0x21Au}}))
        return failProfile("NOD-owned dictionary keys, order, owner, or source frames changed");

    const auto checkOpaque = [&data](std::uint32_t handle, int type,
                                      const char* recordName,
                                      const char* className,
                                      std::uint32_t owner) {
        const DRW_UnsupportedObject* raw =
            DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
                data, data.importGeneration, handle);
        return raw != nullptr && raw->m_handle == handle
            && raw->m_objectType == type
            && raw->m_recordName == recordName
            && raw->m_className == className
            && raw->m_parentHandle == owner
            && raw->m_commonHandleDataValidated
            && drwDwgCommonLinkEvidenceValidated(
                raw->m_commonLinkEvidence);
    };
    const std::array<std::tuple<std::uint32_t, int, const char*,
                                const char*, std::uint32_t>, 4> rawProfiles{{
        {0x18081u, 515, "ACDBSECTIONVIEWSTYLE",
         "AcDbSectionViewStyle", 0x219u},
        {0x21Au, 515, "ACDBSECTIONVIEWSTYLE",
         "AcDbSectionViewStyle", 0x219u},
        {0x18082u, 516, "ACDBDETAILVIEWSTYLE",
         "AcDbDetailViewStyle", 0x21Bu},
        {0x21Cu, 516, "ACDBDETAILVIEWSTYLE",
         "AcDbDetailViewStyle", 0x21Bu}}};
    for (const auto& profile : rawProfiles)
        if (!checkOpaque(std::get<0>(profile), std::get<1>(profile),
                         std::get<2>(profile), std::get<3>(profile),
                         std::get<4>(profile)))
            return failProfile("raw class, type, source handle, owner, or common-link proof mismatch");

    const auto detailMatches = [&data](std::uint32_t handle,
            const char* name, std::uint32_t dictionary) {
        const auto style = std::find_if(data.detailViewStyles.begin(),
            data.detailViewStyles.end(), [handle](const DRW_DetailViewStyle& row) {
                return row.handle == handle;
            });
        return style != data.detailViewStyles.end()
            && style->name == name && style->parentHandle == dictionary
            && style->tType == DRW::DETAILVIEWSTYLE
            && style->m_identifierStyleHandle == 0x11u
            && style->m_viewLabelTextStyleHandle == 0x11u
            && style->m_boundaryLineTypeHandle == 0x16u
            && style->m_connectionLineTypeHandle == 0x16u
            && style->m_borderLineTypeHandle == 0x16u
            && style->m_arrowSymbolHandle == 0u;
    };
    const auto sectionMatches = [&data](std::uint32_t handle,
            const char* name, std::uint32_t dictionary) {
        const auto style = std::find_if(data.sectionViewStyles.begin(),
            data.sectionViewStyles.end(), [handle](const DRW_SectionViewStyle& row) {
                return row.handle == handle;
            });
        return style != data.sectionViewStyles.end()
            && style->name == name && style->parentHandle == dictionary
            && style->tType == DRW::SECTIONVIEWSTYLE
            && style->m_identifierStyleHandle == 0x11u
            && style->m_viewLabelTextStyleHandle == 0x11u
            && style->m_planeLineTypeHandle == 0x16u
            && style->m_bendLineTypeHandle == 0x16u
            && style->m_arrowStartSymbolHandle == 0u
            && style->m_arrowEndSymbolHandle == 0u;
    };
    if (!detailMatches(0x18082u, "Imperial24", 0x21Bu)
        || !detailMatches(0x21Cu, "Metric50", 0x21Bu)
        || !sectionMatches(0x18081u, "Imperial24", 0x219u)
        || !sectionMatches(0x21Au, "Metric50", 0x219u))
        return failProfile("typed style identity, owner, or resource roles changed");

    dx_data projection;
    if (!DxIfaceStandardDwgCaptureTestAccess::selectPhysicalModelDocViewStyleGraph(
            data, projection))
        return failProfile("could not construct the exact source-backed selected graph");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    struct Cleanup {
        std::array<std::filesystem::path, 2> paths;
        ~Cleanup() {
            for (const auto& path : paths) {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        }
    } cleanup{{
        std::filesystem::temp_directory_path()
            / ("libdxfrw-ac1021-modeldoc-ascii-"
               + std::to_string(nonce) + ".dxf"),
        std::filesystem::temp_directory_path()
            / ("libdxfrw-ac1021-modeldoc-binary-"
               + std::to_string(nonce) + ".dxf")}};
    class LateStyleFailure final : public dx_iface {
    public:
        bool failAfterObjects{false};
        void writeObjects() override {
            dx_iface::writeObjects();
            if (failAfterObjects)
                throw std::bad_alloc();
        }
    };
    for (std::size_t index = 0u; index < cleanup.paths.size(); ++index) {
        const bool binary = index != 0u;
        LateStyleFailure writer;
        const auto write = [&]() {
            return writer.fileExport(cleanup.paths[index].string(),
                DRW::AC1021, binary, &projection, false, true,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        const std::string sentinel = "ModelDocViewStyle prior destination";
        const auto destinationIsSentinel = [&]() {
            std::ifstream file(cleanup.paths[index], std::ios::binary);
            return file && std::string{
                std::istreambuf_iterator<char>(file), {}} == sentinel;
        };
        {
            std::ofstream file(cleanup.paths[index],
                               std::ios::binary | std::ios::trunc);
            file << sentinel;
        }
        writer.failAfterObjects = true;
        const bool failedExport = write();
        writer.failAfterObjects = false;
        if (failedExport || !destinationIsSentinel())
            return failProfile("post-OBJECTS failure did not roll back destination");
        if (!write())
            return failProfile(binary
                ? "AC1021 Binary selected graph did not retry on the same adapter"
                : "AC1021 ASCII selected graph did not retry on the same adapter");
        dx_data readback;
        dx_iface readbackIface;
        if (!readbackIface.fileImport(
                cleanup.paths[index].string(), &readback, false))
            return failProfile(binary
                ? "AC1021 Binary selected readback import failed"
                : "AC1021 ASCII selected readback import failed");
        if (readback.detailViewStyles.size() != 2u
            || readback.sectionViewStyles.size() != 2u
            || readback.dictionaries.size() != 7u
            || !readback.hasNamedObjectDictionary
            || readback.namedObjectDictionary.handle != 0xCu
            || !readback.hasClosedModelDocViewStyleResourceReferences()) {
            return failProfile(binary
                ? "AC1021 Binary selected output/readback failed"
                : "AC1021 ASCII selected output/readback failed");
        }
        const auto rootEdgeCount = [&readback](const char* name,
                                                std::uint32_t handle) {
            return std::count_if(
                readback.namedObjectDictionary.m_entries.begin(),
                readback.namedObjectDictionary.m_entries.end(),
                [name, handle](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == name && entry.m_handle == handle;
                });
        };
        if (rootEdgeCount("ACAD_DETAILVIEWSTYLE", 0x21Bu) != 1
            || rootEdgeCount("ACAD_SECTIONVIEWSTYLE", 0x219u) != 1)
            return failProfile("selected output lost a NOD-to-style-dictionary key edge");
        for (const auto& style : readback.detailViewStyles)
            if (style.parentHandle != 0x21Bu
                || (style.handle != 0x18082u && style.handle != 0x21Cu)
                || style.xDictHandle
                    != (style.handle == 0x18082u ? 246841u : 246835u))
                return failProfile("DETAILVIEWSTYLE readback identity or owner changed");
        for (const auto& style : readback.sectionViewStyles)
            if (style.parentHandle != 0x219u
                || (style.handle != 0x18081u && style.handle != 0x21Au)
                || style.xDictHandle
                    != (style.handle == 0x18081u ? 246839u : 246833u)
                || style.m_hatchBackgroundColor != 257)
                return failProfile("SECTIONVIEWSTYLE readback identity or owner changed");

        const auto sameVariant = [](const DRW_Variant& lhs,
                                    const DRW_Variant& rhs) {
            if (lhs.code() != rhs.code() || lhs.type() != rhs.type())
                return false;
            switch (lhs.type()) {
            case DRW_Variant::STRING:
                return lhs.c_str() != nullptr && rhs.c_str() != nullptr
                    && std::string(lhs.c_str()) == rhs.c_str();
            case DRW_Variant::INTEGER:
                return lhs.i_val() == rhs.i_val();
            case DRW_Variant::INTEGER64:
                return lhs.i64_val() == rhs.i64_val();
            case DRW_Variant::DOUBLE:
                return lhs.d_val() == rhs.d_val();
            case DRW_Variant::COORD: {
                const DRW_Coord* left = lhs.coord();
                const DRW_Coord* right = rhs.coord();
                return left != nullptr && right != nullptr
                    && left->x == right->x && left->y == right->y
                    && left->z == right->z;
            }
            case DRW_Variant::BINARY:
                return lhs.binary() != nullptr && rhs.binary() != nullptr
                    && *lhs.binary() == *rhs.binary();
            case DRW_Variant::INVALID:
                return false;
            }
            return false;
        };
        const auto checkExtensionRecord = [&](std::uint32_t owner,
                std::uint32_t dictionaryHandle, std::uint32_t recordHandle) {
            const auto dictionary = std::find_if(readback.dictionaries.begin(),
                readback.dictionaries.end(), [dictionaryHandle](
                        const DRW_Dictionary& row) {
                    return row.handle == dictionaryHandle;
                });
            const auto sourceDictionary = std::find_if(
                projection.dictionaries.begin(), projection.dictionaries.end(),
                [dictionaryHandle](const DRW_Dictionary& row) {
                    return row.handle == dictionaryHandle;
                });
            if (dictionary == readback.dictionaries.end()
                || sourceDictionary == projection.dictionaries.end()
                || dictionary->parentHandle != owner
                || dictionary->reactorHandles != sourceDictionary->reactorHandles
                || dictionary->xDictHandle != sourceDictionary->xDictHandle
                || dictionary->m_entries.size() != 1u
                || dictionary->m_entries.front().m_name != "ACAD_XREC_ROUNDTRIP"
                || dictionary->m_entries.front().m_handle != recordHandle) {
                return false;
            }
            const auto record = std::find_if(readback.xRecords.begin(),
                readback.xRecords.end(), [recordHandle](const DRW_XRecord& row) {
                    return row.handle == recordHandle;
                });
            const auto sourceRecord = std::find_if(projection.xRecords.begin(),
                projection.xRecords.end(), [recordHandle](const DRW_XRecord& row) {
                    return row.handle == recordHandle;
                });
            if (record == readback.xRecords.end()
                || sourceRecord == projection.xRecords.end()
                || record->parentHandle != dictionaryHandle
                || record->reactorHandles != sourceRecord->reactorHandles
                || sourceRecord->reactorCount()
                    != static_cast<std::int32_t>(
                        sourceRecord->reactorHandles.size())
                || record->xDictHandle != sourceRecord->xDictHandle
                || record->m_dataEntries.size()
                    != sourceRecord->m_dataEntries.size()) {
                return false;
            }
            for (std::size_t entry = 0u;
                 entry < record->m_dataEntries.size(); ++entry)
                if (!sameVariant(record->m_dataEntries[entry],
                                 sourceRecord->m_dataEntries[entry]))
                    return false;
            return true;
        };
        if (!checkExtensionRecord(0x18082u, 246841u, 246842u)
            || !checkExtensionRecord(0x21Cu, 246835u, 246836u)
            || !checkExtensionRecord(0x18081u, 246839u, 246840u)
            || !checkExtensionRecord(0x21Au, 246833u, 246834u))
            return failProfile("extension-dictionary/XRECORD owner, key, target, or payload changed");
    }
    std::cout << "AC1021 ModelDocViewStyle: source graph, selected ASCII/Binary output/readback, rollback and retry PASS\n";
    return true;
}

static bool dbColorPhysicalEedSource(const std::filesystem::path& path) {
    const auto fail = [](const char* message) {
        std::cerr << "DBCOLOR physical EED source: " << message << '\n';
        return false;
    };
    dx_data data;
    dx_iface importer;
    if (!importer.fileImport(path.string(), &data, false)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1021
        || data.dwgDbColorEedSourceCaptureFailed()
        || data.dwgDbColorCaptureFailed
        || !data.hasNamedObjectDictionary
        || data.namedObjectDictionary.handle != 0xCu)
        return fail("physical source import or capture failed");
    const dx_data::DwgDbColorKey key{data.importGeneration, 0x369B0u};
    const auto source = data.dwgDbColorEedSourceRecords().find(key);
    const auto color = data.dwgDbColorObjects.find(key);
    const auto* raw = DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
        data, key.first, key.second);
    if (source == data.dwgDbColorEedSourceRecords().end()
        || color == data.dwgDbColorObjects.end()
        || raw == nullptr
        || source->second.version != DRW::AC1021
        || raw->m_version != DRW::AC1021
        || raw->m_handle != key.second
        || raw->m_objectType != 551
        || raw->m_className != "AcDbColor"
        || raw->m_recordName != "DBCOLOR"
        || !raw->m_commonHandleDataValidated
        || raw->m_parentHandle != 0x6Bu
        || raw->m_reactorHandles != std::vector<std::uint32_t>{0x6Bu}
        || source->second.appIds.size() != 1u
        || source->second.appIds.front().indexInExtData != 0u
        || source->second.appIds.front().handleRef != 0x12u
        || !source->second.layers.empty())
        return fail("physical APPID role was not preserved");
    const auto app = std::count_if(data.appIds.begin(), data.appIds.end(),
        [](const DRW_AppId& value) {
            return value.handle == 0x12u && value.parentHandle == 0x9u
                && value.name == "ACAD";
        });
    const auto dictionary = std::find_if(data.dictionaries.begin(),
        data.dictionaries.end(), [](const DRW_Dictionary& value) {
            return value.handle == 0x6Bu;
        });
    if (app != 1 || dictionary == data.dictionaries.end()
        || dictionary->parentHandle != 0xCu
        || dictionary->reactorHandles != std::vector<std::uint32_t>{0xCu}
        || std::count_if(data.namedObjectDictionary.m_entries.begin(),
                         data.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_COLOR" && entry.m_handle == 0x6Bu;
            }) != 1
        || dictionary->m_entries.size() != 1u
        || dictionary->m_entries.front().m_name != "RAL CLASSIC$RAL 7047"
        || dictionary->m_entries.front().m_handle != key.second)
        return fail("physical APPID or rooted dictionary source graph changed");
    const DRW_DbColor& value = color->second;
    if (value.handle != key.second || value.parentHandle != 0x6Bu
        || value.reactorHandles != std::vector<std::uint32_t>{0x6Bu}
        || value.reactorCount() != 1 || value.extensionDictionaryFlag() != 1u
        || value.xDictHandle != 0u || value.rgb != 0xCFD0CF
        || value.bookName != "RAL CLASSIC" || value.name != "RAL 7047"
        || value.extData.size() != 53u || value.extData.front() == nullptr
        || value.extData.front()->code() != 1001
        || value.extData.front()->type() != DRW_Variant::STRING
        || std::string(value.extData.front()->c_str()) != "ACAD"
        || !value.pendingAppIdResolutions.empty())
        return fail("physical typed color, common references, or APPID changed");
    for (std::size_t index = 0; index < 13u; ++index) {
        const std::size_t offset = 1u + index * 4u;
        const auto* tag = value.extData[offset];
        const auto* aci = value.extData[offset + 1u];
        const auto* rgb = value.extData[offset + 2u];
        const auto* name = value.extData[offset + 3u];
        if (tag == nullptr || aci == nullptr || rgb == nullptr || name == nullptr
            || tag->code() != 1000 || tag->type() != DRW_Variant::STRING
            || std::string(tag->c_str()) != "DBColXD"
            || aci->code() != 1070 || aci->type() != DRW_Variant::INTEGER
            || aci->content.i != 254
            || rgb->code() != 1071 || rgb->type() != DRW_Variant::INTEGER
            || rgb->content.i != -1026567985
            || name->code() != 1000 || name->type() != DRW_Variant::STRING
            || std::string(name->c_str()) != "RAL CLASSIC$RAL 7047")
            return fail("physical repeated EED tuple changed");
    }
    dx_iface graph;
    if (!DxIfaceExtensionGraphTestAccess::dbColorEedDependencies(graph, data))
        return fail("physical DBCOLOR EED did not bind to source APPID rows");
    if (!dbColorSelectedEedProjection(*dictionary, value, DRW::AC1021))
        return fail("selected source graph did not survive rollback, retry and DXF readback");
    dx_data selected;
    if (!DxIfaceStandardDwgCaptureTestAccess::selectPhysicalDbColorGraph(
            data, selected, 0x369B0u, 0x6Bu, 0x12u))
        return fail("could not construct exact physical AC1021 DBCOLOR projection");
    if (!DxIfaceExtensionGraphTestAccess::prepare(graph, selected, true))
        return fail("physical DBCOLOR projection with complete proof was refused");
    const auto rejectsMissingDbColorProof = [&]() {
        return !DxIfaceExtensionGraphTestAccess::prepare(graph, selected, true)
            && graph.extensionGraphFailure()
                == dx_iface::ExtensionGraphFailure::InvalidGraph
            && graph.extensionGraphFailureDetail().find(
                "DWG DBCOLOR source EED, APPID, or LAYER dependency") == 0u;
    };
    selected.appIds.front().name = "ALTERED_ACAD";
    if (!rejectsMissingDbColorProof())
        return fail("DBCOLOR graph preparation accepted a changed APPID row");
    selected.appIds.front().name = "ACAD";
    if (!dbColorPhysicalSelectedAdapterOutput(selected, 0x369B0u, 0x6Bu))
        return fail("adapter DBCOLOR graph output/readback or retry failed");
    DxIfaceExtensionGraphTestAccess::eraseOpaqueClassFrame(
        selected, selected.importGeneration, key.second);
    if (!rejectsMissingDbColorProof())
        return fail("DBCOLOR graph preparation accepted a missing raw source frame");
    std::cout << "Physical DBCOLOR APPID, rooted owner graph and 13 EED tuples pass selected ASCII/Binary adapter output\n";
    return true;
}

static bool dbColorEedSourceCaptureControls() {
    const auto fail = [](const char* message) {
        std::cerr << "DBCOLOR EED source capture: " << message << '\n';
        return false;
    };
    dx_data data;
    dx_iface iface;
    iface.cData = &data;
    data.sourceFormat = dx_source_format::DWG;
    data.dwgReadOutcome.attempted = true;
    data.importGeneration = 1u;
    std::vector<DRW_TableEntry::PendingHandleRef> appIds{{0u, 0x12u, 0u, false}};
    std::vector<DRW_TableEntry::PendingHandleRef> layers{{3u, 0x22u, 0u, false}};
    iface.addDwgDbColorEedSource(DRW::AC1021, 0x123u, appIds, layers);
    const auto first = data.dwgDbColorEedSourceRecords().find({1u, 0x123u});
    if (data.dwgDbColorEedSourceCaptureFailed()
        || first == data.dwgDbColorEedSourceRecords().end()
        || first->second.version != DRW::AC1021
        || first->second.appIds.size() != 1u
        || first->second.appIds.front().indexInExtData != 0u
        || first->second.appIds.front().handleRef != 0x12u
        || first->second.layers.size() != 1u
        || first->second.layers.front().indexInExtData != 3u
        || first->second.layers.front().handleRef != 0x22u)
        return fail("source roles not retained");
    appIds.front().handleRef = 0x99u;
    layers.clear();
    if (first->second.appIds.front().handleRef != 0x12u
        || first->second.layers.size() != 1u)
        return fail("borrowed callback input was not copied");
    data.importGeneration = 2u;
    iface.addDwgDbColorEedSource(DRW::AC1027, 0x123u, appIds, layers);
    const auto second = data.dwgDbColorEedSourceRecords().find({2u, 0x123u});
    if (data.dwgDbColorEedSourceCaptureFailed()
        || second == data.dwgDbColorEedSourceRecords().end()
        || second->second.version != DRW::AC1027
        || second->second.appIds.front().handleRef != 0x99u
        || first->second.appIds.front().handleRef != 0x12u)
        return fail("source handle was not isolated by import generation");
    const std::size_t bytes = data.dwgDbColorEedSourceBytes();
    iface.addDwgDbColorEedSource(DRW::AC1027, 0x123u, appIds, layers);
    if (!data.dwgDbColorEedSourceCaptureFailed()
        || data.dwgDbColorEedSourceRecords().size() != 2u
        || data.dwgDbColorEedSourceBytes() != bytes
        || second->second.appIds.front().handleRef != 0x99u)
        return fail("duplicate source did not fail without changing prior capture");
    // dx_data retains multiple import generations. A failed capture latches
    // across later uses of that data object rather than silently treating the
    // retained partial history as complete; a fresh data object is required.
    data.importGeneration = 3u;
    iface.addDwgDbColorEedSource(DRW::AC1021, 0x124u, appIds, layers);
    if (!data.dwgDbColorEedSourceCaptureFailed()
        || data.dwgDbColorEedSourceRecords().size() != 2u
        || data.dwgDbColorEedSourceBytes() != bytes)
        return fail("capture failure did not remain latched across generations");

    dx_data limited;
    iface.cData = &limited;
    limited.sourceFormat = dx_source_format::DWG;
    limited.dwgReadOutcome.attempted = true;
    limited.importGeneration = 3u;
    DxIfaceStandardDwgCaptureTestAccess::setDbColorEedSourceBytes(
        limited, dx_iface::DwgDbColorCaptureMaxRetainedBytes);
    iface.addDwgDbColorEedSource(DRW::AC1021, 0x123u, appIds, layers);
    if (!limited.dwgDbColorEedSourceCaptureFailed()
        || !limited.dwgDbColorEedSourceRecords().empty()
        || limited.dwgDbColorEedSourceBytes()
            != dx_iface::DwgDbColorCaptureMaxRetainedBytes)
        return fail("budget rejection published partial source evidence");

    dx_data retry;
    iface.cData = &retry;
    retry.sourceFormat = dx_source_format::DWG;
    retry.dwgReadOutcome.attempted = true;
    retry.importGeneration = 4u;
    iface.addDwgDbColorEedSource(DRW::AC1021, 0x123u, appIds, layers);
    if (retry.dwgDbColorEedSourceCaptureFailed()
        || retry.dwgDbColorEedSourceRecords().count({4u, 0x123u}) != 1u)
        return fail("same adapter did not capture after retry with fresh data");
    return true;
}
