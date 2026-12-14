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
bool associativeDxfStrictLossGate() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-associative-loss-gate-" + std::to_string(nonce));
    std::error_code filesystemError;
    if (!std::filesystem::create_directories(directory, filesystemError)
        || filesystemError)
        return fail("could not create associative loss-gate scratch directory");

    const std::filesystem::path associativeInput = directory / "source.dxf";
    const std::string associativeDrawing =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1024\n"
        "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
        "0\nDICTIONARY\n5\nC\n330\n0\n100\nAcDbDictionary\n"
        "280\n1\n281\n1\n3\nACAD_ASSOCIATIONS\n360\n20\n"
        "0\nDICTIONARY\n5\n20\n330\nC\n100\nAcDbDictionary\n"
        "280\n1\n281\n1\n3\nACDBASSOCACTION\n360\n50\n"
        "0\nACDBASSOCACTION\n5\n50\n330\n20\n"
        "100\nAcDbAssocAction\n90\n7\n301\nPRIVATE_SOURCE_SENTINEL\n"
        "0\nENDSEC\n0\nEOF\n";
    {
        std::ofstream output(associativeInput, std::ios::binary);
        if (!output)
            return fail("could not create generated associative loss-gate input");
        output.write(associativeDrawing.data(),
                     static_cast<std::streamsize>(associativeDrawing.size()));
        if (!output)
            return fail("could not write generated associative loss-gate input");
    }

    dx_data data;
    dx_iface adapter;
    if (!adapter.fileImport(associativeInput.string(), &data, false))
        return fail("generated associative loss-gate input did not import");
    const dx_associativeDxfImportReceipt& receipt = data.associativeDxfImport;
    if (!receipt.successful || receipt.generation != data.importGeneration
        || receipt.sourceVersion != DRW::AC1024
        || receipt.typedCallbacks != 1u || receipt.rawCallbacks != 1u
        || receipt.rawGroupCount != 5u || receipt.resourceLimitExceeded
        || receipt.unclassifiedHandleCodeGroups != 1u
        || !receipt.handleCodeScanComplete
        || receipt.rootedOwnerChains != 1u
        || !receipt.ownerChainScanComplete
        || !receipt.captureComplete || receipt.retainedRecords != 1u
        || receipt.qualifiedRecords != 0u
        || data.associativeObjects.size() != 1u
        || data.rawAssociativeObjects.size() != 1u)
    {
        std::cerr << "associative import receipt source="
                  << static_cast<int>(receipt.sourceVersion)
                  << " expectedSource=" << static_cast<int>(DRW::AC1024)
                  << " generation=" << receipt.generation
                  << " importGeneration=" << data.importGeneration
                  << " successful=" << receipt.successful
                  << " typed=" << receipt.typedCallbacks
                  << " raw=" << receipt.rawCallbacks
                  << " groups=" << receipt.rawGroupCount
                  << " resourceLimit=" << receipt.resourceLimitExceeded
                  << " unclassified=" << receipt.unclassifiedHandleCodeGroups
                  << " handleScan=" << receipt.handleCodeScanComplete
                  << " ownerChains=" << receipt.rootedOwnerChains
                  << " ownerScan=" << receipt.ownerChainScanComplete
                  << " capture=" << receipt.captureComplete
                  << " retained=" << receipt.retainedRecords
                  << " qualified=" << receipt.qualifiedRecords
                  << " models=" << data.associativeObjects.size()
                  << " rawModels=" << data.rawAssociativeObjects.size()
                  << '\n';
        return fail("associative import did not retain and pair the source record");
    }

    const std::filesystem::path destination = directory / "existing-output.dxf";
    const std::string existingDestination = "KEEP_EXISTING_DESTINATION\n";
    {
        std::ofstream output(destination, std::ios::binary);
        if (!output)
            return fail("could not create destination preservation control");
        output.write(existingDestination.data(),
                     static_cast<std::streamsize>(existingDestination.size()));
    }
    std::ostringstream diagnostics;
    std::streambuf* previousError = std::cerr.rdbuf(diagnostics.rdbuf());
    // ACDBASSOCACTION is outside the currently closed associative replay profile.
    const bool rejected = !adapter.fileExport(
        destination.string(), DRW::AC1024, false, &data, false, true);
    std::cerr.rdbuf(previousError);
    std::ifstream destinationInput(destination, std::ios::binary);
    const std::string preservedDestination(
        (std::istreambuf_iterator<char>(destinationInput)),
        std::istreambuf_iterator<char>());
    if (!rejected)
        return fail("strict associative output unexpectedly succeeded");
    if (destinationInput.bad() || preservedDestination != existingDestination)
        return fail("strict associative refusal changed destination bytes");
    const std::string diagnostic = diagnostics.str();
    if (diagnostic.find(
            "same-version AC1024 typed/raw identity") == std::string::npos) {
        std::cerr << "strict associative diagnostic: " << diagnostic << '\n';
        return fail("strict associative refusal diagnostic changed");
    }
    if (diagnostic.find("PRIVATE_SOURCE_SENTINEL") != std::string::npos) {
        std::cerr << "strict associative diagnostic: " << diagnostic << '\n';
        return fail("strict associative diagnostic fields or redaction changed");
    }

    const std::filesystem::path correctedInput = directory / "corrected.dxf";
    const std::string correctedDrawing =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1024\n"
        "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n0\nENDSEC\n0\nEOF\n";
    {
        std::ofstream output(correctedInput, std::ios::binary);
        if (!output)
            return fail("could not create corrected generated DXF input");
        output.write(correctedDrawing.data(),
                     static_cast<std::streamsize>(correctedDrawing.size()));
        if (!output)
            return fail("could not write corrected generated DXF input");
    }
    dx_data correctedData;
    if (!adapter.fileImport(correctedInput.string(), &correctedData, false)
        || correctedData.importGeneration != 1u
        || correctedData.associativeDxfImport.generation
            != correctedData.importGeneration
        || !correctedData.associativeDxfImport.successful
        || correctedData.associativeDxfImport.typedCallbacks != 0u
        || correctedData.associativeDxfImport.rawCallbacks != 0u
        || correctedData.associativeDxfImport.unclassifiedHandleCodeGroups != 0u
        || !correctedData.associativeDxfImport.handleCodeScanComplete
        || correctedData.associativeDxfImport.rootedOwnerChains != 0u
        || !correctedData.associativeDxfImport.ownerChainScanComplete
        || !correctedData.associativeDxfImport.captureComplete)
        return fail("corrected same-adapter import did not produce an empty associative receipt");
    std::ostringstream correctedDiagnostics;
    previousError = std::cerr.rdbuf(correctedDiagnostics.rdbuf());
    const bool correctedExport = adapter.fileExport(
        destination.string(), DRW::AC1024, false, &correctedData, false, true);
    std::cerr.rdbuf(previousError);
    if (!correctedExport) {
        std::cerr << "corrected strict associative retry diagnostic: "
                  << correctedDiagnostics.str() << '\n';
        return fail("same-adapter corrected strict export retry was rejected");
    }
    std::ifstream correctedOutput(destination, std::ios::binary);
    const std::string correctedBytes(
        (std::istreambuf_iterator<char>(correctedOutput)),
        std::istreambuf_iterator<char>());
    if (correctedOutput.bad()
        || correctedBytes == existingDestination
        || correctedBytes.find("PRIVATE_SOURCE_SENTINEL") != std::string::npos
        || correctedBytes.find("EOF") == std::string::npos)
        return fail("corrected strict retry did not publish a clean DXF");

    if (!adapter.fileImport(correctedInput.string(), &data, false))
        return fail("same-container repeated corrected import was rejected");
    if (data.associativeObjects.size() != 1u
        || data.rawAssociativeObjects.size() != 1u
        || data.associativeDxfImport.typedCallbacks != 0u
        || data.associativeDxfImport.rawCallbacks != 0u)
        return fail("repeated import did not isolate old associative callbacks");
    std::ostringstream repeatedDiagnostics;
    previousError = std::cerr.rdbuf(repeatedDiagnostics.rdbuf());
    const bool repeatedRejected = !adapter.fileExport(
        destination.string(), DRW::AC1024, false, &data, false, true);
    std::cerr.rdbuf(previousError);
    std::ifstream afterRepeatedImport(destination, std::ios::binary);
    const std::string afterRepeatedBytes(
        (std::istreambuf_iterator<char>(afterRepeatedImport)),
        std::istreambuf_iterator<char>());
    if (!repeatedRejected || afterRepeatedImport.bad()
        || afterRepeatedBytes != correctedBytes
        || afterRepeatedBytes.find("PRIVATE_SOURCE_SENTINEL")
            != std::string::npos
        || repeatedDiagnostics.str().find(
               "same-version AC1024 typed/raw identity") == std::string::npos)
        return fail("repeated import mixed old associative records into strict output");

    class MismatchedRawAdapter final : public dx_iface {
    public:
        void addRawDxfObject(const DRW_RawDxfObject& source) override {
            DRW_RawDxfObject mismatched = source;
            if (mismatched.name == "ACDBASSOCACTION")
                ++mismatched.parentHandle;
            dx_iface::addRawDxfObject(mismatched);
        }
    } mismatchedAdapter;
    dx_data mismatchedData;
    if (!mismatchedAdapter.fileImport(
            associativeInput.string(), &mismatchedData, false)
        || !mismatchedData.associativeDxfImport.successful
        || mismatchedData.associativeDxfImport.typedCallbacks != 1u
        || mismatchedData.associativeDxfImport.rawCallbacks != 1u
        || mismatchedData.associativeDxfImport.captureComplete
        || mismatchedData.associativeDxfImport.retainedRecords != 0u)
        return fail("mismatched typed/raw associative identity was accepted as a complete capture");
    std::ostringstream mismatchDiagnostics;
    previousError = std::cerr.rdbuf(mismatchDiagnostics.rdbuf());
    const bool mismatchRejected = !mismatchedAdapter.fileExport(
        destination.string(), DRW::AC1024, false, &mismatchedData, false, true);
    std::cerr.rdbuf(previousError);
    std::ifstream afterMismatchAttempt(destination, std::ios::binary);
    const std::string afterMismatchBytes(
        (std::istreambuf_iterator<char>(afterMismatchAttempt)),
        std::istreambuf_iterator<char>());
    if (!mismatchRejected || afterMismatchAttempt.bad()
        || afterMismatchBytes != correctedBytes
        || mismatchDiagnostics.str().find(
               "same-version AC1024 typed/raw identity") == std::string::npos)
        return fail("strict output did not preserve destination for a mismatched associative pair");

    class DuplicatePairAdapter final : public dx_iface {
    public:
        void addAssociativeObject(
                const DRW_AssociativeObject& object) override {
            dx_iface::addAssociativeObject(object);
            dx_iface::addAssociativeObject(object);
        }
        void addRawDxfObject(const DRW_RawDxfObject& object) override {
            dx_iface::addRawDxfObject(object);
            dx_iface::addRawDxfObject(object);
        }
    } duplicateAdapter;
    dx_data duplicateData;
    if (!duplicateAdapter.fileImport(
            associativeInput.string(), &duplicateData, false)
        || duplicateData.associativeDxfImport.typedCallbacks != 2u
        || duplicateData.associativeDxfImport.rawCallbacks != 2u
        || duplicateData.associativeDxfImport.captureComplete
        || duplicateData.associativeDxfImport.retainedRecords != 0u)
        return fail("duplicate typed/raw associative identity was accepted as a complete capture");
    std::ostringstream duplicateDiagnostics;
    previousError = std::cerr.rdbuf(duplicateDiagnostics.rdbuf());
    const bool duplicateRejected = !duplicateAdapter.fileExport(
        destination.string(), DRW::AC1024, false, &duplicateData, false, true);
    std::cerr.rdbuf(previousError);
    std::ifstream afterDuplicateAttempt(destination, std::ios::binary);
    const std::string afterDuplicateBytes(
        (std::istreambuf_iterator<char>(afterDuplicateAttempt)),
        std::istreambuf_iterator<char>());
    if (!duplicateRejected || afterDuplicateAttempt.bad()
        || afterDuplicateBytes != correctedBytes
        || duplicateDiagnostics.str().find(
               "same-version AC1024 typed/raw identity") == std::string::npos)
        return fail("strict output did not preserve destination for a duplicate associative pair");

    std::filesystem::remove_all(directory, filesystemError);
    if (filesystemError)
        return fail("could not remove associative loss-gate scratch controls");
    return true;
}

