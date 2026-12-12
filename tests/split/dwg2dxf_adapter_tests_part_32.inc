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
bool physicalAc1021TrueTypeStrictOutputReadback(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& outputDirectory) {
    std::filesystem::create_directories(outputDirectory);
    for (const bool binary : {false, true}) {
        dx_iface sourceReader;
        dx_data source;
        if (!sourceReader.fileImport(sourcePath.string(), &source, false)
            || source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1021
            || !source.dwgReadOutcome.operationSucceeded
            || source.dwgReadOutcome.observations.entityParseFailures != 0u
            || source.dwgReadOutcome.observations.objectParseFailures != 0u
            || source.dwgReadOutcome.observations.frames.sourceFrames != 173u
            || source.dwgReadOutcome.observations.frames.status
                != DRW_DwgFrameCoverageStatus::FinalizedComplete
            || source.dwgReadOutcome.observations.frames.dispositions[
                static_cast<std::size_t>(DRW_DwgFrameDisposition::Published)]
                != 173u
            || source.dwgReadOutcome.observations.integrity.retained != 0u)
            return fail("truetype strict-output source census is incomplete");

        std::uint32_t control = 0u, extensionHandle = 0u;
        if (!source.getLayerTableControlExtensionDictionary(
                control, extensionHandle))
            return fail("truetype LayerStates source root is missing");
        const auto layerStates = std::find_if(source.dictionaries.begin(),
            source.dictionaries.end(), [extensionHandle](
                    const DRW_Dictionary& row) {
                return row.handle == extensionHandle;
            });
        if (layerStates == source.dictionaries.end())
            return fail("truetype LayerStates extension dictionary is ambiguous");
        const auto stateEntry = std::find_if(layerStates->m_entries.begin(),
            layerStates->m_entries.end(), [](const DRW_Dictionary::Entry& row) {
                return row.m_name == "ACAD_LAYERSTATES";
            });
        if (stateEntry == layerStates->m_entries.end())
            return fail("truetype LayerStates named root is missing");
        const auto stateDictionary = std::find_if(source.dictionaries.begin(),
            source.dictionaries.end(), [stateEntry](
                    const DRW_Dictionary& row) {
                return row.handle == stateEntry->m_handle;
            });
        if (stateDictionary == source.dictionaries.end()
            || stateDictionary->m_entries.size() != 1u
            || stateDictionary->m_entries.front().m_name
                != "ACAD_VIEWS_default")
            return fail("truetype LayerStates selected dictionary shape changed");
        const std::uint32_t recordHandle =
            stateDictionary->m_entries.front().m_handle;
        auto record = std::find_if(source.xRecords.begin(),
            source.xRecords.end(), [recordHandle](const DRW_XRecord& row) {
                return row.handle == recordHandle;
            });
        if (record == source.xRecords.end() || record->m_dataEntries.size() != 27u
            || record->m_handleValues.size() != 8u)
            return fail("truetype LayerStates XRECORD source payload changed");
        std::vector<std::pair<int, std::uint32_t>> expectedReferences;
        for (const auto& reference : record->m_handleValues)
            if (reference.first == 330 || reference.first == 331)
                expectedReferences.push_back(reference);
        if (expectedReferences.size() != 8u)
            return fail("truetype LayerStates XRECORD role census changed");

        const auto output = outputDirectory
            / (binary ? "truetype-strict-binary.dxf"
                      : "truetype-strict-ascii.dxf");
        const std::string sentinel = "preserve invalid XRECORD target\n";
        { std::ofstream seed(output, std::ios::binary | std::ios::trunc);
          seed << sentinel; }
        const std::uint32_t originalTarget = record->m_handleValues.front().second;
        record->m_handleValues.front().second = 0xFFFFFFFEu;
        dx_iface writer;
        const auto exportStrict = [&]() {
            return writer.fileExport(output.string(), DRW::AC1021, binary,
                &source, false, false,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::RequireComplete);
        };
        if (exportStrict())
            return fail("truetype strict output accepted an unresolved XRECORD target");
        { std::ifstream input(output, std::ios::binary);
          const std::string retained{
              std::istreambuf_iterator<char>(input), {}};
          if (retained != sentinel)
              return fail("unresolved XRECORD target replaced the output destination"); }
        record->m_handleValues.front().second = originalTarget;
        if (!exportStrict())
            return fail("truetype strict output did not retry on the same adapter: "
                + writer.extensionGraphFailureDetail());

        dx_iface outputReader;
        dx_data readback;
        if (!outputReader.fileImport(output.string(), &readback, false)
            || readback.sourceFormat != dx_source_format::DXF
            || readback.sourceVersion != DRW::AC1021
            || readback.xRecords.size() != source.xRecords.size()
            || readback.layers.size() != source.layers.size()
            || readback.lineTypes.size() != source.lineTypes.size())
            return fail("truetype strict DXF output did not freshly read back completely");
        const auto outputRecord = std::find_if(readback.xRecords.begin(),
            readback.xRecords.end(), [recordHandle](const DRW_XRecord& row) {
                return row.handle == recordHandle;
            });
        if (outputRecord == readback.xRecords.end()
            || outputRecord->parentHandle != stateDictionary->handle
            || outputRecord->m_dataEntries.size() != 27u)
            return fail("truetype LayerStates XRECORD owner or payload changed on readback");
        std::vector<std::pair<int, std::uint32_t>> expectedOutputReferences;
        for (const auto& reference : expectedReferences) {
            if (reference.first == 330) {
                const auto sourceLayer = std::find_if(source.layers.begin(),
                    source.layers.end(), [&reference](const DRW_Layer& row) {
                        return row.handle == reference.second;
                    });
                if (sourceLayer == source.layers.end())
                    return fail("truetype source group-330 target disappeared");
                const auto emittedLayer = std::find_if(readback.layers.begin(),
                    readback.layers.end(), [&sourceLayer](const DRW_Layer& row) {
                        return row.name == sourceLayer->name;
                    });
                if (emittedLayer == readback.layers.end())
                    return fail("truetype source group-330 LAYER identity was not emitted");
                expectedOutputReferences.emplace_back(330, emittedLayer->handle);
            } else {
                const auto sourceLineType = std::find_if(source.lineTypes.begin(),
                    source.lineTypes.end(), [&reference](const DRW_LType& row) {
                        return row.handle == reference.second;
                    });
                if (sourceLineType == source.lineTypes.end())
                    return fail("truetype source group-331 target disappeared");
                const auto emittedLineType = std::find_if(readback.lineTypes.begin(),
                    readback.lineTypes.end(), [&sourceLineType](const DRW_LType& row) {
                        return row.name == sourceLineType->name;
                    });
                if (emittedLineType == readback.lineTypes.end())
                    return fail("truetype source group-331 LTYPE identity was not emitted");
                expectedOutputReferences.emplace_back(331, emittedLineType->handle);
            }
        }
        std::size_t layerRefs = 0u, lineTypeRefs = 0u, group370 = 0u;
        std::vector<std::pair<int, std::uint32_t>> outputReferences;
        for (const DRW_Variant& value : outputRecord->m_dataEntries) {
            if (value.code() == 330) {
                std::uint64_t target = 0u;
                if (value.type() == DRW_Variant::STRING) {
                    const char* text = value.c_str();
                    if (text == nullptr || *text == '\0')
                        return fail("truetype XRECORD group-330 handle is empty");
                    const char* end = text + std::char_traits<char>::length(text);
                    const auto parsed = std::from_chars(text, end, target, 16);
                    if (parsed.ec != std::errc{} || parsed.ptr != end)
                        return fail("truetype XRECORD group-330 handle is malformed");
                } else if (value.type() == DRW_Variant::INTEGER64) {
                    target = static_cast<std::uint64_t>(value.i64_val());
                } else if (value.type() == DRW_Variant::INTEGER) {
                    target = static_cast<std::uint64_t>(value.i_val());
                } else {
                    return fail("truetype XRECORD group-330 target type changed");
                }
                if (std::none_of(readback.layers.begin(), readback.layers.end(),
                        [target](const DRW_Layer& row) {
                            return row.handle == target;
                        }))
                    return fail("truetype XRECORD group-330 target is not an emitted LAYER");
                if (target > std::numeric_limits<std::uint32_t>::max())
                    return fail("truetype XRECORD group-330 target overflows source handles");
                outputReferences.emplace_back(330,
                    static_cast<std::uint32_t>(target));
                ++layerRefs;
            } else if (value.code() == 331) {
                std::uint64_t target = 0u;
                if (value.type() == DRW_Variant::STRING) {
                    const char* text = value.c_str();
                    if (text == nullptr || *text == '\0')
                        return fail("truetype XRECORD group-331 handle is empty");
                    const char* end = text + std::char_traits<char>::length(text);
                    const auto parsed = std::from_chars(text, end, target, 16);
                    if (parsed.ec != std::errc{} || parsed.ptr != end)
                        return fail("truetype XRECORD group-331 handle is malformed");
                } else if (value.type() == DRW_Variant::INTEGER64) {
                    target = static_cast<std::uint64_t>(value.i64_val());
                } else if (value.type() == DRW_Variant::INTEGER) {
                    target = static_cast<std::uint64_t>(value.i_val());
                } else {
                    return fail("truetype XRECORD group-331 target type changed");
                }
                if (std::none_of(readback.lineTypes.begin(), readback.lineTypes.end(),
                        [target](const DRW_LType& row) {
                            return row.handle == target;
                        }))
                    return fail("truetype XRECORD group-331 target is not an emitted LTYPE");
                if (target > std::numeric_limits<std::uint32_t>::max())
                    return fail("truetype XRECORD group-331 target overflows source handles");
                outputReferences.emplace_back(331,
                    static_cast<std::uint32_t>(target));
                ++lineTypeRefs;
            } else if (value.code() == 370) {
                if (value.type() != DRW_Variant::INTEGER || value.i_val() != -3)
                    return fail("truetype XRECORD group-370 typed value changed");
                ++group370;
            }
        }
        std::sort(outputReferences.begin(), outputReferences.end());
        std::sort(expectedOutputReferences.begin(), expectedOutputReferences.end());
        if (layerRefs != 4u || lineTypeRefs != 4u || group370 != 4u
            || outputReferences != expectedOutputReferences)
            return fail("truetype XRECORD reference or LayerStates value counts changed");

        auto mutable370 = std::find_if(outputRecord->m_dataEntries.begin(),
            outputRecord->m_dataEntries.end(), [](const DRW_Variant& value) {
                return value.code() == 370;
            });
        if (mutable370 == outputRecord->m_dataEntries.end())
            return fail("truetype DXF-origin LayerStates group 370 disappeared");
        const DRW_Variant original370 = *mutable370;
        mutable370->addInt(370, -2);
        const auto resave = outputDirectory
            / (binary ? "truetype-resave-binary.dxf"
                      : "truetype-resave-ascii.dxf");
        const std::string resaveSentinel = "preserve changed group 370\n";
        { std::ofstream seed(resave, std::ios::binary | std::ios::trunc);
          seed << resaveSentinel; }
        dx_iface dxfWriter;
        const auto resaveSource = [&]() {
            return dxfWriter.fileExport(resave.string(), DRW::AC1021, binary,
                &readback, false, false,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::RequireComplete);
        };
        if (resaveSource())
            return fail("mutated DXF-origin LayerStates group 370 was accepted");
        { std::ifstream input(resave, std::ios::binary);
          const std::string retained{
              std::istreambuf_iterator<char>(input), {}};
          if (retained != resaveSentinel)
              return fail("mutated DXF-origin group 370 replaced the resave destination"); }
        *mutable370 = original370;
        if (!resaveSource())
            return fail("corrected DXF-origin LayerStates group 370 did not retry: "
                + dxfWriter.extensionGraphFailureDetail());
        dx_iface resaveReader;
        dx_data resaveReadback;
        if (!resaveReader.fileImport(resave.string(), &resaveReadback, false)
            || resaveReadback.sourceFormat != dx_source_format::DXF
            || resaveReadback.sourceVersion != DRW::AC1021
            || resaveReadback.xRecords.size() != readback.xRecords.size())
            return fail("DXF-origin LayerStates retry did not freshly import");
        const auto resavedRecord = std::find_if(resaveReadback.xRecords.begin(),
            resaveReadback.xRecords.end(), [recordHandle](
                    const DRW_XRecord& row) {
                return row.handle == recordHandle;
            });
        if (resavedRecord == resaveReadback.xRecords.end()
            || resavedRecord->parentHandle != outputRecord->parentHandle
            || resavedRecord->m_dataEntries.size() != 27u)
            return fail("DXF-origin LayerStates retry changed its owner or payload shape");
        std::size_t resavedGroup330 = 0u, resavedGroup331 = 0u,
                    resavedGroup370 = 0u;
        for (const DRW_Variant& value : resavedRecord->m_dataEntries) {
            if (value.code() == 330)
                ++resavedGroup330;
            else if (value.code() == 331)
                ++resavedGroup331;
            else if (value.code() == 370) {
                if (value.type() != DRW_Variant::INTEGER || value.i_val() != -3)
                    return fail("DXF-origin LayerStates retry changed group 370");
                ++resavedGroup370;
            }
        }
        if (resavedGroup330 != 4u || resavedGroup331 != 4u
            || resavedGroup370 != 4u)
            return fail("DXF-origin LayerStates retry lost typed reference/value groups");
    }
    std::cout << "Physical AC1021 truetype strict output/readback PASS "
              << "encodings=ASCII,Binary sourceFrames=173 published=173 "
              << "XRECORD=330:LAYERx4,331:LTYPEx4,370x4 rollback=pass retry=pass\n";
    return true;
}

