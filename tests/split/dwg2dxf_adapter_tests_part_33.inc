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
bool physicalAc1021AcDsDecomposeDataOutputReadback(
        const std::filesystem::path& sourcePath) {
    constexpr std::uint32_t rootHandle = 246782u;
    constexpr std::uint32_t schemasHandle = 246783u;
    constexpr std::uint32_t recordsHandle = 246784u;
    constexpr std::uint32_t mutatedRecordHandle = 246777u;
    const std::array<std::uint32_t, 5> recordHandles{
        246777u, 246778u, 246779u, 246780u, 246781u};
    const std::string rootName = "AcDsDecomposeData";
    const auto dictionaryByHandle = [](const dx_data& data,
                                       std::uint32_t handle)
            -> const DRW_Dictionary* {
        const DRW_Dictionary* result = nullptr;
        for (const DRW_Dictionary& candidate : data.dictionaries) {
            if (candidate.handle != handle) continue;
            if (result != nullptr) return nullptr;
            result = &candidate;
        }
        return result;
    };
    const auto recordByHandle = [](const dx_data& data,
                                   std::uint32_t handle)
            -> const DRW_XRecord* {
        const DRW_XRecord* result = nullptr;
        for (const DRW_XRecord& candidate : data.xRecords) {
            if (candidate.handle != handle) continue;
            if (result != nullptr) return nullptr;
            result = &candidate;
        }
        return result;
    };
    const auto variantEqual = [](const DRW_Variant& source,
                                const DRW_Variant& output,
                                const std::map<std::uint32_t, std::uint32_t>& handles) {
        if (source.code() != output.code() || source.type() != output.type())
            return false;
        switch (source.type()) {
        case DRW_Variant::STRING:
            return std::string(source.c_str()) == output.c_str();
        case DRW_Variant::INTEGER:
            return source.i_val() == output.i_val();
        case DRW_Variant::INTEGER64: {
            const std::int64_t value = source.i64_val();
            if (source.code() == 341) {
                if (value <= 0
                    || value > std::numeric_limits<std::uint32_t>::max())
                    return false;
                const auto mapped = handles.find(
                    static_cast<std::uint32_t>(value));
                return mapped != handles.end()
                    && output.i64_val() == mapped->second;
            }
            return value == output.i64_val();
        }
        case DRW_Variant::DOUBLE:
            return source.d_val() == output.d_val();
        case DRW_Variant::COORD: {
            const DRW_Coord* left = source.coord();
            const DRW_Coord* right = output.coord();
            return left != nullptr && right != nullptr
                && left->x == right->x && left->y == right->y
                && left->z == right->z;
        }
        case DRW_Variant::BINARY: {
            const auto* left = source.binary();
            const auto* right = output.binary();
            return left != nullptr && right != nullptr && *left == *right;
        }
        default:
            return false;
        }
    };
    const auto hasOnlyReactorAppGroup = [](const DRW_XRecord& record) {
        if (record.appData.empty())
            return record.reactorHandles.empty();
        if (record.appData.size() != 1u)
            return false;
        const std::list<DRW_Variant>& group = record.appData.front();
        if (group.size() != record.reactorHandles.size() + 2u)
            return false;
        auto value = group.begin();
        if (value->code() != 102 || value->type() != DRW_Variant::STRING
            || value->c_str() == nullptr
            || std::string(value->c_str()) != "ACAD_REACTORS")
            return false;
        ++value;
        for (std::size_t index = 0; index < record.reactorHandles.size();
                ++index, ++value)
            if (value->code() != 330)
                return false;
        return value->code() == 102
            && value->type() == DRW_Variant::STRING
            && value->c_str() != nullptr
            && std::string(value->c_str()) == "}";
    };
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceVersion != DRW::AC1021
        || !source.hasNamedObjectDictionary)
        return fail("physical AC1021 AcDsDecomposeData import failed");
    dx_data projection;
    if (!DxIfaceStandardDwgCaptureTestAccess::
            selectPhysicalAc1021AcDsDecomposeDataGraph(source, projection)
        || projection.xRecords.size() != recordHandles.size()
        || projection.dictionaries.size() < 3u
        || projection.namedObjectDictionary.m_entries.size() != 1u
        || DxIfaceStandardDwgCaptureTestAccess::
            standardSourceFrameCount(projection) < 8u
        || !projection.hasCompleteDwgLineTypeControlMembership())
        return fail("physical AC1021 AcDsDecomposeData projection is not closed");

    struct Writer final : dx_iface {
        bool mutateAfterObjects{false};
        void writeObjects() override {
            dx_iface::writeObjects();
            if (!mutateAfterObjects || cData == nullptr) return;
            for (DRW_XRecord& record : cData->xRecords) {
                if (record.handle != 246777u) continue;
                record.reactorHandles.clear();
                return;
            }
        }
    } writer;
    writer.cData = &projection;
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-acds-decompose-ac1021-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel = "AC1021 AcDsDecomposeData sentinel\n";
        const auto seedDestination = [&]() {
            std::ofstream output(outputPath, std::ios::binary | std::ios::trunc);
            return output && static_cast<bool>(output << sentinel);
        };
        const auto destinationIsSentinel = [&]() {
            std::ifstream input(outputPath, std::ios::binary);
            const std::string contents{
                std::istreambuf_iterator<char>(input), {}};
            return contents == sentinel;
        };
        const auto write = [&]() {
            return writer.fileExport(
                outputPath.string(), DRW::AC1021, binary, &projection,
                false, false, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        if (!seedDestination())
            return fail("could not seed AcDsDecomposeData output sentinel");
        writer.mutateAfterObjects = true;
        if (write() || !destinationIsSentinel())
            return fail("late AcDsDecomposeData mutation published output");
        DRW_XRecord* mutableRecord = nullptr;
        for (DRW_XRecord& record : projection.xRecords)
            if (record.handle == mutatedRecordHandle)
                mutableRecord = &record;
        if (mutableRecord == nullptr || !mutableRecord->reactorHandles.empty())
            return fail("AcDsDecomposeData mutation hook did not reach OBJECTS");
        mutableRecord->reactorHandles = {schemasHandle};
        writer.mutateAfterObjects = false;
        if (!write())
            return fail("restored AcDsDecomposeData graph did not retry on same adapter: "
                + writer.extensionGraphFailureDetail());

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1021
            || !output.hasNamedObjectDictionary)
            return fail("AcDsDecomposeData output readback import failed");
        const auto outputRootEntry = std::find_if(
            output.namedObjectDictionary.m_entries.begin(),
            output.namedObjectDictionary.m_entries.end(),
            [&rootName](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == rootName;
            });
        const DRW_Dictionary* sourceRoot =
            dictionaryByHandle(source, rootHandle);
        if (std::count_if(
                output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [&rootName](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == rootName;
                }) != 1
            || outputRootEntry == output.namedObjectDictionary.m_entries.end()
            || sourceRoot == nullptr
            || outputRootEntry->m_dxfHandleCode
                != (sourceRoot->hardOwner
                    ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                    : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner)) {
            std::cerr << "AcDsDecomposeData root diagnostic keyCount="
                      << std::count_if(
                             output.namedObjectDictionary.m_entries.begin(),
                             output.namedObjectDictionary.m_entries.end(),
                             [&rootName](const DRW_Dictionary::Entry& entry) {
                                 return entry.m_name == rootName;
                             })
                      << " rootPresent="
                      << (outputRootEntry
                          != output.namedObjectDictionary.m_entries.end())
                      << " sourceHardOwner="
                      << (sourceRoot ? sourceRoot->hardOwner : -1)
                      << " outputRole="
                      << (outputRootEntry
                          == output.namedObjectDictionary.m_entries.end()
                          ? -1 : static_cast<int>(
                                outputRootEntry->m_dxfHandleCode)) << '\n';
            return fail("AcDsDecomposeData NOD root key or owner role changed");
        }
        const std::uint32_t outputRootHandle = outputRootEntry->m_handle;
        const DRW_Dictionary* outputRoot =
            dictionaryByHandle(output, outputRootHandle);
        if (outputRoot == nullptr
            || outputRoot->parentHandle != output.namedObjectDictionary.handle
            || outputRoot->m_entries.size() != 2u
            || outputRoot->m_entries[0].m_name != "AcDsRecords"
            || outputRoot->m_entries[1].m_name != "AcDsSchemas")
            return fail("AcDsDecomposeData first dictionary level changed on readback");
        const std::uint32_t outputRecordsHandle =
            outputRoot->m_entries[0].m_handle;
        const std::uint32_t outputSchemasHandle =
            outputRoot->m_entries[1].m_handle;
        const DRW_Dictionary* outputRecords =
            dictionaryByHandle(output, outputRecordsHandle);
        const DRW_Dictionary* outputSchemas =
            dictionaryByHandle(output, outputSchemasHandle);
        const DRW_Dictionary* sourceSchemas =
            dictionaryByHandle(source, schemasHandle);
        const DRW_Dictionary* sourceRecords =
            dictionaryByHandle(source, recordsHandle);
        if (outputRecords == nullptr || outputSchemas == nullptr
            || sourceRoot == nullptr || sourceSchemas == nullptr
            || sourceRecords == nullptr
            || outputRecords->parentHandle != outputRootHandle
            || outputSchemas->parentHandle != outputRootHandle
            || !outputRecords->m_entries.empty()
            || outputSchemas->m_entries.size() != recordHandles.size())
            return fail("AcDsDecomposeData nested dictionary ownership changed");

        std::map<std::uint32_t, std::uint32_t> handleMap{
            {rootHandle, outputRootHandle},
            {schemasHandle, outputSchemasHandle},
            {recordsHandle, outputRecordsHandle}};
        for (std::size_t index = 0; index < recordHandles.size(); ++index) {
            if (sourceSchemas->m_entries[index].m_name
                    != outputSchemas->m_entries[index].m_name)
                return fail("AcDsDecomposeData schema key order changed on readback");
            handleMap.emplace(recordHandles[index],
                outputSchemas->m_entries[index].m_handle);
        }
        const auto verifyDictionaryEntries = [&](const DRW_Dictionary& from,
                                                 const DRW_Dictionary& to) {
            if (from.m_entries.size() != to.m_entries.size()) return false;
            const auto mappedOwner = handleMap.find(from.handle);
            if (mappedOwner == handleMap.end()
                || mappedOwner->second != to.handle)
                return false;
            for (std::size_t index = 0; index < from.m_entries.size(); ++index) {
                const DRW_Dictionary::Entry& sourceEntry = from.m_entries[index];
                const DRW_Dictionary::Entry& outputEntry = to.m_entries[index];
                const auto mappedTarget = handleMap.find(sourceEntry.m_handle);
                if (sourceEntry.m_name != outputEntry.m_name
                    || mappedTarget == handleMap.end()
                    || mappedTarget->second != outputEntry.m_handle)
                    return false;
                const DRW_Dictionary::Entry::DxfHandleCode expectedCode =
                    sourceEntry.m_dxfHandleCode
                        == DRW_Dictionary::Entry::DxfHandleCode::Unspecified
                    ? (from.hardOwner
                        ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                        : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner)
                    : sourceEntry.m_dxfHandleCode;
                if (outputEntry.m_dxfHandleCode != expectedCode)
                    return false;
            }
            return true;
        };
        if (!verifyDictionaryEntries(*sourceRoot, *outputRoot)
            || !verifyDictionaryEntries(*sourceSchemas, *outputSchemas)
            || !verifyDictionaryEntries(*sourceRecords, *outputRecords))
            return fail("AcDsDecomposeData dictionary key/target/role readback changed");

        for (std::size_t index = 0; index < recordHandles.size(); ++index) {
            const std::uint32_t sourceHandle = recordHandles[index];
            const std::uint32_t outputHandle =
                outputSchemas->m_entries[index].m_handle;
            const DRW_XRecord* from = recordByHandle(source, sourceHandle);
            const DRW_XRecord* to = recordByHandle(output, outputHandle);
            if (from == nullptr || to == nullptr
                || to->parentHandle != outputSchemasHandle
                || to->reactorHandles
                    != std::vector<std::uint32_t>{outputSchemasHandle}
                || to->m_cloning != from->m_cloning
                || to->xDictHandle != 0u || !to->extData.empty()
                || !from->appData.empty()
                || !hasOnlyReactorAppGroup(*to) || to->m_rawDataValid
                || !to->m_rawData.empty()
                || to->m_dataEntries.size() != from->m_dataEntries.size()
                || to->m_handleValues.size() != from->m_handleValues.size()
                || to->m_values.size() != from->m_values.size()) {
                std::cerr << "AcDsDecomposeData XRECORD diagnostic index="
                          << index << " from=" << (from != nullptr)
                          << " to=" << (to != nullptr);
                if (from != nullptr && to != nullptr)
                    std::cerr << " parent=" << to->parentHandle << "/"
                              << outputSchemasHandle << " reactors="
                              << to->reactorHandles.size() << " cloning="
                              << to->m_cloning << "/" << from->m_cloning
                              << " reactor="
                              << (to->reactorHandles.empty()
                                  ? 0u : to->reactorHandles.front())
                              << " extData=" << to->extData.size()
                              << " appData=" << to->appData.size()
                              << " canonicalReactors="
                              << hasOnlyReactorAppGroup(*to)
                              << " dataEntries=" << to->m_dataEntries.size()
                              << "/" << from->m_dataEntries.size()
                              << " handleValues=" << to->m_handleValues.size()
                              << "/" << from->m_handleValues.size()
                              << " values=" << to->m_values.size() << "/"
                              << from->m_values.size() << " xdict="
                              << to->xDictHandle << " raw=" << to->m_rawDataValid;
                std::cerr << '\n';
                return fail("AcDsDecomposeData XRECORD ownership/payload shape changed");
            }
            for (std::size_t valueIndex = 0;
                    valueIndex < from->m_dataEntries.size(); ++valueIndex)
                if (!variantEqual(from->m_dataEntries[valueIndex],
                                  to->m_dataEntries[valueIndex], handleMap))
                    return fail("AcDsDecomposeData ordered XRECORD body changed");
            for (std::size_t valueIndex = 0;
                    valueIndex < from->m_values.size(); ++valueIndex)
                if (!variantEqual(from->m_values[valueIndex],
                                  to->m_values[valueIndex], handleMap))
                    return fail("AcDsDecomposeData compatibility XRECORD view changed");
            std::vector<std::pair<int, std::uint32_t>> expectedHandles;
            for (const auto& handleValue : from->m_handleValues) {
                const auto target = handleMap.find(handleValue.second);
                if (target == handleMap.end())
                    return fail("AcDsDecomposeData handle target was not selected");
                expectedHandles.emplace_back(handleValue.first, target->second);
            }
            if (to->m_handleValues != expectedHandles)
                return fail("AcDsDecomposeData ordered handle-value targets changed");
        }
        std::cout << "Physical AC1021 AcDsDecomposeData "
                  << (binary ? "Binary" : "ASCII")
                  << " selected output/readback passed for the two-level dictionary, five XRECORDs and four remapped group-341 references; late mutation preserved the destination and same-adapter retry succeeded.\n";
    }
    return true;
}