bool collectPlaceholderLinks(
        const DRW_RawDxfObject& object,
        std::vector<std::uint32_t>& reactors,
        std::vector<std::uint32_t>& owners) {
    bool inReactors = false;
    std::size_t ownerCount = 0;
    for (const DRW_Variant& group : object.groups) {
        if (group.code() == 102) {
            if (group.type() != DRW_Variant::STRING
                || group.c_str() == nullptr)
                return false;
            const std::string marker(group.c_str());
            if (marker == "{ACAD_REACTORS" && !inReactors) {
                inReactors = true;
            } else if (marker == "}" && inReactors) {
                inReactors = false;
            } else {
                return false;
            }
        } else if (group.code() == 330) {
            std::uint32_t handle = 0;
            if (group.type() == DRW_Variant::INTEGER) {
                if (group.i_val() < 0)
                    return false;
                handle = static_cast<std::uint32_t>(group.i_val());
            } else if (group.type() == DRW_Variant::STRING
                       && group.c_str() != nullptr) {
                const std::string text(group.c_str());
                std::uint64_t parsed = 0;
                const auto result = std::from_chars(
                    text.data(), text.data() + text.size(), parsed, 16);
                if (result.ec != std::errc{}
                    || result.ptr != text.data() + text.size()
                    || parsed > std::numeric_limits<std::uint32_t>::max())
                    return false;
                handle = static_cast<std::uint32_t>(parsed);
            } else {
                return false;
            }
            if (inReactors)
                reactors.push_back(handle);
            else {
                owners.push_back(handle);
                ++ownerCount;
            }
        } else if (group.code() != 5) {
            return false;
        }
    }
    return !inReactors && ownerCount == 1u;
}

bool verifyDictionaryPlaceholderReceipts(dx_data& imported,
        DRW_RawDxfObject& importedPlaceholder,
        std::vector<DRW_Variant>& scopedReactorGroups,
        std::vector<UTF8STRING>& scopedReactorValues,
        std::vector<DRW_Variant>& reactorScope) {
    const std::vector<DRW_Variant> originalPlaceholderGroups =
        importedPlaceholder.groups;
    const std::vector<UTF8STRING> originalPlaceholderValues =
        importedPlaceholder.rawValues;
    const auto receiptAcceptsPlaceholder = [&](
        const std::vector<DRW_Variant>& groups,
        const std::vector<UTF8STRING>& values) {
        importedPlaceholder.groups = groups;
        importedPlaceholder.rawValues = values;
        const bool accepted =
            imported.hasSingleSuccessfulDictionaryDefaultImport();
        importedPlaceholder.groups = originalPlaceholderGroups;
        importedPlaceholder.rawValues = originalPlaceholderValues;
        return accepted;
    };
    const auto receiptRejectsPlaceholder = [&](
        const std::vector<DRW_Variant>& groups,
        const std::vector<UTF8STRING>& values) {
        return !receiptAcceptsPlaceholder(groups, values);
    };
    scopedReactorGroups =
        originalPlaceholderGroups;
    scopedReactorValues =
        originalPlaceholderValues;
    const auto ownerGroup = std::find_if(
        scopedReactorGroups.begin(), scopedReactorGroups.end(),
        [](const DRW_Variant& group) { return group.code() == 330; });
    if (ownerGroup == scopedReactorGroups.end())
        return fail("generated PLACEHOLDER source has no owner group");
    const std::size_t ownerIndex = static_cast<std::size_t>(
        std::distance(scopedReactorGroups.begin(), ownerGroup));
    reactorScope = {
        DRW_Variant(102, UTF8STRING("{ACAD_REACTORS")),
        DRW_Variant(330, UTF8STRING("10")),
        DRW_Variant(102, UTF8STRING("}"))};
    scopedReactorGroups.insert(ownerGroup, reactorScope.begin(),
                               reactorScope.end());
    if (importedPlaceholder.hasRawValues) {
        scopedReactorValues.insert(
            scopedReactorValues.begin()
                + static_cast<std::ptrdiff_t>(ownerIndex),
            {"{ACAD_REACTORS", "10", "}"});
    }
    if (!receiptAcceptsPlaceholder(scopedReactorGroups,
                                   scopedReactorValues))
        return fail("complete scoped PLACEHOLDER reactor was not recognized in its own group-102 scope");

    std::vector<DRW_Variant> multipleReactorGroups =
        scopedReactorGroups;
    std::vector<UTF8STRING> multipleReactorValues =
        scopedReactorValues;
    multipleReactorGroups.insert(
        multipleReactorGroups.begin()
            + static_cast<std::ptrdiff_t>(ownerIndex + 2u),
        DRW_Variant(330, UTF8STRING("10")));
    if (importedPlaceholder.hasRawValues) {
        multipleReactorValues.insert(
            multipleReactorValues.begin()
                + static_cast<std::ptrdiff_t>(ownerIndex + 2u),
            "10");
    }
    if (!receiptRejectsPlaceholder(multipleReactorGroups,
                                   multipleReactorValues))
        return fail("multiple PLACEHOLDER reactor pointers exceeded the admitted bounded profile");

    std::vector<DRW_Variant> unclosedReactorGroups =
        scopedReactorGroups;
    std::vector<UTF8STRING> unclosedReactorValues =
        scopedReactorValues;
    unclosedReactorGroups.erase(
        unclosedReactorGroups.begin()
            + static_cast<std::ptrdiff_t>(ownerIndex + 2u));
    if (importedPlaceholder.hasRawValues) {
        unclosedReactorValues.erase(
            unclosedReactorValues.begin()
                + static_cast<std::ptrdiff_t>(ownerIndex + 2u));
    }
    if (!receiptRejectsPlaceholder(unclosedReactorGroups,
                                   unclosedReactorValues))
        return fail("unclosed PLACEHOLDER reactor scope was accepted");

    std::vector<DRW_Variant> unscopedReactorGroups =
        originalPlaceholderGroups;
    std::vector<UTF8STRING> unscopedReactorValues =
        originalPlaceholderValues;
    const auto unscopedOwner = std::find_if(
        unscopedReactorGroups.begin(), unscopedReactorGroups.end(),
        [](const DRW_Variant& group) { return group.code() == 330; });
    const std::size_t unscopedOwnerIndex = static_cast<std::size_t>(
        std::distance(unscopedReactorGroups.begin(), unscopedOwner));
    unscopedReactorGroups.insert(unscopedOwner,
                                 DRW_Variant(330, UTF8STRING("C")));
    if (importedPlaceholder.hasRawValues) {
        unscopedReactorValues.insert(
            unscopedReactorValues.begin()
                + static_cast<std::ptrdiff_t>(unscopedOwnerIndex),
            "C");
    }
    if (!receiptRejectsPlaceholder(unscopedReactorGroups,
                                   unscopedReactorValues))
        return fail("unscoped PLACEHOLDER code-330 reference was accepted as a reactor");

    std::vector<DRW_Variant> duplicateOwnerGroups =
        originalPlaceholderGroups;
    std::vector<UTF8STRING> duplicateOwnerValues =
        originalPlaceholderValues;
    duplicateOwnerGroups.emplace_back(330, UTF8STRING("10"));
    if (importedPlaceholder.hasRawValues)
        duplicateOwnerValues.emplace_back("10");
    if (!receiptRejectsPlaceholder(duplicateOwnerGroups,
                                   duplicateOwnerValues))
        return fail("duplicate PLACEHOLDER owner was accepted");

    std::vector<DRW_Variant> missingOwnerGroups =
        originalPlaceholderGroups;
    std::vector<UTF8STRING> missingOwnerValues =
        originalPlaceholderValues;
    missingOwnerGroups.pop_back();
    if (importedPlaceholder.hasRawValues)
        missingOwnerValues.pop_back();
    if (!receiptRejectsPlaceholder(missingOwnerGroups,
                                   missingOwnerValues))
        return fail("PLACEHOLDER without a trailing owner was accepted");

    importedPlaceholder.groups = scopedReactorGroups;
    importedPlaceholder.rawValues = scopedReactorValues;
    if (!imported.hasSingleSuccessfulDictionaryDefaultImport())
        return fail("rooted WDFLT graph lost its validated scoped reactor before export");

    return true;
}

bool verifyTypedDwgDictionaryDefault(const std::filesystem::path& directory) {
    // Synthetic DWG-origin receipt: exercise the typed callback adapter path
    // without claiming that a real DWG reader produced this graph.
    dx_data typedDwg;
    typedDwg.importGeneration = 1;
    typedDwg.sourceFormat = dx_source_format::DWG;
    typedDwg.sourceVersion = DRW::AC1027;
    typedDwg.dwgReadOutcome.attempted = true;
    typedDwg.dwgReadOutcome.operationSucceeded = true;
    typedDwg.dwgReadOutcome.sourceVersion = DRW::AC1027;
    typedDwg.hasNamedObjectDictionary = true;
    typedDwg.namedObjectDictionary.handle = 0xCu;
    typedDwg.namedObjectDictionary.name = "NOD";
    typedDwg.namedObjectDictionary.m_entries.push_back(
        {"ACAD_PLOTSTYLENAME", 0x900u});
    DRW_DictionaryWithDefault typedDictionary;
    typedDictionary.handle = 0x900u;
    typedDictionary.parentHandle = 0xCu;
    typedDictionary.hardOwner = 0;
    typedDictionary.cloning = 1;
    typedDictionary.m_defaultEntryHandle = 0x901u;
    typedDwg.dictionaryWithDefaults.push_back(typedDictionary);
    DRW_AcDbPlaceholder typedPlaceholder;
    typedPlaceholder.handle = 0x901u;
    typedPlaceholder.parentHandle = 0x900u;
    typedPlaceholder.reactorHandles = {0x900u};
    typedDwg.placeholders.push_back(typedPlaceholder);
    dx_dictionaryDefaultImportReceipt& typedReceipt =
        typedDwg.dictionaryDefaultImport;
    typedReceipt.generation = 1;
    typedReceipt.sourceFormat = dx_source_format::DWG;
    typedReceipt.sourceVersion = DRW::AC1027;
    typedReceipt.dictionaryWithDefaultRange = {0u, 1u};
    typedReceipt.placeholderRange = {0u, 1u};
    typedReceipt.successful = true;
    if (!typedDwg.hasSingleSuccessfulDictionaryDefaultImport())
        return fail("synthetic typed DWG receipt did not validate its owner-dictionary reactor");

    const std::filesystem::path typedOutput =
        directory / "typed-dwg-reactor.dxf";
    const std::string typedSentinel = "preserve typed refusal\n";
    {
        std::ofstream existing(typedOutput, std::ios::binary);
        if (!existing || !(existing << typedSentinel))
            return fail("could not seed the typed DWG refusal destination");
    }
    dx_iface typedWriter;
    typedDwg.placeholders.front().reactorHandles = {0xBEEFu};
    const bool typedRefused = !typedWriter.fileExport(
        typedOutput.string(), DRW::AC1027, false, &typedDwg, false);
    std::ifstream typedSentinelInput(typedOutput, std::ios::binary);
    const std::string typedPreserved{
        std::istreambuf_iterator<char>{typedSentinelInput},
        std::istreambuf_iterator<char>{}};
    if (!typedRefused || typedPreserved != typedSentinel)
        return fail("typed PLACEHOLDER reactor outside the owner graph was not refused atomically");
    typedDwg.placeholders.front().reactorHandles = {0x900u};
    if (!typedWriter.fileExport(typedOutput.string(), DRW::AC1027, false,
                               &typedDwg, false))
        return fail("corrected typed PLACEHOLDER owner-dictionary reactor did not retry on the same adapter");
    dx_data typedReadback;
    dx_iface typedRereader;
    if (!typedRereader.fileImport(typedOutput.string(), &typedReadback, false)
        || !typedReadback.hasSingleSuccessfulDictionaryDefaultImport()
        || typedReadback.rawPlaceholders.size() != 1u
        || typedReadback.dictionaryWithDefaults.size() != 1u)
        return fail("typed DWG-origin PLACEHOLDER reactor did not survive DXF readback");
    std::vector<std::uint32_t> typedReactors;
    std::vector<std::uint32_t> typedOwners;
    if (!collectPlaceholderLinks(typedReadback.rawPlaceholders.front(),
                                 typedReactors, typedOwners)
        || typedReactors != std::vector<std::uint32_t>{
            typedReadback.dictionaryWithDefaults.front().handle}
        || typedOwners != std::vector<std::uint32_t>{
            typedReadback.dictionaryWithDefaults.front().handle})
        return fail("typed PLACEHOLDER reactor and owner did not resolve to the emitted WDFLT");
    return true;
}