bool physicalAc1021EmptyLayerStateProjection(
        const std::filesystem::path& sourcePath) {
    const auto uniqueDictionary = [](const dx_data& data,
                                    std::uint32_t handle)
            -> const DRW_Dictionary* {
        const DRW_Dictionary* result = nullptr;
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle != handle) continue;
            if (result != nullptr) return nullptr;
            result = &dictionary;
        }
        return result;
    };
    for (const bool binary : {false, true}) {
        dx_iface sourceReader;
        dx_data source;
        std::uint32_t control = 0u, extension = 0u;
        if (!sourceReader.fileImport(sourcePath.string(), &source, false)
            || !DxIfaceStandardDwgCaptureTestAccess::
                makeEmptyAc1021LayerStateProjection(source, control,
                                                     extension))
            return fail("physical AC1021 empty LayerStates graph could not be projected");

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-layerstates-ac1021-empty-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};

        dx_iface writer;
        writer.cData = &source;
        if (!DxIfaceStandardDwgCaptureTestAccess::prepareLayerStateOutput(
                writer, DRW::AC1024))
            return fail("physical AC1021 empty LayerStates output preparation failed");
        DRW_Dictionary* sourceExtension = nullptr;
        for (DRW_Dictionary& candidate : source.dictionaries)
            if (candidate.handle == extension) {
                if (sourceExtension != nullptr)
                    return fail("physical AC1021 LayerStates extension dictionary is ambiguous");
                sourceExtension = &candidate;
            }
        if (sourceExtension == nullptr || (sourceExtension->m_entries.size() != 1u
            && sourceExtension->m_entries.size() != 3u))
            return fail("physical AC1021 LayerStates root changed before output");
        const auto originalEntries = sourceExtension->m_entries;
        const std::size_t expectedRootCount = originalEntries.size();
        sourceExtension->m_entries.front().m_name += "_MUTATED";
        const std::string sentinel =
            "AC1021 LayerStates destination sentinel\n";
        {
            std::ofstream existing(outputPath,
                                   std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not seed AC1021 LayerStates destination sentinel");
        }
        const auto write = [&]() {
            return writer.fileExport(outputPath.string(), DRW::AC1024, binary,
                &source, false, true,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        if (write())
            return fail("mutated AC1021 LayerStates source graph was published");
        {
            std::ifstream input(outputPath, std::ios::binary);
            const std::string retained{
                std::istreambuf_iterator<char>(input), {}};
            if (retained != sentinel)
                return fail("AC1021 LayerStates mutation refusal changed the destination");
        }
        sourceExtension->m_entries = originalEntries;
        if (!write()) {
            std::cerr << "AC1021 LayerStates projection detail: "
                      << writer.extensionGraphFailureDetail() << '\n';
            return fail("corrected AC1021 LayerStates source did not retry on the same adapter");
        }

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1024)
            return fail("AC1021 LayerStates output failed fresh DXF readback");
        std::uint32_t outputControl = 0u, outputExtension = 0u;
        if (!output.getLayerTableControlExtensionDictionary(
                outputControl, outputExtension)
            || outputControl != control || outputExtension != extension)
            return fail("AC1021 LayerStates readback changed the LAYER_CONTROL extension edge");
        const DRW_Dictionary* readbackExtension =
            uniqueDictionary(output, outputExtension);
        if (readbackExtension == nullptr
            || readbackExtension->parentHandle != outputControl
            || readbackExtension->m_entries.size() != expectedRootCount)
            return fail("AC1021 LayerStates readback changed the extension owner or root count");
        const std::set<std::string> expectedNames = expectedRootCount == 1u
            ? std::set<std::string>{"ACAD_LAYERSTATES"}
            : std::set<std::string>{"ACAD_LAYERFILTERS",
                                    "ACAD_LAYERSTATES",
                                    "ACLYDICTIONARY"};
        std::set<std::string> actualNames;
        for (const DRW_Dictionary::Entry& entry :
             readbackExtension->m_entries) {
            actualNames.insert(entry.m_name);
            if (entry.m_dxfHandleCode
                != DRW_Dictionary::Entry::DxfHandleCode::HardOwner)
                return fail("AC1021 LayerStates readback changed a root handle role");
            const DRW_Dictionary* child = uniqueDictionary(output,
                                                           entry.m_handle);
            if (child == nullptr
                || child->parentHandle != outputExtension
                || !child->m_entries.empty())
                return fail("AC1021 LayerStates readback changed an empty child dictionary");
        }
        if (actualNames != expectedNames || !output.xRecords.empty())
            return fail("AC1021 LayerStates readback changed the empty-root profile");
        std::cout << "Physical AC1021 empty LayerStates projection "
                  << (binary ? "Binary" : "ASCII")
                  << " output/readback passed; mutation refusal preserved the destination and the same adapter retried successfully.\n";
    }
    return true;
}