bool physicalAc1021SiberiaDictionaryOutputReadback(
        const std::filesystem::path& sourcePath) {
    constexpr std::uint32_t sourceRootHandle = 233291u;
    constexpr std::uint32_t sourceChildHandle = 233292u;
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1021
        || !source.hasNamedObjectDictionary)
        return fail("AC1021 Siberia dictionary source import failed");
    const DRW_Dictionary* sourceRoot = nullptr;
    const DRW_Dictionary* sourceChild = nullptr;
    for (const DRW_Dictionary& dictionary : source.dictionaries) {
        if (dictionary.handle == sourceRootHandle) {
            if (sourceRoot != nullptr)
                return fail("duplicate AC1021 Siberia root dictionary");
            sourceRoot = &dictionary;
        }
        if (dictionary.handle == sourceChildHandle) {
            if (sourceChild != nullptr)
                return fail("duplicate AC1021 Siberia child dictionary");
            sourceChild = &dictionary;
        }
    }
    const auto rootFrame =
        DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
            source, source.importGeneration, sourceRootHandle);
    const auto childFrame =
        DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
            source, source.importGeneration, sourceChildHandle);
    dx_data projection;
    if (sourceRoot == nullptr || sourceChild == nullptr
        || rootFrame == nullptr || childFrame == nullptr
        || rootFrame->m_objectType != 42u || childFrame->m_objectType != 42u
        || !DxIfaceStandardDwgCaptureTestAccess::
            selectPhysicalAc1021SiberiaDictionaryGraph(source, projection)
        || DxIfaceStandardDwgCaptureTestAccess::
            standardSourceFrameCount(projection) != 2u)
        return fail("AC1021 Siberia source role/frame profile changed");
    std::cout << "AC1021 Siberia dictionary source profile root=0x"
              << std::hex << sourceRootHandle << " child=0x"
              << sourceChildHandle << std::dec
              << " rootOffset=" << rootFrame->m_objectOffset
              << " rootSize=" << rootFrame->m_objectSize
              << " childOffset=" << childFrame->m_objectOffset
              << " childSize=" << childFrame->m_objectSize
              << " nodHardOwner=" << source.namedObjectDictionary.hardOwner
              << " rootHardOwner=" << sourceRoot->hardOwner
              << " childHardOwner=" << sourceChild->hardOwner
              << " rootOwner=" << sourceRoot->parentHandle
              << " childOwner=" << sourceChild->parentHandle
              << " entries=1/0 reactors=1/1.\n";

    const auto uniqueDictionary = [](const dx_data& data,
                                     std::uint32_t handle) {
        const DRW_Dictionary* result = nullptr;
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle != handle) continue;
            if (result != nullptr) return static_cast<const DRW_Dictionary*>(nullptr);
            result = &dictionary;
        }
        return result;
    };
    struct Writer final : dx_iface {
        bool mutateAfterObjects{false};
        void writeObjects() override {
            dx_iface::writeObjects();
            if (!mutateAfterObjects || cData == nullptr) return;
            for (DRW_Dictionary& dictionary : cData->dictionaries) {
                if (dictionary.handle != 233292u) continue;
                dictionary.reactorHandles.clear();
                return;
            }
        }
    } writer;
    writer.cData = &projection;
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-siberia-ac1021-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel = "AC1021 Siberia sentinel\n";
        const auto seedDestination = [&]() {
            std::ofstream output(outputPath, std::ios::binary | std::ios::trunc);
            return output && static_cast<bool>(output << sentinel);
        };
        const auto destinationIsSentinel = [&]() {
            std::ifstream input(outputPath, std::ios::binary);
            const std::string contents{
                std::istreambuf_iterator<char>(input), {}};
            return contents == sentinel;
        };
        const auto write = [&]() {
            return writer.fileExport(
                outputPath.string(), DRW::AC1021, binary, &projection,
                false, false, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        if (!seedDestination())
            return fail("could not seed Siberia output sentinel");
        writer.mutateAfterObjects = true;
        if (write() || !destinationIsSentinel())
            return fail("late Siberia dictionary mutation published output");
        DRW_Dictionary* mutableChild = nullptr;
        for (DRW_Dictionary& dictionary : projection.dictionaries)
            if (dictionary.handle == sourceChildHandle)
                mutableChild = &dictionary;
        if (mutableChild == nullptr || !mutableChild->reactorHandles.empty())
            return fail("Siberia mutation hook did not reach OBJECTS");
        mutableChild->reactorHandles = {sourceRootHandle};
        writer.mutateAfterObjects = false;
        if (!write())
            return fail("restored Siberia graph did not retry: "
                + writer.extensionGraphFailureDetail());

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1021
            || !output.hasNamedObjectDictionary)
            return fail("Siberia output readback import failed");
        const auto rootEntry = std::find_if(
            output.namedObjectDictionary.m_entries.begin(),
            output.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "Siberia";
            });
        const DRW_Dictionary* outputRoot = rootEntry
                == output.namedObjectDictionary.m_entries.end()
            ? nullptr : uniqueDictionary(output, rootEntry->m_handle);
        if (std::count_if(
                output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "Siberia";
                }) != 1u
            || outputRoot == nullptr
            || outputRoot->parentHandle != output.namedObjectDictionary.handle
            || outputRoot->m_entries.size() != 1u
            || outputRoot->m_entries.front().m_name != "Styles")
            return fail("Siberia root/dictionary entry changed on readback");
        const DRW_Dictionary* outputChild = uniqueDictionary(
            output, outputRoot->m_entries.front().m_handle);
        if (outputChild == nullptr
            || outputChild->parentHandle != outputRoot->handle
            || !outputChild->m_entries.empty()
            || outputRoot->reactorHandles
                != std::vector<std::uint32_t>{output.namedObjectDictionary.handle}
            || outputChild->reactorHandles
                != std::vector<std::uint32_t>{outputRoot->handle})
            return fail("Siberia dictionary owner/reactor graph changed on readback");
        const auto expectedRootCode = source.namedObjectDictionary.hardOwner
            ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
            : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner;
        const auto expectedChildCode = sourceRoot->m_entries.front().m_dxfHandleCode
                == DRW_Dictionary::Entry::DxfHandleCode::Unspecified
            ? (sourceRoot->hardOwner
                ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner)
            : sourceRoot->m_entries.front().m_dxfHandleCode;
        if (rootEntry->m_dxfHandleCode != expectedRootCode
            || outputRoot->m_entries.front().m_dxfHandleCode
                != expectedChildCode) {
            std::cerr << "Siberia role diagnostic root="
                      << static_cast<int>(rootEntry->m_dxfHandleCode) << "/"
                      << static_cast<int>(expectedRootCode)
                      << " sourceRootHard=" << sourceRoot->hardOwner
                      << " nodHard=" << source.namedObjectDictionary.hardOwner
                      << " child=" << static_cast<int>(
                             outputRoot->m_entries.front().m_dxfHandleCode)
                      << "/" << static_cast<int>(expectedChildCode)
                      << " sourceRootChild=" << static_cast<int>(
                             sourceRoot->m_entries.front().m_dxfHandleCode)
                      << " sourceRootHard=" << sourceRoot->hardOwner << '\n';
            return fail("Siberia dictionary hard/soft entry roles changed");
        }
        std::cout << "Physical AC1021 Siberia dictionary "
                  << (binary ? "Binary" : "ASCII")
                  << " selected output/readback passed for the two-level empty-child graph; late mutation preserved the destination and same-adapter retry succeeded.\n";
    }
    return true;
}