bool dictionaryWithDefaultAdapterRoundTrip() {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dictionary-default-adapter-"
           + std::to_string(nonce));
    std::error_code filesystemError;
    if (!std::filesystem::create_directories(directory, filesystemError)
        || filesystemError)
        return fail("could not create generated dictionary-default test directory");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{directory};
    const std::filesystem::path source = directory / "source.dxf";
    // Exercise an out-of-owner-order source that the reader accepts, with the
    // PLACEHOLDER before its DICTIONARYWDFLT owner; export must restore the
    // owner-before-owned OBJECTS order.
    const std::string sourceText =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
        "9\n$CEPSNTYPE\n380\n3\n9\n$CEPSNID\n390\n11\n"
        "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
        "0\nDICTIONARY\n5\nC\n330\n0\n100\nAcDbDictionary\n"
        "280\n1\n281\n1\n3\nACAD_PLOTSTYLENAME\n350\n10\n"
        "0\nACDBPLACEHOLDER\n5\n11\n330\n10\n"
        "0\nDICTIONARYWDFLT\n5\n10\n330\nC\n100\nAcDbDictionary\n"
        "281\n1\n100\nAcDbDictionaryWithDefault\n340\n11\n"
        "0\nENDSEC\n0\nEOF\n";
    {
        std::ofstream output(source, std::ios::binary);
        if (!output || !(output << sourceText))
            return fail("could not write generated dictionary-default source DXF");
    }

    for (const bool binary : {false, true}) {
        dx_data imported;
        dx_iface reader;
        if (!reader.fileImport(source.string(), &imported, false)
            || !imported.hasSingleSuccessfulDictionaryDefaultImport()
            || imported.dictionaryWithDefaults.size() != 1u
            || imported.rawDictionaryWithDefaults.size() != 1u
            || imported.rawPlaceholders.size() != 1u
            || !imported.hasNamedObjectDictionary)
            return fail("generated dictionary-default source did not produce a complete import receipt");
        std::uint64_t sourcePlotStyleHandle = 0;
        bool hasSourcePlotStyleHandle = false;
        if (!imported.headerC.getDxfPlotStyleIdHandle(
                sourcePlotStyleHandle, hasSourcePlotStyleHandle)
            || !hasSourcePlotStyleHandle || sourcePlotStyleHandle != 0x11u)
            return fail("generated dictionary-default source lost its HEADER plot-style reference");

        dx_iface graphBudgetProbe;
        auto graphLimits = dx_iface::ExtensionGraphLimits{100u, 0u, 100u};
        graphBudgetProbe.setExtensionGraphLimits(graphLimits);
        if (DxIfaceExtensionGraphTestAccess::prepare(
                graphBudgetProbe, imported, true)
            || graphBudgetProbe.extensionGraphFailure()
                != dx_iface::ExtensionGraphFailure::EdgeLimit
            || graphBudgetProbe.extensionGraphFailureDetail()
                != "DICTIONARYWDFLT NOD entry inspection limit"
            || graphBudgetProbe.extensionGraphStats().examinedEdges != 0u
            || graphBudgetProbe.extensionGraphStats().visitedNodes != 0u)
            return fail("DICTIONARYWDFLT NOD pre-scan exceeded its edge budget before refusal");

        DRW_RawDxfObject& importedPlaceholder = imported.rawPlaceholders.front();
        std::vector<DRW_Variant> scopedReactorGroups;
        std::vector<UTF8STRING> scopedReactorValues;
        std::vector<DRW_Variant> reactorScope;
        if (!verifyDictionaryPlaceholderReceipts(imported, importedPlaceholder,
                scopedReactorGroups, scopedReactorValues, reactorScope)) return false;

        const auto rootEntry = std::find_if(
            imported.namedObjectDictionary.m_entries.begin(),
            imported.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_PLOTSTYLENAME";
            });
        const std::size_t canonicalRootEntryCount =
            static_cast<std::size_t>(std::count_if(
                imported.namedObjectDictionary.m_entries.begin(),
                imported.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_PLOTSTYLENAME";
                }));
        if (rootEntry == imported.namedObjectDictionary.m_entries.end()
            || canonicalRootEntryCount != 1u
            || rootEntry->m_handle
                != imported.dictionaryWithDefaults.front().handle)
            return fail("generated dictionary-default source has no canonical NOD root edge");

        const std::filesystem::path output = directory
            / (binary ? "roundtrip-binary.dxf" : "roundtrip-ascii.dxf");
        const std::string sentinel = "preserve rejected destination\n";
        {
            std::ofstream existing(output, std::ios::binary);
            if (!existing || !(existing << sentinel))
                return fail("could not write dictionary-default refusal sentinel");
        }
        const std::string originalName = rootEntry->m_name;
        rootEntry->m_name = "UNROOTED_PLOTSTYLE_CONTROL";
        dx_iface rejectedWriter;
        const bool rejected = !rejectedWriter.fileExport(
            output.string(), DRW::AC1027, binary, &imported, false);
        std::ifstream preservedInput(output, std::ios::binary);
        const std::string preserved{
            std::istreambuf_iterator<char>{preservedInput},
            std::istreambuf_iterator<char>{}};
        rootEntry->m_name = originalName;
        if (!rejected || preserved != sentinel)
            return fail("unrooted dictionary-default graph was not rejected atomically");

        const std::string originalPlotStyleHandle = "11";
        imported.headerC.addStr("$CEPSNID", "12", 390);
        const bool wrongPlotStyleTargetRejected =
            !rejectedWriter.fileExport(output.string(), DRW::AC1027,
                                       binary, &imported, false);
        std::ifstream wrongPlotStyleTargetPreservedInput(output,
                                                         std::ios::binary);
        const std::string wrongPlotStyleTargetPreserved{
            std::istreambuf_iterator<char>{wrongPlotStyleTargetPreservedInput},
            std::istreambuf_iterator<char>{}};
        const std::string wrongPlotStyleTargetDiagnostic =
            rejectedWriter.extensionGraphFailureDetail();
        imported.headerC.addStr("$CEPSNID", originalPlotStyleHandle, 390);
        if (!wrongPlotStyleTargetRejected
            || wrongPlotStyleTargetDiagnostic.find(
                "HEADER $CEPSNID does not target") == std::string::npos
            || wrongPlotStyleTargetPreserved != sentinel)
            return fail("HEADER CEPSNID target outside the default-plot-style graph was not refused atomically");

        imported.headerC.addInt("$CEPSNTYPE", 2, 380);
        const bool wrongPlotStyleTypeRejected =
            !rejectedWriter.fileExport(output.string(), DRW::AC1027,
                                       binary, &imported, false);
        std::ifstream wrongPlotStyleTypePreservedInput(output,
                                                        std::ios::binary);
        const std::string wrongPlotStyleTypePreserved{
            std::istreambuf_iterator<char>{wrongPlotStyleTypePreservedInput},
            std::istreambuf_iterator<char>{}};
        imported.headerC.addInt("$CEPSNTYPE", 3, 380);
        if (!wrongPlotStyleTypeRejected
            || wrongPlotStyleTypePreserved != sentinel)
            return fail("non-style `$CEPSNTYPE` with a live CEPSNID was not refused atomically");

        imported.namedObjectDictionary.m_entries.push_back(
            {"ACAD_PLOTSTYLENAME",
             imported.dictionaryWithDefaults.front().handle});
        const bool duplicateRootRejected = !rejectedWriter.fileExport(
            output.string(), DRW::AC1027, binary, &imported, false);
        const std::string duplicateRootDiagnostic =
            rejectedWriter.extensionGraphFailureDetail();
        imported.namedObjectDictionary.m_entries.pop_back();
        std::ifstream duplicateRootPreservedInput(output, std::ios::binary);
        const std::string duplicateRootPreserved{
            std::istreambuf_iterator<char>{duplicateRootPreservedInput},
            std::istreambuf_iterator<char>{}};
        if (!duplicateRootRejected
            || duplicateRootDiagnostic.find(
                "DICTIONARYWDFLT must be rooted exactly once by ACAD_PLOTSTYLENAME")
                == std::string::npos
            || duplicateRootPreserved != sentinel)
            return fail("duplicate DICTIONARYWDFLT root key was not refused atomically");

        dx_data aliasedRootData;
        dx_iface aliasedRootReader;
        if (!aliasedRootReader.fileImport(source.string(), &aliasedRootData,
                                          false)
            || !aliasedRootData.hasSingleSuccessfulDictionaryDefaultImport()
            || aliasedRootData.rawPlaceholders.size() != 1u)
            return fail("could not construct fresh dictionary-default alias control");
        DRW_RawDxfObject& aliasedPlaceholder =
            aliasedRootData.rawPlaceholders.front();
        aliasedPlaceholder.groups = scopedReactorGroups;
        aliasedPlaceholder.rawValues = scopedReactorValues;
        if (!aliasedRootData.hasSingleSuccessfulDictionaryDefaultImport())
            return fail("fresh dictionary-default alias control lost scoped reactor evidence");
        const auto aliasedRoot = std::find_if(
            aliasedRootData.namedObjectDictionary.m_entries.begin(),
            aliasedRootData.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_PLOTSTYLENAME";
            });
        if (aliasedRoot
            == aliasedRootData.namedObjectDictionary.m_entries.end())
            return fail("fresh dictionary-default alias control has no canonical root");
        DRW_Dictionary::Entry aliasedRootEntry = *aliasedRoot;
        aliasedRootEntry.m_name = "ACAD_PLOTSTYLENAME_ALIAS";
        aliasedRootData.namedObjectDictionary.m_entries.push_back(
            aliasedRootEntry);
        dx_iface aliasedRootWriter;
        const bool aliasedRootRejected = !aliasedRootWriter.fileExport(
            output.string(), DRW::AC1027, binary, &aliasedRootData, true);
        const std::string aliasedRootDiagnostic =
            aliasedRootWriter.extensionGraphFailureDetail();
        aliasedRootData.namedObjectDictionary.m_entries.pop_back();
        std::ifstream aliasedRootPreservedInput(output, std::ios::binary);
        const std::string aliasedRootPreserved{
            std::istreambuf_iterator<char>{aliasedRootPreservedInput},
            std::istreambuf_iterator<char>{}};
        if (!aliasedRootRejected
            || aliasedRootDiagnostic.find(
                "DICTIONARYWDFLT must be rooted exactly once by ACAD_PLOTSTYLENAME")
                == std::string::npos
            || aliasedRootPreserved != sentinel)
            return fail("aliased DICTIONARYWDFLT root was not refused atomically: rejected="
                + std::to_string(aliasedRootRejected)
                + ", diagnostic=" + aliasedRootDiagnostic
                + ", destinationPreserved="
                + std::to_string(aliasedRootPreserved == sentinel));

        if (!aliasedRootWriter.fileExport(output.string(), DRW::AC1027,
                                          binary, &aliasedRootData, false))
            return fail("corrected aliased DICTIONARYWDFLT graph did not retry on the same adapter");
        dx_data aliasedRootReadback;
        dx_iface aliasedRootRereader;
        const bool aliasedRootRead = aliasedRootRereader.fileImport(
            output.string(), &aliasedRootReadback, false);
        const std::size_t repairedAliasedRootCount = static_cast<std::size_t>(
            std::count_if(
                aliasedRootReadback.namedObjectDictionary.m_entries.begin(),
                aliasedRootReadback.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_PLOTSTYLENAME";
                }));
        if (!aliasedRootRead
            || !aliasedRootReadback.hasSingleSuccessfulDictionaryDefaultImport()
            || repairedAliasedRootCount != 1u)
            return fail("corrected DICTIONARYWDFLT alias retry lost its unique root or payload pair");
        {
            std::ofstream existing(output,
                                  std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not restore dictionary-default sentinel after alias retry");
        }

        std::size_t reactorTargetIndex = importedPlaceholder.groups.size();
        bool inReactors = false;
        for (std::size_t index = 0;
             index < importedPlaceholder.groups.size(); ++index) {
            const DRW_Variant& group = importedPlaceholder.groups[index];
            if (group.code() == 102 && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr) {
                inReactors = std::string(group.c_str()) == "{ACAD_REACTORS";
            } else if (inReactors && group.code() == 330) {
                reactorTargetIndex = index;
                break;
            }
        }
        if (reactorTargetIndex >= importedPlaceholder.groups.size())
            return fail("generated rooted PLACEHOLDER has no scoped reactor target");
        importedPlaceholder.groups[reactorTargetIndex] =
            DRW_Variant(330, UTF8STRING("DEAD"));
        if (importedPlaceholder.hasRawValues)
            importedPlaceholder.rawValues[reactorTargetIndex] = "DEAD";
        const bool unresolvedReactorRejected = !rejectedWriter.fileExport(
            output.string(), DRW::AC1027, binary, &imported, false);
        std::ifstream reactorPreservedInput(output, std::ios::binary);
        const std::string reactorPreserved{
            std::istreambuf_iterator<char>{reactorPreservedInput},
            std::istreambuf_iterator<char>{}};
        importedPlaceholder.groups[reactorTargetIndex] =
            reactorScope[1];
        if (importedPlaceholder.hasRawValues)
            importedPlaceholder.rawValues[reactorTargetIndex] = "10";
        if (!unresolvedReactorRejected || reactorPreserved != sentinel)
            return fail("unresolved PLACEHOLDER reactor did not refuse atomically");

        if (!rejectedWriter.fileExport(output.string(), DRW::AC1027, binary,
                                       &imported, false))
            return fail("corrected rooted dictionary-default reactor graph did not retry on the same adapter");
        dx_data readback;
        dx_iface rereader;
        if (!rereader.fileImport(output.string(), &readback, false)
            || !readback.hasSingleSuccessfulDictionaryDefaultImport()
            || readback.dictionaryWithDefaults.size() != 1u
            || readback.rawDictionaryWithDefaults.size() != 1u
            || readback.rawPlaceholders.size() != 1u
            || !readback.hasNamedObjectDictionary)
            return fail("dictionary-default output did not re-import as one complete pair");

        const DRW_DictionaryWithDefault& dictionary =
            readback.dictionaryWithDefaults.front();
        const DRW_RawDxfObject& rawPlaceholder =
            readback.rawPlaceholders.front();
        const auto outputRootEntry = std::find_if(
            readback.namedObjectDictionary.m_entries.begin(),
            readback.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_PLOTSTYLENAME";
            });
        const std::size_t outputCanonicalRootEntryCount =
            static_cast<std::size_t>(std::count_if(
                readback.namedObjectDictionary.m_entries.begin(),
                readback.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_PLOTSTYLENAME";
                }));
        std::uint64_t emittedPlotStyleHandle = 0;
        bool hasEmittedPlotStyleHandle = false;
        const auto emittedPlotStyleType = readback.headerC.vars.find(
            "$CEPSNTYPE");
        if (!readback.headerC.getDxfPlotStyleIdHandle(
                emittedPlotStyleHandle, hasEmittedPlotStyleHandle)
            || !hasEmittedPlotStyleHandle
            || emittedPlotStyleHandle != rawPlaceholder.handle
            || emittedPlotStyleType == readback.headerC.vars.end()
            || emittedPlotStyleType->second == nullptr
            || emittedPlotStyleType->second->type() != DRW_Variant::INTEGER
            || emittedPlotStyleType->second->content.i != 3)
            return fail("HEADER CEPSNID was not remapped to the emitted default PLACEHOLDER");
        if (outputRootEntry == readback.namedObjectDictionary.m_entries.end()
            || outputCanonicalRootEntryCount != 1u
            || readback.namedObjectDictionary.parentHandle != 0u
            || outputRootEntry->m_handle != dictionary.handle
            || dictionary.parentHandle
                != readback.namedObjectDictionary.handle
            || dictionary.m_defaultEntryHandle != rawPlaceholder.handle
            || rawPlaceholder.parentHandle != dictionary.handle)
            return fail("dictionary-default root/default/owner handles changed across round-trip");

        std::vector<std::uint32_t> emittedReactors;
        std::vector<std::uint32_t> emittedOwners;
        if (!collectPlaceholderLinks(rawPlaceholder, emittedReactors,
                                     emittedOwners)
            || emittedReactors != std::vector<std::uint32_t>{dictionary.handle}
            || emittedOwners != std::vector<std::uint32_t>{dictionary.handle})
            return fail("PLACEHOLDER reactor and owner handles were not both remapped to the emitted WDFLT");

        const auto classCount = [&readback](const std::string& recordName) {
            const auto found = std::find_if(
                readback.dxfClasses.begin(), readback.dxfClasses.end(),
                [&recordName](const DRW_Class& cls) {
                    return cls.recName == recordName;
                });
            return found == readback.dxfClasses.end()
                ? -1 : found->instanceCount;
        };
        if (classCount("DICTIONARYWDFLT") != 1
            || classCount("ACDBPLACEHOLDER") != 1)
            return fail("dictionary-default output CLASS instance counts are not exact");

        std::vector<std::pair<std::string, std::string>> objectRecordOrder;
        if (!readDxfObjectsRecordOrder(output, binary, objectRecordOrder)
            || objectRecordOrder.empty()
            || objectRecordOrder.front().first != "DICTIONARY"
            || objectRecordOrder.front().second
                != std::to_string(readback.namedObjectDictionary.handle))
            return fail("dictionary-default output did not emit the actual NOD first");
        const auto objectRecordIndex = [&objectRecordOrder](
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
        const std::size_t dictionaryIndex = objectRecordIndex(
            "DICTIONARYWDFLT", dictionary.handle);
        const std::size_t placeholderIndex = objectRecordIndex(
            "ACDBPLACEHOLDER", rawPlaceholder.handle);
        if (dictionaryIndex == objectRecordOrder.size()
            || placeholderIndex == objectRecordOrder.size()
            || dictionaryIndex >= placeholderIndex)
            return fail("default PLACEHOLDER was emitted before its owning DICTIONARYWDFLT");
    }

    return verifyTypedDwgDictionaryDefault(directory);
}