bool physicalAc1021EmptyLayerExtensionOutputReadback(
        const std::filesystem::path& sourcePath) {
    constexpr std::uint32_t layerHandle = 0x3B3D3u;
    constexpr std::uint32_t dictionaryHandle = 0x3B3D4u;
    const auto uniqueDictionary = [](const dx_data& data,
                                     std::uint32_t handle) {
        const DRW_Dictionary* result = nullptr;
        for (const DRW_Dictionary& row : data.dictionaries) {
            if (row.handle != handle)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_Dictionary*>(nullptr);
            result = &row;
        }
        return result;
    };
    for (const bool binary : {false, true}) {
        dx_iface sourceReader;
        dx_data source;
        if (!sourceReader.fileImport(sourcePath.string(), &source, false)
            || source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1021)
            return fail("physical layer-extension witness is not an AC1021 DWG");
        const auto sourceLayer = std::find_if(source.layers.begin(),
            source.layers.end(), [](const DRW_Layer& layer) {
                return layer.handle == layerHandle;
            });
        const DRW_Dictionary* sourceDictionary = uniqueDictionary(
            source, dictionaryHandle);
        const auto* sourceFrame =
            DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
                source, source.importGeneration, dictionaryHandle);
        if (sourceLayer == source.layers.end()
            || sourceLayer->xDictHandle != dictionaryHandle
            || sourceDictionary == nullptr
            || sourceDictionary->parentHandle != layerHandle
            || !sourceDictionary->m_entries.empty()
            || sourceDictionary->hardOwner != 1
            || sourceDictionary->cloning != 1
            || sourceDictionary->countCap
            || !sourceDictionary->reactorHandles.empty()
            || sourceDictionary->xDictHandle != 0u
            || !sourceDictionary->appData.empty()
            || !sourceDictionary->extData.empty()
            || sourceDictionary->hasDataStorageBinaryData()
            || sourceDictionary->hasDwgCommonLinkTail()
            || !sourceDictionary->pendingAppIdResolutions.empty()
            || !sourceDictionary->pendingLayerRefResolutions.empty()
            || sourceFrame == nullptr
            || sourceFrame->m_objectType != 42u
            || sourceFrame->m_version != DRW::AC1021
            || sourceFrame->m_isEntity || sourceFrame->m_hasDataStorage)
            return fail("physical empty layer extension dictionary source profile changed");
        const std::string layerName = sourceLayer->name;
        const std::uint32_t originalOwner = sourceDictionary->parentHandle;
        if (!DxIfaceStandardDwgCaptureTestAccess::
                makeAc1021EmptyLayerExtensionProjection(
                    source, layerHandle, dictionaryHandle))
            return fail("physical empty layer-extension graph could not be projected");

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-layer-extension-ac1021-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};

        dx_iface writer;
        writer.cData = &source;
        auto mutableDictionary = std::find_if(source.dictionaries.begin(),
            source.dictionaries.end(), [](const DRW_Dictionary& dictionary) {
                return dictionary.handle == dictionaryHandle;
            });
        if (mutableDictionary == source.dictionaries.end())
            return fail("projected layer extension dictionary disappeared");
        const std::string sentinel = "layer extension destination sentinel\n";
        {
            std::ofstream existing(outputPath,
                                   std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not seed layer extension destination");
        }
        mutableDictionary->parentHandle = DRW::NoHandle;
        const auto write = [&]() {
            return writer.fileExport(outputPath.string(), DRW::AC1024,
                binary, &source, false, true,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        if (write())
            return fail("invalid layer extension owner was emitted");
        {
            std::ifstream input(outputPath, std::ios::binary);
            const std::string retained{
                std::istreambuf_iterator<char>(input), {}};
            if (retained != sentinel)
                return fail("invalid layer extension graph changed destination");
        }
        mutableDictionary->parentHandle = originalOwner;
        if (!write())
            return fail("corrected physical layer extension graph failed same-writer retry");
        if (!DxIfaceStandardDwgCaptureTestAccess::standardDwgOutputQualified(
                writer, source.importGeneration, dictionaryHandle))
            return fail("physical layer extension DICTIONARY source frame was not output-qualified");

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1024)
            return fail("layer extension output failed fresh DXF readback");
        const auto outputLayer = std::find_if(output.layers.begin(),
            output.layers.end(), [&layerName](const DRW_Layer& layer) {
                return layer.name == layerName;
            });
        if (outputLayer == output.layers.end()
            || outputLayer->xDictHandle == 0u
            || outputLayer->xDictHandle == DRW::NoHandle)
            return fail("fresh layer readback lost its extension dictionary link");
        const DRW_Dictionary* outputDictionary = uniqueDictionary(
            output, outputLayer->xDictHandle);
        if (outputDictionary == nullptr
            || outputDictionary->parentHandle != outputLayer->handle
            || outputDictionary->hardOwner != 1
            || outputDictionary->cloning != 1
            || !outputDictionary->m_entries.empty()
            || !outputDictionary->reactorHandles.empty()
            || outputDictionary->xDictHandle != 0u
            || !outputDictionary->appData.empty()
            || !outputDictionary->extData.empty()
            || std::any_of(output.xRecords.begin(), output.xRecords.end(),
                [outputDictionary](const DRW_XRecord& record) {
                    return record.parentHandle == outputDictionary->handle;
                }))
            return fail("fresh layer extension dictionary owner or empty body changed");
        std::cout << "Physical AC1021 empty layer extension "
                  << (binary ? "Binary" : "ASCII")
                  << " output/readback passed; standard source-frame proof was recorded, invalid owner refusal preserved the destination, and the same adapter retried successfully.\n";
    }
    return true;
}

bool physicalAc1021PlotSettingsRootOutputReadback(
        const std::filesystem::path& sourcePath) {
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
    for (const bool binary : {false, true}) {
        dx_iface sourceReader;
        dx_data source;
        if (!sourceReader.fileImport(sourcePath.string(), &source, false)
            || source.sourceVersion != DRW::AC1021
            || !source.hasNamedObjectDictionary)
            return fail("AC1021 PlotSettings source projection could not be prepared");

        const auto nodRoot = std::find_if(
            source.namedObjectDictionary.m_entries.begin(),
            source.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_PLOTSETTINGS";
            });
        const std::uint32_t plotHandle = nodRoot
                == source.namedObjectDictionary.m_entries.end()
            ? 0u : nodRoot->m_handle;
        const DRW_Dictionary* plotSettings = uniqueDictionary(source, plotHandle);
        const DRW_UnsupportedObject* sourceFrame =
            DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
                source, source.importGeneration, plotHandle);
        if (source.namedObjectDictionary.handle != 0x0Cu
            || source.namedObjectDictionary.parentHandle != 0u
            || source.namedObjectDictionary.hardOwner != 0
            || source.namedObjectDictionary.cloning != 1
            || !source.namedObjectDictionary.hasCompleteDwgEntries()
            || plotHandle != 0x19u
            || std::count_if(
                source.namedObjectDictionary.m_entries.begin(),
                source.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_PLOTSETTINGS";
                }) != 1
            || plotSettings == nullptr
            || plotSettings->parentHandle != source.namedObjectDictionary.handle
            || plotSettings->hardOwner != 0 || plotSettings->cloning != 1
            || plotSettings->countCap || !plotSettings->hasCompleteDwgEntries()
            || !plotSettings->m_entries.empty()
            || plotSettings->xDictHandle != 0u
            || !plotSettings->appData.empty() || !plotSettings->extData.empty()
            || plotSettings->hasDataStorageBinaryData()
            || plotSettings->hasDwgCommonLinkTail()
            || !plotSettings->pendingAppIdResolutions.empty()
            || !plotSettings->pendingLayerRefResolutions.empty()
            || plotSettings->reactorHandles
                != std::vector<std::uint32_t>{source.namedObjectDictionary.handle}
            || sourceFrame == nullptr || sourceFrame->m_objectType != 42u
            || sourceFrame->m_handle != plotHandle
            || sourceFrame->m_version != DRW::AC1021
            || sourceFrame->m_isEntity || sourceFrame->m_hasDataStorage
            || sourceFrame->m_rawBytes.empty()
            || sourceFrame->m_objectSize == 0u
            || !DxIfaceStandardDwgCaptureTestAccess::standardSourceEligible(
                source, plotHandle))
            return fail("AC1021 ACAD_PLOTSETTINGS source frame/owner/reactor profile changed");
        struct Writer final : dx_iface {
            std::uint32_t targetHandle{0u};
            bool mutateAfterObjects{false};
            void writeObjects() override {
                dx_iface::writeObjects();
                if (!mutateAfterObjects || cData == nullptr) return;
                for (DRW_Dictionary& dictionary : cData->dictionaries) {
                    if (dictionary.handle == targetHandle) {
                        dictionary.reactorHandles.clear();
                        return;
                    }
                }
            }
        } writer;
        writer.cData = &source;
        writer.targetHandle = plotHandle;

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-plotsettings-ac1021-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel = "AC1021 PlotSettings sentinel\n";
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
            return fail("could not seed AC1021 PlotSettings destination sentinel");
        writer.mutateAfterObjects = true;
        if (write() || !destinationIsSentinel())
            return fail("late AC1021 PlotSettings reactor mutation published or replaced destination");
        DRW_Dictionary* mutablePlotSettings = nullptr;
        for (DRW_Dictionary& dictionary : source.dictionaries)
            if (dictionary.handle == plotHandle)
                mutablePlotSettings = &dictionary;
        if (mutablePlotSettings == nullptr)
            return fail("AC1021 PlotSettings source disappeared after refusal");
        if (!mutablePlotSettings->reactorHandles.empty())
            return fail("late AC1021 PlotSettings reactor mutation did not run");
        mutablePlotSettings->reactorHandles = {
            source.namedObjectDictionary.handle};
        writer.mutateAfterObjects = false;
        if (!write())
            return fail("corrected AC1021 PlotSettings source did not retry on the same adapter");
        if (!DxIfaceStandardDwgCaptureTestAccess::standardOutputHas(
                writer, plotHandle))
            return fail("AC1021 PlotSettings source frame was not output-qualified on retry");
        std::cout << "AC1021 ACAD_PLOTSETTINGS source frame handle=0x"
                  << std::hex << plotHandle << std::dec
                  << " offset=" << sourceFrame->m_objectOffset
                  << " size=" << sourceFrame->m_objectSize
                  << " body-bytes=" << sourceFrame->m_rawBytes.size()
                  << " body-bits=" << sourceFrame->m_bodyBitSize << ".\n";

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1021
            || !output.hasNamedObjectDictionary)
            return fail("AC1021 PlotSettings output failed fresh DXF readback");
        const auto outputRoot = std::find_if(
            output.namedObjectDictionary.m_entries.begin(),
            output.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_PLOTSETTINGS";
            });
        const auto layoutRoot = std::find_if(
            output.namedObjectDictionary.m_entries.begin(),
            output.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_LAYOUT";
            });
        const DRW_Dictionary* outputPlotSettings = outputRoot
                == output.namedObjectDictionary.m_entries.end()
            ? nullptr : uniqueDictionary(output, outputRoot->m_handle);
        const auto outputRootRole = outputRoot
                == output.namedObjectDictionary.m_entries.end()
            ? DRW_Dictionary::Entry::DxfHandleCode::Unspecified
            : outputRoot->m_dxfHandleCode;
        const auto expectedRootRole = nodRoot->m_dxfHandleCode
                == DRW_Dictionary::Entry::DxfHandleCode::Unspecified
            ? (source.namedObjectDictionary.hardOwner
                ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner)
            : nodRoot->m_dxfHandleCode;
        if (std::count_if(
                output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_PLOTSETTINGS";
                }) != 1
            || outputRoot == output.namedObjectDictionary.m_entries.end()
            || outputRoot->m_handle == output.namedObjectDictionary.handle
            || outputRootRole != expectedRootRole
            || std::count_if(
                output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [outputRoot](const DRW_Dictionary::Entry& entry) {
                    return entry.m_handle == outputRoot->m_handle;
                }) != 1
            || outputPlotSettings == nullptr
            || outputPlotSettings->handle != outputRoot->m_handle
            || outputPlotSettings->parentHandle
                != output.namedObjectDictionary.handle
            || outputPlotSettings->hardOwner != 0
            || outputPlotSettings->cloning != 1
            || outputPlotSettings->countCap
            || !outputPlotSettings->hasCompleteDwgEntries()
            || !outputPlotSettings->m_entries.empty()
            || outputPlotSettings->xDictHandle != 0u
            || !outputPlotSettings->extData.empty()
            || outputPlotSettings->reactorHandles
                != std::vector<std::uint32_t>{
                    output.namedObjectDictionary.handle}
            || layoutRoot == output.namedObjectDictionary.m_entries.end())
            return fail("AC1021 PlotSettings fresh readback changed the root edge, unique target, owner, empty body or reactor");
        std::cout << "Physical AC1021 ACAD_PLOTSETTINGS empty-root "
                  << (binary ? "Binary" : "ASCII")
                  << " output/readback passed; late reactor mutation preserved the destination and the same adapter retried successfully.\n";
    }
    return true;
}