bool physicalAc1021PreviousProductInfoOutputReadback(
        const std::filesystem::path& sourcePath) {
    constexpr std::uint32_t sourceHandle = 534u;
    const std::string rootName = "ACAD_CIP_PREVIOUS_PRODUCT_INFO";
    const std::vector<std::string> expectedValues{"ACD", "2016", "ACD_F_S"};
    const auto uniqueRecord = [](const dx_data& data, std::uint32_t handle) {
        const DRW_XRecord* result = nullptr;
        for (const DRW_XRecord& record : data.xRecords) {
            if (record.handle != handle) continue;
            if (result != nullptr) return static_cast<const DRW_XRecord*>(nullptr);
            result = &record;
        }
        return result;
    };
    for (const bool binary : {false, true}) {
        dx_iface sourceReader;
        dx_data source;
        if (!sourceReader.fileImport(sourcePath.string(), &source, false)
            || source.sourceVersion != DRW::AC1021
            || !source.hasNamedObjectDictionary)
            return fail("AC1021 CIP physical source import failed");
        const auto root = std::find_if(
            source.namedObjectDictionary.m_entries.begin(),
            source.namedObjectDictionary.m_entries.end(),
            [&rootName](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == rootName;
            });
        const DRW_XRecord* record = uniqueRecord(source, sourceHandle);
        const DRW_UnsupportedObject* sourceFrame =
            DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
                source, source.importGeneration, sourceHandle);
        if (root == source.namedObjectDictionary.m_entries.end()
            || std::count_if(
                source.namedObjectDictionary.m_entries.begin(),
                source.namedObjectDictionary.m_entries.end(),
                [&rootName](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == rootName;
                }) != 1
            || root->m_handle != sourceHandle
            || record == nullptr || record->handle != sourceHandle
            || record->parentHandle != source.namedObjectDictionary.handle
            || record->reactorHandles
                != std::vector<std::uint32_t>{source.namedObjectDictionary.handle}
            || record->m_cloning != 1
            || record->m_values.size() != expectedValues.size()
            || record->m_dataEntries.size() != expectedValues.size()
            || !record->m_handleValues.empty() || record->m_rawDataValid
            || !record->m_rawData.empty() || record->xDictHandle != 0u
            || !record->appData.empty() || !record->extData.empty()
            || record->hasDataStorageBinaryData()
            || !record->hasDwgCommonLinkTail()
            || sourceFrame == nullptr || sourceFrame->m_objectType != 79u
            || sourceFrame->m_handle != sourceHandle
            || sourceFrame->m_version != DRW::AC1021
            || sourceFrame->m_isEntity || sourceFrame->m_hasDataStorage
            || sourceFrame->m_rawBytes.empty() || sourceFrame->m_objectSize == 0u
            || !DxIfaceStandardDwgCaptureTestAccess::standardSourceEligible(
                source, sourceHandle))
            return fail("AC1021 CIP source root/XRECORD profile changed");
        for (std::size_t index = 0; index < expectedValues.size(); ++index) {
            const DRW_Variant& value = record->m_dataEntries[index];
            if (value.code() != 300 || value.type() != DRW_Variant::STRING
                || value.c_str() != expectedValues[index]
                || record->m_values[index].code() != 300
                || record->m_values[index].type() != DRW_Variant::STRING
                || record->m_values[index].c_str() != expectedValues[index])
                return fail("AC1021 CIP source XRECORD ordered string values changed");
        }

        struct Writer final : dx_iface {
            std::uint32_t targetHandle{0u};
            bool mutateAfterObjects{false};
            void writeObjects() override {
                dx_iface::writeObjects();
                if (!mutateAfterObjects || cData == nullptr) return;
                for (DRW_XRecord& record : cData->xRecords)
                    if (record.handle == targetHandle) {
                        record.reactorHandles.clear();
                        return;
                    }
            }
        } writer;
        writer.cData = &source;
        writer.targetHandle = sourceHandle;
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-cip-ac1021-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel = "AC1021 CIP sentinel\n";
        const auto seedDestination = [&]() {
            std::ofstream output(outputPath, std::ios::binary | std::ios::trunc);
            return output && static_cast<bool>(output << sentinel);
        };
        const auto destinationIsSentinel = [&]() {
            std::ifstream input(outputPath, std::ios::binary);
            const std::string actual{
                std::istreambuf_iterator<char>(input), {}};
            return actual == sentinel;
        };
        const auto write = [&]() {
            return writer.fileExport(
                outputPath.string(), DRW::AC1021, binary, &source,
                false, false, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        if (!seedDestination())
            return fail("could not seed AC1021 CIP destination sentinel");
        writer.mutateAfterObjects = true;
        if (write() || !destinationIsSentinel())
            return fail("late AC1021 CIP reactor mutation published output");
        DRW_XRecord* mutableRecord = nullptr;
        for (DRW_XRecord& candidate : source.xRecords)
            if (candidate.handle == sourceHandle) mutableRecord = &candidate;
        if (mutableRecord == nullptr || !mutableRecord->reactorHandles.empty())
            return fail("late AC1021 CIP mutation did not run");
        mutableRecord->reactorHandles = {source.namedObjectDictionary.handle};
        writer.mutateAfterObjects = false;
        if (!write())
            return fail("restored AC1021 CIP graph did not retry on same adapter");
        if (!DxIfaceStandardDwgCaptureTestAccess::standardOutputHas(
                writer, sourceHandle)
            || !DxIfaceStandardDwgCaptureTestAccess::generatedRootsFinal(
                writer, 2u, true))
            return fail("AC1021 CIP source frame/generated-root proofs did not finalize");

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1021
            || !output.hasNamedObjectDictionary)
            return fail("AC1021 CIP output readback import failed");
        const auto outputRoot = std::find_if(
            output.namedObjectDictionary.m_entries.begin(),
            output.namedObjectDictionary.m_entries.end(),
            [&rootName](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == rootName;
            });
        const DRW_XRecord* outputRecord = outputRoot
                == output.namedObjectDictionary.m_entries.end()
            ? nullptr : uniqueRecord(output, outputRoot->m_handle);
        if (std::count_if(
                output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [&rootName](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == rootName;
                }) != 1
            || outputRoot == output.namedObjectDictionary.m_entries.end()
            || outputRoot->m_dxfHandleCode
                != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
            || outputRecord == nullptr
            || outputRecord->parentHandle != output.namedObjectDictionary.handle
            || outputRecord->reactorHandles
                != std::vector<std::uint32_t>{output.namedObjectDictionary.handle}
            || outputRecord->m_values.size() != expectedValues.size()
            || outputRecord->m_dataEntries.size() != expectedValues.size()
            || !outputRecord->m_handleValues.empty()
            || !outputRecord->extData.empty())
            return fail("AC1021 CIP readback changed NOD/XRECORD graph or payload size");
        for (std::size_t index = 0; index < expectedValues.size(); ++index) {
            const DRW_Variant& value = outputRecord->m_dataEntries[index];
            if (value.code() != 300 || value.type() != DRW_Variant::STRING
                || value.c_str() != expectedValues[index]
                || outputRecord->m_values[index].code() != 300
                || outputRecord->m_values[index].type() != DRW_Variant::STRING
                || outputRecord->m_values[index].c_str() != expectedValues[index])
                return fail("AC1021 CIP readback changed ordered XRECORD values");
        }
        std::cout << "AC1021 CIP XRECORD source frame handle=0x"
                  << std::hex << sourceHandle << std::dec
                  << " offset=" << sourceFrame->m_objectOffset
                  << " size=" << sourceFrame->m_objectSize << ".\n"
                  << "Physical AC1021 ACAD_CIP_PREVIOUS_PRODUCT_INFO "
                  << (binary ? "Binary" : "ASCII")
                  << " output/readback preserved the NOD edge and all three ordered strings; late reactor mutation preserved the destination and same-adapter retry succeeded.\n";
    }
    return true;
}