void populateExtensionChain(dx_data& data, std::size_t count, bool wide = false) {
    DRW_LType lineType;
    lineType.name = "ByLayer";
    lineType.handle = 0x101u;
    lineType.xDictHandle = 0x201u;
    data.lineTypes.push_back(lineType);
    for (std::size_t i = 0; i < count; ++i) {
        DRW_Dictionary dictionary;
        dictionary.handle = static_cast<std::uint32_t>(0x201u + i);
        dictionary.parentHandle = i == 0 ? 0x101u
            : (wide ? 0x201u : dictionary.handle - 1u);
        if (wide && i == 0) {
            for (std::size_t j = 1; j < count; ++j)
                dictionary.m_entries.push_back({"LEAF_" + std::to_string(j),
                    static_cast<std::uint32_t>(0x201u + j)});
        } else if (!wide && i + 1u < count) {
            dictionary.m_entries.push_back({"NEXT", dictionary.handle + 1u});
        }
        data.dictionaries.push_back(dictionary);
    }
}

void populateVisualStyleGraph(dx_data& data, bool addStyleToRoot = true) {
    data.hasNamedObjectDictionary = true;
    data.namedObjectDictionary.handle = 0xCu;
    data.namedObjectDictionary.name = "NOD";
    data.namedObjectDictionary.m_entries.push_back(
        {"ACAD_VISUALSTYLE", 0x700u});

    DRW_Dictionary styles;
    styles.handle = 0x700u;
    styles.parentHandle = 0xCu;
    if (addStyleToRoot) {
        // Deliberately non-monotonic entry order relative to source handles.
        styles.m_entries.push_back({"SECOND_STYLE", 0x80u});
        styles.m_entries.push_back({"CUSTOM_STYLE", 0x1Cu});
    }
    data.dictionaries.push_back(styles);

    DRW_VisualStyle style;
    style.handle = 0x1Cu; // Deliberately collides with a fixed writer handle.
    style.parentHandle = styles.handle;
    style.name = "CUSTOM_STYLE";
    style.desc = "generated visual style";
    style.type = 24;
    data.visualStyles.push_back(style);

    DRW_VisualStyle secondStyle;
    secondStyle.handle = 0x80u;
    secondStyle.parentHandle = styles.handle;
    secondStyle.desc = "second generated visual style";
    secondStyle.type = 25;
    data.visualStyles.push_back(secondStyle);

    DRW_RawDxfObject rawStyle;
    rawStyle.name = "VISUALSTYLE";
    rawStyle.handle = style.handle;
    rawStyle.parentHandle = style.parentHandle;
    rawStyle.groups = {
        DRW_Variant(5, std::string("1C")),
        DRW_Variant(330, std::string("700")),
        DRW_Variant(100, std::string("AcDbVisualStyle")),
        DRW_Variant(2, std::string("CUSTOM_STYLE")),
        DRW_Variant(70, std::int32_t(24)),
        DRW_Variant(71, std::int32_t(3)),
        DRW_Variant(40, 0.75)};
    data.rawVisualStyleObjects.push_back(std::move(rawStyle));

    DRW_RawDxfObject rawSecondStyle;
    rawSecondStyle.name = "VISUALSTYLE";
    rawSecondStyle.handle = secondStyle.handle;
    rawSecondStyle.parentHandle = secondStyle.parentHandle;
    rawSecondStyle.groups = {
        DRW_Variant(5, std::string("80")),
        DRW_Variant(330, std::string("700")),
        DRW_Variant(100, std::string("AcDbVisualStyle")),
        DRW_Variant(2, std::string("SECOND_STYLE")),
        DRW_Variant(70, std::int32_t(25)),
        DRW_Variant(71, std::int32_t(4)),
        DRW_Variant(40, 0.5)};
    data.rawVisualStyleObjects.push_back(std::move(rawSecondStyle));

    DRW_Vport vport;
    vport.name = "*ACTIVE";
    vport.visualStyleHandle = style.handle;
    data.VPorts.push_back(vport);

    DRW_View view;
    view.name = "STYLE_VIEW";
    view.m_visualStyleHandle = secondStyle.handle;
    data.views.push_back(view);

    auto* viewport = new DRW_Viewport();
    viewport->visualStyleHandle = style.handle;
    data.mBlock->ent.push_back(viewport);
}

void populateTypedAc1024VisualStyleGraph(dx_data& data) {
    data.sourceFormat = dx_source_format::DWG;
    data.sourceVersion = DRW::AC1024;
    data.importGeneration = 1u;
    data.dwgReadOutcome.attempted = true;
    data.dwgReadOutcome.operationSucceeded = true;
    data.dwgReadOutcome.sourceVersion = DRW::AC1024;
    data.hasNamedObjectDictionary = true;
    data.namedObjectDictionary.handle = 0xCu;
    data.namedObjectDictionary.name = "NOD";
    data.namedObjectDictionary.m_entries.push_back(
        {"ACAD_VISUALSTYLE", 0x700u});

    DRW_Dictionary styles;
    styles.handle = 0x700u;
    styles.parentHandle = data.namedObjectDictionary.handle;
    styles.m_entries.push_back({"GENERATED_STYLE", 0x520u});
    data.dictionaries.push_back(styles);

    DRW_VisualStyle style;
    style.handle = 0x520u;
    style.parentHandle = styles.handle;
    style.setDwgCommonObjectState(1, 1u, false);
    style.reactorHandles.push_back(styles.handle);
    style.desc = "Generated AC1024 VisualStyle";
    style.type = 8;
    style.m_bodyDecoded = true;
    style.m_body.extLightingModel = 2;
    style.m_body.faceLightingModel = 2;
    style.m_body.faceLightingQuality = 2;
    style.m_body.faceColorMode = 1;
    style.m_body.faceModifier = 0;
    style.m_body.faceOpacity = 0.625;
    style.m_body.faceSpecular = 4.5;
    style.m_body.faceMonoColor = 256;
    style.m_body.edgeModel = 1;
    style.m_body.edgeStyle = 0;
    style.m_body.edgeIntersectionColor = 7;
    style.m_body.edgeObscuredColor = 256;
    style.m_body.edgeObscuredLtype = 1;
    style.m_body.edgeIntersectionLtype = 1;
    style.m_body.edgeCreaseAngle = 0.75;
    style.m_body.edgeModifier = 3;
    style.m_body.edgeColor = 7;
    style.m_body.edgeOpacity = 0.875;
    style.m_body.edgeWidth = 1;
    style.m_body.edgeOverhang = 2;
    style.m_body.edgeJitter = 3;
    style.m_body.edgeSilhouetteColor = 256;
    style.m_body.edgeSilhouetteWidth = 4;
    style.m_body.edgeHaloGap = 5;
    style.m_body.edgeIsolines = 6;
    style.m_body.edgeDoHidePrecision = true;
    style.m_body.displaySettings = 7;
    style.m_body.displayBrightness = 8.5;
    style.m_body.displayShadowType = 1;
    DRW_VisualStyleEncoding& encoding = style.m_body.m_encoding;
    encoding.companionCount = 28u;
    encoding.colorCount = 5u;
    encoding.hasSourceIsolines = true;
    encoding.sourceIsolines = 6;
    for (std::size_t index = 0u; index < encoding.companionCount; ++index)
        encoding.companions[index] =
            static_cast<std::uint16_t>(index % 2u);
    const std::array<std::uint32_t, 5> rawColors{{
        0xC2FFFFFFu, 0xC3000007u, 0xC8000000u,
        0xC2787878u, 0xC3000007u}};
    for (std::size_t index = 0u; index < encoding.colorCount; ++index) {
        DRW_VisualStyleColor& color = encoding.colors[index];
        color.present = true;
        color.modern = true;
        color.rawIndex = 0u;
        color.rawRgb = rawColors[index];
        color.normalizedIndex = index == 2u ? 256
            : ((rawColors[index] >> 24u) == 0xC2u ? 256 : 7);
    }
    dx_iface capture;
    capture.cData = &data;
    capture.addVisualStyle(style);

    dx_visualStyleImportReceipt& receipt = data.visualStyleImport;
    receipt.generation = 1u;
    receipt.sourceFormat = dx_source_format::DWG;
    receipt.sourceVersion = DRW::AC1024;
    receipt.visualStyleBegin = 0u;
    receipt.visualStyleEnd = data.visualStyles.size();
    receipt.rawVisualStyleBegin = 0u;
    receipt.rawVisualStyleEnd = data.rawVisualStyleObjects.size();
    receipt.typedRetainedRecords = data.visualStyleTypedRetainedRecords;
    receipt.typedRetainedBytes = data.visualStyleTypedRetainedBytes;
    receipt.successful = true;
}