bool physicalAc1021EmptyGroupDictionaryOutputReadback(
        const std::filesystem::path& sourcePath) {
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
    for (const bool binary : {false, true}) {
        dx_iface sourceReader;
        dx_data source;
        if (!sourceReader.fileImport(sourcePath.string(), &source, false)
            || source.sourceVersion != DRW::AC1021
            || !source.hasNamedObjectDictionary || !source.groups.empty())
            return fail("AC1021 empty ACAD_GROUP source is not the zero-GROUP profile");
        const auto root = std::find_if(
            source.namedObjectDictionary.m_entries.begin(),
            source.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_GROUP";
            });
        const std::uint32_t groupHandle = root
                == source.namedObjectDictionary.m_entries.end()
            ? 0u : root->m_handle;
        const DRW_Dictionary* groupDictionary =
            uniqueDictionary(source, groupHandle);
        const DRW_UnsupportedObject* sourceFrame =
            DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
                source, source.importGeneration, groupHandle);
        if (source.namedObjectDictionary.handle != 0x0Cu
            || source.namedObjectDictionary.hardOwner != 0
            || source.namedObjectDictionary.cloning != 1
            || groupHandle != 0x0Du
            || std::count_if(
                source.namedObjectDictionary.m_entries.begin(),
                source.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_GROUP";
                }) != 1
            || groupDictionary == nullptr
            || groupDictionary->parentHandle
                != source.namedObjectDictionary.handle
            || groupDictionary->hardOwner != 0
            || groupDictionary->cloning != 1
            || groupDictionary->countCap
            || !groupDictionary->hasCompleteDwgEntries()
            || !groupDictionary->m_entries.empty()
            || groupDictionary->xDictHandle != 0u
            || !groupDictionary->appData.empty()
            || !groupDictionary->extData.empty()
            || groupDictionary->hasDataStorageBinaryData()
            || groupDictionary->hasDwgCommonLinkTail()
            || groupDictionary->reactorHandles
                != std::vector<std::uint32_t>{
                    source.namedObjectDictionary.handle}
            || sourceFrame == nullptr || sourceFrame->m_objectType != 42u
            || sourceFrame->m_handle != groupHandle
            || sourceFrame->m_version != DRW::AC1021
            || sourceFrame->m_isEntity || sourceFrame->m_hasDataStorage
            || sourceFrame->m_rawBytes.empty()
            || sourceFrame->m_objectSize == 0u
            || !DxIfaceStandardDwgCaptureTestAccess::standardSourceEligible(
                source, groupHandle))
            return fail("AC1021 ACAD_GROUP source frame/owner/reactor profile changed");

        struct Writer final : dx_iface {
            std::uint32_t targetHandle{0u};
            bool mutateAfterObjects{false};
            void writeObjects() override {
                dx_iface::writeObjects();
                if (!mutateAfterObjects || cData == nullptr) return;
                for (DRW_Dictionary& dictionary : cData->dictionaries) {
                    if (dictionary.handle == targetHandle) {
                        dictionary.reactorHandles.clear();
                        return;
                    }
                }
            }
        } writer;
        writer.cData = &source;
        writer.targetHandle = groupHandle;
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-acad-group-ac1021-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel = "AC1021 ACAD_GROUP sentinel\n";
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
            return fail("could not seed AC1021 ACAD_GROUP destination sentinel");
        writer.mutateAfterObjects = true;
        if (write() || !destinationIsSentinel())
            return fail("late AC1021 ACAD_GROUP reactor mutation published or replaced destination");
        DRW_Dictionary* mutableGroupDictionary = nullptr;
        for (DRW_Dictionary& dictionary : source.dictionaries)
            if (dictionary.handle == groupHandle)
                mutableGroupDictionary = &dictionary;
        if (mutableGroupDictionary == nullptr
            || !mutableGroupDictionary->reactorHandles.empty())
            return fail("late AC1021 ACAD_GROUP mutation did not run");
        mutableGroupDictionary->reactorHandles = {
            source.namedObjectDictionary.handle};
        writer.mutateAfterObjects = false;
        if (!write())
            return fail("corrected AC1021 ACAD_GROUP source did not retry on the same adapter");
        if (!DxIfaceStandardDwgCaptureTestAccess::standardOutputHas(
                writer, groupHandle)
            || !DxIfaceStandardDwgCaptureTestAccess::generatedRootsFinal(
                writer, 2u, true))
            return fail("AC1021 ACAD_GROUP source frame or generated-root proof was not published");

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1021
            || !output.hasNamedObjectDictionary || !output.groups.empty())
            return fail("AC1021 ACAD_GROUP output failed fresh DXF readback");
        const auto outputRoot = std::find_if(
            output.namedObjectDictionary.m_entries.begin(),
            output.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_GROUP";
            });
        const DRW_Dictionary* outputGroupDictionary = outputRoot
                == output.namedObjectDictionary.m_entries.end()
            ? nullptr : uniqueDictionary(output, outputRoot->m_handle);
        if (std::count_if(
                output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_GROUP";
                }) != 1
            || outputRoot == output.namedObjectDictionary.m_entries.end()
            || outputRoot->m_handle != 0xDu
            || outputRoot->m_dxfHandleCode
                != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
            || outputGroupDictionary == nullptr
            || outputGroupDictionary->handle != outputRoot->m_handle
            || outputGroupDictionary->parentHandle
                != output.namedObjectDictionary.handle
            || outputGroupDictionary->hardOwner != 0
            || outputGroupDictionary->cloning != 1
            || outputGroupDictionary->countCap
            || !outputGroupDictionary->hasCompleteDwgEntries()
            || !outputGroupDictionary->m_entries.empty()
            || outputGroupDictionary->reactorHandles
                != std::vector<std::uint32_t>{
                    output.namedObjectDictionary.handle})
            return fail("AC1021 ACAD_GROUP fresh readback changed its generated root/key/owner/reactor graph");
        std::cout << "AC1021 ACAD_GROUP source frame handle=0x"
                  << std::hex << groupHandle << std::dec
                  << " offset=" << sourceFrame->m_objectOffset
                  << " size=" << sourceFrame->m_objectSize
                  << " body-bytes=" << sourceFrame->m_rawBytes.size() << ".\n"
                  << "Physical AC1021 ACAD_GROUP empty-root "
                  << (binary ? "Binary" : "ASCII")
                  << " output/readback passed through the generated-root path; late reactor mutation preserved the destination and same-adapter retry succeeded.\n";
    }
    return true;
}