bool physicalAc1021RecomposeDataOutputReadback(
        const std::filesystem::path& sourcePath) {
    constexpr std::uint32_t recordHandle = 246776u;
    constexpr std::uint32_t tableStyleHandle = 127u;
    const std::string rootName = "ACDB_RECOMPOSE_DATA";
    const auto uniqueRecord = [](const dx_data& data, std::uint32_t handle) {
        const DRW_XRecord* result = nullptr;
        for (const DRW_XRecord& record : data.xRecords) {
            if (record.handle != handle) continue;
            if (result != nullptr) return static_cast<const DRW_XRecord*>(nullptr);
            result = &record;
        }
        return result;
    };
    const auto uniqueTableStyle = [](const dx_data& data, std::uint32_t handle) {
        const DRW_TableStyle* result = nullptr;
        for (const DRW_TableStyle& style : data.tableStyles) {
            if (style.handle != handle) continue;
            if (result != nullptr) return static_cast<const DRW_TableStyle*>(nullptr);
            result = &style;
        }
        return result;
    };
    for (const bool binary : {false, true}) {
        dx_iface sourceReader;
        dx_data source;
        if (!sourceReader.fileImport(sourcePath.string(), &source, false)
            || source.sourceVersion != DRW::AC1021
            || !source.hasNamedObjectDictionary)
            return fail("AC1021 recompose-data source import failed");
        const auto root = std::find_if(
            source.namedObjectDictionary.m_entries.begin(),
            source.namedObjectDictionary.m_entries.end(),
            [&rootName](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == rootName;
            });
        const DRW_XRecord* record = uniqueRecord(source, recordHandle);
        const DRW_TableStyle* tableStyle = uniqueTableStyle(source, tableStyleHandle);
        const DRW_Layer* sourceLayerExtensionOwner = nullptr;
        std::size_t sourceLayerExtensionOwnerMatches = 0u;
        for (const DRW_Layer& layer : source.layers) {
            if (layer.xDictHandle != 0x13Cu)
                continue;
            sourceLayerExtensionOwner = &layer;
            ++sourceLayerExtensionOwnerMatches;
        }
        const DRW_Dictionary* sourceLayerExtension = nullptr;
        std::size_t sourceLayerExtensionMatches = 0u;
        for (const DRW_Dictionary& dictionary : source.dictionaries) {
            if (dictionary.handle != 0x13Cu)
                continue;
            sourceLayerExtension = &dictionary;
            ++sourceLayerExtensionMatches;
        }
        const DRW_UnsupportedObject* sourceFrame =
            DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
                source, source.importGeneration, recordHandle);
        const DRW_UnsupportedObject* layerExtensionFrame =
            DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
                source, source.importGeneration, 0x13Cu);
        const DRW_UnsupportedObject* tableStyleFrame =
            DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
                source, source.importGeneration, tableStyleHandle);
        if (root == source.namedObjectDictionary.m_entries.end()
            || root->m_handle != recordHandle
            || std::count_if(
                source.namedObjectDictionary.m_entries.begin(),
                source.namedObjectDictionary.m_entries.end(),
                [&rootName](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == rootName;
                }) != 1
            || record == nullptr || record->handle != recordHandle
            || record->parentHandle != source.namedObjectDictionary.handle
            || record->reactorHandles
                != std::vector<std::uint32_t>{source.namedObjectDictionary.handle}
            || record->m_cloning != 1
            || record->m_values.size() != 1u
            || record->m_values.front().code() != 90
            || record->m_values.front().type() != DRW_Variant::INTEGER
            || record->m_values.front().i_val() != 1
            || record->m_dataEntries.size() != 2u
            || record->m_dataEntries[0].code() != 90
            || record->m_dataEntries[0].type() != DRW_Variant::INTEGER
            || record->m_dataEntries[0].i_val() != 1
            || record->m_dataEntries[1].code() != 330
            || record->m_dataEntries[1].type() != DRW_Variant::INTEGER64
            || record->m_dataEntries[1].i64_val() != tableStyleHandle
            || record->m_handleValues
                != std::vector<std::pair<int, std::uint32_t>>{{330, tableStyleHandle}}
            || !record->m_rawData.empty() || record->m_rawDataValid
            || record->xDictHandle != 0u || !record->appData.empty()
            || !record->extData.empty() || record->hasDataStorageBinaryData()
            || !record->hasDwgCommonLinkTail()
            || tableStyle == nullptr || tableStyle->m_name != "Standard"
            || sourceFrame == nullptr || sourceFrame->m_objectType != 79u
            || sourceFrame->m_version != DRW::AC1021
            || !DxIfaceStandardDwgCaptureTestAccess::standardSourceEligible(
                source, recordHandle)
            || sourceLayerExtensionOwnerMatches != 1u
            || sourceLayerExtensionOwner == nullptr
            || sourceLayerExtensionOwner->handle != 0x10u
            || sourceLayerExtensionMatches != 1u
            || sourceLayerExtension == nullptr
            || sourceLayerExtension->parentHandle
                != sourceLayerExtensionOwner->handle
            || !sourceLayerExtension->m_entries.empty()
            || !sourceLayerExtension->reactorHandles.empty()
            || layerExtensionFrame == nullptr
            || layerExtensionFrame->m_objectType != 42u
            || !DxIfaceStandardDwgCaptureTestAccess::standardSourceEligible(
                source, 0x13Cu)
            || !DxIfaceStandardDwgCaptureTestAccess::standardSourceEligible(
                source, 0x7Eu)
            || !DxIfaceStandardDwgCaptureTestAccess::standardSourceEligible(
                source, 0x162u)
            || tableStyleFrame == nullptr || tableStyleFrame->m_objectType != 504u)
            return fail("AC1021 recompose-data record/target profile changed");
        dx_data projection;
        const bool projectionSelected =
            DxIfaceStandardDwgCaptureTestAccess::
                selectPhysicalAc1021RecomposeDataGraph(source, projection);
        if (!projectionSelected) {
            std::cerr << "AC1021 recompose-data projection selection failed: tableStyles="
                      << source.tableStyles.size() << " cellStyleMaps="
                      << source.cellStyleMaps.size() << " xRecords="
                      << source.xRecords.size() << " projectionDictionaries="
                      << projection.dictionaries.size() << '\n';
            return fail("AC1021 recompose-data source projection is not closed");
        }
        if (projection.xRecords.size() != 1u
            || projection.tableStyles.size() != 1u
            || DxIfaceStandardDwgCaptureTestAccess::
                standardSourceFrameCount(projection) != 5u
            || projection.cellStyleMaps.size() != 1u
            || projection.namedObjectDictionary.m_entries.size() != 2u) {
            std::cerr << "AC1021 recompose-data projection counts xrecords="
                      << projection.xRecords.size() << " tableStyles="
                      << projection.tableStyles.size() << " standardFrames="
                      << DxIfaceStandardDwgCaptureTestAccess::
                             standardSourceFrameCount(projection)
                      << " cellStyleMaps=" << projection.cellStyleMaps.size()
                      << " NODEntries="
                      << projection.namedObjectDictionary.m_entries.size()
                      << '\n';
            return fail("AC1021 recompose-data source projection is not closed");
        }

        struct Writer final : dx_iface {
            bool mutateAfterObjects{false};
            void writeObjects() override {
                dx_iface::writeObjects();
                if (!mutateAfterObjects || cData == nullptr) return;
                for (DRW_XRecord& item : cData->xRecords)
                    if (item.handle == 246776u) {
                        item.reactorHandles.clear();
                        return;
                    }
            }
        } writer;
        writer.cData = &projection;
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-recompose-data-ac1021-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel = "AC1021 recompose-data sentinel\n";
        const auto seedDestination = [&]() {
            std::ofstream output(outputPath, std::ios::binary | std::ios::trunc);
            return output && static_cast<bool>(output << sentinel);
        };
        const auto destinationIsSentinel = [&]() {
            std::ifstream input(outputPath, std::ios::binary);
            const std::string actual{
                std::istreambuf_iterator<char>(input), {}};
            return actual == sentinel;
        };
        const auto write = [&]() {
            return writer.fileExport(
                outputPath.string(), DRW::AC1021, binary, &projection,
                false, false, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        if (!seedDestination())
            return fail("could not seed AC1021 recompose-data sentinel");
        writer.mutateAfterObjects = true;
        if (write() || !destinationIsSentinel())
            return fail("late AC1021 recompose-data mutation published output");
        DRW_XRecord* mutableRecord = nullptr;
        for (DRW_XRecord& item : projection.xRecords)
            if (item.handle == recordHandle) mutableRecord = &item;
        if (mutableRecord == nullptr || !mutableRecord->reactorHandles.empty()) {
            std::cerr << "AC1021 recompose-data mutation hook did not reach OBJECTS; detail="
                      << writer.extensionGraphFailureDetail() << '\n';
            return fail("late AC1021 recompose-data mutation did not run");
        }
        mutableRecord->reactorHandles = {projection.namedObjectDictionary.handle};
        writer.mutateAfterObjects = false;
        if (!write())
            return fail("restored AC1021 recompose-data graph did not retry on same adapter");
        if (!DxIfaceStandardDwgCaptureTestAccess::standardDwgOutputQualified(
                writer, source.importGeneration, 0x13Cu))
            return fail("AC1021 recompose-data layer extension DICTIONARY source frame was not output-qualified");
        for (const std::uint32_t handle : {0x7Eu, 0x162u, recordHandle}) {
            if (!DxIfaceStandardDwgCaptureTestAccess::standardDwgOutputQualified(
                    writer, source.importGeneration, handle))
                return fail("AC1021 Recompose Data TABLESTYLE graph standard frame "
                    + std::to_string(handle)
                    + " lacks finalized output proof");
        }

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1021
            || !output.hasNamedObjectDictionary)
            return fail("AC1021 recompose-data output readback import failed");
        const auto outputRoot = std::find_if(
            output.namedObjectDictionary.m_entries.begin(),
            output.namedObjectDictionary.m_entries.end(),
            [&rootName](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == rootName;
            });
        const DRW_XRecord* outputRecord = outputRoot
                == output.namedObjectDictionary.m_entries.end()
            ? nullptr : uniqueRecord(output, outputRoot->m_handle);
        if (std::count_if(
                output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [&rootName](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == rootName;
                }) != 1
            || outputRoot == output.namedObjectDictionary.m_entries.end()
            || outputRoot->m_dxfHandleCode
                != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
            || outputRecord == nullptr
            || outputRecord->parentHandle != output.namedObjectDictionary.handle
            || outputRecord->reactorHandles
                != std::vector<std::uint32_t>{output.namedObjectDictionary.handle}
            || outputRecord->m_values.size() != 1u
            || outputRecord->m_values.front().code() != 90
            || outputRecord->m_values.front().type() != DRW_Variant::INTEGER
            || outputRecord->m_values.front().i_val() != 1
            || outputRecord->m_dataEntries.size() != 2u
            || outputRecord->m_dataEntries[0].code() != 90
            || outputRecord->m_dataEntries[0].i_val() != 1
            || outputRecord->m_dataEntries[1].code() != 330
            || outputRecord->m_dataEntries[1].type() != DRW_Variant::INTEGER64
            || outputRecord->m_handleValues.size() != 1u
            || outputRecord->m_handleValues.front().first != 330)
            return fail("AC1021 recompose-data readback changed root or ordered handle payload");
        const std::uint32_t outputTableStyleHandle =
            outputRecord->m_handleValues.front().second;
        const DRW_TableStyle* outputTableStyle =
            uniqueTableStyle(output, outputTableStyleHandle);
        if (outputRecord->m_dataEntries[1].i64_val()
                != outputTableStyleHandle
            || outputTableStyle == nullptr
            || outputTableStyle->m_name != "Standard")
            return fail("AC1021 recompose-data code-330 target no longer resolves to Standard TABLESTYLE");
        const DRW_Dictionary* styleOwner = nullptr;
        std::size_t styleOwnerMatches = 0u;
        for (const DRW_Dictionary& dictionary : output.dictionaries) {
            if (dictionary.handle != outputTableStyle->parentHandle)
                continue;
            styleOwner = &dictionary;
            ++styleOwnerMatches;
        }
        if (styleOwnerMatches != 1u || styleOwner == nullptr
            || styleOwner->parentHandle != output.namedObjectDictionary.handle
            || styleOwner->m_entries.size() != 1u
            || styleOwner->m_entries.front().m_name != "Standard"
            || styleOwner->m_entries.front().m_handle
                != outputTableStyle->handle
            || std::count_if(
                output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [styleOwner](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_TABLESTYLE"
                        && entry.m_handle == styleOwner->handle;
                }) != 1)
            return fail("AC1021 recompose-data readback lost NOD/TABLESTYLE owner edges");
        const DRW_Dictionary* styleExtension = nullptr;
        std::size_t styleExtensionMatches = 0u;
        for (const DRW_Dictionary& dictionary : output.dictionaries) {
            if (dictionary.handle != outputTableStyle->xDictHandle)
                continue;
            styleExtension = &dictionary;
            ++styleExtensionMatches;
        }
        const DRW_CellStyleMap* outputCellMap = nullptr;
        if (styleExtensionMatches == 1u && styleExtension != nullptr
            && styleExtension->parentHandle == outputTableStyle->handle
            && styleExtension->m_entries.size() == 1u
            && styleExtension->m_entries.front().m_name
                == "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP") {
            for (const DRW_CellStyleMap& candidate : output.cellStyleMaps) {
                if (candidate.handle != styleExtension->m_entries.front().m_handle)
                    continue;
                if (outputCellMap != nullptr) {
                    outputCellMap = nullptr;
                    break;
                }
                outputCellMap = &candidate;
            }
        }
        if (outputCellMap == nullptr
            || outputCellMap->parentHandle != styleExtension->handle
            || outputCellMap->reactorHandles
                != std::vector<std::uint32_t>{styleExtension->handle}
            || outputCellMap->m_cellStyles.size() != 3u)
            return fail("AC1021 recompose-data TABLESTYLE extension/CELLSTYLEMAP graph did not read back closed");
        for (const DRW_Layer& sourceLayer : projection.layers) {
            if (sourceLayer.xDictHandle == 0u)
                continue;
            const DRW_Layer* outputLayer = nullptr;
            std::size_t outputLayerMatches = 0u;
            for (const DRW_Layer& candidate : output.layers) {
                if (candidate.name != sourceLayer.name)
                    continue;
                outputLayer = &candidate;
                ++outputLayerMatches;
            }
            const DRW_Dictionary* outputLayerExtension = nullptr;
            std::size_t outputLayerExtensionMatches = 0u;
            if (outputLayer != nullptr) {
                for (const DRW_Dictionary& candidate : output.dictionaries) {
                    if (candidate.handle != outputLayer->xDictHandle)
                        continue;
                    outputLayerExtension = &candidate;
                    ++outputLayerExtensionMatches;
                }
            }
            if (outputLayerMatches != 1u || outputLayer == nullptr
                || outputLayerExtensionMatches != 1u
                || outputLayerExtension == nullptr
                || outputLayerExtension->parentHandle != outputLayer->handle
                || !outputLayerExtension->m_entries.empty())
                return fail("AC1021 recompose-data layer extension DICTIONARY did not read back closed");
            if (sourceLayer.xDictHandle == 0x13Cu
                && (outputLayer->xDictHandle
                        != outputLayerExtension->handle
                    || !outputLayerExtension->reactorHandles.empty()))
                return fail("AC1021 recompose-data selected layer extension identity/roles changed on readback");
        }
        std::cout << "AC1021 ACDB_RECOMPOSE_DATA source frame handle=0x"
                  << std::hex << recordHandle << std::dec
                  << " offset=" << sourceFrame->m_objectOffset
                  << " size=" << sourceFrame->m_objectSize
                  << " sourceHandleCode=330 target=TABLESTYLE:Standard outputTarget=0x"
                  << std::hex << outputTableStyleHandle << std::dec << ".\n"
                  << "Physical AC1021 ACDB_RECOMPOSE_DATA "
                  << (binary ? "Binary" : "ASCII")
                  << " output/readback preserved its scalar and TABLESTYLE handle reference; late reactor mutation preserved the destination and same-adapter retry succeeded.\n";
    }
    return true;
}