bool ac1024VisualStyleExtensionProfileControls() {
    dx_data data;
    populateTypedAc1024VisualStyleGraph(data);
    DRW_VisualStyle& style = data.visualStyles.front();
    style.setDwgCommonObjectState(1, 0u, false);
    style.xDictHandle = 0x701u;

    DRW_Dictionary extension;
    extension.reset();
    extension.handle = style.xDictHandle;
    extension.parentHandle = style.handle;
    extension.cloning = 1;
    extension.hardOwner = 1;
    extension.setDwgCommonObjectState(0, 1u, false);
    extension.m_entries.push_back({"ACAD_XREC_ROUNDTRIP", 0x702u});
    data.dictionaries.push_back(extension);

    DRW_XRecord record;
    record.handle = 0x702u;
    record.parentHandle = extension.handle;
    record.m_cloning = 1;
    record.setDwgCommonObjectState(1, 1u, false);
    record.reactorHandles.push_back(extension.handle);
    for (int i = 0; i < 126; ++i)
        record.m_dataEntries.emplace_back(90, i);
    data.xRecords.push_back(record);
    DxIfaceStandardDwgCaptureTestAccess::seedVisualStyleProfileFrame(
        data, extension.handle, DRW_Dictionary::kDwgFixedType);
    DxIfaceStandardDwgCaptureTestAccess::seedVisualStyleProfileFrame(
        data, record.handle, 79);
    if (!data.hasCompleteAc1024VisualStyleSourceProfile())
        return fail("generated AC1024 VisualStyle extension graph was refused");

    data.xRecords.front().parentHandle = 0u;
    if (data.hasCompleteAc1024VisualStyleSourceProfile())
        return fail("VisualStyle extension accepted an invalid XRecord owner");
    data.xRecords.front().parentHandle = extension.handle;
    data.dictionaries.back().m_entries.front().m_name = "WRONG_KEY";
    if (data.hasCompleteAc1024VisualStyleSourceProfile())
        return fail("VisualStyle extension accepted an invalid dictionary key");
    data.dictionaries.back().m_entries.front().m_name = "ACAD_XREC_ROUNDTRIP";
    data.xRecords.front().m_dataEntries.pop_back();
    if (data.hasCompleteAc1024VisualStyleSourceProfile())
        return fail("VisualStyle extension accepted an incomplete XRecord");
    data.xRecords.front().m_dataEntries.emplace_back(90, 125);
    DxIfaceStandardDwgCaptureTestAccess::eraseVisualStyleProfileFrame(
        data, record.handle);
    if (data.hasCompleteAc1024VisualStyleSourceProfile())
        return fail("VisualStyle extension accepted an absent source frame");
    DxIfaceStandardDwgCaptureTestAccess::seedVisualStyleProfileFrame(
        data, record.handle, 79);
    if (!data.hasCompleteAc1024VisualStyleSourceProfile())
        return fail("restored VisualStyle extension profile was refused");
    return true;
}

void populateTypedAc1021VisualStyleGraph(dx_data& data) {
    data.sourceFormat = dx_source_format::DWG;
    data.sourceVersion = DRW::AC1021;
    data.importGeneration = 1u;
    data.dwgReadOutcome.attempted = true;
    data.dwgReadOutcome.operationSucceeded = true;
    data.dwgReadOutcome.sourceVersion = DRW::AC1021;
    data.hasNamedObjectDictionary = true;
    data.namedObjectDictionary.handle = 0xCu;
    data.namedObjectDictionary.name = "NOD";
    data.namedObjectDictionary.m_entries.push_back(
        {"ACAD_VISUALSTYLE", 0x700u});

    DRW_Dictionary styles;
    styles.handle = 0x700u;
    styles.parentHandle = data.namedObjectDictionary.handle;
    styles.m_entries.push_back({"GENERATED_STYLE", 0x520u});
    data.dictionaries.push_back(styles);

    DRW_VisualStyle style;
    style.handle = 0x520u;
    style.parentHandle = styles.handle;
    style.setDwgCommonObjectState(1, 1u, false);
    style.reactorHandles.push_back(styles.handle);
    style.desc = "Generated AC1021 VisualStyle";
    style.type = 8;
    style.m_bodyDecoded = true;
    style.m_body.faceLightingModel = 2;
    style.m_body.faceLightingQuality = 2;
    style.m_body.faceColorMode = 1;
    style.m_body.faceModifier = 3;
    style.m_body.faceOpacity = 0.625;
    style.m_body.faceSpecular = 4.5;
    style.m_body.faceMonoColor = 256;
    style.m_body.edgeModel = 1;
    style.m_body.edgeStyle = 0;
    style.m_body.edgeIntersectionColor = 7;
    style.m_body.edgeObscuredColor = 257;
    style.m_body.edgeObscuredLtype = 1;
    style.m_body.edgeIntersectionLtype = 2;
    style.m_body.edgeCreaseAngle = 0.75;
    style.m_body.edgeModifier = 3;
    style.m_body.edgeColor = 7;
    style.m_body.edgeOpacity = 0.875;
    style.m_body.edgeWidth = 1;
    style.m_body.edgeOverhang = 2;
    style.m_body.edgeJitter = 3;
    style.m_body.edgeSilhouetteColor = 7;
    style.m_body.edgeSilhouetteWidth = 4;
    style.m_body.edgeHaloGap = 5;
    style.m_body.edgeIsolines = 6;
    style.m_body.edgeDoHidePrecision = true;
    style.m_body.edgeStyleApply = 2;
    style.m_body.displaySettings = 7;
    style.m_body.displayBrightness = 8.0;
    style.m_body.displayShadowType = 1;
    style.m_body.legacyReserved = 12.5;
    style.m_body.hasLegacyReserved = true;
    DRW_VisualStyleEncoding& encoding = style.m_body.m_encoding;
    encoding.colorCount = 5u;
    const std::array<std::uint32_t, 5> rawColors{{
        0xC2FFFFFFu, 0xC3000007u, 0xC8000000u,
        0xC2808080u, 0xC3000007u}};
    const std::array<int, 5> indices{{256, 7, 256, 256, 7}};
    const std::array<std::uint16_t, 5> cmcIndices{{5u, 7u, 0u, 7u, 7u}};
    for (std::size_t index = 0u; index < encoding.colorCount; ++index) {
        DRW_VisualStyleColor& color = encoding.colors[index];
        color.present = true;
        color.modern = true;
        color.rawIndex = 0u;
        color.cmcIndex = cmcIndices[index];
        color.rawRgb = rawColors[index];
        color.normalizedIndex = indices[index];
    }
    dx_iface capture;
    capture.cData = &data;
    capture.addVisualStyle(style);

    dx_visualStyleImportReceipt& receipt = data.visualStyleImport;
    receipt.generation = 1u;
    receipt.sourceFormat = dx_source_format::DWG;
    receipt.sourceVersion = DRW::AC1021;
    receipt.visualStyleBegin = 0u;
    receipt.visualStyleEnd = data.visualStyles.size();
    receipt.rawVisualStyleBegin = 0u;
    receipt.rawVisualStyleEnd = data.rawVisualStyleObjects.size();
    receipt.typedRetainedRecords = data.visualStyleTypedRetainedRecords;
    receipt.typedRetainedBytes = data.visualStyleTypedRetainedBytes;
    receipt.successful = true;
}

bool typedAc1021VisualStyleWriterRoundTrip(
        const std::filesystem::path& directory) {
    std::filesystem::create_directories(directory);
    for (const bool binary : {false, true}) {
        const auto output = directory / (binary
            ? "typed-visual-style-ac1021-binary.dxf"
            : "typed-visual-style-ac1021-ascii.dxf");
        dx_data data;
        populateTypedAc1021VisualStyleGraph(data);
        if (!data.hasCompleteAc1021VisualStyleSourceProfile())
            return fail("generated AC1021 VisualStyle source profile was not admitted");
        dx_iface writer;
        if (!writer.fileExport(output.string(), DRW::AC1021, binary, &data,
                               false, false,
                               dx_dxfSourceTextPolicy::Compatible,
                               DRW::DxfTextWritePolicy::Compatible,
                               dx_dxfProxyGraphicsPolicy::Compatible,
                               dx_dwgReadCompletenessPolicy::Legacy))
            return fail("typed AC1021 VisualStyle did not export: "
                + writer.extensionGraphFailureDetail());

        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(output.string(), &readback, false)
            || readback.visualStyles.size() != 1u
            || readback.rawVisualStyleObjects.size() != 1u)
            return fail("typed AC1021 VisualStyle did not reimport as one typed/raw pair");
        const DRW_RawDxfObject& raw = readback.rawVisualStyleObjects.front();
        const auto groupIndex = [&raw](int code) {
            for (std::size_t index = 0u; index < raw.groups.size(); ++index)
                if (raw.groups[index].code() == code)
                    return index;
            return raw.groups.size();
        };
        if (raw.m_version != DRW::AC1021
            || groupIndex(174) == raw.groups.size()
            || groupIndex(45) == raw.groups.size()
            || raw.groups[groupIndex(174)].i_val() != 2
            || raw.groups[groupIndex(45)].d_val() != 12.5
            || groupIndex(63) == raw.groups.size()
            || raw.groups[groupIndex(63)].i_val() != 7
            || groupIndex(421) == raw.groups.size()
            || raw.groups[groupIndex(421)].i64_val() != 0xC2FFFFFFu
            || groupIndex(66) == raw.groups.size()
            || raw.groups[groupIndex(66)].i_val() != 9
            || groupIndex(424) == raw.groups.size()
            || raw.groups[groupIndex(424)].i64_val() != 0xC2808080u)
            return fail("AC1021 VisualStyle legacy fields or CMC extension changed on readback");
        const DRW_VisualStyle& typed = readback.visualStyles.front();
        if (typed.m_body.edgeStyleApply != 2)
            return fail("AC1021 VisualStyle typed edgeStyleApply changed on readback");
        if (!typed.m_body.hasLegacyReserved
            || typed.m_body.legacyReserved != 12.5)
            return fail("AC1021 VisualStyle typed reserved double changed on readback");

        const std::string sentinel = "preserve on rejected AC1021 CMC\n";
        { std::ofstream existing(output, std::ios::binary | std::ios::trunc);
          existing << sentinel; }
        DRW_VisualStyle& mutableStyle = data.visualStyles.front();
        const std::uint32_t savedRgb =
            mutableStyle.m_body.m_encoding.colors[0].rawRgb;
        mutableStyle.m_body.m_encoding.colors[0].rawRgb = 0xC2A1B2C3u;
        if (writer.fileExport(output.string(), DRW::AC1021, binary, &data,
                false, false,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::Legacy))
            return fail("unqualified AC1021 CMC color was emitted");
        std::ifstream sentinelInput(output, std::ios::binary);
        const std::string retained{
            std::istreambuf_iterator<char>(sentinelInput),
            std::istreambuf_iterator<char>()};
        if (retained != sentinel)
            return fail("rejected AC1021 CMC color replaced the prior destination");
        mutableStyle.m_body.m_encoding.colors[0].rawRgb = savedRgb;
        if (!writer.fileExport(output.string(), DRW::AC1021, binary, &data,
                false, false,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::Legacy))
            return fail("corrected AC1021 VisualStyle retry failed");
        dx_data retryReadback;
        dx_iface retryReader;
        if (!retryReader.fileImport(output.string(), &retryReadback, false)
            || retryReadback.visualStyles.size() != 1u
            || retryReadback.rawVisualStyleObjects.size() != 1u)
            return fail("corrected AC1021 VisualStyle retry did not read back");
    }
    return true;
}