bool physicalAc1021NodDictionaryGraphOutputReadback(
        const std::filesystem::path& sourcePath,
        const std::string& rootName,
        std::uint32_t expectedHandle,
        bool imageGeneratedRoot,
        const std::string& childName = {},
        std::uint32_t expectedChildHandle = 0u,
        const std::string& expectedEedAppId = {}) {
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
    const auto uniqueXRecord = [](const dx_data& data,
                                  std::uint32_t handle) {
        const DRW_XRecord* result = nullptr;
        for (const DRW_XRecord& record : data.xRecords) {
            if (record.handle != handle) continue;
            if (result != nullptr) return static_cast<const DRW_XRecord*>(nullptr);
            result = &record;
        }
        return result;
    };
    const auto uniqueAppId = [](const dx_data& data,
                                const std::string& name) {
        const DRW_AppId* result = nullptr;
        for (const DRW_AppId& appId : data.appIds) {
            if (appId.name != name) continue;
            if (result != nullptr) return static_cast<const DRW_AppId*>(nullptr);
            result = &appId;
        }
        return result;
    };
    const auto validExpectedEed = [&expectedEedAppId](const DRW_Dictionary& dictionary) {
        if (expectedEedAppId.empty()) return dictionary.extData.empty();
        return dictionary.extData.size() == 2u
            && dictionary.extData[0] != nullptr
            && dictionary.extData[0]->code() == 1001
            && dictionary.extData[0]->type() == DRW_Variant::STRING
            && std::string(dictionary.extData[0]->c_str()) == expectedEedAppId
            && dictionary.extData[1] != nullptr
            && dictionary.extData[1]->code() == 1040
            && dictionary.extData[1]->type() == DRW_Variant::DOUBLE
            && std::isfinite(dictionary.extData[1]->d_val());
    };
    for (const bool binary : {false, true}) {
        dx_iface sourceReader;
        dx_data source;
        if (!sourceReader.fileImport(sourcePath.string(), &source, false)
            || source.sourceVersion != DRW::AC1021
            || !source.hasNamedObjectDictionary
            || !source.imageDefinitions.empty()
            || !source.imageDefinitionReactors.empty())
            return fail("AC1021 empty NOD dictionary source is not the zero-image profile");
        const auto root = std::find_if(
            source.namedObjectDictionary.m_entries.begin(),
            source.namedObjectDictionary.m_entries.end(),
            [&rootName](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == rootName;
            });
        const std::uint32_t dictionaryHandle = root
                == source.namedObjectDictionary.m_entries.end()
            ? 0u : root->m_handle;
        const DRW_Dictionary* imageDictionary =
            uniqueDictionary(source, dictionaryHandle);
        const DRW_Dictionary::Entry* childEntry = nullptr;
        if (imageDictionary != nullptr && !childName.empty()) {
            for (const DRW_Dictionary::Entry& entry : imageDictionary->m_entries) {
                if (entry.m_name != childName) continue;
                if (childEntry != nullptr) return fail("duplicate AC1021 child dictionary key");
                childEntry = &entry;
            }
        }
        const DRW_XRecord* childRecord = expectedChildHandle == 0u
            ? nullptr : uniqueXRecord(source, expectedChildHandle);
        const DRW_AppId* sourceEedAppId = expectedEedAppId.empty()
            ? nullptr : uniqueAppId(source, expectedEedAppId);
        const DRW_UnsupportedObject* sourceFrame =
            DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
                source, source.importGeneration, dictionaryHandle);
        if (source.namedObjectDictionary.handle != 0x0Cu
            || source.namedObjectDictionary.hardOwner != 0
            || source.namedObjectDictionary.cloning != 1
            || dictionaryHandle != expectedHandle
            || std::count_if(
                source.namedObjectDictionary.m_entries.begin(),
                source.namedObjectDictionary.m_entries.end(),
                [&rootName](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == rootName;
                }) != 1
            || imageDictionary == nullptr
            || imageDictionary->parentHandle
                != source.namedObjectDictionary.handle
            || imageDictionary->hardOwner != 0
            || imageDictionary->cloning != 1
            || imageDictionary->countCap
            || !imageDictionary->hasCompleteDwgEntries()
            || imageDictionary->xDictHandle != 0u
            || !imageDictionary->appData.empty()
            || !validExpectedEed(*imageDictionary)
            || (!expectedEedAppId.empty()
                && (sourceEedAppId == nullptr || sourceEedAppId->handle == 0u
                    || sourceEedAppId->handle == DRW::NoHandle))
            || imageDictionary->hasDataStorageBinaryData()
            || imageDictionary->hasDwgCommonLinkTail()
            || (childName.empty()
                ? (!imageDictionary->m_entries.empty() || expectedChildHandle != 0u)
                : (imageDictionary->m_entries.size() != 1u
                    || childEntry == nullptr
                    || childEntry->m_handle != expectedChildHandle
                    || childEntry->m_dxfHandleCode
                        != DRW_Dictionary::Entry::DxfHandleCode::Unspecified
                    || childRecord == nullptr
                    || childRecord->handle != expectedChildHandle
                    || childRecord->parentHandle != dictionaryHandle
                    || childRecord->reactorHandles
                        != std::vector<std::uint32_t>{dictionaryHandle}
                    || !childRecord->m_values.empty()
                    || !childRecord->m_handleValues.empty()
                    || !childRecord->m_dataEntries.empty()
                    || childRecord->m_rawDataValid
                    || childRecord->xDictHandle != 0u
                    || !childRecord->appData.empty()
                    || !childRecord->extData.empty()
                    || childRecord->hasDataStorageBinaryData()
                    || !childRecord->hasDwgCommonLinkTail()))
            || imageDictionary->reactorHandles
                != std::vector<std::uint32_t>{
                    source.namedObjectDictionary.handle}
            || sourceFrame == nullptr || sourceFrame->m_objectType != 42u
            || sourceFrame->m_handle != dictionaryHandle
            || sourceFrame->m_version != DRW::AC1021
            || sourceFrame->m_isEntity || sourceFrame->m_hasDataStorage
            || sourceFrame->m_rawBytes.empty()
            || sourceFrame->m_objectSize == 0u
            || !DxIfaceStandardDwgCaptureTestAccess::standardSourceEligible(
                source, dictionaryHandle))
            return fail("AC1021 " + rootName + " source frame/owner/reactor profile changed");
        const DRW_UnsupportedObject* childSourceFrame = nullptr;
        if (expectedChildHandle != 0u) {
            childSourceFrame =
                DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
                    source, source.importGeneration, expectedChildHandle);
            if (childSourceFrame == nullptr || childSourceFrame->m_objectType != 79u
                || childSourceFrame->m_handle != expectedChildHandle
                || childSourceFrame->m_version != DRW::AC1021
                || childSourceFrame->m_isEntity || childSourceFrame->m_hasDataStorage
                || childSourceFrame->m_rawBytes.empty()
                || childSourceFrame->m_objectSize == 0u
                || !DxIfaceStandardDwgCaptureTestAccess::standardSourceEligible(
                    source, expectedChildHandle))
                return fail("AC1021 " + rootName + " child XRECORD source frame changed");
        }

        struct Writer final : dx_iface {
            std::uint32_t targetHandle{0u};
            std::uint32_t targetChildHandle{0u};
            bool mutateAfterObjects{false};
            void writeObjects() override {
                dx_iface::writeObjects();
                if (!mutateAfterObjects || cData == nullptr) return;
                for (DRW_Dictionary& dictionary : cData->dictionaries) {
                    if (dictionary.handle == targetHandle) {
                        dictionary.reactorHandles.clear();
                    }
                }
                for (DRW_XRecord& record : cData->xRecords)
                    if (record.handle == targetChildHandle)
                        record.reactorHandles.clear();
            }
        } writer;
        writer.cData = &source;
        writer.targetHandle = dictionaryHandle;
        writer.targetChildHandle = expectedChildHandle;
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-nod-dict-ac1021-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel = "AC1021 NOD dictionary sentinel\n";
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
            return fail("could not seed AC1021 NOD dictionary destination sentinel");
        writer.mutateAfterObjects = true;
        if (write() || !destinationIsSentinel())
            return fail("late AC1021 NOD dictionary reactor mutation published or replaced destination");
        DRW_Dictionary* mutableImageDictionary = nullptr;
        for (DRW_Dictionary& dictionary : source.dictionaries)
            if (dictionary.handle == dictionaryHandle)
                mutableImageDictionary = &dictionary;
        if (mutableImageDictionary == nullptr
            || !mutableImageDictionary->reactorHandles.empty())
            return fail("late AC1021 NOD dictionary mutation did not run");
        mutableImageDictionary->reactorHandles = {
            source.namedObjectDictionary.handle};
        DRW_XRecord* mutableChildRecord = nullptr;
        for (DRW_XRecord& record : source.xRecords)
            if (record.handle == expectedChildHandle) mutableChildRecord = &record;
        if (expectedChildHandle != 0u
            && (mutableChildRecord == nullptr
                || !mutableChildRecord->reactorHandles.empty()))
            return fail("late AC1021 child XRECORD mutation did not run");
        if (mutableChildRecord != nullptr)
            mutableChildRecord->reactorHandles = {dictionaryHandle};
        writer.mutateAfterObjects = false;
        if (!write())
            return fail("corrected AC1021 NOD dictionary source did not retry on the same adapter");
        if (!DxIfaceStandardDwgCaptureTestAccess::standardOutputHas(
                writer, dictionaryHandle)
            || (expectedChildHandle != 0u
                && !DxIfaceStandardDwgCaptureTestAccess::standardOutputHas(
                    writer, expectedChildHandle))
            || !DxIfaceStandardDwgCaptureTestAccess::generatedRootsFinal(
                writer, 2u, true)
            || (imageGeneratedRoot
                && !DxIfaceStandardDwgCaptureTestAccess::rasterFinal(writer, 0u)))
            return fail("AC1021 " + rootName + " source frame/root proof was not finalized");

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1021
            || !output.hasNamedObjectDictionary
            || !output.imageDefinitions.empty()
            || !output.imageDefinitionReactors.empty())
            return fail("AC1021 " + rootName + " output failed fresh dictionary readback");
        const auto outputRoot = std::find_if(
            output.namedObjectDictionary.m_entries.begin(),
            output.namedObjectDictionary.m_entries.end(),
            [&rootName](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == rootName;
            });
        const DRW_Dictionary* outputImageDictionary = outputRoot
                == output.namedObjectDictionary.m_entries.end()
            ? nullptr : uniqueDictionary(output, outputRoot->m_handle);
        const DRW_Dictionary::Entry* outputChildEntry = nullptr;
        if (outputImageDictionary != nullptr && !childName.empty()) {
            for (const DRW_Dictionary::Entry& entry : outputImageDictionary->m_entries) {
                if (entry.m_name != childName) continue;
                if (outputChildEntry != nullptr)
                    return fail("duplicate AC1021 output child dictionary key");
                outputChildEntry = &entry;
            }
        }
        const DRW_XRecord* outputChildRecord = expectedChildHandle == 0u
            ? nullptr : (outputChildEntry == nullptr
                ? nullptr : uniqueXRecord(output, outputChildEntry->m_handle));
        const DRW_AppId* outputEedAppId = expectedEedAppId.empty()
            ? nullptr : uniqueAppId(output, expectedEedAppId);
        const bool outputEedMatches = expectedEedAppId.empty()
            ? (outputImageDictionary != nullptr
                && outputImageDictionary->extData.empty())
            : (outputImageDictionary != nullptr
                && validExpectedEed(*outputImageDictionary)
                && outputEedAppId != nullptr
                && outputEedAppId->handle != 0u
                && outputEedAppId->handle != DRW::NoHandle
                && outputImageDictionary->extData[1]->d_val()
                    == imageDictionary->extData[1]->d_val());
        if (std::count_if(
                output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [&rootName](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == rootName;
                }) != 1
            || outputRoot == output.namedObjectDictionary.m_entries.end()
            || outputRoot->m_handle == output.namedObjectDictionary.handle
            || outputRoot->m_dxfHandleCode
                != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
            || outputImageDictionary == nullptr
            || outputImageDictionary->handle != outputRoot->m_handle
            || outputImageDictionary->parentHandle
                != output.namedObjectDictionary.handle
            || outputImageDictionary->hardOwner != 0
            || outputImageDictionary->cloning != 1
            || outputImageDictionary->countCap
            || !outputImageDictionary->hasCompleteDwgEntries()
            || !outputEedMatches
            || (childName.empty()
                ? !outputImageDictionary->m_entries.empty()
                : (outputImageDictionary->m_entries.size() != 1u
                    || outputChildEntry == nullptr
                    || outputChildEntry->m_handle == outputImageDictionary->handle
                    || outputChildEntry->m_dxfHandleCode
                        != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
                    || outputChildRecord == nullptr
                    || outputChildRecord->parentHandle != outputImageDictionary->handle
                    || outputChildRecord->m_values.size() != 0u
                    || outputChildRecord->m_dataEntries.size() != 0u
                    || outputChildRecord->reactorHandles
                        != std::vector<std::uint32_t>{outputImageDictionary->handle}))
            || outputImageDictionary->reactorHandles
                != std::vector<std::uint32_t>{
                    output.namedObjectDictionary.handle})
            return fail("AC1021 " + rootName + " fresh readback changed its generated root/key/owner/reactor graph");
        std::cout << "AC1021 " << rootName << " source frame handle=0x"
                  << std::hex << dictionaryHandle << std::dec
                  << " offset=" << sourceFrame->m_objectOffset
                  << " size=" << sourceFrame->m_objectSize
                  << " body-bytes=" << sourceFrame->m_rawBytes.size() << ".\n";
        if (childSourceFrame != nullptr)
            std::cout << "AC1021 " << rootName << " child source frame handle=0x"
                      << std::hex << expectedChildHandle << std::dec
                      << " offset=" << childSourceFrame->m_objectOffset
                      << " size=" << childSourceFrame->m_objectSize
                      << " body-bytes=" << childSourceFrame->m_rawBytes.size() << ".\n";
        if (!expectedEedAppId.empty())
            std::cout << "AC1021 " << rootName << " EED APPID=" << expectedEedAppId
                      << " APPID-handle=" << sourceEedAppId->handle
                      << " EED-groups=" << imageDictionary->extData.size()
                      << " EED-value=" << imageDictionary->extData[1]->d_val() << ".\n";
        std::cout << "Physical AC1021 " << rootName
                  << (childName.empty() ? " empty-root " : " child-graph ")
                  << (binary ? "Binary" : "ASCII")
                  << " output/readback passed through the "
                  << (imageGeneratedRoot ? "image-generated-root" : "regular source-backed dictionary")
                  << " path; late reactor mutation preserved the destination and same-adapter retry succeeded.\n";
    }
    return true;
}