bool physicalTableStyleSourceProfile(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1018
        || source.tableStyles.size() != 1u)
        return fail("physical TABLESTYLE source is not the one-record AC1018 profile");

    const DRW_TableStyle& style = source.tableStyles.front();
    if (style.m_name != "Standard" || style.m_rowStyles.size() != 3u
        || style.m_r24PrefixPresent || !style.m_cellStyles.empty())
        return fail("physical AC1018 TABLESTYLE header is outside the legacy profile");
    for (const DRW_TableStyleRowStyle& row : style.m_rowStyles) {
        if (row.m_borders.size() != 6u)
            return fail("physical AC1018 TABLESTYLE row has the wrong border count");
        for (std::size_t index = 0; index < row.m_borders.size(); ++index) {
            const DRW_TableStyleBorder& border = row.m_borders[index];
            if (border.m_edgeFlags != static_cast<int>(1u << index)
                || border.m_lineWeight != -2
                || border.m_propertyOverrideFlags != 0
                || border.m_borderType != 0
                || border.m_lineTypeHandle != 0u
                || border.m_doubleLineSpacing != 0.0)
                return fail("physical AC1018 TABLESTYLE border lost its signed lineweight or legacy defaults");
        }
    }
    std::cerr << "Physical AC1018 TABLESTYLE source profile passed: 3 rows, "
                 "18 signed -2 lineweights, and legacy border defaults.\n";
    return true;
}

bool physicalAc1018TableStyleOutputRefusal(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1018
        || source.tableStyles.size() != 1u
        || !source.hasNamedObjectDictionary)
        return fail("physical TABLESTYLE source is not the selected AC1018 profile");

    const DRW_TableStyle& style = source.tableStyles.front();
    constexpr double heights[]{4.5, 6.0, 4.5};
    constexpr int alignments[]{2, 5, 5};
    if (style.handle != 0x6Bu || style.m_name != "Standard"
        || style.parentHandle != 0x6Au || style.m_rowStyles.size() != 3u
        || style.m_r24PrefixPresent || !style.m_cellStyles.empty()
        || style.m_flowDirection != 0 || style.m_flags != 0
        || style.m_horizontalCellMargin != 1.5
        || style.m_verticalCellMargin != 1.5
        || style.m_titleSuppressed || style.m_headerSuppressed)
        return fail("physical AC1018 TABLESTYLE changed from its receipt-bound legacy profile");

    const DRW_UnsupportedObject* sourceFrame =
        DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
            source, source.importGeneration, style.handle);
    if (sourceFrame == nullptr || sourceFrame->m_objectType != 505
        || sourceFrame->m_handle != style.handle
        || sourceFrame->m_version != DRW::AC1018
        || !sourceFrame->m_isCustomClass
        || !sourceFrame->m_typedPayloadValidated
        || sourceFrame->m_className != "AcDbTableStyle"
        || sourceFrame->m_recordName != "TABLESTYLE"
        || sourceFrame->m_commonLinkEvidence
            != DRW_DwgCommonLinkEvidence::Unknown)
        return fail("physical AC1018 TABLESTYLE source-frame identity changed");

    const DRW_Dictionary* styleDictionary = nullptr;
    std::size_t rootMatches = 0u;
    std::size_t dictionaryMatches = 0u;
    for (const DRW_Dictionary::Entry& entry :
         source.namedObjectDictionary.m_entries) {
        if (entry.m_name != "ACAD_TABLESTYLE")
            continue;
        ++rootMatches;
        for (const DRW_Dictionary& dictionary : source.dictionaries) {
            if (dictionary.handle != entry.m_handle)
                continue;
            styleDictionary = &dictionary;
            ++dictionaryMatches;
        }
    }
    if (rootMatches != 1u || dictionaryMatches != 1u
        || styleDictionary == nullptr || styleDictionary->handle != 0x6Au
        || styleDictionary->parentHandle
            != source.namedObjectDictionary.handle
        || styleDictionary->m_entries.size() != 1u
        || styleDictionary->m_entries.front().m_name != style.m_name
        || styleDictionary->m_entries.front().m_handle != style.handle)
        return fail("physical AC1018 TABLESTYLE root/dictionary key binding changed");

    const auto validCmc = [](const DRW_TableStyleCmcColor& color,
                             std::uint8_t method, int rgb) {
        return color.m_rgb == rgb && color.m_name.empty()
            && color.m_bookName.empty() && color.m_method == method
            && color.m_flags == 0u && color.m_reservedIndex == 0u;
    };
    for (std::size_t index = 0u; index < style.m_rowStyles.size(); ++index) {
        const DRW_TableStyleRowStyle& row = style.m_rowStyles[index];
        if (row.m_textStyleHandle != 0x11u
            || row.m_textHeight != heights[index]
            || row.m_textAlignment != alignments[index]
            || row.m_textColor != 0
            || !validCmc(row.m_textColorCmc, 0xC1u, -1)
            || row.m_fillColor != 256
            || !validCmc(row.m_fillColorCmc, 0xC8u, 0)
            || row.m_hasBackgroundColor || row.m_valueDataType != 0
            || row.m_valueUnitType != 0 || !row.m_valueFormatString.empty()
            || row.m_borders.size() != 6u)
            return fail("physical AC1018 TABLESTYLE row differs from the witnessed legacy values");
        for (std::size_t borderIndex = 0u;
             borderIndex < row.m_borders.size(); ++borderIndex) {
            const DRW_TableStyleBorder& border = row.m_borders[borderIndex];
            if (border.m_edgeFlags != static_cast<int>(1u << borderIndex)
                || border.m_lineWeight != -2 || border.m_visible != 1
                || border.m_color != 0
                || !validCmc(border.m_colorCmc, 0xC1u, -1)
                || border.m_propertyOverrideFlags != 0
                || border.m_borderType != 0 || border.m_lineTypeHandle != 0u
                || border.m_doubleLineSpacing != 0.0)
                return fail("physical AC1018 TABLESTYLE border differs from the witnessed profile");
        }
    }
    std::size_t textStyleMatches = 0u;
    const DRW_Textstyle* textStyle = nullptr;
    for (const DRW_Textstyle& candidate : source.textStyles) {
        if (candidate.handle != 0x11u)
            continue;
        textStyle = &candidate;
        ++textStyleMatches;
    }
    if (textStyleMatches != 1u || textStyle == nullptr
        || textStyle->name != "Standard")
        return fail("physical AC1018 TABLESTYLE text-style source dependency changed");

    const bool styleAlreadyQualified =
        DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
            source, source.importGeneration, style.handle);
    const bool dictionaryAlreadyQualified =
        DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
            source, source.importGeneration, styleDictionary->handle);
    if (styleAlreadyQualified || dictionaryAlreadyQualified)
        return fail("physical AC1018 TABLESTYLE unexpectedly entered output-qualified state");

    // This full-import attempt deliberately does not prune unrelated records.
    // Its refusal is the current source-closure boundary, not a TABLESTYLE
    // serializer result. Selected generated writer order is covered separately.
    for (const bool binary : {false, true}) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-tablestyle-ac1018-refusal-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel =
            "preserve physical AC1018 TABLESTYLE destination\n";
        {
            std::ofstream existing(outputPath,
                                   std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not seed physical AC1018 TABLESTYLE refusal sentinel");
        }

        dx_iface writer;
        const bool refused = !writer.fileExport(
            outputPath.string(), DRW::AC1024, binary, &source, false, true,
            dx_dxfSourceTextPolicy::RequireValidSource,
            DRW::DxfTextWritePolicy::RequireLossless,
            dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
            dx_dwgReadCompletenessPolicy::AllowPartial);
        std::ifstream input(outputPath, std::ios::binary);
        const std::string contents{
            std::istreambuf_iterator<char>{input}, {}};
        if (!refused || (!input.good() && !input.eof())
            || contents != sentinel
            || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, style.handle)
            || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, styleDictionary->handle))
            return fail("physical AC1018 whole-source refusal did not preserve destination and TABLESTYLE qualification state");
    }
    std::cerr << "Physical AC1018 TABLESTYLE source profile passed; full-source "
                 "ASCII/Binary export remains atomically refused and does not "
                 "qualify the TABLESTYLE graph.\n";
    return true;
}

bool physicalAc1018EmptyTextStyleOutputRefusal(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1018)
        return fail("physical empty-name STYLE source is not AC1018 DWG");

    auto emptyStyle = std::find_if(
        source.textStyles.begin(), source.textStyles.end(),
        [](const DRW_Textstyle& style) { return style.name.empty(); });
    if (emptyStyle == source.textStyles.end()
        || emptyStyle->handle != 0xDFu
        || emptyStyle->font != "ltypeshp.shx"
        || emptyStyle->bigFont.size() != 0u
        || (emptyStyle->flags & 0x01) != 0)
        return fail("physical AC1018 empty-name STYLE profile changed");

    const DRW_Textstyle original = *emptyStyle;
    const std::vector<std::string> expectedNames{
        "Standard", "SIMPLEX", "COMPLEX", "ROMANS", "symbol"};
    const auto stamp = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto output = std::filesystem::temp_directory_path()
            / ("libdxfrw-ac1018-empty-style-" + std::to_string(stamp)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const std::string sentinel =
            "preserve AC1018 empty-name STYLE destination\n";
        {
            std::ofstream prior(output, std::ios::binary);
            if (!prior)
                return fail("could not create empty-name STYLE destination sentinel");
            prior << sentinel;
            if (!prior)
                return fail("could not write empty-name STYLE destination sentinel");
        }

        dx_data projection;
        projection.sourceVersion = source.sourceVersion;
        projection.textStyles = source.textStyles;
        projection.appIds = source.appIds;
        auto projectedEmptyStyle = std::find_if(
            projection.textStyles.begin(), projection.textStyles.end(),
            [&original](const DRW_Textstyle& style) {
                return style.handle == original.handle;
            });
        if (projectedEmptyStyle == projection.textStyles.end()
            || !projectedEmptyStyle->name.empty()) {
            std::filesystem::remove(output);
            return fail("selected physical STYLE projection lost the empty-name source row");
        }

        dx_iface exporter;
        auto* text = new DRW_Text();
        text->styleH.ref = original.handle;
        text->style.clear();
        projection.mBlock->ent.push_back(text);
        const bool referencedRejected = !exporter.fileExport(
            output.string(), DRW::AC1024, binary, &projection, false, true);
        std::ifstream refusedOutput(output, std::ios::binary);
        const std::string refusedBytes{
            std::istreambuf_iterator<char>(refusedOutput),
            std::istreambuf_iterator<char>()};
        if (!referencedRejected || refusedBytes != sentinel
            || projectedEmptyStyle->name != original.name
            || projectedEmptyStyle->handle != original.handle
            || projectedEmptyStyle->font != original.font
            || projectedEmptyStyle->flags != original.flags) {
            std::filesystem::remove(output);
            return fail("referenced empty-name STYLE did not refuse atomically and preserve caller state");
        }

        projectedEmptyStyle->flags |= 0x01;
        const bool shapeStyleRejected = !exporter.fileExport(
            output.string(), DRW::AC1024, binary, &projection, false, true);
        std::ifstream shapeRefusedOutput(output, std::ios::binary);
        const std::string shapeRefusedBytes{
            std::istreambuf_iterator<char>(shapeRefusedOutput),
            std::istreambuf_iterator<char>()};
        if (!shapeStyleRejected || shapeRefusedBytes != sentinel
            || projectedEmptyStyle->name != original.name
            || projectedEmptyStyle->handle != original.handle
            || projectedEmptyStyle->font != original.font
            || projectedEmptyStyle->flags != (original.flags | 0x01)) {
            projectedEmptyStyle->flags = original.flags;
            std::filesystem::remove(output);
            return fail("referenced shape STYLE with empty name was emitted or changed caller state");
        }
        projectedEmptyStyle->flags = original.flags;

        projection.mBlock->ent.remove(text);
        delete text;
        if (!exporter.fileExport(output.string(), DRW::AC1024, binary,
                                 &projection, false, true)) {
            std::filesystem::remove(output);
            return fail("unreferenced empty-name STYLE could not be omitted on same-adapter retry");
        }
        dx_iface outputReader;
        dx_data outputData;
        if (!outputReader.fileImport(output.string(), &outputData, false)
            || outputData.textStyles.size() != expectedNames.size()) {
            std::filesystem::remove(output);
            return fail("empty-name STYLE projection did not freshly import with the expected table size");
        }
        std::vector<std::string> outputNames;
        for (const DRW_Textstyle& style : outputData.textStyles)
            outputNames.push_back(style.name);
        std::sort(outputNames.begin(), outputNames.end());
        std::vector<std::string> sortedExpectedNames = expectedNames;
        std::sort(sortedExpectedNames.begin(), sortedExpectedNames.end());
        if (outputNames != sortedExpectedNames
            || projectedEmptyStyle->name != original.name) {
            std::filesystem::remove(output);
            return fail("ASCII/Binary STYLE output did not omit only the empty-name row");
        }
        std::filesystem::remove(output);
    }
    std::cerr << "Physical AC1018 unreferenced empty-name STYLE is omitted from selected "
                 "ASCII/Binary output; a referenced row refuses atomically, and "
                 "same-adapter retry freshly imports the five named records.\n";
    return true;
}