bool physicalAc1021VisualStyleOutput(const std::filesystem::path& sourcePath,
                                    const std::filesystem::path& directory) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false))
        return fail("physical AC1021 VisualStyle source failed ordinary import");
    if (source.sourceVersion != DRW::AC1021
        || source.visualStyles.size() != 16u
        || !source.hasCompleteAc1021VisualStyleSourceProfile()) {
        std::cerr << "physical VISUALSTYLE diagnostic: version="
                  << source.sourceVersion << " count="
                  << source.visualStyles.size() << " complete="
                  << source.hasCompleteAc1021VisualStyleSourceProfile()
                  << " retained=" << source.visualStyleTypedRetainedRecords
                  << " bytes=" << source.visualStyleTypedRetainedBytes
                  << " receipt=" << source.visualStyleImport.typedRetainedRecords
                  << '/' << source.visualStyleImport.typedRetainedBytes
                  << " successful=" << source.visualStyleImport.successful
                  << " captureFailed=" << source.visualStyleImport.typedCaptureFailed
                  << '\n';
        for (const DRW_VisualStyle& style : source.visualStyles)
            std::cerr << "style " << style.handle << " decoded="
                      << style.m_bodyDecoded << " colors="
                      << static_cast<int>(style.m_body.m_encoding.colorCount)
                      << " reserved=" << style.m_body.hasLegacyReserved << ':'
                      << style.m_body.legacyReserved << " companions="
                      << static_cast<int>(style.m_body.m_encoding.companionCount)
                      << " isolines="
                      << style.m_body.m_encoding.hasSourceIsolines
                      << " owner=" << style.parentHandle << " reactors="
                      << style.reactorHandles.size() << " xdict="
                      << style.xDictHandle << " xdictFlag="
                      << static_cast<unsigned>(style.extensionDictionaryFlag())
                      << " edgeIsolines=" << style.m_body.edgeIsolines
                      << " dataStorage=" << style.hasDataStorageBinaryData()
                      << " extData=" << style.extData.size()
                      << " appData=" << style.appData.size()
                      << " pendingApp=" << style.pendingAppIdResolutions.size()
                      << " pendingLayer=" << style.pendingLayerRefResolutions.size()
                      << '\n';
        if (!source.visualStyles.empty()) {
            for (const DRW_Variant* value : source.visualStyles.front().extData) {
                if (value == nullptr)
                    continue;
                std::cerr << "style EED code=" << value->code()
                          << " type=" << value->type();
                if (value->type() == DRW_Variant::STRING)
                    std::cerr << " string=" << value->c_str();
                else if (value->type() == DRW_Variant::INTEGER)
                    std::cerr << " int=" << value->i_val();
                else if (value->type() == DRW_Variant::INTEGER64)
                    std::cerr << " int64=" << value->i64_val();
                else if (value->type() == DRW_Variant::DOUBLE)
                    std::cerr << " double=" << value->d_val();
                std::cerr << '\n';
            }
            const DRW_VisualStyleEncoding& encoding =
                source.visualStyles.front().m_body.m_encoding;
            for (std::size_t index = 0u; index < encoding.colorCount; ++index) {
                const DRW_VisualStyleColor& color = encoding.colors[index];
                std::cerr << "color " << index << " present=" << color.present
                          << " modern=" << color.modern << " rawIndex="
                          << color.rawIndex << " rawRgb=0x" << std::hex
                          << color.rawRgb << std::dec << " method=0x"
                          << std::hex
                          << static_cast<unsigned>(color.rawRgb >> 24u)
                          << std::dec << " flags="
                          << static_cast<unsigned>(color.flags)
                          << " index=" << color.normalizedIndex << '\n';
            }
        }
        return fail("physical AC1021 VisualStyle source did not match the bounded profile");
    }

    std::uint32_t styleDictionaryHandle = 0u;
    std::size_t rootMatches = 0u;
    for (const DRW_Dictionary::Entry& entry :
         source.namedObjectDictionary.m_entries) {
        if (entry.m_name == "ACAD_VISUALSTYLE") {
            styleDictionaryHandle = entry.m_handle;
            ++rootMatches;
        }
    }
    const DRW_Dictionary* sourceStyleDictionary = nullptr;
    for (const DRW_Dictionary& dictionary : source.dictionaries) {
        if (dictionary.handle != styleDictionaryHandle)
            continue;
        sourceStyleDictionary = &dictionary;
    }
    if (rootMatches != 1u || sourceStyleDictionary == nullptr
        || sourceStyleDictionary->m_entries.size() != source.visualStyles.size())
        return fail("physical AC1021 VISUALSTYLE dictionary does not cover the typed source set");

    dx_data selected;
    selected.sourceFormat = dx_source_format::DWG;
    selected.sourceVersion = DRW::AC1021;
    selected.importGeneration = source.importGeneration;
    selected.dwgReadOutcome = source.dwgReadOutcome;
    selected.visualStyleImport = source.visualStyleImport;
    selected.visualStyleTypedRetainedRecords =
        source.visualStyleTypedRetainedRecords;
    selected.visualStyleTypedRetainedBytes =
        source.visualStyleTypedRetainedBytes;
    selected.visualStyles = source.visualStyles;
    selected.appIds = source.appIds;
    selected.hasNamedObjectDictionary = true;
    selected.namedObjectDictionary.handle = source.namedObjectDictionary.handle;
    selected.namedObjectDictionary.name = "NOD";
    selected.namedObjectDictionary.m_entries.push_back(
        {"ACAD_VISUALSTYLE", styleDictionaryHandle});
    DRW_Dictionary styleDictionary = *sourceStyleDictionary;
    selected.dictionaries.push_back(styleDictionary);
    if (!selected.hasCompleteAc1021VisualStyleSourceProfile())
        return fail("selected physical AC1021 VisualStyle profile lost source admission");

    std::filesystem::create_directories(directory);
    for (const bool binary : {false, true}) {
        const std::filesystem::path output = directory
            / (binary ? "physical-visual-style-ac1021-binary.dxf"
                      : "physical-visual-style-ac1021-ascii.dxf");
        dx_iface writer;
        if (!writer.fileExport(output.string(), DRW::AC1021, binary,
                &selected, false, false,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::Legacy))
            return fail("selected physical AC1021 VisualStyle output failed: "
                + writer.extensionGraphFailureDetail());
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(output.string(), &readback, false)
            || readback.visualStyles.size() != source.visualStyles.size()
            || readback.rawVisualStyleObjects.size()
                != source.visualStyles.size())
            return fail("selected physical AC1021 VisualStyle output did not reimport completely");
        for (const DRW_VisualStyle& original : source.visualStyles) {
            const auto found = std::find_if(readback.visualStyles.begin(),
                readback.visualStyles.end(), [&original](
                    const DRW_VisualStyle& candidate) {
                        return candidate.handle == original.handle;
                    });
            if (found == readback.visualStyles.end()
                || found->desc != original.desc
                || found->type != original.type
                || found->parentHandle != original.parentHandle
                || found->m_body.edgeStyleApply
                    != original.m_body.edgeStyleApply
                || found->m_body.hasLegacyReserved
                    != original.m_body.hasLegacyReserved
                || found->m_body.legacyReserved
                    != original.m_body.legacyReserved)
                return fail("physical AC1021 VisualStyle field or owner changed on output readback");
        }
    }

    class LateVisualStyleMutation final : public dx_iface {
    public:
        bool mutateAfterObjects{false};
        std::uint32_t targetHandle{0u};

        void writeObjects() override {
            dx_iface::writeObjects();
            if (!mutateAfterObjects || cData == nullptr)
                return;
            const auto found = std::find_if(cData->visualStyles.begin(),
                cData->visualStyles.end(), [this](const DRW_VisualStyle& row) {
                    return row.handle == targetHandle;
                });
            if (found != cData->visualStyles.end())
                found->desc += " late-mutation";
        }
    };

    const DRW_VisualStyle originalStyle = source.visualStyles.front();
    const std::filesystem::path retryPath = directory
        / "physical-visual-style-ac1021-rollback-retry.dxf";
    const std::string sentinel = "VISUALSTYLE destination sentinel\n";
    { std::ofstream existing(retryPath, std::ios::binary | std::ios::trunc);
      existing << sentinel; }
    LateVisualStyleMutation retryWriter;
    retryWriter.targetHandle = originalStyle.handle;
    retryWriter.mutateAfterObjects = true;
    const auto exportSelected = [&]() {
        return retryWriter.fileExport(
            retryPath.string(), DRW::AC1021, false, &selected, false, false,
            dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::Compatible,
            dx_dwgReadCompletenessPolicy::Legacy);
    };
    if (exportSelected())
        return fail("late physical VISUALSTYLE mutation was accepted");
    { std::ifstream preserved(retryPath, std::ios::binary);
      const std::string bytes{std::istreambuf_iterator<char>(preserved), {}};
      if (bytes != sentinel)
          return fail("rejected physical VISUALSTYLE mutation replaced the destination"); }
    const auto restore = std::find_if(selected.visualStyles.begin(),
        selected.visualStyles.end(), [&originalStyle](const DRW_VisualStyle& row) {
            return row.handle == originalStyle.handle;
        });
    if (restore == selected.visualStyles.end())
        return fail("physical VISUALSTYLE mutation target disappeared");
    *restore = originalStyle;
    retryWriter.mutateAfterObjects = false;
    if (!exportSelected())
        return fail("restored physical VISUALSTYLE source could not retry on the same adapter");
    dx_data retryReadback;
    dx_iface retryReader;
    if (!retryReader.fileImport(retryPath.string(), &retryReadback, false)
        || retryReadback.visualStyles.size() != source.visualStyles.size()
        || retryReadback.rawVisualStyleObjects.size() != source.visualStyles.size())
        return fail("physical VISUALSTYLE same-adapter retry did not read back all typed/raw records");
    const auto retryStyle = std::find_if(retryReadback.visualStyles.begin(),
        retryReadback.visualStyles.end(), [&originalStyle](const DRW_VisualStyle& row) {
            return row.handle == originalStyle.handle;
        });
    if (retryStyle == retryReadback.visualStyles.end()
        || retryStyle->desc != originalStyle.desc
        || retryStyle->type != originalStyle.type
        || retryStyle->parentHandle != originalStyle.parentHandle
        || originalStyle.reactorHandles.size() != 1u
        || originalStyle.reactorHandles.front() != originalStyle.parentHandle
        || retryStyle->reactorHandles.size() != 1u
        || retryStyle->reactorHandles.front() != retryStyle->parentHandle)
        return fail("physical VISUALSTYLE retry changed the selected record identity or fields");

    return true;
}