bool generatedAc1021AseHierarchyEntityTargetRoundtrip() {
    const auto base = std::filesystem::temp_directory_path()
        / ("libdxfrw-ase-ac1021-insert-targets-"
            + std::to_string(std::chrono::steady_clock::now()
                .time_since_epoch().count()));
    struct Cleanup {
        std::vector<std::filesystem::path> paths;
        ~Cleanup() {
            for (const auto& path : paths) {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        }
    } cleanup;
    dx_data source;
    source.sourceFormat = dx_source_format::DWG;
    source.sourceVersion = DRW::AC1021;
    source.hasNamedObjectDictionary = true;
    source.namedObjectDictionary.handle = 0x400u;
    source.namedObjectDictionary.hardOwner = 0;
    source.namedObjectDictionary.cloning = 1;
    source.namedObjectDictionary.m_entries.push_back(
        {"ASE_INDEX_DICTIONARY", 0x401u});
    DRW_Dictionary dictionary;
    dictionary.handle = 0x401u;
    dictionary.parentHandle = source.namedObjectDictionary.handle;
    dictionary.reactorHandles = {source.namedObjectDictionary.handle};
    dictionary.hardOwner = 0;
    dictionary.cloning = 1;
    dictionary.m_entries.push_back(
        {"ASEBlockHierarchyIndexRecord", 0x402u});
    source.dictionaries.push_back(dictionary);
    DRW_XRecord cache;
    cache.handle = 0x402u;
    cache.parentHandle = dictionary.handle;
    cache.reactorHandles = {dictionary.handle};
    cache.m_cloning = 1;
    constexpr std::uint32_t targetCount = 208u;
    for (std::uint32_t index = 0u; index < targetCount; ++index) {
        auto* insert = new DRW_Insert;
        insert->handle = 0x600u + index;
        insert->name = "ASE_PROFILE_BLOCK";
        insert->blockRecH.ref = 0x500u;
        insert->basePoint = DRW_Coord(index, 0.0, 0.0);
        source.mBlock->ent.push_back(insert);
        cache.m_handleValues.emplace_back(330, insert->handle);
        cache.m_dataEntries.emplace_back(
            330, static_cast<int>(insert->handle));
    }
    source.xRecords.push_back(cache);
    DRW_Block_Record blockRecord;
    blockRecord.handle = 0x500u;
    blockRecord.name = "ASE_PROFILE_BLOCK";
    source.blockRecords.push_back(blockRecord);
    auto* targetBlock = new dx_ifaceBlock;
    targetBlock->name = blockRecord.name;
    targetBlock->handle = 0x501u;
    targetBlock->parentHandle = blockRecord.handle;
    source.blocks.push_back(targetBlock);

    for (const bool binary : {false, true}) {
        dx_iface writer;
        const auto outputPath = std::filesystem::path(
            base.string() + (binary ? "-binary.dxf" : "-ascii.dxf"));
        cleanup.paths.push_back(outputPath);
        const auto write = [&]() {
            return writer.fileExport(
                outputPath.string(), DRW::AC1021, binary, &source,
                false, false, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::RequireComplete);
        };
        const std::string sentinel = "ASE cache output sentinel\n";
        const auto seed = [&]() {
            std::ofstream output(outputPath,
                std::ios::binary | std::ios::trunc);
            return output && static_cast<bool>(output << sentinel);
        };
        const auto stillSeeded = [&]() {
            std::ifstream input(outputPath, std::ios::binary);
            return std::string{std::istreambuf_iterator<char>(input), {}}
                == sentinel;
        };
        auto target = source.mBlock->ent.begin();
        if (target == source.mBlock->ent.end())
            return fail("generated ASE profile has no model-space INSERTs");
        DRW_Entity* original = *target;
        auto* wrongKind = new DRW_Line;
        wrongKind->handle = original->handle;
        *target = wrongKind;
        if (!seed() || write() || !stillSeeded()) {
            *target = original;
            delete wrongKind;
            return fail("wrong-kind ASE target was published or changed the destination");
        }
        *target = original;
        delete wrongKind;

        const auto missingPosition = std::next(source.mBlock->ent.begin());
        if (missingPosition == source.mBlock->ent.end())
            return fail("generated ASE profile lacks its second target");
        DRW_Entity* missing = *missingPosition;
        const auto restorePosition = std::next(missingPosition);
        source.mBlock->ent.erase(missingPosition);
        if (!seed() || write() || !stillSeeded()) {
            source.mBlock->ent.insert(restorePosition, missing);
            return fail("dangling ASE target was published or changed the destination");
        }
        source.mBlock->ent.insert(restorePosition, missing);
        if (!write())
            return fail("corrected ASE target graph did not retry on the same writer");

        dx_iface reader;
        dx_data output;
        const bool readbackOk = reader.fileImport(
            outputPath.string(), &output, false);
        if (!readbackOk
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1021
            || !output.hasNamedObjectDictionary
            || output.mBlock->ent.size() != targetCount
            || output.xRecords.size() != 1u)
            return fail("generated ASE cache output failed fresh ASCII/Binary readback");
        const auto outputCache = std::find_if(
            output.xRecords.begin(), output.xRecords.end(),
            [](const DRW_XRecord& record) {
                return record.m_handleValues.size() == targetCount;
            });
        const DRW_Dictionary* outputDictionary = nullptr;
        if (outputCache != output.xRecords.end()) {
            for (const DRW_Dictionary& candidate : output.dictionaries) {
                if (candidate.handle != outputCache->parentHandle)
                    continue;
                if (outputDictionary != nullptr)
                    return fail("ASE cache owner handle is ambiguous after readback");
                outputDictionary = &candidate;
            }
        }
        if (outputCache == output.xRecords.end()
            || outputCache->m_dataEntries.size() != targetCount
            || outputDictionary == nullptr
            || outputDictionary->parentHandle
                != output.namedObjectDictionary.handle
            || outputDictionary->reactorHandles
                != std::vector<std::uint32_t>{
                    output.namedObjectDictionary.handle}
            || outputDictionary->m_entries.size() != 1u
            || outputDictionary->m_entries.front().m_name
                != "ASEBlockHierarchyIndexRecord"
            || outputDictionary->m_entries.front().m_handle
                != outputCache->handle
            || outputCache->reactorHandles
                != std::vector<std::uint32_t>{outputDictionary->handle})
            return fail("ASE cache readback changed its owner, reactor, or ordered payload");
        const std::size_t outputRootMatches = static_cast<std::size_t>(
            std::count_if(
                output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [outputDictionary](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ASE_INDEX_DICTIONARY"
                        && entry.m_handle == outputDictionary->handle;
                }));
        if (outputRootMatches != 1u
            || outputCache->m_cloning != 1)
            return fail("ASE cache NOD root or XRECORD cloning field changed on readback");
        std::unordered_set<std::uint32_t> outputInsertHandles;
        for (const DRW_Entity* entity : output.mBlock->ent) {
            if (entity == nullptr || entity->eType != DRW::INSERT
                || !outputInsertHandles.insert(entity->handle).second)
                return fail("ASE output did not retain unique model-space INSERT handles");
        }
        for (std::size_t index = 0u; index < targetCount; ++index) {
            const auto& reference = outputCache->m_handleValues[index];
            const DRW_Variant& payload = outputCache->m_dataEntries[index];
            const std::uint64_t payloadHandle =
                payload.type() == DRW_Variant::INTEGER
                    && payload.i_val() >= 0
                ? static_cast<std::uint32_t>(payload.i_val())
                : payload.type() == DRW_Variant::INTEGER64
                    && payload.i64_val() >= 0
                ? static_cast<std::uint64_t>(payload.i64_val())
                : std::numeric_limits<std::uint64_t>::max();
            if (reference.first != 330
                || outputInsertHandles.count(reference.second) != 1u
                || payload.code() != 330
                || payloadHandle != reference.second) {
                return fail("ASE output handle remapping or payload order did not read back");
            }
        }
    }
    std::cout << "Generated AC1021 ASE hierarchy cache: 208 model-space INSERT references round-trip in ASCII/Binary; wrong-kind and dangling targets preserve the destination; same-writer correction retries pass.\n";
    return true;
}

bool generatedAc1021EmptyAseHierarchyCacheRoundtrip() {
    const auto base = std::filesystem::temp_directory_path()
        / ("libdxfrw-ase-ac1021-empty-cache-"
            + std::to_string(std::chrono::steady_clock::now()
                .time_since_epoch().count()));
    struct Cleanup {
        std::vector<std::filesystem::path> paths;
        ~Cleanup() {
            for (const auto& path : paths) {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        }
    } cleanup;
    dx_data source;
    source.sourceFormat = dx_source_format::DWG;
    source.sourceVersion = DRW::AC1021;
    source.hasNamedObjectDictionary = true;
    source.namedObjectDictionary.handle = 0x400u;
    source.namedObjectDictionary.hardOwner = 0;
    source.namedObjectDictionary.cloning = 1;
    source.namedObjectDictionary.m_entries.push_back(
        {"ASE_INDEX_DICTIONARY", 0x401u});
    DRW_Dictionary dictionary;
    dictionary.handle = 0x401u;
    dictionary.parentHandle = source.namedObjectDictionary.handle;
    dictionary.reactorHandles = {source.namedObjectDictionary.handle};
    dictionary.hardOwner = 0;
    dictionary.cloning = 1;
    dictionary.m_entries.push_back(
        {"ASEBlockHierarchyIndexRecord", 0x402u});
    source.dictionaries.push_back(dictionary);
    DRW_XRecord cache;
    cache.handle = 0x402u;
    cache.parentHandle = dictionary.handle;
    cache.reactorHandles = {dictionary.handle};
    cache.m_cloning = 1;
    source.xRecords.push_back(cache);

    for (const bool binary : {false, true}) {
        dx_iface writer;
        const auto outputPath = std::filesystem::path(
            base.string() + (binary ? "-binary.dxf" : "-ascii.dxf"));
        cleanup.paths.push_back(outputPath);
        const auto write = [&]() {
            return writer.fileExport(
                outputPath.string(), DRW::AC1021, binary, &source,
                false, false, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::RequireComplete);
        };
        const std::string sentinel = "ASE empty-cache sentinel\n";
        const auto seed = [&]() {
            std::ofstream output(outputPath,
                std::ios::binary | std::ios::trunc);
            return output && static_cast<bool>(output << sentinel);
        };
        const auto stillSeeded = [&]() {
            std::ifstream input(outputPath, std::ios::binary);
            return std::string{std::istreambuf_iterator<char>(input), {}}
                == sentinel;
        };
        source.namedObjectDictionary.m_entries.front().m_name =
            "UNQUALIFIED_ASE_ROOT";
        if (!seed() || write() || !stillSeeded())
            return fail("unqualified ASE empty-cache NOD root was published");
        source.namedObjectDictionary.m_entries.front().m_name =
            "ASE_INDEX_DICTIONARY";
        source.namedObjectDictionary.m_entries.push_back(
            {"ASE_INDEX_DICTIONARY", 0x403u});
        if (!seed() || write() || !stillSeeded())
            return fail("duplicate ASE empty-cache NOD root was published");
        source.namedObjectDictionary.m_entries.pop_back();
        if (!write())
            return fail("corrected ASE empty-cache graph did not retry on the same writer");

        dx_iface reader;
        dx_data output;
        if (!reader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1021
            || !output.hasNamedObjectDictionary)
            return fail("ASE empty-cache output failed fresh ASCII/Binary readback");
        const auto rootMatches = std::count_if(
            output.namedObjectDictionary.m_entries.begin(),
            output.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ASE_INDEX_DICTIONARY";
            });
        const auto root = std::find_if(
            output.namedObjectDictionary.m_entries.begin(),
            output.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ASE_INDEX_DICTIONARY";
            });
        const DRW_Dictionary* outputDictionary = nullptr;
        if (root != output.namedObjectDictionary.m_entries.end()) {
            for (const DRW_Dictionary& candidate : output.dictionaries) {
                if (candidate.handle != root->m_handle)
                    continue;
                if (outputDictionary != nullptr)
                    return fail("ASE empty-cache output root is ambiguous");
                outputDictionary = &candidate;
            }
        }
        const auto child = outputDictionary == nullptr
            ? std::vector<DRW_Dictionary::Entry>::const_iterator{}
            : std::find_if(outputDictionary->m_entries.begin(),
                outputDictionary->m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ASEBlockHierarchyIndexRecord";
                });
        const DRW_XRecord* outputCache = nullptr;
        if (outputDictionary != nullptr
            && child != outputDictionary->m_entries.end()) {
            for (const DRW_XRecord& candidate : output.xRecords) {
                if (candidate.handle != child->m_handle)
                    continue;
                if (outputCache != nullptr)
                    return fail("ASE empty-cache XRECORD is ambiguous after readback");
                outputCache = &candidate;
            }
        }
        if (rootMatches != 1u
            || root == output.namedObjectDictionary.m_entries.end()
            || root->m_dxfHandleCode
                != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
            || outputDictionary == nullptr
            || outputDictionary->parentHandle
                != output.namedObjectDictionary.handle
            || outputDictionary->reactorHandles
                != std::vector<std::uint32_t>{
                    output.namedObjectDictionary.handle}
            || outputDictionary->m_entries.size() != 1u
            || child == outputDictionary->m_entries.end()
            || outputCache == nullptr
            || outputCache->parentHandle != outputDictionary->handle
            || outputCache->reactorHandles
                != std::vector<std::uint32_t>{outputDictionary->handle}
            || outputCache->m_cloning != 1
            || !outputCache->m_values.empty()
            || !outputCache->m_handleValues.empty()
            || !outputCache->m_dataEntries.empty())
            return fail("ASE empty-cache readback changed its root, owner, reactor, or empty body");
    }
    std::cout << "Generated AC1021 ASE empty hierarchy cache: exact nested NOD dictionary/XRECORD graph round-trips in ASCII/Binary; wrong-root refusal preserves the destination and correction retries on the same writer.\n";
    return true;
}