bool physicalTableStyleOutputReadback(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024
        || source.tableStyles.size() != 1u
        || !source.hasNamedObjectDictionary)
        return fail("physical TABLESTYLE source is not the one-record AC1024 R24 profile");

    const auto sameAsciiSymbol = [](const std::string& lhs,
                                    const std::string& rhs) {
        return lhs.size() == rhs.size()
            && std::equal(lhs.begin(), lhs.end(), rhs.begin(),
                [](unsigned char left, unsigned char right) {
                    return std::toupper(left) == std::toupper(right);
                });
    };
    const auto uniqueDictionary = [](const dx_data& data,
                                     std::uint32_t handle) {
        const DRW_Dictionary* result = nullptr;
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle != handle)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_Dictionary*>(nullptr);
            result = &dictionary;
        }
        return result;
    };
    const auto uniqueTextStyle = [](const dx_data& data,
                                    std::uint32_t handle) {
        const DRW_Textstyle* result = nullptr;
        for (const DRW_Textstyle& style : data.textStyles) {
            if (style.handle != handle)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_Textstyle*>(nullptr);
            result = &style;
        }
        return result;
    };
    const auto tableStyleDictionary = [&uniqueDictionary, &sameAsciiSymbol](
            const dx_data& data) {
        if (!data.hasNamedObjectDictionary)
            return static_cast<const DRW_Dictionary*>(nullptr);
        std::uint32_t handle = 0u;
        std::size_t matches = 0u;
        for (const DRW_Dictionary::Entry& entry :
             data.namedObjectDictionary.m_entries) {
            if (!sameAsciiSymbol(entry.m_name, "ACAD_TABLESTYLE"))
                continue;
            handle = entry.m_handle;
            ++matches;
        }
        if (matches != 1u)
            return static_cast<const DRW_Dictionary*>(nullptr);
        return uniqueDictionary(data, handle);
    };
    const auto tableStyleEntryCount = [&sameAsciiSymbol](
            const DRW_Dictionary& dictionary, const std::string& name,
            std::uint32_t handle) {
        const std::size_t keyMatches = static_cast<std::size_t>(std::count_if(
            dictionary.m_entries.begin(), dictionary.m_entries.end(),
            [&sameAsciiSymbol, &name](const DRW_Dictionary::Entry& entry) {
                return sameAsciiSymbol(entry.m_name, name);
            }));
        const std::size_t targetMatches = static_cast<std::size_t>(std::count_if(
            dictionary.m_entries.begin(), dictionary.m_entries.end(),
            [handle](const DRW_Dictionary::Entry& entry) {
                return entry.m_handle == handle;
            }));
        if (keyMatches != 1u || targetMatches != 1u)
            return std::size_t{0};
        return static_cast<std::size_t>(std::count_if(
            dictionary.m_entries.begin(), dictionary.m_entries.end(),
            [&sameAsciiSymbol, &name, handle](
                    const DRW_Dictionary::Entry& entry) {
                return sameAsciiSymbol(entry.m_name, name)
                    && entry.m_handle == handle;
            }));
    };

    DRW_TableStyle& sourceStyle = source.tableStyles.front();
    const DRW_Dictionary* sourceDictionary = tableStyleDictionary(source);
    if (sourceStyle.handle == 0u || sourceStyle.m_name != "Standard"
        || sourceDictionary == nullptr
        || sourceDictionary->parentHandle != source.namedObjectDictionary.handle
        || sourceStyle.parentHandle != sourceDictionary->handle
        || tableStyleEntryCount(*sourceDictionary, sourceStyle.m_name,
                                sourceStyle.handle) != 1u)
        return fail("physical TABLESTYLE ACAD_TABLESTYLE root/key/owner is not uniquely closed");

    const auto validCmc = [](const DRW_TableStyleCmcColor& cmc,
                             std::uint8_t method) {
        return cmc.m_rgb == -1 && cmc.m_name.empty()
            && cmc.m_bookName.empty() && cmc.m_method == method
            && cmc.m_flags == 0u && cmc.m_reservedIndex == 0u;
    };
    const auto validMargins = [](const DRW_TableStyleCellStyle& style,
                                 bool overridden) {
        return overridden
            ? style.m_marginOverrideFlags == 1
                && style.m_verticalMargin == 0.06
                && style.m_horizontalMargin == 0.06
                && style.m_bottomMargin == 0.06
                && style.m_rightMargin == 0.06
                && style.m_marginHorizontalSpacing == 0.18
                && style.m_marginVerticalSpacing == 0.18
            : style.m_marginOverrideFlags == 0
                && style.m_verticalMargin == 0.0
                && style.m_horizontalMargin == 0.0
                && style.m_bottomMargin == 0.0
                && style.m_rightMargin == 0.0
                && style.m_marginHorizontalSpacing == 0.0
                && style.m_marginVerticalSpacing == 0.0;
    };
    const auto validStyle = [&validCmc, &validMargins](
            const DRW_TableStyleCellStyle& style, int id, int styleClass,
            const char* name, int alignment, double textHeight,
            int mergeFlags, std::uint32_t textStyleHandle,
            std::size_t borderCount, bool marginsOverridden,
            std::uint8_t backgroundColorMethod) {
        const DRW_TableStyleContentFormat& format = style.m_contentFormat;
        if (style.m_type != 5 || !style.m_hasData
            || style.m_propertyOverrideFlags != 0u
            || style.m_mergeFlags != static_cast<std::uint32_t>(mergeFlags)
            || style.m_backgroundColor != 256
            || !validCmc(style.m_backgroundColorCmc, backgroundColorMethod)
            || style.m_contentLayout != 1u
            || format.m_propertyOverrideFlags != 0u
            || format.m_propertyFlags != 0u
            || format.m_valueDataType != 512
            || format.m_valueUnitType != 0
            || !format.m_valueFormatString.empty()
            || format.m_rotation != 0.0 || format.m_blockScale != 1.0
            || format.m_cellAlignment != alignment
            || format.m_contentColor != 0
            || !validCmc(format.m_contentColorCmc, 0xC1u)
            || format.m_textStyleHandle != textStyleHandle
            || format.m_textHeight != textHeight
            || !validMargins(style, marginsOverridden)
            || style.m_id != id || style.m_styleClass != styleClass
            || style.m_name != name || style.m_borders.size() != borderCount)
            return false;
        for (std::size_t index = 0; index < style.m_borders.size(); ++index) {
            const DRW_TableStyleBorder& border = style.m_borders[index];
            if (border.m_edgeFlags != static_cast<int>(1u << index)
                || border.m_propertyOverrideFlags != 0
                || border.m_borderType != 1 || border.m_color != 0
                || !validCmc(border.m_colorCmc, 0xC1u)
                || border.m_lineWeight != -2
                || border.m_lineTypeHandle != 0u || border.m_visible != 0
                || border.m_doubleLineSpacing != 0.045)
                return false;
        }
        return true;
    };
    const std::uint32_t physicalTextStyleHandle =
        sourceStyle.m_cellStyles.empty() ? 0u
        : sourceStyle.m_cellStyles.front().m_contentFormat.m_textStyleHandle;
    const auto standardMargins = [&validMargins](
            const DRW_TableStyleCellStyle& style) {
        return validMargins(style, true);
    };
    const auto inheritedMargins = [&validMargins](
            const DRW_TableStyleCellStyle& style) {
        return validMargins(style, false);
    };
    const bool customMarginsOverridden = std::all_of(
        sourceStyle.m_cellStyles.cbegin(), sourceStyle.m_cellStyles.cend(),
        standardMargins);
    const bool customMarginsInherited = std::all_of(
        sourceStyle.m_cellStyles.cbegin(), sourceStyle.m_cellStyles.cend(),
        inheritedMargins);
    if (!sourceStyle.m_r24PrefixPresent
        || sourceStyle.m_r24ClassVersion != 0u
        || (sourceStyle.m_r24UnknownValue1 != 0
            && sourceStyle.m_r24UnknownValue1 != 8)
        || sourceStyle.m_r24UnknownValue2 != 101
        || sourceStyle.m_unknownHandle != 0u
        || sourceStyle.m_flowDirection != 0 || sourceStyle.m_flags != 0
        || sourceStyle.m_horizontalCellMargin != 0.0
        || sourceStyle.m_verticalCellMargin != 0.0
        || sourceStyle.m_titleSuppressed || sourceStyle.m_headerSuppressed
        || !sourceStyle.m_rowStyles.empty()
        || sourceStyle.m_cellStyles.size() != 3u
        || (!customMarginsOverridden && !customMarginsInherited)
        || !validStyle(sourceStyle.m_tableCellStyle, 4, 2, "Table", 1,
                       0.18, 0, 0u, 0u, true, 0xC8u)
        || !validStyle(sourceStyle.m_cellStyles[0], 1, 1, "_TITLE", 5,
                       0.25, 0x8000, physicalTextStyleHandle, 6u,
                       customMarginsOverridden, 0xC8u)
        || !validStyle(sourceStyle.m_cellStyles[1], 2, 1, "_HEADER", 5,
                       0.18, 0, physicalTextStyleHandle, 6u,
                       customMarginsOverridden, 0xC8u)
        || !validStyle(sourceStyle.m_cellStyles[2], 3, 2, "_DATA", 2,
                       0.18, 0, physicalTextStyleHandle, 6u,
                       customMarginsOverridden, 0xC8u))
        return fail("physical TABLESTYLE source fields are outside the admitted R24 profile");
    const DRW_Textstyle* sourceTextStyle =
        uniqueTextStyle(source, physicalTextStyleHandle);
    if (physicalTextStyleHandle == 0u || sourceTextStyle == nullptr
        || sourceTextStyle->name.empty())
        return fail("physical TABLESTYLE source text-style reference does not resolve uniquely");

    for (const bool binary : {false, true}) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-tablestyle-physical-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel =
            "preserve physical R24 TABLESTYLE destination\n";
        {
            std::ofstream existing(outputPath,
                                   std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not seed physical TABLESTYLE destination sentinel");
        }
        dx_iface writer;
        const auto exportPartial = [&]() {
            return writer.fileExport(
                outputPath.string(), DRW::AC1024, binary, &source, false, true,
                dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        const auto destinationIsSentinel = [&]() {
            std::ifstream input(outputPath, std::ios::binary);
            const std::string contents{
                std::istreambuf_iterator<char>{input}, {}};
            return input.good() || input.eof() ? contents == sentinel : false;
        };
        const std::int32_t sourcePrefixValue1 =
            sourceStyle.m_r24UnknownValue1;
        sourceStyle.m_r24UnknownValue1 = 9;
        const bool prefixRejected = !exportPartial();
        sourceStyle.m_r24UnknownValue1 = sourcePrefixValue1;
        if (!prefixRejected || !destinationIsSentinel())
            return fail("unwitnessed physical R24 TABLESTYLE prefix was not refused atomically");
        sourceStyle.m_cellStyles.front().m_contentFormat.m_textStyleHandle =
            0x999u;
        const bool referenceRejected = !exportPartial();
        sourceStyle.m_cellStyles.front().m_contentFormat.m_textStyleHandle =
            physicalTextStyleHandle;
        if (!referenceRejected || !destinationIsSentinel())
            return fail("unresolved physical R24 TABLESTYLE text-style reference was not refused atomically");
        if (!exportPartial())
            return fail("corrected physical R24 TABLESTYLE could not retry on the same adapter: "
                + writer.extensionGraphFailureDetail());

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1024
            || output.rawTableStyles.size() != 1u
            || output.tableStyles.size() != 1u)
            return fail("physical R24 TABLESTYLE output did not freshly import as one raw and typed style record");
        const DRW_Dictionary* outputDictionary =
            tableStyleDictionary(output);
        const DRW_RawDxfObject& raw = output.rawTableStyles.front();
        if (outputDictionary == nullptr
            || outputDictionary->parentHandle
                != output.namedObjectDictionary.handle
            || raw.name != "TABLESTYLE"
            || raw.handle == 0u || raw.handle == DRW::NoHandle
            || raw.parentHandle != outputDictionary->handle
            || tableStyleEntryCount(*outputDictionary, sourceStyle.m_name,
                                    raw.handle) != 1u)
            return fail("physical ACAD_TABLESTYLE output key/owner/readback is not uniquely closed");

        const auto integerValues = [&raw](int code) {
            std::vector<int> values;
            for (const DRW_Variant& group : raw.groups)
                if (group.code() == code
                    && group.type() == DRW_Variant::INTEGER)
                    values.push_back(group.i_val());
            return values;
        };
        const auto doubleValues = [&raw](int code) {
            std::vector<double> values;
            for (const DRW_Variant& group : raw.groups)
                if (group.code() == code
                    && group.type() == DRW_Variant::DOUBLE)
                    values.push_back(group.d_val());
            return values;
        };
        const auto stringValues = [&raw](int code) {
            std::vector<std::string> values;
            for (const DRW_Variant& group : raw.groups)
                if (group.code() == code
                    && group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr)
                    values.emplace_back(group.c_str());
            return values;
        };
        const auto countString = [&raw](int code, const char* value) {
            return static_cast<std::size_t>(std::count_if(
                raw.groups.begin(), raw.groups.end(), [code, value](
                        const DRW_Variant& group) {
                    return group.code() == code
                        && group.type() == DRW_Variant::STRING
                        && group.c_str() != nullptr
                        && std::string(group.c_str()) == value;
                }));
        };
        std::vector<std::tuple<int, int, std::string>> identities;
        for (std::size_t index = 0; index + 4u < raw.groups.size(); ++index) {
            const DRW_Variant& marker = raw.groups[index];
            if (marker.code() != 1 || marker.type() != DRW_Variant::STRING
                || marker.c_str() == nullptr
                || std::string(marker.c_str()) != "CELLSTYLE_BEGIN")
                continue;
            const DRW_Variant& id = raw.groups[index + 1u];
            const DRW_Variant& styleClass = raw.groups[index + 2u];
            const DRW_Variant& name = raw.groups[index + 3u];
            const DRW_Variant& end = raw.groups[index + 4u];
            if (id.code() != 90 || id.type() != DRW_Variant::INTEGER
                || styleClass.code() != 91
                || styleClass.type() != DRW_Variant::INTEGER
                || name.code() != 300 || name.type() != DRW_Variant::STRING
                || name.c_str() == nullptr || end.code() != 309
                || end.type() != DRW_Variant::STRING || end.c_str() == nullptr
                || std::string(end.c_str()) != "CELLSTYLE_END")
                return fail("physical R24 TABLESTYLE cell-style identity span is malformed");
            identities.emplace_back(id.i_val(), styleClass.i_val(), name.c_str());
        }
        const std::vector<std::tuple<int, int, std::string>> expectedIdentities{
            {4, 2, "Table"}, {1, 1, "_TITLE"},
            {2, 1, "_HEADER"}, {3, 2, "_DATA"}};
        std::vector<int> expectedBorders;
        std::vector<double> expectedMargins;
        std::vector<double> expectedTextHeights;
        std::vector<int> expectedColors;
        const auto appendExpectedStyle = [&expectedBorders, &expectedMargins,
                                           &expectedTextHeights,
                                           &expectedColors](
                const DRW_TableStyleCellStyle& style) {
            const auto color = [](int scalar,
                                  const DRW_TableStyleCmcColor& cmc) {
                return cmc.m_method == 0xC8u ? 257 : scalar;
            };
            expectedColors.push_back(
                color(style.m_backgroundColor, style.m_backgroundColorCmc));
            expectedColors.push_back(color(
                style.m_contentFormat.m_contentColor,
                style.m_contentFormat.m_contentColorCmc));
            expectedMargins.push_back(style.m_contentFormat.m_rotation);
            if (style.m_marginOverrideFlags != 0) {
                expectedMargins.insert(expectedMargins.end(), {
                    style.m_verticalMargin, style.m_horizontalMargin,
                    style.m_bottomMargin, style.m_rightMargin,
                    style.m_marginHorizontalSpacing,
                    style.m_marginVerticalSpacing});
            }
            expectedTextHeights.push_back(
                style.m_contentFormat.m_textHeight);
            for (const DRW_TableStyleBorder& border : style.m_borders) {
                expectedBorders.push_back(border.m_edgeFlags);
                expectedColors.push_back(color(border.m_color,
                                               border.m_colorCmc));
                expectedMargins.push_back(border.m_doubleLineSpacing);
            }
        };
        appendExpectedStyle(sourceStyle.m_tableCellStyle);
        for (const DRW_TableStyleCellStyle& style : sourceStyle.m_cellStyles)
            appendExpectedStyle(style);
        std::vector<int> expectedMarginFlags{
            sourceStyle.m_tableCellStyle.m_marginOverrideFlags};
        std::size_t expectedMarginMarkers =
            sourceStyle.m_tableCellStyle.m_marginOverrideFlags != 0 ? 1u : 0u;
        for (const DRW_TableStyleCellStyle& style : sourceStyle.m_cellStyles) {
            expectedMarginFlags.push_back(style.m_marginOverrideFlags);
            if (style.m_marginOverrideFlags != 0)
                ++expectedMarginMarkers;
        }
        std::vector<std::uint32_t> emittedContentTextStyles;
        for (const DRW_Variant& group : raw.groups) {
            if (group.code() != 340 || group.type() != DRW_Variant::STRING
                || group.c_str() == nullptr)
                continue;
            std::size_t parsed = 0u;
            const unsigned long value = std::stoul(group.c_str(), &parsed, 16);
            if (parsed != std::string(group.c_str()).size()
                || value > std::numeric_limits<std::uint32_t>::max())
                return fail("physical R24 TABLESTYLE emitted malformed group-340 handle");
            if (value != 0u)
                emittedContentTextStyles.push_back(
                    static_cast<std::uint32_t>(value));
        }
        const DRW_Textstyle* outputTextStyle = nullptr;
        std::size_t outputTextStyleMatches = 0u;
        for (const DRW_Textstyle& textStyle : output.textStyles) {
            if (!sameAsciiSymbol(textStyle.name, sourceTextStyle->name))
                continue;
            outputTextStyle = &textStyle;
            ++outputTextStyleMatches;
        }
        const DRW_TableStyle& outputTypedStyle = output.tableStyles.front();
        const std::uint32_t outputTextStyleHandle = outputTextStyle != nullptr
            ? outputTextStyle->handle : 0u;
        const bool typedNestedStylesMatch =
            outputTypedStyle.m_name == sourceStyle.m_name
            && outputTypedStyle.m_rowStyles.empty()
            && outputTypedStyle.m_cellStyles.size() == 3u
            && outputTextStyle != nullptr
            && validStyle(outputTypedStyle.m_tableCellStyle, 4, 2, "Table", 1,
                          0.18, 0, 0u, 0u, true,
                          static_cast<std::uint8_t>(dwgColor::BYLAYER))
            && validStyle(outputTypedStyle.m_cellStyles[0], 1, 1, "_TITLE", 5,
                          0.25, 0x8000, outputTextStyleHandle, 6u,
                          customMarginsOverridden,
                          static_cast<std::uint8_t>(dwgColor::BYLAYER))
            && validStyle(outputTypedStyle.m_cellStyles[1], 2, 1, "_HEADER", 5,
                          0.18, 0, outputTextStyleHandle, 6u,
                          customMarginsOverridden,
                          static_cast<std::uint8_t>(dwgColor::BYLAYER))
            && validStyle(outputTypedStyle.m_cellStyles[2], 3, 2, "_DATA", 2,
                          0.18, 0, outputTextStyleHandle, 6u,
                          customMarginsOverridden,
                          static_cast<std::uint8_t>(dwgColor::BYLAYER));
        if (identities != expectedIdentities
            || countString(1, "TABLEFORMAT_BEGIN") != 4u
            || countString(1, "CONTENTFORMAT_BEGIN") != 4u
            || countString(1, "CELLMARGIN_BEGIN") != expectedMarginMarkers
            || countString(1, "GRIDFORMAT_BEGIN") != 18u
            || countString(1, "CELLSTYLE_BEGIN") != 4u
            || countString(309, "TABLEFORMAT_END") != 4u
            || integerValues(95) != expectedBorders
            || integerValues(171) != expectedMarginFlags
            || doubleValues(40) != expectedMargins
            || doubleValues(144) != expectedTextHeights
            || integerValues(62) != expectedColors
            || stringValues(3) != std::vector<std::string>{sourceStyle.m_name}
            || emittedContentTextStyles.size() != 3u
            || outputTextStyleMatches != 1u || outputTextStyle == nullptr
            || !typedNestedStylesMatch
            || outputTextStyle->handle == 0u
            || !std::all_of(emittedContentTextStyles.begin(),
                            emittedContentTextStyles.end(),
                [outputTextStyle](std::uint32_t handle) {
                    return handle == outputTextStyle->handle;
                }))
            return fail("physical R24 TABLESTYLE source fields or text-style references changed on output/readback");
        std::cerr << "Physical R24 TABLESTYLE "
                  << (binary ? "Binary" : "ASCII")
                  << " readback passed: physical source fields, root/key/owner, "
                     "rich cell-style markers, borders/colors/margins, remapped "
                     "text-style references, atomic refusal and same-adapter retry.\n";
    }
    return true;
}