bool physicalVisualStyleExtensionGraphOutput(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& directory) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || (source.sourceVersion != DRW::AC1021
            && source.sourceVersion != DRW::AC1024)
        || source.visualStyles.size()
            != (source.sourceVersion == DRW::AC1021 ? 25u : 24u)
        || !source.hasCompleteDwgVisualStyleSourceProfile())
        return fail("DWG VisualStyle extension graph did not match its source profile");

    const DRW_Dictionary* styleDictionary = nullptr;
    std::uint32_t styleDictionaryHandle = 0u;
    std::size_t rootMatches = 0u;
    for (const DRW_Dictionary::Entry& entry :
         source.namedObjectDictionary.m_entries) {
        if (entry.m_name != "ACAD_VISUALSTYLE")
            continue;
        styleDictionaryHandle = entry.m_handle;
        ++rootMatches;
    }
    for (const DRW_Dictionary& dictionary : source.dictionaries)
        if (dictionary.handle == styleDictionaryHandle)
            styleDictionary = &dictionary;
    if (rootMatches != 1u || styleDictionary == nullptr
        || styleDictionary->m_entries.size() != source.visualStyles.size())
        return fail("DWG VisualStyle root dictionary was not complete");

    dx_data selected;
    selected.sourceFormat = source.sourceFormat;
    selected.sourceVersion = source.sourceVersion;
    selected.importGeneration = source.importGeneration;
    selected.dwgReadOutcome = source.dwgReadOutcome;
    selected.visualStyleImport = source.visualStyleImport;
    selected.visualStyleTypedRetainedRecords =
        source.visualStyleTypedRetainedRecords;
    selected.visualStyleTypedRetainedBytes =
        source.visualStyleTypedRetainedBytes;
    selected.visualStyles = source.visualStyles;
    selected.appIds = source.appIds;
    selected.hasNamedObjectDictionary = true;
    selected.namedObjectDictionary.handle = source.namedObjectDictionary.handle;
    selected.namedObjectDictionary.name = "NOD";
    selected.namedObjectDictionary.m_entries.push_back(
        {"ACAD_VISUALSTYLE", styleDictionaryHandle});
    selected.dictionaries.push_back(*styleDictionary);

    std::set<std::uint32_t> standardFrameHandles;
    for (const DRW_VisualStyle& style : source.visualStyles) {
        if (style.xDictHandle == 0u)
            return fail("AC1021 source profile unexpectedly omitted a style XDictionary");
        const auto extension = std::find_if(source.dictionaries.begin(),
            source.dictionaries.end(), [&style](const DRW_Dictionary& row) {
                return row.handle == style.xDictHandle;
            });
        if (extension == source.dictionaries.end()
            || extension->m_entries.size() != 1u)
            return fail("DWG VisualStyle XDictionary is missing its single entry");
        const std::uint32_t recordHandle = extension->m_entries.front().m_handle;
        const auto record = std::find_if(source.xRecords.begin(),
            source.xRecords.end(), [recordHandle](const DRW_XRecord& row) {
                return row.handle == recordHandle;
            });
        if (record == source.xRecords.end())
            return fail("DWG VisualStyle XDictionary target XRecord is missing");
        selected.dictionaries.push_back(*extension);
        selected.xRecords.push_back(*record);
        standardFrameHandles.insert(extension->handle);
        standardFrameHandles.insert(record->handle);
    }
    DxIfaceStandardDwgCaptureTestAccess::retainStandardFrames(
        source, selected, standardFrameHandles);
    if (!selected.hasCompleteDwgVisualStyleSourceProfile())
        return fail("selected DWG VisualStyle extension graph lost source admission");

    // Profile admission must fail on broken graph roles before serialization.
    const std::uint32_t savedOwner = selected.xRecords.front().parentHandle;
    selected.xRecords.front().parentHandle = 0u;
    if (selected.hasCompleteDwgVisualStyleSourceProfile())
        return fail("VisualStyle extension XRecord with wrong owner was admitted");
    selected.xRecords.front().parentHandle = savedOwner;
    const std::string savedKey = selected.dictionaries.back().m_entries.front().m_name;
    selected.dictionaries.back().m_entries.front().m_name = "WRONG_KEY";
    if (selected.hasCompleteDwgVisualStyleSourceProfile())
        return fail("VisualStyle extension dictionary with wrong key was admitted");
    selected.dictionaries.back().m_entries.front().m_name = savedKey;
    if (!selected.hasCompleteDwgVisualStyleSourceProfile())
        return fail("restored VisualStyle extension graph did not regain admission");

    std::filesystem::create_directories(directory);
    for (const bool binary : {false, true}) {
        const auto output = directory / (binary
            ? "physical-visual-style-xdict-binary.dxf"
            : "physical-visual-style-xdict-ascii.dxf");
        dx_iface writer;
        if (!writer.fileExport(output.string(), source.sourceVersion, binary,
                &selected, false, false,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::Legacy))
            return fail("DWG VisualStyle extension graph output failed: "
                + writer.extensionGraphFailureDetail());
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(output.string(), &readback, false)
            || readback.visualStyles.size() != selected.visualStyles.size()
            || readback.dictionaries.size()
                != selected.dictionaries.size() + 1u
            || readback.xRecords.size() != selected.xRecords.size())
            return fail("DWG VisualStyle extension graph readback was incomplete: styles="
                + std::to_string(readback.visualStyles.size()) + "/"
                + std::to_string(selected.visualStyles.size()) + " dictionaries="
                + std::to_string(readback.dictionaries.size()) + "/"
                + std::to_string(selected.dictionaries.size()) + " xrecords="
                + std::to_string(readback.xRecords.size()) + "/"
                + std::to_string(selected.xRecords.size()));
        std::uint32_t outputStyleDictionary = 0u;
        std::size_t outputRootMatches = 0u;
        for (const DRW_Dictionary::Entry& entry :
             readback.namedObjectDictionary.m_entries) {
            if (entry.m_name == "ACAD_VISUALSTYLE") {
                outputStyleDictionary = entry.m_handle;
                ++outputRootMatches;
            }
        }
        if (!readback.hasNamedObjectDictionary || outputRootMatches != 1u
            || outputStyleDictionary == 0u
            || outputStyleDictionary == DRW::NoHandle)
            return fail("DWG VisualStyle NOD root edge is missing or ambiguous");
        for (const DRW_VisualStyle& original : selected.visualStyles) {
            const auto found = std::find_if(readback.visualStyles.begin(),
                readback.visualStyles.end(), [&original](
                    const DRW_VisualStyle& candidate) {
                        return candidate.handle == original.handle;
                    });
            if (found == readback.visualStyles.end()
                || original.parentHandle != styleDictionaryHandle
                || found->parentHandle != outputStyleDictionary
                || found->xDictHandle != original.xDictHandle
                || original.reactorHandles.size() != 1u
                || original.reactorHandles.front() != styleDictionaryHandle
                || found->reactorHandles.size() != 1u
                || found->reactorHandles.front() != outputStyleDictionary
                || found->m_body.edgeStyleApply != original.m_body.edgeStyleApply
                || found->m_body.legacyReserved != original.m_body.legacyReserved
                || found->extData.size() != original.extData.size())
                return fail("DWG VisualStyle extension owner/body changed on readback handle="
                    + std::to_string(original.handle) + " owner="
                    + std::to_string(found == readback.visualStyles.end()
                        ? 0u : found->parentHandle) + "/"
                    + std::to_string(original.parentHandle) + " xdict="
                    + std::to_string(found == readback.visualStyles.end()
                        ? 0u : found->xDictHandle) + "/"
                    + std::to_string(original.xDictHandle) + " eed="
                    + std::to_string(found == readback.visualStyles.end()
                        ? 0u : found->extData.size()) + "/"
                    + std::to_string(original.extData.size()));
            for (std::size_t index = 0u; index < original.extData.size(); ++index) {
                const DRW_Variant* expected = original.extData[index];
                const DRW_Variant* actual = found->extData[index];
                if (expected == nullptr || actual == nullptr
                    || actual->code() != expected->code()
                    || actual->type() != expected->type())
                    return fail("DWG VisualStyle EED group shape changed on readback");
                if ((expected->type() == DRW_Variant::STRING
                        && std::string(actual->c_str()) != expected->c_str())
                    || (expected->type() == DRW_Variant::INTEGER
                        && actual->i_val() != expected->i_val()))
                    return fail("DWG VisualStyle EED value changed on readback");
            }
            if (!original.extData.empty()) {
                const auto raw = std::find_if(readback.rawVisualStyleObjects.begin(),
                    readback.rawVisualStyleObjects.end(), [&found](const DRW_RawDxfObject& carrier) {
                        return carrier.handle == found->handle;
                    });
                if (raw == readback.rawVisualStyleObjects.end())
                    return fail("DWG VisualStyle XDATA ordering needs the raw output record");
                const auto isXdata = [](const DRW_Variant& group) {
                    return group.code() >= 1000 && group.code() <= 1071;
                };
                const auto start = std::find_if(raw->groups.begin(), raw->groups.end(), isXdata);
                if (start == raw->groups.end() || start->code() != 1001
                    || !std::all_of(start, raw->groups.end(), isXdata))
                    return fail("DWG VisualStyle XDATA must follow all definition groups");
            }
        }
        for (const DRW_Dictionary& original : selected.dictionaries) {
            const std::uint32_t expectedHandle =
                original.handle == styleDictionaryHandle
                ? outputStyleDictionary : original.handle;
            const auto found = std::find_if(readback.dictionaries.begin(),
                readback.dictionaries.end(), [expectedHandle](
                    const DRW_Dictionary& candidate) {
                        return candidate.handle == expectedHandle;
                    });
            if (found == readback.dictionaries.end()
                || found->parentHandle != (original.handle == styleDictionaryHandle
                    ? readback.namedObjectDictionary.handle
                    : original.parentHandle)
                || found->cloning != original.cloning
                || found->hardOwner != original.hardOwner
                || found->xDictHandle != original.xDictHandle
                || found->reactorHandles != original.reactorHandles
                || found->m_entries.size() != original.m_entries.size())
                return fail("DWG VisualStyle dictionary owner or entry count changed");
            for (std::size_t index = 0u; index < original.m_entries.size(); ++index)
                if (found->m_entries[index].m_name
                        != original.m_entries[index].m_name
                    || found->m_entries[index].m_handle
                        != original.m_entries[index].m_handle)
                    return fail("DWG VisualStyle dictionary edge changed on readback");
        }
        for (const DRW_XRecord& original : selected.xRecords) {
            const auto found = std::find_if(readback.xRecords.begin(),
                readback.xRecords.end(), [&original](
                    const DRW_XRecord& candidate) {
                        return candidate.handle == original.handle;
                    });
            if (found == readback.xRecords.end()
                || found->parentHandle != original.parentHandle
                || found->m_cloning != original.m_cloning
                || found->xDictHandle != original.xDictHandle
                || found->reactorHandles != original.reactorHandles
                || found->m_handleValues != original.m_handleValues
                || found->extData.size() != original.extData.size()
                || found->m_dataEntries.size() != original.m_dataEntries.size())
                return fail("DWG VisualStyle XRecord common/payload shape changed handle="
                    + std::to_string(original.handle) + " owner="
                    + std::to_string(found == readback.xRecords.end()
                        ? 0u : found->parentHandle) + "/"
                    + std::to_string(original.parentHandle) + " clone="
                    + std::to_string(found == readback.xRecords.end()
                        ? 0 : found->m_cloning) + "/"
                    + std::to_string(original.m_cloning) + " xdict="
                    + std::to_string(found == readback.xRecords.end()
                        ? 0u : found->xDictHandle) + "/"
                    + std::to_string(original.xDictHandle) + " reactors="
                    + std::to_string(found == readback.xRecords.end()
                        ? 0u : found->reactorHandles.size()) + "/"
                    + std::to_string(original.reactorHandles.size()) + " handles="
                    + std::to_string(found == readback.xRecords.end()
                        ? 0u : found->m_handleValues.size()) + "/"
                    + std::to_string(original.m_handleValues.size()) + " eed="
                    + std::to_string(found == readback.xRecords.end()
                        ? 0u : found->extData.size()) + "/"
                    + std::to_string(original.extData.size()) + " appdata="
                    + std::to_string(found == readback.xRecords.end()
                        ? 0u : found->m_dataEntries.size()) + "/"
                    + std::to_string(original.m_dataEntries.size()));
            for (std::size_t index = 0u; index < original.m_dataEntries.size(); ++index) {
                const DRW_Variant& expected = original.m_dataEntries[index];
                const DRW_Variant& actual = found->m_dataEntries[index];
                if (actual.code() != expected.code()
                    || actual.type() != expected.type())
                    return fail("DWG VisualStyle XRecord value type/order changed");
                switch (expected.type()) {
                case DRW_Variant::STRING:
                    if (std::string(actual.c_str()) != expected.c_str())
                        return fail("DWG VisualStyle XRecord string changed");
                    break;
                case DRW_Variant::INTEGER:
                    if (actual.i_val() != expected.i_val())
                        return fail("DWG VisualStyle XRecord integer changed");
                    break;
                case DRW_Variant::INTEGER64:
                    if (actual.i64_val() != expected.i64_val())
                        return fail("DWG VisualStyle XRecord integer64 changed");
                    break;
                case DRW_Variant::DOUBLE:
                    if (actual.d_val() != expected.d_val())
                        return fail("DWG VisualStyle XRecord double changed");
                    break;
                case DRW_Variant::COORD:
                case DRW_Variant::BINARY:
                case DRW_Variant::INVALID:
                    return fail("DWG VisualStyle XRecord contains an unqualified value type");
                }
            }
        }
        const std::string sentinel =
            "preserve rejected DWG VisualStyle extension graph\n";
        { std::ofstream existing(output, std::ios::binary | std::ios::trunc);
          existing << sentinel; }
        const DRW_XRecord savedRecord = selected.xRecords.front();
        selected.xRecords.front().m_dataEntries.front().addString(
            102, "{MUTATED_SOURCE_PROFILE");
        if (writer.fileExport(output.string(), source.sourceVersion, binary,
                &selected, false, false,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::Legacy))
            return fail("mutated DWG VisualStyle XRecord source was emitted");
        std::ifstream sentinelInput(output, std::ios::binary);
        const std::string retained{
            std::istreambuf_iterator<char>(sentinelInput),
            std::istreambuf_iterator<char>()};
        if (retained != sentinel)
            return fail("rejected DWG VisualStyle graph replaced the destination");
        selected.xRecords.front() = savedRecord;
        if (!writer.fileExport(output.string(), source.sourceVersion, binary,
                &selected, false, false,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::Legacy))
            return fail("corrected DWG VisualStyle graph same-writer retry failed");
        dx_data retryReadback;
        dx_iface retryReader;
        if (!retryReader.fileImport(output.string(), &retryReadback, false)
            || retryReadback.visualStyles.size() != selected.visualStyles.size()
            || retryReadback.xRecords.size() != selected.xRecords.size())
            return fail("corrected DWG VisualStyle graph retry did not read back");
    }
    std::cout << "physicalVisualStyleExtensionGraphOutput PASS"
              << " encodings=ASCII,Binary visualStyles=" << selected.visualStyles.size()
              << " dictionaries=" << selected.dictionaries.size()
              << " xrecords=" << selected.xRecords.size()
              << " orderedXRecordValues=" << selected.xRecords.front().m_dataEntries.size()
              << " rollback=pass sameWriterRetry=pass\n";
    return true;
}