bool inspectAc1021NodXRecordSourceProfile(
        const std::filesystem::path& sourcePath,
        const std::string& rootName,
        std::uint32_t expectedHandle) {
    dx_iface reader;
    dx_data data;
    if (!reader.fileImport(sourcePath.string(), &data, false)
        || data.sourceVersion != DRW::AC1021
        || !data.hasNamedObjectDictionary)
        return fail("AC1021 NOD XRECORD source import failed");
    std::vector<const DRW_Dictionary::Entry*> roots;
    for (const DRW_Dictionary::Entry& entry : data.namedObjectDictionary.m_entries)
        if (entry.m_name == rootName) roots.push_back(&entry);
    if (roots.size() != 1u || roots.front()->m_handle != expectedHandle)
        return fail("AC1021 " + rootName + " NOD source edge changed");
    std::vector<const DRW_XRecord*> records;
    for (const DRW_XRecord& record : data.xRecords)
        if (record.handle == roots.front()->m_handle) records.push_back(&record);
    if (records.size() != 1u)
        return fail("AC1021 " + rootName + " source XRECORD identity is ambiguous");
    const DRW_XRecord& record = *records.front();
    const DRW_UnsupportedObject* frame =
        DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
            data, data.importGeneration, record.handle);
    std::cout << "AC1021 " << rootName << " handle=0x"
              << std::hex << record.handle << std::dec
              << " owner=0x" << std::hex << record.parentHandle << std::dec
              << " cloning=" << record.m_cloning
              << " values=" << record.m_values.size()
              << " dataEntries=" << record.m_dataEntries.size()
              << " handleValues=" << record.m_handleValues.size()
              << " reactors=" << record.reactorHandles.size()
              << " xdict=" << record.xDictHandle
              << " appData=" << record.appData.size()
              << " extData=" << record.extData.size()
              << " rawDataValid=" << record.m_rawDataValid
              << " rawDataBytes=" << record.m_rawData.size()
              << " commonLinkTail=" << record.hasDwgCommonLinkTail()
              << " frameEligible="
              << DxIfaceStandardDwgCaptureTestAccess::standardSourceEligible(
                     data, record.handle)
              << " frameOffset=" << (frame ? frame->m_objectOffset : 0u)
              << " frameSize=" << (frame ? frame->m_objectSize : 0u) << '\n';
    for (std::size_t index = 0; index < record.m_dataEntries.size(); ++index) {
        const DRW_Variant& value = record.m_dataEntries[index];
        std::cout << " data[" << index << "] code=" << value.code()
                  << " type=" << value.type();
        if (value.type() == DRW_Variant::STRING)
            std::cout << " string=" << value.c_str();
        else if (value.type() == DRW_Variant::INTEGER)
            std::cout << " integer=" << value.i_val();
        else if (value.type() == DRW_Variant::INTEGER64)
            std::cout << " integer64=" << value.i64_val();
        else if (value.type() == DRW_Variant::DOUBLE)
            std::cout << " double=" << std::setprecision(17) << value.d_val();
        else if (value.type() == DRW_Variant::COORD) {
            const DRW_Coord* coord = value.coord();
            std::cout << " coord=" << (coord ? coord->x : 0.0)
                      << ',' << (coord ? coord->y : 0.0)
                      << ',' << (coord ? coord->z : 0.0);
        } else if (value.type() == DRW_Variant::BINARY) {
            const auto* bytes = value.binary();
            std::cout << " bytes=" << (bytes ? bytes->size() : 0u);
        }
        std::cout << '\n';
    }
    for (const auto& handleValue : record.m_handleValues)
        std::cout << " handleValue code=" << handleValue.first
                  << " target=" << handleValue.second << '\n';
    for (std::size_t index = 0; index < record.m_values.size(); ++index) {
        const DRW_Variant& value = record.m_values[index];
        std::cout << " compatibilityValue[" << index << "] code=" << value.code()
                  << " type=" << value.type();
        if (value.type() == DRW_Variant::STRING)
            std::cout << " string=" << value.c_str();
        else if (value.type() == DRW_Variant::INTEGER)
            std::cout << " integer=" << value.i_val();
        else if (value.type() == DRW_Variant::INTEGER64)
            std::cout << " integer64=" << value.i64_val();
        else if (value.type() == DRW_Variant::DOUBLE)
            std::cout << " double=" << std::setprecision(17) << value.d_val();
        std::cout << '\n';
    }
    for (std::size_t index = 0; index < record.extData.size(); ++index) {
        const DRW_Variant* value = record.extData[index];
        if (value == nullptr) continue;
        std::cout << " EED[" << index << "] code=" << value->code()
                  << " type=" << value->type();
        if (value->type() == DRW_Variant::STRING)
            std::cout << " string=" << value->c_str();
        else if (value->type() == DRW_Variant::DOUBLE)
            std::cout << " double=" << std::setprecision(17) << value->d_val();
        std::cout << '\n';
    }
    return true;
}