bool physicalAc1021TableStyleSourceProbe(
        const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data data;
    if (!reader.fileImport(sourcePath.string(), &data, false)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1021
        || data.tableStyles.size() != 1u)
        return fail("physical AC1021 TABLESTYLE source probe import failed");
    const DRW_TableStyle& style = data.tableStyles.front();
    std::cout << "handle=" << std::hex << style.handle << " owner="
              << style.parentHandle << std::dec << " name=" << style.m_name
              << " flow=" << style.m_flowDirection << " flags=" << style.m_flags
              << " margins=" << style.m_horizontalCellMargin << ','
              << style.m_verticalCellMargin << " suppressed="
              << style.m_titleSuppressed << ',' << style.m_headerSuppressed
              << " rows=" << style.m_rowStyles.size() << " cells="
              << style.m_cellStyles.size() << " r24="
              << style.m_r24PrefixPresent << '\n';
    for (std::size_t i = 0; i < style.m_rowStyles.size(); ++i) {
        const DRW_TableStyleRowStyle& row = style.m_rowStyles[i];
        std::cout << "row=" << i << " textStyle=" << std::hex
                  << row.m_textStyleHandle << std::dec << " height="
                  << row.m_textHeight << " align=" << row.m_textAlignment
                  << " textColor=" << row.m_textColor << " fill="
                  << row.m_fillColor << " background="
                  << row.m_hasBackgroundColor << " dataType="
                  << row.m_valueDataType << " unit=" << row.m_valueUnitType
                  << " format=" << row.m_valueFormatString
                  << " borders=" << row.m_borders.size() << '\n';
        for (std::size_t j = 0; j < row.m_borders.size(); ++j) {
            const DRW_TableStyleBorder& border = row.m_borders[j];
            std::cout << "border=" << j << " edge=" << border.m_edgeFlags
                      << " weight=" << border.m_lineWeight << " visible="
                      << border.m_visible << " color=" << border.m_color
                      << " type=" << border.m_borderType << " lineType="
                      << std::hex << border.m_lineTypeHandle << std::dec
                      << " spacing=" << border.m_doubleLineSpacing << '\n';
        }
    }
    for (const DRW_Textstyle& textStyle : data.textStyles)
        std::cout << "style=" << std::hex << textStyle.handle << std::dec
                  << " name=" << textStyle.name << '\n';
    for (const DRW_Dictionary& dictionary : data.dictionaries) {
        if (dictionary.handle != style.parentHandle)
            continue;
        std::cout << "dictionary=" << std::hex << dictionary.handle
                  << std::dec << " owner=" << dictionary.parentHandle
                  << " entries=" << dictionary.m_entries.size() << '\n';
        for (const DRW_Dictionary::Entry& entry : dictionary.m_entries)
            std::cout << "entry=" << entry.m_name << ':' << std::hex
                      << entry.m_handle << std::dec << '\n';
    }
    return true;
}