bool typedAc1024VisualStyleWriterRoundTrip(
        const std::filesystem::path& directory) {
    std::filesystem::create_directories(directory);
    const auto hasGroup = [](const DRW_RawDxfObject& object, int code,
                             const auto& predicate) {
        return std::any_of(object.groups.begin(), object.groups.end(),
            [code, &predicate](const DRW_Variant& group) {
                return group.code() == code && predicate(group);
            });
    };
    for (const bool binary : {false, true}) {
        const auto output = directory / (binary
            ? "typed-visual-style-ac1024-binary.dxf"
            : "typed-visual-style-ac1024-ascii.dxf");
        dx_data data;
        populateTypedAc1024VisualStyleGraph(data);
        if (!data.hasCompleteAc1024VisualStyleSourceProfile())
            return fail("generated AC1024 VisualStyle source profile was not admitted");
        dx_iface writer;
        if (!writer.fileExport(output.string(), DRW::AC1024, binary, &data,
                               false, false,
                               dx_dxfSourceTextPolicy::Compatible,
                               DRW::DxfTextWritePolicy::Compatible,
                               dx_dxfProxyGraphicsPolicy::Compatible,
                               dx_dwgReadCompletenessPolicy::Legacy))
            return fail("typed AC1024 VisualStyle did not export: "
                + writer.extensionGraphFailureDetail());

        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(output.string(), &readback, false)
            || readback.visualStyles.size() != 1u
            || readback.rawVisualStyleObjects.size() != 1u)
            return fail("typed AC1024 VisualStyle output did not reimport as one typed/raw pair");
        const DRW_RawDxfObject& raw = readback.rawVisualStyleObjects.front();
        const std::size_t companionCount = static_cast<std::size_t>(
            std::count_if(raw.groups.begin(), raw.groups.end(),
                [](const DRW_Variant& group) { return group.code() == 176; }));
        std::vector<int> actualCompanions;
        for (const DRW_Variant& group : raw.groups)
            if (group.code() == 176)
                actualCompanions.push_back(group.i_val());
        std::vector<int> expectedCompanions;
        for (std::size_t index = 0u; index < 28u; ++index)
            expectedCompanions.push_back(static_cast<int>(index % 2u));
        const std::size_t packedColorCount = static_cast<std::size_t>(
            std::count_if(raw.groups.begin(), raw.groups.end(),
                [](const DRW_Variant& group) {
                    return group.code() >= 421 && group.code() <= 425;
                }));
        const std::vector<int> expectedPropertyCodes{
            71, 176, 72, 176, 73, 176, 90, 176, 40, 176, 41, 176,
            63, 421, 176, 74, 176, 91, 176, 64, 176, 65, 176, 75,
            176, 175, 176, 42, 176, 92, 176, 66, 424, 176, 43, 176,
            76, 176, 77, 176, 78, 176, 67, 176, 79, 176, 170, 176,
            171, 176, 290, 176, 93, 176, 44, 176, 173, 176};
        std::vector<int> actualPropertyCodes;
        const auto bodyStart = std::find_if(
            raw.groups.begin(), raw.groups.end(),
            [](const DRW_Variant& group) { return group.code() == 291; });
        if (bodyStart != raw.groups.end()) {
            for (auto group = std::next(bodyStart); group != raw.groups.end();
                 ++group)
                actualPropertyCodes.push_back(group->code());
        }
        const auto packedColorMatches = [&raw, binary](
                                           int code,
                                           std::uint32_t expected) {
            for (std::size_t index = 0u; index < raw.groups.size(); ++index) {
                const DRW_Variant& group = raw.groups[index];
                if (group.code() != code)
                    continue;
                if (binary)
                    return group.type() == DRW_Variant::INTEGER
                        && static_cast<std::uint32_t>(group.i_val())
                            == expected;
                return index < raw.rawValues.size()
                    && raw.rawValues[index] == std::to_string(expected);
            }
            return false;
        };
        if (companionCount != 28u || actualCompanions != expectedCompanions
            || packedColorCount != 2u
            || actualPropertyCodes != expectedPropertyCodes
            || !hasGroup(raw, 2, [](const DRW_Variant& group) {
                return group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr
                    && std::string_view(group.c_str())
                        == "Generated AC1024 VisualStyle";
            })
            || !packedColorMatches(421, 0xC2FFFFFFu)
            || !packedColorMatches(424, 0xC2787878u))
            return fail("typed VisualStyle output lost properties or unsigned CMC color payloads");
        const DRW_VisualStyle& typed = readback.visualStyles.front();
        if (typed.desc != "Generated AC1024 VisualStyle" || typed.type != 8)
            return fail("typed VisualStyle readback lost its description or type");

        const std::string sentinel = "preserve on invalid typed style\n";
        { std::ofstream existing(output, std::ios::binary | std::ios::trunc);
          existing << sentinel; }
        DRW_VisualStyle& invalid = data.visualStyles.front();
        const std::uint8_t savedFlags = invalid.m_body.m_encoding.colors[0].flags;
        invalid.m_body.m_encoding.colors[0].flags = 1u;
        if (writer.fileExport(output.string(), DRW::AC1024, binary, &data,
                              false, false,
                              dx_dxfSourceTextPolicy::Compatible,
                              DRW::DxfTextWritePolicy::Compatible,
                              dx_dxfProxyGraphicsPolicy::Compatible,
                              dx_dwgReadCompletenessPolicy::Legacy))
            return fail("unqualified typed CMC color flags were emitted");
        std::ifstream sentinelInput(output, std::ios::binary);
        const std::string retained{std::istreambuf_iterator<char>(sentinelInput),
                                   std::istreambuf_iterator<char>()};
        if (retained != sentinel)
            return fail("invalid typed VisualStyle replaced the prior destination");
        invalid.m_body.m_encoding.colors[0].flags = savedFlags;
        if (!writer.fileExport(output.string(), DRW::AC1024, binary, &data,
                               false, false,
                               dx_dxfSourceTextPolicy::Compatible,
                               DRW::DxfTextWritePolicy::Compatible,
                               dx_dxfProxyGraphicsPolicy::Compatible,
                               dx_dwgReadCompletenessPolicy::Legacy))
            return fail("corrected AC1024 VisualStyle retry failed");
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
    }
    return true;
}

bool visualStyleGraphRoundTrip(const std::filesystem::path& directory,
                               bool binary, bool strict) {
    const auto path = directory / (std::string("visual-style-")
        + (strict ? "strict-" : "tolerant-")
        + (binary ? "binary.dxf" : "ascii.dxf"));
    dx_data data;
    populateVisualStyleGraph(data);
    dx_iface iface;
    if (!iface.fileExport(path.string(), DRW::AC1027, binary, &data, false,
                          strict))
        return fail("closed VisualStyle graph did not export");

    dx_data readback;
    dx_iface reader;
    if (!reader.fileImport(path.string(), &readback, false))
        return fail("closed VisualStyle graph did not reopen");
    if (readback.visualStyles.size() != 2u
        || readback.rawVisualStyleObjects.size() != 2u
        || readback.dictionaries.empty()
        || !readback.hasNamedObjectDictionary
        || !readback.hasSingleSuccessfulVisualStyleImport()) {
        return fail("VisualStyle typed/raw/root records were not all retained (styles="
            + std::to_string(readback.visualStyles.size()) + ", raw="
            + std::to_string(readback.rawVisualStyleObjects.size())
            + ", dictionaries=" + std::to_string(readback.dictionaries.size())
            + ", nod=" + std::to_string(readback.hasNamedObjectDictionary) + ")");
    }
    const auto rawGroupName = [](const DRW_RawDxfObject& object) {
        for (const DRW_Variant& group : object.groups) {
            if (group.code() == 2 && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr)
                return std::string(group.c_str());
        }
        return std::string{};
    };
    const DRW_RawDxfObject* rawStyle = nullptr;
    const DRW_RawDxfObject* rawSecondStyle = nullptr;
    for (const DRW_RawDxfObject& candidate : readback.rawVisualStyleObjects) {
        if (rawGroupName(candidate) == "CUSTOM_STYLE")
            rawStyle = &candidate;
        else if (rawGroupName(candidate) == "SECOND_STYLE")
            rawSecondStyle = &candidate;
    }
    if (rawStyle == nullptr || rawSecondStyle == nullptr
        || rawStyle->groups.size() != 7u || rawStyle->groups[6].code() != 40
        || rawStyle->groups[6].type() != DRW_Variant::DOUBLE
        || rawStyle->groups[6].d_val() != 0.75
        || rawSecondStyle->groups.size() != 7u
        || rawSecondStyle->groups[6].d_val() != 0.5)
        return fail("VisualStyle non-handle raw groups changed during export");
    const auto rootStyleEntry = std::find_if(
        readback.namedObjectDictionary.m_entries.begin(),
        readback.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_VISUALSTYLE";
        });
    const std::size_t rootStyleEntryCount =
        static_cast<std::size_t>(std::count_if(
            readback.namedObjectDictionary.m_entries.begin(),
            readback.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_VISUALSTYLE";
            }));
    const DRW_Dictionary* styleDictionary = nullptr;
    if (rootStyleEntry != readback.namedObjectDictionary.m_entries.end()) {
        for (const DRW_Dictionary& dictionary : readback.dictionaries) {
            if (dictionary.handle == rootStyleEntry->m_handle) {
                styleDictionary = &dictionary;
                break;
            }
        }
    }
    if (rootStyleEntryCount != 1u || styleDictionary == nullptr
        || styleDictionary->parentHandle != readback.namedObjectDictionary.handle)
        return fail("ACAD_VISUALSTYLE root edge did not resolve to its dictionary");
    const auto findEntry = [styleDictionary](const std::string& name) {
        return std::find_if(styleDictionary->m_entries.begin(),
            styleDictionary->m_entries.end(), [&name](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == name;
            });
    };
    const auto customEntry = findEntry("CUSTOM_STYLE");
    const auto secondEntry = findEntry("SECOND_STYLE");
    if (styleDictionary->m_entries.size() != 2u
        || customEntry == styleDictionary->m_entries.end()
        || secondEntry == styleDictionary->m_entries.end()
        || customEntry == secondEntry
        || std::count_if(styleDictionary->m_entries.begin(),
            styleDictionary->m_entries.end(), [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "CUSTOM_STYLE";
            }) != 1u
        || std::count_if(styleDictionary->m_entries.begin(),
            styleDictionary->m_entries.end(), [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "SECOND_STYLE";
            }) != 1u
        || styleDictionary->m_entries.front().m_name != "SECOND_STYLE"
        || styleDictionary->m_entries.back().m_name != "CUSTOM_STYLE")
        return fail("VisualStyle dictionary lost its non-monotonic source order");

    std::vector<std::pair<std::string, std::string>> objectRecordOrder;
    if (!readDxfObjectsRecordOrder(path, binary, objectRecordOrder)
        || objectRecordOrder.empty()
        || objectRecordOrder.front().first != "DICTIONARY"
        || objectRecordOrder.front().second
            != std::to_string(readback.namedObjectDictionary.handle)
        || readback.namedObjectDictionary.parentHandle != 0u)
        return fail("VisualStyle output did not emit the actual NOD first");
    std::set<std::string> emittedVisualStyleObjectHandles;
    for (const auto& record : objectRecordOrder) {
        if (record.second.empty()
            || !emittedVisualStyleObjectHandles.insert(record.second).second)
            return fail("VisualStyle output has a missing or duplicate OBJECTS handle");
    }
    const auto objectRecordIndex = [&objectRecordOrder](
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
            : static_cast<std::size_t>(
                std::distance(objectRecordOrder.begin(), found));
    };
    const std::size_t styleDictionaryIndex = objectRecordIndex(
        "DICTIONARY", styleDictionary->handle);
    const std::size_t customStyleIndex = objectRecordIndex(
        "VISUALSTYLE", customEntry->m_handle);
    const std::size_t secondStyleIndex = objectRecordIndex(
        "VISUALSTYLE", secondEntry->m_handle);
    if (styleDictionaryIndex == objectRecordOrder.size()
        || customStyleIndex == objectRecordOrder.size()
        || secondStyleIndex == objectRecordOrder.size()
        || styleDictionaryIndex >= customStyleIndex
        || styleDictionaryIndex >= secondStyleIndex)
        return fail("ACAD_VISUALSTYLE dictionary was not emitted before both keyed styles");

    const std::uint32_t emittedStyleHandle = customEntry->m_handle;
    const std::uint32_t emittedSecondStyleHandle = secondEntry->m_handle;
    const auto typedCustomStyle = std::find_if(
        readback.visualStyles.begin(), readback.visualStyles.end(),
        [emittedStyleHandle](const DRW_VisualStyle& candidate) {
            return candidate.handle == emittedStyleHandle;
        });
    const auto typedSecondStyle = std::find_if(
        readback.visualStyles.begin(), readback.visualStyles.end(),
        [emittedSecondStyleHandle](const DRW_VisualStyle& candidate) {
            return candidate.handle == emittedSecondStyleHandle;
        });
    if (emittedStyleHandle == 0 || emittedStyleHandle == 0x1Cu
        || emittedSecondStyleHandle != 0x80u
        || rawStyle->handle != emittedStyleHandle
        || rawSecondStyle->handle != emittedSecondStyleHandle
        || typedCustomStyle == readback.visualStyles.end()
        || typedSecondStyle == readback.visualStyles.end()
        || typedCustomStyle->parentHandle != styleDictionary->handle
        || typedSecondStyle->parentHandle != styleDictionary->handle
        || rawStyle->parentHandle != styleDictionary->handle
        || rawSecondStyle->parentHandle != styleDictionary->handle)
        return fail("VisualStyle identity collision remap or owner changed");
    const auto matchesStyle = [emittedStyleHandle](std::uint32_t handle) {
        return handle == emittedStyleHandle;
    };
    if (readback.VPorts.size() != 1u
        || !matchesStyle(readback.VPorts.front().visualStyleHandle)
        || readback.views.size() != 1u
        || readback.views.front().m_visualStyleHandle != emittedSecondStyleHandle)
        return fail("VPORT/VIEW VisualStyle reference did not follow remap");
    const DRW_Viewport* viewport = nullptr;
    for (const DRW_Entity* entity : readback.mBlock->ent) {
        viewport = dynamic_cast<const DRW_Viewport*>(entity);
        if (viewport != nullptr)
            break;
    }
    if (viewport == nullptr || !matchesStyle(viewport->visualStyleHandle))
        return fail("VIEWPORT VisualStyle reference did not follow remap");

    const std::uint32_t styleDictionaryHandle =
        data.namedObjectDictionary.m_entries.front().m_handle;
    const std::string sentinel = "VISUALSTYLE root graph sentinel\n";
    const auto rejectRootMutation = [&](const char* key,
                                         const char* description) {
        {
            std::ofstream existing(path, std::ios::binary | std::ios::trunc);
            existing << sentinel;
            if (!existing)
                return fail("could not create VisualStyle root destination sentinel");
        }
        data.namedObjectDictionary.m_entries.push_back(
            {key, styleDictionaryHandle});
        const bool rejected = !iface.fileExport(
            path.string(), DRW::AC1027, binary, &data, false, strict);
        std::ifstream preservedInput(path, std::ios::binary);
        const std::string preserved{
            std::istreambuf_iterator<char>(preservedInput),
            std::istreambuf_iterator<char>()};
        data.namedObjectDictionary.m_entries.pop_back();
        const bool retried = iface.fileExport(
            path.string(), DRW::AC1027, binary, &data, false, strict);
        if (!rejected || preserved != sentinel || !retried)
            return fail(description);
        return true;
    };
    if (!rejectRootMutation(
            "ACAD_VISUALSTYLE",
            "duplicate ACAD_VISUALSTYLE root was not refused atomically and retryably")
        || !rejectRootMutation(
            "GENERATED_VISUALSTYLE_ALIAS",
            "ACAD_VISUALSTYLE dictionary alias was not refused atomically and retryably"))
        return false;
    return true;
}
}