bool inspectAc1021AcDsDecomposeDataSourceProfile(
        const std::filesystem::path& sourcePath) {
    constexpr std::uint32_t rootHandle = 246782u;
    constexpr std::uint32_t schemasHandle = 246783u;
    constexpr std::uint32_t recordsHandle = 246784u;
    const std::array<std::uint32_t, 5> recordHandles{
        246777u, 246778u, 246779u, 246780u, 246781u};
    dx_iface reader;
    dx_data data;
    if (!reader.fileImport(sourcePath.string(), &data, false)
        || data.sourceVersion != DRW::AC1021
        || !data.hasNamedObjectDictionary)
        return fail("AC1021 AcDsDecomposeData source import failed");
    const auto countDictionary = [&data](std::uint32_t handle) {
        return std::count_if(
            data.dictionaries.begin(), data.dictionaries.end(),
            [handle](const DRW_Dictionary& dictionary) {
                return dictionary.handle == handle;
            });
    };
    const auto dictionary = [&data](std::uint32_t handle)
            -> const DRW_Dictionary* {
        const DRW_Dictionary* result = nullptr;
        for (const DRW_Dictionary& candidate : data.dictionaries) {
            if (candidate.handle != handle) continue;
            if (result != nullptr) return nullptr;
            result = &candidate;
        }
        return result;
    };
    const DRW_Dictionary* root = dictionary(rootHandle);
    const DRW_Dictionary* schemas = dictionary(schemasHandle);
    const DRW_Dictionary* records = dictionary(recordsHandle);
    const auto rootEdge = std::find_if(
        data.namedObjectDictionary.m_entries.begin(),
        data.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "AcDsDecomposeData"
                && entry.m_handle == rootHandle;
        });
    const auto rootEdgeCount = std::count_if(
        data.namedObjectDictionary.m_entries.begin(),
        data.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "AcDsDecomposeData"
                && entry.m_handle == rootHandle;
        });
    if (rootEdge == data.namedObjectDictionary.m_entries.end()
        || rootEdgeCount != 1
        || countDictionary(rootHandle) != 1u
        || countDictionary(schemasHandle) != 1u
        || countDictionary(recordsHandle) != 1u
        || root == nullptr || schemas == nullptr || records == nullptr
        || root->parentHandle != data.namedObjectDictionary.handle
        || root->reactorHandles
            != std::vector<std::uint32_t>{data.namedObjectDictionary.handle}
        || !root->hasCompleteDwgEntries()
        || root->m_entries.size() != 2u
        || root->m_entries[0].m_name != "AcDsRecords"
        || root->m_entries[0].m_handle != recordsHandle
        || root->m_entries[1].m_name != "AcDsSchemas"
        || root->m_entries[1].m_handle != schemasHandle
        || schemas->parentHandle != rootHandle
        || schemas->reactorHandles != std::vector<std::uint32_t>{rootHandle}
        || !schemas->hasCompleteDwgEntries()
        || schemas->m_entries.size() != recordHandles.size()
        || records->parentHandle != rootHandle
        || records->reactorHandles != std::vector<std::uint32_t>{rootHandle}
        || !records->hasCompleteDwgEntries()
        || !records->m_entries.empty())
        return fail("AC1021 AcDsDecomposeData dictionary graph changed");
    for (const std::uint32_t handle :
            {rootHandle, schemasHandle, recordsHandle}) {
        const DRW_UnsupportedObject* frame =
            DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
                data, data.importGeneration, handle);
        if (frame == nullptr
            || !DxIfaceStandardDwgCaptureTestAccess::standardSourceEligible(
                data, handle))
            return fail("AC1021 AcDsDecomposeData dictionary source frame is ineligible");
        std::cout << " dictionary handle=0x" << std::hex << handle << std::dec
                  << " owner=" << (handle == rootHandle
                        ? data.namedObjectDictionary.handle : rootHandle)
                  << " entries=" << (handle == rootHandle
                        ? root->m_entries.size()
                        : (handle == schemasHandle ? schemas->m_entries.size()
                                                   : records->m_entries.size()))
                  << " frameOffset=" << frame->m_objectOffset
                  << " frameSize=" << frame->m_objectSize << '\n';
    }
    std::cout << "AC1021 AcDsDecomposeData NOD handle=0x"
              << std::hex << data.namedObjectDictionary.handle << std::dec
              << " root=0x" << std::hex << rootHandle << std::dec
              << " schemas=0x" << std::hex << schemasHandle << std::dec
              << " records=0x" << std::hex << recordsHandle << std::dec
              << " schemaEntries=" << schemas->m_entries.size()
              << " recordsEntries=" << records->m_entries.size() << '\n';
    std::set<std::string> schemaNames;
    for (std::size_t index = 0; index < recordHandles.size(); ++index) {
        const std::uint32_t handle = recordHandles[index];
        const DRW_Dictionary::Entry& entry = schemas->m_entries[index];
        if (entry.m_name.empty() || !schemaNames.insert(entry.m_name).second)
            return fail("AC1021 AcDsDecomposeData schema keys are empty or duplicated");
        const DRW_XRecord* record = nullptr;
        std::size_t recordMatches = 0u;
        for (const DRW_XRecord& candidate : data.xRecords) {
            if (candidate.handle != handle) continue;
            record = &candidate;
            ++recordMatches;
        }
        const DRW_UnsupportedObject* frame =
            DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
                data, data.importGeneration, handle);
        if (recordMatches != 1u || record == nullptr
            || entry.m_handle != handle
            || record->parentHandle != schemasHandle
            || record->reactorHandles
                != std::vector<std::uint32_t>{schemasHandle}
            || !record->hasDwgCommonLinkTail()
            || record->xDictHandle != 0u || !record->appData.empty()
            || !record->extData.empty() || record->m_rawDataValid
            || !record->m_rawData.empty()
            || frame == nullptr
            || !DxIfaceStandardDwgCaptureTestAccess::standardSourceEligible(
                data, handle))
            return fail("AC1021 AcDsDecomposeData schema XRECORD role/profile changed");
        std::vector<std::pair<int, std::uint32_t>> orderedHandleValues;
        for (const DRW_Variant& value : record->m_dataEntries) {
            if (value.code() != 341)
                continue;
            if (value.type() != DRW_Variant::INTEGER64
                || value.i64_val() <= 0
                || value.i64_val() > std::numeric_limits<std::uint32_t>::max())
                return fail("AC1021 AcDsDecomposeData handle field is malformed");
            orderedHandleValues.emplace_back(
                value.code(), static_cast<std::uint32_t>(value.i64_val()));
        }
        if (orderedHandleValues != record->m_handleValues
            || (index == 0u
                && record->m_handleValues
                    != std::vector<std::pair<int, std::uint32_t>>{
                        {341, recordHandles[1]}, {341, recordHandles[2]},
                        {341, recordHandles[3]}, {341, recordHandles[4]}})
            || (index != 0u && !record->m_handleValues.empty()))
            return fail("AC1021 AcDsDecomposeData handle-field order/targets changed");
        std::cout << " record index=" << index << " key=" << entry.m_name
                  << " handle=0x" << std::hex << handle << std::dec
                  << " owner=0x" << std::hex << record->parentHandle << std::dec
                  << " values=" << record->m_values.size()
                  << " dataEntries=" << record->m_dataEntries.size()
                  << " handleValues=" << record->m_handleValues.size()
                  << " reactors=" << record->reactorHandles.size()
                  << " xdict=" << record->xDictHandle
                  << " EED=" << record->extData.size()
                  << " appData=" << record->appData.size()
                  << " rawDataValid=" << record->m_rawDataValid
                  << " rawDataBytes=" << record->m_rawData.size()
                  << " frameOffset=" << frame->m_objectOffset
                  << " frameSize=" << frame->m_objectSize << '\n';
        for (std::size_t item = 0; item < record->m_dataEntries.size(); ++item) {
            const DRW_Variant& value = record->m_dataEntries[item];
            std::cout << "  data[" << item << "] code=" << value.code()
                      << " type=" << value.type();
            if (value.type() == DRW_Variant::STRING)
                std::cout << " string=" << value.c_str();
            else if (value.type() == DRW_Variant::INTEGER)
                std::cout << " integer=" << value.i_val();
            else if (value.type() == DRW_Variant::INTEGER64)
                std::cout << " integer64=" << value.i64_val();
            else if (value.type() == DRW_Variant::DOUBLE)
                std::cout << " double=" << std::setprecision(17)
                          << value.d_val();
            std::cout << '\n';
        }
        for (const auto& reference : record->m_handleValues)
            std::cout << "  handleValue code=" << reference.first
                      << " target=" << reference.second << '\n';
    }
    return true;
}
}