bool physicalAc1021TableStyleSelectedOutput(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1021
        || source.tableStyles.size() != 1u
        || source.tableStyles.front().handle != 0x172u
        || source.tableStyles.front().parentHandle != 0x171u
        || source.tableStyles.front().m_name != "Standard"
        || source.tableStyles.front().m_rowStyles.size() != 3u
        || !source.hasNamedObjectDictionary)
        return fail("physical AC1021 TABLESTYLE source identity/profile changed");

    dx_data projection;
    if (!DxIfaceStandardDwgCaptureTestAccess::
            selectPhysicalAc1021TableStyleGraph(source, projection)
        || projection.tableStyles.size() != 1u
        || projection.dictionaries.size() != 1u
        || !projection.hasNamedObjectDictionary
        || !projection.hasCompleteDwgLineTypeControlMembership())
        return fail("physical AC1021 TABLESTYLE projection lost source baselines or LTYPE membership");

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
            / ("libdxfrw-ac1021-tablestyle-ascii-"
               + std::to_string(nonce) + ".dxf"),
        std::filesystem::temp_directory_path()
            / ("libdxfrw-ac1021-tablestyle-binary-"
               + std::to_string(nonce) + ".dxf")}};

    DRW_TableStyle& style = projection.tableStyles.front();
    const std::uint32_t sourceTextStyle =
        style.m_rowStyles.front().m_textStyleHandle;
    if (sourceTextStyle == 0u || sourceTextStyle == DRW::NoHandle
        || std::count_if(projection.textStyles.begin(),
                         projection.textStyles.end(),
            [sourceTextStyle](const DRW_Textstyle& candidate) {
                return candidate.handle == sourceTextStyle;
            }) != 1)
        return fail("physical AC1021 TABLESTYLE text-style dependency is not unique");

    for (std::size_t index = 0u; index < cleanup.paths.size(); ++index) {
        const bool binary = index != 0u;
        const std::filesystem::path& output = cleanup.paths[index];
        const std::string sentinel =
            "preserve physical AC1021 TABLESTYLE destination\n";
        {
            std::ofstream prior(output, std::ios::binary | std::ios::trunc);
            if (!prior || !(prior << sentinel))
                return fail("could not seed physical AC1021 TABLESTYLE destination");
        }
        dx_iface writer;
        const auto exportProjection = [&]() {
            return writer.fileExport(
                output.string(), DRW::AC1021, binary, &projection, false, true,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        const auto destinationIsSentinel = [&]() {
            std::ifstream prior(output, std::ios::binary);
            const std::string contents{
                std::istreambuf_iterator<char>{prior}, {}};
            return prior.good() || prior.eof() ? contents == sentinel : false;
        };

        style.m_rowStyles.front().m_textStyleHandle = 0x999u;
        const bool wrongReferenceRefused = !exportProjection();
        style.m_rowStyles.front().m_textStyleHandle = sourceTextStyle;
        if (!wrongReferenceRefused || !destinationIsSentinel())
            return fail("physical AC1021 TABLESTYLE accepted a dangling text-style target or changed destination");
        if (!exportProjection())
            return fail("physical AC1021 TABLESTYLE retry failed: "
                + writer.extensionGraphFailureDetail());

        dx_iface outputReader;
        dx_data readback;
        const bool readbackImported = outputReader.fileImport(
            output.string(), &readback, false);
        if (!readbackImported
            || readback.sourceFormat != dx_source_format::DXF
            || readback.sourceVersion != DRW::AC1021
            || readback.tableStyles.size() != 1u
            || readback.rawTableStyles.size() != 1u
            || readback.dictionaries.empty()
            || !readback.hasNamedObjectDictionary) {
            std::cerr << "physical AC1021 readback diagnostic: imported="
                      << readbackImported << " format="
                      << static_cast<int>(readback.sourceFormat)
                      << " version=" << static_cast<int>(readback.sourceVersion)
                      << " tableStyles=" << readback.tableStyles.size()
                      << " raw=" << readback.rawTableStyles.size()
                      << " dictionaries=" << readback.dictionaries.size()
                      << " NOD=" << readback.hasNamedObjectDictionary << '\n';
            return fail(binary
                ? "physical AC1021 Binary TABLESTYLE output/readback failed"
                : "physical AC1021 ASCII TABLESTYLE output/readback failed");
        }
        const DRW_TableStyle& actual = readback.tableStyles.front();
        const DRW_RawDxfObject& raw = readback.rawTableStyles.front();
        if (actual.m_rowStyles.size() != 3u)
            return fail("physical AC1021 TABLESTYLE row count changed on readback");
        const DRW_Dictionary* outputDictionary = nullptr;
        std::size_t outputDictionaryMatches = 0u;
        for (const DRW_Dictionary& candidate : readback.dictionaries) {
            if (candidate.handle != actual.parentHandle)
                continue;
            outputDictionary = &candidate;
            ++outputDictionaryMatches;
        }
        std::size_t emittedTextStyleMatches = 0u;
        for (const DRW_Textstyle& textStyle : readback.textStyles) {
            if (textStyle.handle != 0u && textStyle.name == "Standard")
                ++emittedTextStyleMatches;
        }
        const bool handleAlias = std::any_of(
            readback.textStyles.begin(), readback.textStyles.end(),
            [&actual](const DRW_Textstyle& textStyle) {
                return textStyle.handle == 0u
                    || textStyle.handle == actual.handle;
            });
        const std::array<double, 3> heights{0.18, 0.25, 0.18};
        const std::array<int, 3> alignments{2, 5, 5};
        if (actual.handle == 0u || actual.handle == sourceTextStyle
            || handleAlias || actual.m_name != "Standard"
            || outputDictionaryMatches != 1u || outputDictionary == nullptr
            || outputDictionary->parentHandle
                != readback.namedObjectDictionary.handle
            || emittedTextStyleMatches != 1u
            || actual.m_rowStyles.size() != 3u
            || raw.handle != actual.handle
            || actual.m_horizontalCellMargin != 0.06
            || actual.m_verticalCellMargin != 0.06
            || actual.m_titleSuppressed || actual.m_headerSuppressed) {
            return fail("physical AC1021 TABLESTYLE output changed its identity, owner, or header fields");
        }
        for (std::size_t rowIndex = 0u; rowIndex < 3u; ++rowIndex) {
            const DRW_TableStyleRowStyle& row = actual.m_rowStyles[rowIndex];
            if (row.m_textHeight != heights[rowIndex]
                || row.m_textAlignment != alignments[rowIndex]
                || row.m_textStyleName != "Standard"
                || row.m_valueDataType != 512
                || row.m_valueUnitType != 0
                || row.m_borders.size() != 6u)
                return fail("physical AC1021 TABLESTYLE row fields changed on readback");
        }
        const bool rootClosed = std::count_if(
            readback.namedObjectDictionary.m_entries.begin(),
            readback.namedObjectDictionary.m_entries.end(),
            [&actual, outputDictionary](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_TABLESTYLE"
                    && entry.m_handle == outputDictionary->handle
                    && std::count_if(
                        outputDictionary->m_entries.begin(),
                        outputDictionary->m_entries.end(),
                        [&actual](const DRW_Dictionary::Entry& nested) {
                            return nested.m_name == actual.m_name
                                && nested.m_handle == actual.handle;
                        }) == 1;
            }) == 1;
        if (!rootClosed)
            return fail("physical AC1021 TABLESTYLE output lost NOD/dictionary/style key closure");
        std::cerr << "Physical AC1021 TABLESTYLE "
                  << (binary ? "Binary" : "ASCII")
                  << " selected output/readback passed; dangling text-style refusal preserved the destination and the same adapter retried successfully.\n";
    }
    return true;
}

bool physicalAc1021CellStyleMapSourceProbe(
        const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data data;
    if (!reader.fileImport(sourcePath.string(), &data, false)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1021
        || data.tableStyles.size() != 1u
        || data.cellStyleMaps.size() != 1u)
        return fail("physical AC1021 CELLSTYLEMAP source inventory changed");
    const DRW_TableStyle& tableStyle = data.tableStyles.front();
    const DRW_CellStyleMap& map = data.cellStyleMaps.front();
    std::cout << "TABLESTYLE=" << std::hex << tableStyle.handle
              << " owner=" << tableStyle.parentHandle
              << " xdict=" << tableStyle.xDictHandle << std::dec
              << " CELLSTYLEMAP=" << std::hex << map.handle
              << " owner=" << map.parentHandle << std::dec
              << " cells=" << map.m_cellStyles.size() << '\n';
    for (const DRW_TableStyleCellStyle& cell : map.m_cellStyles) {
        const DRW_TableStyleContentFormat& format = cell.m_contentFormat;
        std::cout << "cell id=" << cell.m_id << " class=" << cell.m_styleClass
                  << " name=" << cell.m_name << " type=" << cell.m_type
                  << " data=" << cell.m_hasData << " overrides=0x"
                  << std::hex << cell.m_propertyOverrideFlags << " merge=0x"
                  << cell.m_mergeFlags << std::dec << " contentStyle=0x"
                  << std::hex << format.m_textStyleHandle << std::dec
                  << " background=" << cell.m_backgroundColor << "/0x"
                  << std::hex << static_cast<unsigned>(
                         cell.m_backgroundColorCmc.m_method) << std::dec
                  << " height=" << format.m_textHeight
                  << " align=" << format.m_cellAlignment
                  << " layout=" << cell.m_contentLayout
                  << " margins=0x" << std::hex
                  << cell.m_marginOverrideFlags << std::dec << ':'
                  << cell.m_verticalMargin << ',' << cell.m_horizontalMargin
                  << ',' << cell.m_bottomMargin << ',' << cell.m_rightMargin
                  << " borders=" << cell.m_borders.size() << '\n';
        for (const DRW_TableStyleBorder& border : cell.m_borders)
            std::cout << "  border edge=0x" << std::hex << border.m_edgeFlags
                      << " flags=0x" << border.m_propertyOverrideFlags
                      << std::dec << " type=" << border.m_borderType
                      << " weight=" << border.m_lineWeight
                      << " visibleWire=" << border.m_visible << " ltype=0x"
                      << std::hex << border.m_lineTypeHandle << std::dec
                      << " spacing=" << border.m_doubleLineSpacing << '\n';
    }
    return true;
}
}
