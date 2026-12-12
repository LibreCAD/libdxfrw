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
bool preparePhysicalMaterialProjection(
        const dx_data& source, dx_data& selected, dx_data* exportData,
        const DRW_Dictionary& sourceOwner,
        const std::map<std::uint32_t, const DRW_Dictionary*>& sourceDictionaries,
        std::set<std::uint32_t>& selectedXRecordHandles, DRW::Version outputVersion) {
    if (exportData == &selected) {
        selected.sourceFormat = source.sourceFormat;
        selected.sourceVersion = source.sourceVersion;
        selected.importGeneration = source.importGeneration;
        selected.dwgReadOutcome = source.dwgReadOutcome;
        if (outputVersion == DRW::AC1027) {
            DxIfaceStandardDwgCaptureTestAccess::copyAc1027MaterialSourceProof(
                source, selected);
        }
        selected.namedObjectDictionary = source.namedObjectDictionary;
        selected.namedObjectDictionary.m_entries.erase(
            std::remove_if(selected.namedObjectDictionary.m_entries.begin(),
                selected.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name != "ACAD_MATERIAL"
                        && entry.m_name != "ACAD_IMAGE_VARS";
                }), selected.namedObjectDictionary.m_entries.end());
        selected.hasNamedObjectDictionary = true;
        if (outputVersion == DRW::AC1027) {
            selected.dwgRasterVariables = source.dwgRasterVariables;
            selected.rasterVariablesRetainedRecords =
                source.rasterVariablesRetainedRecords;
            selected.rasterVariablesRetainedBytes =
                source.rasterVariablesRetainedBytes;
            selected.rasterVariablesCaptureFailed =
                source.rasterVariablesCaptureFailed;
        }
        std::set<std::uint32_t> selectedDictionaryHandles;
        selectedDictionaryHandles.insert(sourceOwner.handle);
        for (const DRW_Material& material : source.materials) {
            if (material.xDictHandle != 0u)
                selectedDictionaryHandles.insert(material.xDictHandle);
        }
        for (const std::uint32_t handle : selectedDictionaryHandles) {
            const auto dictionary = sourceDictionaries.find(handle);
            if (dictionary == sourceDictionaries.end())
                return fail("selected MATERIAL projection has a missing dependency dictionary");
            selected.dictionaries.push_back(*dictionary->second);
            if (outputVersion == DRW::AC1027
                && !DxIfaceStandardDwgCaptureTestAccess::copyStandardObjectFrame(
                    source, selected, handle))
                return fail("AC1027 selected MATERIAL graph lacks its dictionary source frame");
            if (handle == sourceOwner.handle)
                continue;
            for (const DRW_Dictionary::Entry& entry :
                 dictionary->second->m_entries)
                selectedXRecordHandles.insert(entry.m_handle);
        }
        for (const std::uint32_t handle : selectedXRecordHandles) {
            const auto record = std::find_if(source.xRecords.begin(),
                source.xRecords.end(), [handle](const DRW_XRecord& candidate) {
                    return candidate.handle == handle;
                });
            if (record == source.xRecords.end())
                return fail("selected MATERIAL projection has a non-XRECORD extension target");
            selected.xRecords.push_back(*record);
        }
        selected.materials = source.materials;
        for (const DRW_Class& value : source.dxfClasses)
            if (value.recName == "MATERIAL")
                selected.dxfClasses.push_back(value);
        selected.materialImport = source.materialImport;
        selected.materialRetainedRecords = source.materialRetainedRecords;
        selected.materialRetainedBytes = source.materialRetainedBytes;
        selected.materialCaptureFailed = source.materialCaptureFailed;
        selected.xRecordRetainedRecords = source.xRecordRetainedRecords;
        selected.xRecordRetainedItems = source.xRecordRetainedItems;
        selected.xRecordRetainedBytes = source.xRecordRetainedBytes;
        selected.xRecordCaptureFailed = source.xRecordCaptureFailed;
        selected.namedResourceImport = source.namedResourceImport;
        selected.namedResourceImport.scaleRange = {0u, 0u};
        selected.namedResourceImport.dictionaryVarRange = {0u, 0u};
        selected.namedResourceImport.mLineStyleRange = {0u, 0u};
        selected.namedResourceImport.mLeaderStyleRange = {0u, 0u};
        selected.namedResourceImport.rawRange = {0u, 0u};
        selected.namedResourceImport.typedRetainedRecords = 0u;
        selected.namedResourceImport.typedRetainedBytes = 0u;
        selected.namedResourceImport.typedCaptureFailed = false;
        selected.namedResourceImport.typedResourceLimitExceeded = false;
        selected.namedResourceImport.rawCallbacks = 0u;
        selected.namedResourceImport.rawGroupCount = 0u;
        selected.namedResourceImport.retainedBytes = 0u;
        selected.namedResourceImport.captureFailed = false;
        selected.namedResourceImport.resourceLimitExceeded = false;
        selected.namedResourceImport.successful = true;
        selected.namedResourceTypedRetainedRecords = 0u;
        selected.namedResourceTypedRetainedBytes = 0u;
        selected.namedResourceTypedCaptureFailed = false;
        selected.namedResourceTypedResourceLimitExceeded = false;
        selected.rawNamedResourceRetainedRecords = 0u;
        selected.rawNamedResourceRawGroups = 0u;
        selected.rawNamedResourceRetainedBytes = 0u;
        selected.rawNamedResourceCaptureFailed = false;
        if (!selected.hasSingleSuccessfulNamedResourceImport()
            || !selected.hasSingleSuccessfulMaterialImport())
            return fail("selected MATERIAL projection lost its source receipts");
    }

    return true;
}

template <typename Writer, typename Owners, typename IndexMaterials, typename IndexDictionaries>
bool verifyPhysicalMaterialReadback(
        const dx_data& source, const dx_data& selected, const dx_data* exportData,
        const DRW_Dictionary& sourceOwner, const Owners& sourceOwners,
        const std::map<std::uint32_t, const DRW_Dictionary*>& sourceDictionaries,
        const std::set<std::uint32_t>& selectedXRecordHandles,
        DRW::Version outputVersion, bool binary, const std::filesystem::path& outputPath,
        const Writer& writer, const IndexMaterials& indexMaterials,
        const IndexDictionaries& indexDictionaries) {
    using MaterialsByHandle = std::map<std::uint32_t, const DRW_Material*>;
    using DictionariesByHandle = std::map<std::uint32_t, const DRW_Dictionary*>;
    const auto mapHandle = [&writer](std::uint32_t sourceHandle,
                                     std::uint32_t& outputHandle) {
        outputHandle = 0u;
        if (sourceHandle == 0u)
            return true;
        if (sourceHandle == DRW::NoHandle
            || writer.ambiguousHandles.count(sourceHandle) != 0u)
            return false;
        const auto found = writer.remappedHandles.find(sourceHandle);
        if (found == writer.remappedHandles.end()
            || found->second == 0u || found->second == DRW::NoHandle)
            return false;
        outputHandle = found->second;
        return true;
    };
    const auto isHandleCode = [](int code) {
        return (code >= 320 && code <= 369)
            || (code >= 390 && code <= 399)
            || code == 480 || code == 481 || code == 1005;
    };
    const auto sameDictionaryGraphNode = [&](const DRW_Dictionary& expected,
                                             const DRW_Dictionary& actual) {
        std::uint32_t mappedParent = 0u;
        if (!mapHandle(static_cast<std::uint32_t>(expected.parentHandle),
                mappedParent)
            || actual.parentHandle != mappedParent
            || expected.cloning != actual.cloning
            || expected.hardOwner != actual.hardOwner
            || expected.reactorHandles.size()
                != actual.reactorHandles.size()
            || expected.m_entries.size() != actual.m_entries.size())
            return false;
        for (std::size_t index = 0u;
             index < expected.reactorHandles.size(); ++index) {
            std::uint32_t mappedReactor = 0u;
            if (!mapHandle(expected.reactorHandles[index], mappedReactor)
                || actual.reactorHandles[index] != mappedReactor)
                return false;
        }
        for (std::size_t index = 0u;
             index < expected.m_entries.size(); ++index) {
            const DRW_Dictionary::Entry& lhs = expected.m_entries[index];
            const DRW_Dictionary::Entry& rhs = actual.m_entries[index];
            std::uint32_t mappedTarget = 0u;
            if (lhs.m_name != rhs.m_name
                || (lhs.m_dxfHandleCode
                        != DRW_Dictionary::Entry::DxfHandleCode::Unspecified
                    && lhs.m_dxfHandleCode != rhs.m_dxfHandleCode)
                || !mapHandle(lhs.m_handle, mappedTarget)
                || rhs.m_handle != mappedTarget)
                return false;
        }
        return true;
    };
    const auto sameXRecordPayload = [&](const DRW_XRecord& expected,
                                        const DRW_XRecord& actual) {
        if (expected.m_cloning != actual.m_cloning
            || expected.m_dataEntries.size() != actual.m_dataEntries.size())
            return false;
        for (std::size_t index = 0u;
             index < expected.m_dataEntries.size(); ++index) {
            const DRW_Variant& lhs = expected.m_dataEntries[index];
            const DRW_Variant& rhs = actual.m_dataEntries[index];
            if (lhs.code() != rhs.code())
                return false;
            if (isHandleCode(lhs.code())
                && lhs.type() == DRW_Variant::STRING
                && rhs.type() == DRW_Variant::INTEGER64) {
                if (lhs.content.s == nullptr)
                    return false;
                std::uint64_t sourceTarget = 0u;
                const std::string& text = *lhs.content.s;
                const auto parsed = std::from_chars(text.data(),
                    text.data() + text.size(), sourceTarget, 16);
                std::uint32_t mappedTarget = 0u;
                if (parsed.ec != std::errc()
                    || parsed.ptr != text.data() + text.size()
                    || sourceTarget > std::numeric_limits<std::uint32_t>::max()
                    || !mapHandle(static_cast<std::uint32_t>(sourceTarget),
                        mappedTarget)
                    || rhs.i64_val() != static_cast<std::int64_t>(mappedTarget))
                    return false;
                continue;
            }
            if (lhs.type() != rhs.type())
                return false;
            if (lhs.type() == DRW_Variant::INTEGER
                && lhs.i_val() != rhs.i_val())
                return false;
            if (lhs.type() == DRW_Variant::INTEGER64
                && lhs.i64_val() != rhs.i64_val())
                return false;
            if (lhs.type() == DRW_Variant::STRING
                && (!lhs.content.s || !rhs.content.s
                    || *lhs.content.s != *rhs.content.s))
                return false;
            if (lhs.type() == DRW_Variant::BINARY
                && (!lhs.binary() || !rhs.binary()
                    || *lhs.binary() != *rhs.binary()))
                return false;
            if (lhs.type() == DRW_Variant::DOUBLE
                && lhs.d_val() != rhs.d_val())
                return false;
        }
        return true;
    };
    std::uint32_t outputNodHandle = 0u;
    std::uint32_t outputOwnerHandle = 0u;
    if (!mapHandle(source.namedObjectDictionary.handle, outputNodHandle)
        || !mapHandle(sourceOwner.handle, outputOwnerHandle))
        return fail("physical MATERIAL NOD/owner identities lack staged bindings");

    dx_iface outputReader;
    dx_data output;
    MaterialsByHandle outputByHandle;
    DictionariesByHandle outputDictionaries;
    if (!outputReader.fileImport(outputPath.string(), &output, false)
        || output.sourceFormat != dx_source_format::DXF
        || output.sourceVersion != outputVersion
        || output.materials.size() != sourceOwners.size()
        || !indexMaterials(output, outputByHandle)
        || !indexDictionaries(output, outputDictionaries)
        || !output.hasNamedObjectDictionary
        || output.namedObjectDictionary.handle != outputNodHandle)
        return fail("physical MATERIAL output did not reopen with the expected identities");
    const auto outputOwnerFound = outputDictionaries.find(
        outputOwnerHandle);
    if (outputOwnerFound == outputDictionaries.end()
        || outputOwnerFound->second
            == &output.namedObjectDictionary
        || outputOwnerFound->second->parentHandle != outputNodHandle
        || !sameDictionaryGraphNode(sourceOwner,
            *outputOwnerFound->second)
        || outputOwnerFound->second->m_entries.size()
            != sourceOwner.m_entries.size())
        return fail("physical ACAD_MATERIAL owner dictionary is incomplete on readback");
    const DRW_Dictionary& outputOwner = *outputOwnerFound->second;
    const auto outputRootEntry = std::find_if(
        output.namedObjectDictionary.m_entries.begin(),
        output.namedObjectDictionary.m_entries.end(),
        [outputOwnerHandle](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_MATERIAL"
                && entry.m_handle == outputOwnerHandle;
        });
    if (outputRootEntry == output.namedObjectDictionary.m_entries.end()
        || std::count_if(output.namedObjectDictionary.m_entries.begin(),
            output.namedObjectDictionary.m_entries.end(),
            [outputOwnerHandle](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MATERIAL"
                    && entry.m_handle == outputOwnerHandle;
            }) != 1)
        return fail("physical MATERIAL NOD key does not uniquely bind its owner");

    std::set<std::uint32_t> outputIdentities;
    for (const auto& item : sourceOwners) {
        const std::uint32_t sourceHandle = item.first;
        const auto& expected = item.second;
        std::uint32_t mappedHandle = 0u;
        if (!mapHandle(sourceHandle, mappedHandle)
            || !outputIdentities.insert(mappedHandle).second)
            return fail("physical MATERIAL source identity mapping is ambiguous");
        const auto actualFound = outputByHandle.find(mappedHandle);
        if (actualFound == outputByHandle.end())
            return fail("physical MATERIAL source identity is absent from readback");
        const DRW_Material& actual = *actualFound->second;
        std::uint32_t mappedParent = 0u, mappedXdict = 0u;
        if (!mapHandle(static_cast<std::uint32_t>(
                           expected.material->parentHandle), mappedParent)
            || !mapHandle(expected.material->xDictHandle, mappedXdict)
            || actual.handle != mappedHandle
            || actual.tType != expected.material->tType
            || actual.name != expected.material->name
            || actual.flags != expected.material->flags
            || actual.parentHandle != mappedParent
            || actual.parentHandle != outputOwnerHandle
            || actual.xDictHandle != mappedXdict
            || !dxfMaterial::sameBodyState(*expected.material, actual)
            || actual.reactorHandles.size()
                != expected.material->reactorHandles.size())
            return fail("physical MATERIAL typed fields or common links changed on readback");
        for (std::size_t index = 0u;
             index < expected.material->reactorHandles.size(); ++index) {
            std::uint32_t mappedReactor = 0u;
            if (!mapHandle(expected.material->reactorHandles[index],
                           mappedReactor)
                || actual.reactorHandles[index] != mappedReactor)
                return fail("physical MATERIAL reactor role changed on readback");
        }
        const auto sourceKey = std::find_if(
            sourceOwner.m_entries.begin(), sourceOwner.m_entries.end(),
            [&expected](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == expected.key;
            });
        const auto outputKey = std::find_if(
            outputOwner.m_entries.begin(), outputOwner.m_entries.end(),
            [&expected](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == expected.key;
            });
        if (sourceKey == sourceOwner.m_entries.end()
            || sourceKey->m_handle != sourceHandle
            || outputKey == outputOwner.m_entries.end()
            || std::count_if(outputOwner.m_entries.begin(),
                outputOwner.m_entries.end(), [&expected](
                    const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == expected.key;
                }) != 1
            || outputKey->m_handle != mappedHandle)
            return fail("physical MATERIAL dictionary key does not bind its staged identity");

        if (expected.material->xDictHandle != 0u) {
            const auto sourceExtension = sourceDictionaries.find(
                expected.material->xDictHandle);
            const auto outputExtension = outputDictionaries.find(
                mappedXdict);
            if (sourceExtension == sourceDictionaries.end()
                || outputExtension == outputDictionaries.end()
                || !sameDictionaryGraphNode(*sourceExtension->second,
                    *outputExtension->second)
                || outputExtension->second->parentHandle != mappedHandle
                || sourceExtension->second->m_entries.size()
                    != outputExtension->second->m_entries.size())
                return fail("physical MATERIAL extension-dictionary owner changed on readback");
            for (const DRW_Dictionary::Entry& extensionEntry :
                 sourceExtension->second->m_entries) {
                std::uint32_t mappedTarget = 0u;
                if (!mapHandle(extensionEntry.m_handle, mappedTarget))
                    return fail("physical MATERIAL extension target is unmapped");
                const auto outputEntry = std::find_if(
                    outputExtension->second->m_entries.begin(),
                    outputExtension->second->m_entries.end(),
                    [&extensionEntry](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == extensionEntry.m_name;
                    });
                if (outputEntry == outputExtension->second->m_entries.end()
                    || outputEntry->m_handle != mappedTarget)
                    return fail("physical MATERIAL extension dictionary entry changed on readback");
            }
        }
    }
    if (exportData == &selected) {
        // This selector covers source profiles with different extension
        // dictionary closure sizes; compare against the selected graph.
        if (output.xRecords.size() != selectedXRecordHandles.size()) {
            std::string handles;
            for (const std::uint32_t handle : selectedXRecordHandles)
                handles += " " + std::to_string(handle);
            return fail("AC1021 MATERIAL extension-XRECORD census changed on readback: selected="
                + std::to_string(selectedXRecordHandles.size()) + " output="
                + std::to_string(output.xRecords.size()) + " handles=" + handles);
        }
        std::set<std::uint32_t> emittedXRecordHandles;
        for (const std::uint32_t sourceHandle : selectedXRecordHandles) {
            const auto sourceRecord = std::find_if(source.xRecords.begin(),
                source.xRecords.end(), [sourceHandle](
                    const DRW_XRecord& value) {
                    return value.handle == sourceHandle;
                });
            std::uint32_t mappedHandle = 0u;
            if (sourceRecord == source.xRecords.end()
                || !mapHandle(sourceHandle, mappedHandle)
                || !emittedXRecordHandles.insert(mappedHandle).second)
                return fail("AC1021 MATERIAL extension-XRECORD source identity is missing or ambiguous");
            const auto outputRecord = std::find_if(output.xRecords.begin(),
                output.xRecords.end(), [mappedHandle](
                    const DRW_XRecord& value) {
                    return value.handle == mappedHandle;
                });
            std::uint32_t mappedOwner = 0u;
            if (outputRecord == output.xRecords.end()
                || !mapHandle(static_cast<std::uint32_t>(
                        sourceRecord->parentHandle), mappedOwner)
                || outputRecord->parentHandle != mappedOwner
                || !sameXRecordPayload(*sourceRecord, *outputRecord))
                return fail("AC1021 MATERIAL extension-XRECORD owner or payload changed on readback");
        }
    }
    const auto materialClass = std::find_if(
        output.dxfClasses.begin(), output.dxfClasses.end(),
        [](const DRW_Class& value) {
            return value.recName == "MATERIAL"
                && value.className == "AcDbMaterial";
        });
    const std::size_t materialClassCount = static_cast<std::size_t>(
        std::count_if(output.dxfClasses.begin(),
            output.dxfClasses.end(), [](const DRW_Class& value) {
                return value.recName == "MATERIAL"
                    && value.className == "AcDbMaterial";
            }));
    if (outputIdentities.size() != 3u
        || outputIdentities.size() != outputByHandle.size()
        || materialClassCount != 1u
        || materialClass == output.dxfClasses.end()
        || materialClass->instanceCount != 3) {
        std::string classDetails;
        for (const DRW_Class& value : output.dxfClasses)
            if (value.recName == "MATERIAL")
                classDetails += " [" + value.recName + "/"
                    + value.className + "/"
                    + std::to_string(value.instanceCount) + "]";
        return fail("physical MATERIAL identity or class-instance census changed: identities="
            + std::to_string(outputIdentities.size()) + "/"
            + std::to_string(outputByHandle.size()) + " classCount="
            + std::to_string(materialClassCount) + classDetails);
    }

    std::cerr << "Physical MATERIAL "
              << (binary ? "binary" : "ASCII")
              << " readback passed: 3 identities, ACAD_MATERIAL keys, "
                 "typed body/common links, extension-dictionary roles, "
                 "atomic refusal and same-adapter retry.\n";
    return true;
}

bool physicalMaterialOutputReadback(
        const std::filesystem::path& sourcePath,
        DRW::Version outputVersion = DRW::AC1024) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != outputVersion
        || !source.hasSingleSuccessfulNamedResourceImport()
        || !source.hasNamedObjectDictionary
        || source.materials.size() != 3u)
        return fail("physical MATERIAL source is not the selected three-record profile");

    using MaterialsByHandle = std::map<std::uint32_t, const DRW_Material*>;
    using DictionariesByHandle =
        std::map<std::uint32_t, const DRW_Dictionary*>;
    const auto indexMaterials = [](const dx_data& data,
                                  MaterialsByHandle& indexed) {
        for (const DRW_Material& value : data.materials)
            if (value.handle == 0u || value.handle == DRW::NoHandle
                || !indexed.emplace(value.handle, &value).second)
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
    MaterialsByHandle sourceByHandle;
    DictionariesByHandle sourceDictionaries;
    if (!indexMaterials(source, sourceByHandle)
        || !indexDictionaries(source, sourceDictionaries))
        return fail("physical MATERIAL or dictionary identities are ambiguous");

    const auto materialRoot = std::find_if(
        source.namedObjectDictionary.m_entries.begin(),
        source.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_MATERIAL";
        });
    if (materialRoot == source.namedObjectDictionary.m_entries.end()
        || std::count_if(source.namedObjectDictionary.m_entries.begin(),
            source.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MATERIAL";
            }) != 1)
        return fail("physical MATERIAL NOD owner route is missing or ambiguous");
    const auto sourceOwnerFound = sourceDictionaries.find(
        materialRoot->m_handle);
    if (sourceOwnerFound == sourceDictionaries.end()
        || sourceOwnerFound->second == &source.namedObjectDictionary
        || sourceOwnerFound->second->parentHandle
            != source.namedObjectDictionary.handle
        || !sourceOwnerFound->second->hasCompleteDwgEntries()
        || sourceOwnerFound->second->m_entries.size()
            != source.materials.size())
        return fail("physical ACAD_MATERIAL owner dictionary is incomplete");
    const DRW_Dictionary& sourceOwner = *sourceOwnerFound->second;

    struct MaterialOwner {
        const DRW_Material* material{nullptr};
        std::string key;
    };
    std::map<std::uint32_t, MaterialOwner> sourceOwners;
    std::set<std::string> sourceKeys;
    for (const DRW_Material& material : source.materials) {
        if (!material.hasCompleteDwgSemanticFields()
            || !material.hasDwgRawData()
            || material.dwgRawDataVersion() != outputVersion
            || (outputVersion == DRW::AC1027
                && !material.canReplayAc1027DefaultDwgBody())
            || material.parentHandle != sourceOwner.handle
            || material.reactorCount() != 1
            || material.reactorHandles.size() != 1u
            || material.reactorHandles.front() != sourceOwner.handle)
            return fail("physical MATERIAL has an incomplete typed/common owner profile: handle="
                + std::to_string(material.handle));
        const auto key = std::find_if(sourceOwner.m_entries.begin(),
            sourceOwner.m_entries.end(), [&material](
                const DRW_Dictionary::Entry& entry) {
                return entry.m_handle == material.handle;
            });
        if (key == sourceOwner.m_entries.end() || key->m_name.empty()
            || !sourceKeys.insert(key->m_name).second
            || !sourceOwners.emplace(material.handle,
                MaterialOwner{&material, key->m_name}).second)
            return fail("physical MATERIAL identity has no unique ACAD_MATERIAL key");
        for (const auto& dictionary : sourceDictionaries) {
            const auto aliases = static_cast<std::size_t>(std::count_if(
                dictionary.second->m_entries.begin(),
                dictionary.second->m_entries.end(), [&material](
                    const DRW_Dictionary::Entry& entry) {
                    return entry.m_handle == material.handle;
                }));
            if ((dictionary.first == sourceOwner.handle && aliases != 1u)
                || (dictionary.first != sourceOwner.handle && aliases != 0u))
                return fail("physical MATERIAL is aliased or not uniquely owned");
        }
    }
    if (sourceOwners.size() != 3u || sourceKeys.size() != 3u)
        return fail("physical MATERIAL owner/key census differs from three records");

    dx_data selected;
    std::set<std::uint32_t> selectedXRecordHandles;
    dx_data* const exportData =
        outputVersion == DRW::AC1021 || outputVersion == DRW::AC1027
            ? &selected : &source;
    if (!preparePhysicalMaterialProjection(source, selected, exportData, sourceOwner,
            sourceDictionaries, selectedXRecordHandles, outputVersion))
        return false;

    const auto outputEncoding = [&](bool binary) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-physical-materials-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel =
            "physical MATERIAL destination sentinel\n";
        const auto seedDestination = [&]() {
            std::ofstream existing(outputPath,
                std::ios::binary | std::ios::trunc);
            return existing && static_cast<bool>(existing << sentinel);
        };
        const auto destinationEquals = [&outputPath](
                const std::string& expected) {
            std::ifstream input(outputPath, std::ios::binary);
            return input && std::string{
                std::istreambuf_iterator<char>(input), {}} == expected;
        };
        if (!seedDestination())
            return fail("could not seed physical MATERIAL destination sentinel");

        class LateMaterialMutation final : public dx_iface {
        public:
            bool mutateAfterObjects{false};
            std::uint32_t targetHandle{0u};
            std::map<std::uint32_t, std::uint32_t> remappedHandles;
            std::set<std::uint32_t> ambiguousHandles;

            void writeObjects() override {
                dx_iface::writeObjects();
                if (dxfW != nullptr && cData != nullptr) {
                    const DRW_WritingContext* context =
                        dxfW->getWritingContext();
                    if (context != nullptr)
                        ambiguousHandles = context->ambiguousSourceHandles;
                    const auto capture = [this](std::uint32_t handle) {
                        if (handle == 0u || handle == DRW::NoHandle)
                            return;
                        std::uint32_t mapped = dxfW->remapHandle(handle);
                        const DRW_WritingContext* context =
                            dxfW->getWritingContext();
                        if (context != nullptr) {
                            for (const auto* aliases : {
                                    &context->sourceHandleToWrittenTableMap,
                                    &context->sourceHandleToWrittenObjectMap,
                                    &context->sourceHandleToMintedMap}) {
                                const auto found = aliases->find(handle);
                                if (found == aliases->end())
                                    continue;
                                if (mapped != handle && mapped != found->second)
                                    ambiguousHandles.insert(handle);
                                mapped = found->second;
                            }
                        }
                        const std::uint32_t emittedTable =
                            dxfW->dxfWriteEmittedSourceTableHandle(handle);
                        if (emittedTable != 0u && emittedTable != DRW::NoHandle)
                            mapped = emittedTable;
                        if (mapped != 0u && mapped != DRW::NoHandle)
                            remappedHandles[handle] = mapped;
                    };
                    capture(cData->namedObjectDictionary.handle);
                    for (const DRW_Dictionary& dictionary :
                         cData->dictionaries) {
                        capture(dictionary.handle);
                        capture(static_cast<std::uint32_t>(
                            dictionary.parentHandle));
                        for (const DRW_Dictionary::Entry& entry :
                             dictionary.m_entries)
                            capture(entry.m_handle);
                    }
                    for (const DRW_Material& material : cData->materials) {
                        capture(material.handle);
                        capture(static_cast<std::uint32_t>(
                            material.parentHandle));
                        capture(material.xDictHandle);
                        for (const std::uint32_t reactor :
                             material.reactorHandles)
                            capture(reactor);
                    }
                }
                if (!mutateAfterObjects || cData == nullptr)
                    return;
                for (DRW_Material& material : cData->materials) {
                    if (material.handle != targetHandle)
                        continue;
                    material.m_diffuseColorFactor += 0.125;
                    return;
                }
            }
        } writer;
        const DRW_Material& first = *sourceOwners.begin()->second.material;
        const double originalFactor = first.m_diffuseColorFactor;
        writer.targetHandle = first.handle;
        writer.mutateAfterObjects = true;
        const auto exportPartial = [&]() {
            if (exportData != &source)
                return writer.fileExport(
                    outputPath.string(), outputVersion, binary, exportData,
                    true, false, dx_dxfSourceTextPolicy::Compatible,
                    DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy::Compatible,
                    dx_dwgReadCompletenessPolicy::Legacy);
            return writer.fileExport(
                outputPath.string(), outputVersion, binary, exportData,
                false, true, dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        if (exportPartial() || !destinationEquals(sentinel))
            return fail("late physical MATERIAL mutation did not refuse atomically");
        auto mutableFirst = std::find_if(exportData->materials.begin(),
            exportData->materials.end(), [&first](const DRW_Material& value) {
                return value.handle == first.handle;
            });
        if (mutableFirst == exportData->materials.end())
            return fail("physical MATERIAL mutation target disappeared");
        mutableFirst->m_diffuseColorFactor = originalFactor;
        writer.mutateAfterObjects = false;

        auto mutableOwner = std::find_if(exportData->dictionaries.begin(),
            exportData->dictionaries.end(), [&sourceOwner](
                const DRW_Dictionary& value) {
                return value.handle == sourceOwner.handle;
            });
        if (mutableOwner == exportData->dictionaries.end())
            return fail("physical ACAD_MATERIAL owner dictionary disappeared");
        const auto rejectChangedOwner = [&](const char* label) {
            if (!seedDestination())
                return fail("could not reseed physical MATERIAL destination sentinel");
            if (exportData != &source) {
                if (writer.fileExport(
                        outputPath.string(), outputVersion, binary, exportData,
                        true, false, dx_dxfSourceTextPolicy::Compatible,
                        DRW::DxfTextWritePolicy::Compatible,
                        dx_dxfProxyGraphicsPolicy::Compatible,
                        dx_dwgReadCompletenessPolicy::Legacy)
                    || !destinationEquals(sentinel))
                    return fail(std::string("physical MATERIAL ") + label
                        + " was accepted or replaced the destination");
                return true;
            }
            if (writer.fileExport(
                    outputPath.string(), outputVersion, binary, exportData,
                    false, true, dx_dxfSourceTextPolicy::RequireValidSource,
                    DRW::DxfTextWritePolicy::RequireLossless,
                    dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                    dx_dwgReadCompletenessPolicy::AllowPartial)
                || !destinationEquals(sentinel))
                return fail(std::string("physical MATERIAL ") + label
                    + " was accepted or replaced the destination");
            return true;
        };
        auto firstKey = std::find_if(mutableOwner->m_entries.begin(),
            mutableOwner->m_entries.end(), [&first](
                const DRW_Dictionary::Entry& entry) {
                return entry.m_handle == first.handle;
            });
        const auto secondKey = std::find_if(mutableOwner->m_entries.begin(),
            mutableOwner->m_entries.end(), [&first](
                const DRW_Dictionary::Entry& entry) {
                return entry.m_handle != first.handle;
            });
        if (firstKey == mutableOwner->m_entries.end()
            || secondKey == mutableOwner->m_entries.end())
            return fail("physical MATERIAL alias control lacks two owner entries");
        const std::size_t firstKeyIndex = static_cast<std::size_t>(
            firstKey - mutableOwner->m_entries.begin());
        const DRW_Dictionary::Entry originalKey = *firstKey;
        firstKey->m_handle = secondKey->m_handle;
        if (!rejectChangedOwner("owner-key alias"))
            return false;
        firstKey->m_handle = originalKey.m_handle;
        mutableOwner->m_entries.erase(mutableOwner->m_entries.begin()
            + static_cast<std::ptrdiff_t>(firstKeyIndex));
        if (!rejectChangedOwner("missing owner key"))
            return false;
        mutableOwner->m_entries.insert(mutableOwner->m_entries.begin()
            + static_cast<std::ptrdiff_t>(firstKeyIndex), originalKey);

        if (!exportPartial())
            return fail("corrected physical MATERIAL graph could not retry on the same adapter");

        return verifyPhysicalMaterialReadback(source, selected, exportData, sourceOwner,
            sourceOwners, sourceDictionaries, selectedXRecordHandles, outputVersion,
            binary, outputPath, writer, indexMaterials, indexDictionaries);
    };
    return outputEncoding(false) && outputEncoding(true);
}

bool mLeaderStyleOutputOmitsTableRecordFields(
        const std::filesystem::path& path, bool binary,
        std::size_t expectedStyles) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    if (binary)
        stream.seekg(22);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    bool inMLeaderStyle = false;
    std::size_t styleCount = 0u;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            inMLeaderStyle = reader->getString() == "MLEADERSTYLE";
            if (inMLeaderStyle)
                ++styleCount;
        } else if (inMLeaderStyle && (code == 2 || code == 70)) {
            return false;
        }
    }
    return !stream.bad() && styleCount == expectedStyles;
}

bool physicalAc1021MLeaderStyleEedSourceProfile(
        const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data source;
    if (!reader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1021
        || !source.hasSingleSuccessfulNamedResourceImport()
        || !source.hasNamedObjectDictionary
        || source.mLeaderStyles.size() != 1u)
        return fail("AC1021 MLEADERSTYLE EED source is not the one-record typed profile");

    const DRW_MLeaderStyle& style = source.mLeaderStyles.front();
    const auto root = std::find_if(
        source.namedObjectDictionary.m_entries.begin(),
        source.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_MLEADERSTYLE";
        });
    if (root == source.namedObjectDictionary.m_entries.end()
        || std::count_if(source.namedObjectDictionary.m_entries.begin(),
                         source.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MLEADERSTYLE";
            }) != 1u)
        return fail("AC1021 MLEADERSTYLE has no unique NOD root entry");
    const auto owner = std::find_if(source.dictionaries.begin(),
        source.dictionaries.end(), [&root](const DRW_Dictionary& dictionary) {
            return dictionary.handle == root->m_handle;
        });
    if (owner == source.dictionaries.end()
        || owner->parentHandle != source.namedObjectDictionary.handle
        || !owner->hasCompleteDwgEntries()
        || owner->m_entries.size() != 1u
        || owner->m_entries.front().m_handle != style.handle
        || style.parentHandle != owner->handle)
        return fail("AC1021 MLEADERSTYLE NOD/dictionary/owner graph is not closed");

    const DRW_UnsupportedObject* frame =
        DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
            source, source.importGeneration, style.handle);
    if (style.handle != 0x12Eu || style.tType != DRW::MLEADERSTYLE
        || frame == nullptr || frame->m_handle != style.handle
        || frame->m_version != DRW::AC1021 || frame->m_objectType != 508
        || frame->m_recordName != "MLEADERSTYLE"
        || frame->m_className != "AcDbMLeaderStyle"
        || !frame->m_isCustomClass || frame->m_isEntity)
        return fail("AC1021 MLEADERSTYLE callback does not match its source frame identity");

    if (!style.appData.empty() || style.extData.size() != 2u
        || style.extData[0] == nullptr || style.extData[1] == nullptr
        || style.extData[0]->code() != 1001
        || style.extData[0]->type() != DRW_Variant::STRING
        || style.extData[0]->c_str() == nullptr
        || std::string(style.extData[0]->c_str()) != "ACAD_MLEADERVER"
        || style.extData[1]->code() != 1070
        || style.extData[1]->type() != DRW_Variant::INTEGER
        || style.extData[1]->i_val() != 2)
        return fail("AC1021 MLEADERSTYLE XDATA source profile changed");

    const std::size_t appIdMatches = static_cast<std::size_t>(std::count_if(
        source.appIds.begin(), source.appIds.end(),
        [](const DRW_AppId& appId) {
            return appId.name == "ACAD_MLEADERVER";
        }));
    if (appIdMatches != 1u)
        return fail("AC1021 MLEADERSTYLE XDATA APPID row is missing or ambiguous");

    dx_iface snapshotWriter;
    if (!DxIfaceStandardDwgCaptureTestAccess::
            captureDwgMLeaderStyleSources(snapshotWriter, source))
        return fail("AC1021 MLEADERSTYLE EED source snapshot could not be captured");
    DRW_Variant* versionValue = style.extData[1];
    const DRW_Variant originalVersion = *versionValue;
    *versionValue = DRW_Variant(1070, std::int32_t{3});
    const bool eedMutationDetected = !DxIfaceStandardDwgCaptureTestAccess::
        unchangedDwgMLeaderStyleSources(snapshotWriter);
    *versionValue = originalVersion;
    if (!eedMutationDetected
        || !DxIfaceStandardDwgCaptureTestAccess::
            unchangedDwgMLeaderStyleSources(snapshotWriter))
        return fail("AC1021 MLEADERSTYLE deep EED snapshot did not reject a mutation and permit restored retry");

    std::cout << "AC1021 MLEADERSTYLE EED source profile PASS;"
                 " deep snapshot mutation/refusal and restored retry PASS;"
                 " see selected-output selector for serialization proof"
              << " references: ltype=" << style.leaderLineTypeHandle.ref
              << " arrowBlock=" << style.arrowHeadBlockHandle.ref
              << " textStyle=" << style.textStyleHandle.ref
              << " block=" << style.blockHandle.ref
              << std::endl;
    return true;
}

bool physicalMLeaderStyleOutputReadback(
        const std::filesystem::path& sourcePath,
        DRW::Version targetVersion = DRW::AC1024) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || (source.sourceVersion != DRW::AC1024
            && source.sourceVersion != DRW::AC1021)
        || !source.hasSingleSuccessfulNamedResourceImport()
        || !source.hasNamedObjectDictionary
        || source.mLeaderStyles.size()
            != (source.sourceVersion == DRW::AC1024 ? 2u : 1u))
        return fail("physical MLEADERSTYLE source is not an admitted AC1021/AC1024 profile");

    using StylesByHandle = std::map<std::uint32_t, const DRW_MLeaderStyle*>;
    using DictionariesByHandle =
        std::map<std::uint32_t, const DRW_Dictionary*>;
    const auto indexStyles = [](const dx_data& data, StylesByHandle& indexed) {
        for (const DRW_MLeaderStyle& value : data.mLeaderStyles)
            if (value.handle == 0u || value.handle == DRW::NoHandle
                || !indexed.emplace(value.handle, &value).second)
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
    StylesByHandle sourceByHandle;
    DictionariesByHandle sourceDictionaries;
    if (!indexStyles(source, sourceByHandle)
        || !indexDictionaries(source, sourceDictionaries))
        return fail("physical MLEADERSTYLE or dictionary identities are ambiguous");

    const auto sourceRoot = std::find_if(
        source.namedObjectDictionary.m_entries.begin(),
        source.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_MLEADERSTYLE";
        });
    if (sourceRoot == source.namedObjectDictionary.m_entries.end()
        || std::count_if(source.namedObjectDictionary.m_entries.begin(),
            source.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MLEADERSTYLE";
            }) != 1)
        return fail("physical MLEADERSTYLE NOD owner route is missing or ambiguous");
    const auto sourceOwnerFound = sourceDictionaries.find(sourceRoot->m_handle);
    if (sourceOwnerFound == sourceDictionaries.end()
        || sourceOwnerFound->second == &source.namedObjectDictionary
        || sourceOwnerFound->second->parentHandle
            != source.namedObjectDictionary.handle
        || !sourceOwnerFound->second->hasCompleteDwgEntries()
        || sourceOwnerFound->second->m_entries.size()
            != source.mLeaderStyles.size())
        return fail("physical ACAD_MLEADERSTYLE owner dictionary is incomplete");
    const DRW_Dictionary& sourceOwner = *sourceOwnerFound->second;

    struct StyleOwner {
        const DRW_MLeaderStyle* style{nullptr};
        std::string key;
    };
    std::map<std::uint32_t, StyleOwner> sourceOwners;
    std::set<std::string> sourceKeys;
    const auto containsLType = [](const dx_data& data, std::uint32_t handle) {
        return std::any_of(data.lineTypes.begin(), data.lineTypes.end(),
            [handle](const DRW_LType& value) { return value.handle == handle; });
    };
    const auto containsBlockRecord = [](const dx_data& data,
                                        std::uint32_t handle) {
        return std::any_of(data.blockRecords.begin(), data.blockRecords.end(),
            [handle](const DRW_Block_Record& value) {
                return value.handle == handle;
            });
    };
    const auto containsTextStyle = [](const dx_data& data,
                                      std::uint32_t handle) {
        return std::any_of(data.textStyles.begin(), data.textStyles.end(),
            [handle](const DRW_Textstyle& value) {
                return value.handle == handle;
            });
    };
    for (const DRW_MLeaderStyle& style : source.mLeaderStyles) {
        if (style.tType != DRW::MLEADERSTYLE
            || style.parentHandle != sourceOwner.handle
            || !style.appData.empty()
            || (source.sourceVersion == DRW::AC1024
                && !style.extData.empty())
            || (source.sourceVersion == DRW::AC1021
                && (style.extData.size() != 2u
                    || style.extData[0] == nullptr
                    || style.extData[1] == nullptr
                    || style.extData[0]->code() != 1001
                    || style.extData[0]->type() != DRW_Variant::STRING
                    || style.extData[0]->c_str() == nullptr
                    || std::string(style.extData[0]->c_str())
                        != "ACAD_MLEADERVER"
                    || style.extData[1]->code() != 1070
                    || style.extData[1]->type() != DRW_Variant::INTEGER
                    || style.extData[1]->i_val() != 2))
            || style.hasDataStorageBinaryData()
            || style.hasDwgCommonLinkTail()
            || !style.pendingAppIdResolutions.empty()
            || !style.pendingLayerRefResolutions.empty())
            return fail("physical MLEADERSTYLE has an unexpected owner or type");
        const auto key = std::find_if(sourceOwner.m_entries.begin(),
            sourceOwner.m_entries.end(), [&style](
                const DRW_Dictionary::Entry& entry) {
                return entry.m_handle == style.handle;
            });
        if (key == sourceOwner.m_entries.end() || key->m_name.empty()
            || !sourceKeys.insert(key->m_name).second
            || !sourceOwners.emplace(style.handle,
                StyleOwner{&style, key->m_name}).second)
            return fail("physical MLEADERSTYLE identity has no unique owner key");
        for (const auto& dictionary : sourceDictionaries) {
            const std::size_t aliases = static_cast<std::size_t>(
                std::count_if(dictionary.second->m_entries.begin(),
                    dictionary.second->m_entries.end(), [&style](
                        const DRW_Dictionary::Entry& entry) {
                        return entry.m_handle == style.handle;
                    }));
            if ((dictionary.first == sourceOwner.handle && aliases != 1u)
                || (dictionary.first != sourceOwner.handle && aliases != 0u))
                return fail("physical MLEADERSTYLE is aliased or not uniquely owned");
        }
        if ((style.leaderLineTypeHandle.ref != 0u
                && !containsLType(source, style.leaderLineTypeHandle.ref))
            || (style.arrowHeadBlockHandle.ref != 0u
                && !containsBlockRecord(source,
                    style.arrowHeadBlockHandle.ref))
            || (style.textStyleHandle.ref != 0u
                && !containsTextStyle(source, style.textStyleHandle.ref))
            || (style.blockHandle.ref != 0u
                && !containsBlockRecord(source, style.blockHandle.ref)))
            return fail("physical MLEADERSTYLE reference does not resolve to its declared target role");
    }
    if (sourceOwners.size() != source.mLeaderStyles.size()
        || sourceKeys.size() != source.mLeaderStyles.size())
        return fail("physical MLEADERSTYLE owner/key census differs from imported records");

    if (source.sourceVersion == DRW::AC1021
        && sourceOwners.begin()->first == 0x7784Du) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path strictPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-pool-detail-strict-mleader-"
               + std::to_string(nonce) + ".dxf");
        struct StrictCleanup {
            std::filesystem::path path;
            ~StrictCleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } strictCleanup{strictPath};
        const std::string sentinel =
            "Pool_Detail strict-source refusal sentinel\n";
        {
            std::ofstream existing(strictPath,
                std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not seed strict Pool_Detail destination sentinel");
        }
        dx_iface strictWriter;
        if (strictWriter.fileExport(
                strictPath.string(), source.sourceVersion, false, &source,
                false, true, dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete))
            return fail("malformed Pool_Detail source unexpectedly passed strict output");
        std::ifstream strictOutput(strictPath, std::ios::binary);
        if (!strictOutput
            || std::string{std::istreambuf_iterator<char>(strictOutput), {}}
                != sentinel)
            return fail("strict Pool_Detail refusal replaced its destination");
    }

    dx_data selectedSource;
    dx_data* outputSource = &source;
    if (source.sourceVersion == DRW::AC1021) {
        if (!DxIfaceStandardDwgCaptureTestAccess::
                selectPhysicalAc1021MLeaderStyleGraph(source, selectedSource))
            return fail("physical AC1021 MLEADERSTYLE graph could not be selected with its required table dependencies");
        outputSource = &selectedSource;
    }

    const auto outputEncoding = [&](bool binary) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-physical-mleaderstyles-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel =
            "physical MLEADERSTYLE destination sentinel\n";
        const auto seedDestination = [&]() {
            std::ofstream existing(outputPath,
                std::ios::binary | std::ios::trunc);
            return existing && static_cast<bool>(existing << sentinel);
        };
        const auto destinationEquals = [&outputPath](
                const std::string& expected) {
            std::ifstream input(outputPath, std::ios::binary);
            return input && std::string{
                std::istreambuf_iterator<char>(input), {}} == expected;
        };
        if (!seedDestination())
            return fail("could not seed physical MLEADERSTYLE destination sentinel");

        // AC1024 layer-control source proof belongs to the importing adapter.
        // Exercise its real export path separately; a derived foreign writer
        // cannot carry that proof and cannot run the late-mutation hook.
        if (source.sourceVersion == DRW::AC1024) {
            const auto exportWith = [&](dx_iface& adapter) {
                return adapter.fileExport(
                    outputPath.string(), targetVersion, binary, outputSource,
                    false, true, dx_dxfSourceTextPolicy::RequireValidSource,
                    DRW::DxfTextWritePolicy::RequireLossless,
                    dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                    dx_dwgReadCompletenessPolicy::AllowPartial);
            };
            dx_iface foreign;
            if (exportWith(foreign) || !destinationEquals(sentinel)
                || DxIfaceExtensionGraphTestAccess::failureDetail(foreign).find(
                    "AC1024 LAYER_CONTROL XDictionary requires the current adapter-session source-frame proof")
                    == std::string::npos)
                return fail("foreign AC1024 MLEADERSTYLE adapter was not refused atomically at its source-proof gate");

            auto mutableOwner = std::find_if(source.dictionaries.begin(),
                source.dictionaries.end(), [&sourceOwner](
                    const DRW_Dictionary& value) {
                    return value.handle == sourceOwner.handle;
                });
            if (mutableOwner == source.dictionaries.end()
                || mutableOwner->m_entries.size() < 2u)
                return fail("physical AC1024 MLEADERSTYLE owner is incomplete");
            const std::uint32_t originalHandle = mutableOwner->m_entries[0].m_handle;
            mutableOwner->m_entries[0].m_handle = mutableOwner->m_entries[1].m_handle;
            const bool aliasRefused = !exportWith(sourceReader)
                && destinationEquals(sentinel);
            mutableOwner->m_entries[0].m_handle = originalHandle;
            if (!aliasRefused)
                return fail("AC1024 MLEADERSTYLE owner alias was not refused atomically");
            if (!exportWith(sourceReader))
                return fail("corrected AC1024 MLEADERSTYLE graph could not retry on its importing adapter");
            if (!mLeaderStyleOutputOmitsTableRecordFields(
                    outputPath, binary, sourceOwners.size()))
                return fail("AC1024 MLEADERSTYLE output emitted table-only groups");

            dx_iface outputReader;
            dx_data output;
            StylesByHandle outputByHandle;
            DictionariesByHandle outputDictionaries;
            if (!outputReader.fileImport(outputPath.string(), &output, false)
                || output.sourceFormat != dx_source_format::DXF
                || output.sourceVersion != targetVersion
                || !output.hasNamedObjectDictionary
                || !indexStyles(output, outputByHandle)
                || !indexDictionaries(output, outputDictionaries)
                || outputByHandle.size() != sourceOwners.size())
                return fail("AC1024 MLEADERSTYLE output failed fresh readback");
            const auto root = std::find_if(
                output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_MLEADERSTYLE";
                });
            if (root == output.namedObjectDictionary.m_entries.end()
                || std::count_if(output.namedObjectDictionary.m_entries.begin(),
                    output.namedObjectDictionary.m_entries.end(),
                    [](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == "ACAD_MLEADERSTYLE";
                    }) != 1)
                return fail("AC1024 MLEADERSTYLE root key is missing or ambiguous");
            const auto foundOwner = outputDictionaries.find(root->m_handle);
            if (foundOwner == outputDictionaries.end()
                || foundOwner->second == &output.namedObjectDictionary
                || foundOwner->second->parentHandle != output.namedObjectDictionary.handle
                || foundOwner->second->m_entries.size() != sourceOwners.size())
                return fail("AC1024 MLEADERSTYLE output owner graph is incomplete");
            std::set<std::uint32_t> identities;
            for (const auto& item : sourceOwners) {
                const StyleOwner& expected = item.second;
                const auto& entries = foundOwner->second->m_entries;
                const auto key = std::find_if(entries.begin(), entries.end(),
                    [&expected](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == expected.key;
                    });
                if (key == entries.end()
                    || std::count_if(entries.begin(), entries.end(),
                        [&expected](const DRW_Dictionary::Entry& entry) {
                            return entry.m_name == expected.key;
                        }) != 1
                    || !identities.insert(key->m_handle).second)
                    return fail("AC1024 MLEADERSTYLE output key is missing or ambiguous");
                const auto style = outputByHandle.find(key->m_handle);
                if (style == outputByHandle.end()
                    || style->second->parentHandle != foundOwner->second->handle)
                    return fail("AC1024 MLEADERSTYLE output key has the wrong owner");
                dwgBufferW expectedBody, expectedStrings, expectedHandles;
                dwgBufferW actualBody, actualStrings, actualHandles;
                if (!expected.style->encodeDwg(targetVersion, &expectedBody,
                        &expectedStrings, &expectedHandles)
                    || !style->second->encodeDwg(targetVersion, &actualBody,
                        &actualStrings, &actualHandles)
                    || expectedBody.data() != actualBody.data()
                    || expectedBody.bitPos() != actualBody.bitPos()
                    || expectedStrings.data() != actualStrings.data()
                    || expectedStrings.bitPos() != actualStrings.bitPos())
                    return fail("AC1024 MLEADERSTYLE typed payload changed on readback");
            }
            const auto classCount = std::count_if(output.dxfClasses.begin(),
                output.dxfClasses.end(), [&sourceOwners](const DRW_Class& row) {
                    return row.recName == "MLEADERSTYLE"
                        && row.className == "AcDbMLeaderStyle"
                        && row.instanceCount == static_cast<int>(sourceOwners.size());
                });
            if (classCount != 1)
                return fail("AC1024 MLEADERSTYLE CLASS count changed on readback");
            std::cout << "AC1024 MLEADERSTYLE " << (binary ? "binary" : "ASCII")
                      << " graph and typed readback passed; foreign adapter and"
                         " owner alias refused; same-session retry passed.\n";
            return true;
        }

        class LateMLeaderStyleMutation final : public dx_iface {
        public:
            bool mutateAfterObjects{false};
            std::uint32_t targetHandle{0u};
            std::map<std::uint32_t, std::uint32_t> remappedHandles;
            std::map<std::uint32_t, std::uint32_t> emittedSourceTableHandles;
            std::set<std::uint32_t> ambiguousHandles;

            void writeObjects() override {
                dx_iface::writeObjects();
                if (dxfW != nullptr && cData != nullptr) {
                    const DRW_WritingContext* context =
                        dxfW->getWritingContext();
                    if (context != nullptr)
                        ambiguousHandles = context->ambiguousSourceHandles;
                    const auto capture = [this](std::uint32_t handle) {
                        if (handle == 0u || handle == DRW::NoHandle)
                            return;
                        const std::uint32_t mapped = dxfW->remapHandle(handle);
                        if (mapped != 0u && mapped != DRW::NoHandle)
                            remappedHandles[handle] = mapped;
                    };
                    capture(cData->namedObjectDictionary.handle);
                    for (const DRW_Dictionary& dictionary : cData->dictionaries) {
                        capture(dictionary.handle);
                        capture(static_cast<std::uint32_t>(
                            dictionary.parentHandle));
                        for (const DRW_Dictionary::Entry& entry :
                             dictionary.m_entries)
                            capture(entry.m_handle);
                    }
                    for (const DRW_MLeaderStyle& style : cData->mLeaderStyles) {
                        capture(style.handle);
                        capture(static_cast<std::uint32_t>(style.parentHandle));
                        capture(style.xDictHandle);
                        for (const std::uint32_t reactor : style.reactorHandles)
                            capture(reactor);
                        capture(style.leaderLineTypeHandle.ref);
                        capture(style.arrowHeadBlockHandle.ref);
                        capture(style.textStyleHandle.ref);
                        capture(style.blockHandle.ref);
                    }
                    for (const DRW_AppId& appId : cData->appIds) {
                        if (appId.name == "ACAD_MLEADERVER") {
                            capture(appId.handle);
                            const std::uint32_t emitted =
                                dxfW->dxfWriteEmittedSourceTableHandle(
                                    appId.handle);
                            if (emitted != 0u && emitted != DRW::NoHandle)
                                emittedSourceTableHandles[appId.handle] = emitted;
                        }
                    }
                }
                if (!mutateAfterObjects || cData == nullptr)
                    return;
                for (DRW_MLeaderStyle& style : cData->mLeaderStyles) {
                    if (style.handle != targetHandle)
                        continue;
                    style.firstSegmentAngle += 0.125;
                    return;
                }
            }
        } writer;
        const DRW_MLeaderStyle& first = *sourceOwners.begin()->second.style;
        const double originalAngle = first.firstSegmentAngle;
        writer.targetHandle = first.handle;
        writer.mutateAfterObjects = true;
        const auto exportPartial = [&]() {
            return writer.fileExport(
                outputPath.string(), targetVersion, binary, outputSource,
                false, true, dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        if (outputSource->hasBoundedDwgLinetypeDependencySubset()) {
            if (outputSource->lineTypes.size() != 1u
                || outputSource->dwgReadOutcome.observations.integrity.retained
                    != 3u)
                return fail("selected LTYPE dependency proof lost its exact source baseline");
            const std::string originalDescription =
                outputSource->lineTypes.front().desc;
            outputSource->lineTypes.front().desc += " changed after import";
            if (exportPartial() || !destinationEquals(sentinel))
                return fail("edited selected LTYPE source was accepted or replaced the destination");
            outputSource->lineTypes.front().desc = originalDescription;

            DwgReadIntegrityObservation& excludedError =
                outputSource->dwgReadOutcome.observations.integrity.rows[0];
            const DwgIntegrityCheckKind originalKind = excludedError.kind;
            excludedError.kind = DwgIntegrityCheckKind::PageRange;
            if (exportPartial() || !destinationEquals(sentinel))
                return fail("unclassified source integrity error was accepted or replaced the destination");
            excludedError.kind = originalKind;
        }
        if (exportPartial() || !destinationEquals(sentinel))
            return fail("late physical MLEADERSTYLE mutation did not refuse atomically");
        auto mutableFirst = std::find_if(outputSource->mLeaderStyles.begin(),
            outputSource->mLeaderStyles.end(), [&first](const DRW_MLeaderStyle& value) {
                return value.handle == first.handle;
            });
        if (mutableFirst == outputSource->mLeaderStyles.end())
            return fail("physical MLEADERSTYLE mutation target disappeared");
        mutableFirst->firstSegmentAngle = originalAngle;
        writer.mutateAfterObjects = false;

        auto mutableOwner = std::find_if(outputSource->dictionaries.begin(),
            outputSource->dictionaries.end(), [&sourceOwner](
                const DRW_Dictionary& value) {
                return value.handle == sourceOwner.handle;
            });
        if (mutableOwner == outputSource->dictionaries.end())
            return fail("physical ACAD_MLEADERSTYLE owner dictionary disappeared");
        const auto rejectChangedOwner = [&](const char* label) {
            if (!seedDestination())
                return fail("could not reseed physical MLEADERSTYLE destination sentinel");
            if (writer.fileExport(
                    outputPath.string(), targetVersion, binary, outputSource,
                    false, true, dx_dxfSourceTextPolicy::RequireValidSource,
                    DRW::DxfTextWritePolicy::RequireLossless,
                    dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                    dx_dwgReadCompletenessPolicy::AllowPartial)
                || !destinationEquals(sentinel))
                return fail(std::string("physical MLEADERSTYLE ") + label
                    + " was accepted or replaced the destination");
            return true;
        };
        auto firstKey = std::find_if(mutableOwner->m_entries.begin(),
            mutableOwner->m_entries.end(), [&first](
                const DRW_Dictionary::Entry& entry) {
                return entry.m_handle == first.handle;
            });
        const auto secondKey = std::find_if(mutableOwner->m_entries.begin(),
            mutableOwner->m_entries.end(), [&first](
                const DRW_Dictionary::Entry& entry) {
                return entry.m_handle != first.handle;
            });
        if (firstKey == mutableOwner->m_entries.end())
            return fail("physical MLEADERSTYLE owner dictionary has no style key");
        const std::size_t firstKeyIndex = static_cast<std::size_t>(
            firstKey - mutableOwner->m_entries.begin());
        const DRW_Dictionary::Entry originalKey = *firstKey;
        if (secondKey != mutableOwner->m_entries.end()) {
            firstKey->m_handle = secondKey->m_handle;
            if (!rejectChangedOwner("owner-key alias"))
                return false;
            firstKey->m_handle = originalKey.m_handle;
        }
        mutableOwner->m_entries.erase(mutableOwner->m_entries.begin()
            + static_cast<std::ptrdiff_t>(firstKeyIndex));
        if (!rejectChangedOwner("missing owner key"))
            return false;
        mutableOwner->m_entries.insert(mutableOwner->m_entries.begin()
            + static_cast<std::ptrdiff_t>(firstKeyIndex), originalKey);

        if (!exportPartial())
            return fail("corrected physical MLEADERSTYLE graph could not retry on the same adapter");
        if (!mLeaderStyleOutputOmitsTableRecordFields(
                outputPath, binary, sourceOwners.size()))
            return fail("MLEADERSTYLE output emitted table-only name or flags groups");

        const auto mapHandle = [&writer](std::uint32_t sourceHandle,
                                         std::uint32_t& outputHandle) {
            outputHandle = 0u;
            if (sourceHandle == 0u)
                return true;
            if (sourceHandle == DRW::NoHandle
                || writer.ambiguousHandles.count(sourceHandle) != 0u)
                return false;
            const auto found = writer.remappedHandles.find(sourceHandle);
            if (found == writer.remappedHandles.end()
                || found->second == 0u || found->second == DRW::NoHandle)
                return false;
            outputHandle = found->second;
            return true;
        };
        std::uint32_t outputNodHandle = 0u;
        std::uint32_t outputOwnerHandle = 0u;
        if (!mapHandle(source.namedObjectDictionary.handle, outputNodHandle)
            || !mapHandle(sourceOwner.handle, outputOwnerHandle))
            return fail("physical MLEADERSTYLE NOD/owner identities lack staged bindings");

        dx_iface outputReader;
        dx_data output;
        StylesByHandle outputByHandle;
        DictionariesByHandle outputDictionaries;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != targetVersion
            || output.mLeaderStyles.size() != sourceOwners.size()
            || !indexStyles(output, outputByHandle)
            || !indexDictionaries(output, outputDictionaries)
            || !output.hasNamedObjectDictionary
            || output.namedObjectDictionary.handle != outputNodHandle)
            return fail("physical MLEADERSTYLE output did not reopen with expected identities");
        const auto outputOwnerFound = outputDictionaries.find(outputOwnerHandle);
        if (outputOwnerFound == outputDictionaries.end()
            || outputOwnerFound->second == &output.namedObjectDictionary
            || outputOwnerFound->second->parentHandle != outputNodHandle
            || outputOwnerFound->second->m_entries.size()
                != sourceOwner.m_entries.size())
            return fail("physical ACAD_MLEADERSTYLE owner dictionary is incomplete on readback");
        const DRW_Dictionary& outputOwner = *outputOwnerFound->second;
        const auto outputRoot = std::find_if(
            output.namedObjectDictionary.m_entries.begin(),
            output.namedObjectDictionary.m_entries.end(),
            [outputOwnerHandle](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MLEADERSTYLE"
                    && entry.m_handle == outputOwnerHandle;
            });
        if (outputRoot == output.namedObjectDictionary.m_entries.end()
            || std::count_if(output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [outputOwnerHandle](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_MLEADERSTYLE"
                        && entry.m_handle == outputOwnerHandle;
                }) != 1)
            return fail("physical MLEADERSTYLE NOD key does not uniquely bind its owner");

        const auto payloadParts = [targetVersion](const DRW_MLeaderStyle& expected,
                                     const DRW_MLeaderStyle& actual) {
            dwgBufferW expectedBody, expectedStrings, expectedHandles;
            dwgBufferW actualBody, actualStrings, actualHandles;
            if (!(expected.encodeDwg(targetVersion, &expectedBody,
                    &expectedStrings, &expectedHandles)
                && actual.encodeDwg(targetVersion, &actualBody,
                    &actualStrings, &actualHandles)))
                return std::array<bool, 3>{{false, false, false}};
            return std::array<bool, 3>{{
                expectedBody.data() == actualBody.data()
                    && expectedBody.bitPos() == actualBody.bitPos(),
                expectedStrings.data() == actualStrings.data()
                    && expectedStrings.bitPos() == actualStrings.bitPos(),
                expectedHandles.data() == actualHandles.data()
                    && expectedHandles.bitPos() == actualHandles.bitPos()}};
        };
        const auto samePayload = [&payloadParts](
                const DRW_MLeaderStyle& expected,
                const DRW_MLeaderStyle& actual) {
            const auto parts = payloadParts(expected, actual);
            // Handle stream roles are compared below against fresh readback
            // targets. Source and DXF-origin object common streams can use
            // different legal reference encodings despite identical roles.
            return parts[0] && parts[1];
        };
        const auto sameEedValue = [](const DRW_Variant& expected,
                                     const DRW_Variant& actual) {
            if (expected.code() != actual.code()
                || expected.type() != actual.type())
                return false;
            if (expected.type() == DRW_Variant::STRING)
                return expected.c_str() != nullptr
                    && actual.c_str() != nullptr
                    && std::string(expected.c_str())
                        == std::string(actual.c_str());
            if (expected.type() == DRW_Variant::INTEGER)
                return expected.i_val() == actual.i_val();
            return false;
        };
        const auto reactorAppDataMatches = [](
                const DRW_TableEntry& value,
                const std::vector<std::uint32_t>& expectedReactors) {
            if (expectedReactors.empty())
                return value.appData.empty();
            if (value.appData.size() != 1u)
                return false;
            const auto& group = value.appData.front();
            if (group.size() != expectedReactors.size() + 2u)
                return false;
            auto field = group.begin();
            if (field->code() != 102 || field->type() != DRW_Variant::STRING
                || !field->content.s || *field->content.s != "ACAD_REACTORS")
                return false;
            ++field;
            for (const std::uint32_t expected : expectedReactors) {
                if (field == group.end() || field->code() != 330
                    || field->type() != DRW_Variant::STRING
                    || !field->content.s)
                    return false;
                const std::string& text = *field->content.s;
                std::uint32_t handle = 0u;
                const auto parsed = std::from_chars(text.data(),
                    text.data() + text.size(), handle, 16);
                if (text.empty() || parsed.ec != std::errc{}
                    || parsed.ptr != text.data() + text.size()
                    || handle != expected)
                    return false;
                ++field;
            }
            return field != group.end() && field->code() == 102
                && field->type() == DRW_Variant::STRING
                && field->content.s && *field->content.s == "}";
        };
        const auto sourceLType = [&source](std::uint32_t handle)
                -> const DRW_LType* {
            const DRW_LType* result = nullptr;
            for (const DRW_LType& value : source.lineTypes)
                if (value.handle == handle) {
                    if (result != nullptr)
                        return nullptr;
                    result = &value;
                }
            return result;
        };
        const auto sourceBlockRecord = [&source](std::uint32_t handle)
                -> const DRW_Block_Record* {
            const DRW_Block_Record* result = nullptr;
            for (const DRW_Block_Record& value : source.blockRecords)
                if (value.handle == handle) {
                    if (result != nullptr)
                        return nullptr;
                    result = &value;
                }
            return result;
        };
        const auto sourceTextStyle = [&source](std::uint32_t handle)
                -> const DRW_Textstyle* {
            const DRW_Textstyle* result = nullptr;
            for (const DRW_Textstyle& value : source.textStyles)
                if (value.handle == handle) {
                    if (result != nullptr)
                        return nullptr;
                    result = &value;
                }
            return result;
        };
        const auto outputLTypeByName = [&output](const std::string& name)
                -> const DRW_LType* {
            const DRW_LType* result = nullptr;
            for (const DRW_LType& value : output.lineTypes)
                if (value.name == name) {
                    if (result != nullptr)
                        return nullptr;
                    result = &value;
                }
            return result;
        };
        const auto outputBlockRecordByName = [&output](
                const std::string& name) -> const DRW_Block_Record* {
            const DRW_Block_Record* result = nullptr;
            for (const DRW_Block_Record& value : output.blockRecords)
                if (value.name == name) {
                    if (result != nullptr)
                        return nullptr;
                    result = &value;
                }
            return result;
        };
        const auto outputTextStyleByName = [&output](const std::string& name)
                -> const DRW_Textstyle* {
            const DRW_Textstyle* result = nullptr;
            for (const DRW_Textstyle& value : output.textStyles)
                if (value.name == name) {
                    if (result != nullptr)
                        return nullptr;
                    result = &value;
                }
            return result;
        };
        std::set<std::uint32_t> outputIdentities;
        for (const auto& item : sourceOwners) {
            const std::uint32_t sourceHandle = item.first;
            const StyleOwner& expectedOwner = item.second;
            std::uint32_t mappedHandle = 0u, mappedParent = 0u,
                mappedXdict = 0u;
            if (!mapHandle(sourceHandle, mappedHandle)
                || !outputIdentities.insert(mappedHandle).second
                || !mapHandle(static_cast<std::uint32_t>(
                    expectedOwner.style->parentHandle), mappedParent)
                || !mapHandle(expectedOwner.style->xDictHandle, mappedXdict))
                return fail("physical MLEADERSTYLE source identity mapping is ambiguous");
            const auto actualFound = outputByHandle.find(mappedHandle);
            if (actualFound == outputByHandle.end())
                return fail("physical MLEADERSTYLE source identity is absent from readback");
            const DRW_MLeaderStyle& actual = *actualFound->second;
            DRW_MLeaderStyle expected = *expectedOwner.style;
            expected.parentHandle = mappedParent;
            expected.xDictHandle = mappedXdict;
            std::string unresolvedReferenceRole;
            const auto matchesReference = [&](std::uint32_t sourceReference,
                                              std::uint32_t outputReference,
                                              const char* role) {
                if (sourceReference == 0u)
                    return outputReference == 0u;
                const std::string roleName(role);
                if (roleName == "LTYPE") {
                    const DRW_LType* from = sourceLType(sourceReference);
                    std::string outputName = from == nullptr
                        ? std::string{} : from->name;
                    if (outputName == "BYBLOCK")
                        outputName = "ByBlock";
                    else if (outputName == "BYLAYER")
                        outputName = "ByLayer";
                    else if (outputName == "CONTINUOUS")
                        outputName = "Continuous";
                    const DRW_LType* to = from == nullptr ? nullptr
                        : outputLTypeByName(outputName);
                    if (from == nullptr || to == nullptr
                        || outputReference != to->handle)
                        unresolvedReferenceRole = roleName + " source="
                            + std::to_string(sourceReference) + " output="
                            + std::to_string(outputReference);
                    return from != nullptr && to != nullptr
                        && outputReference == to->handle;
                }
                if (roleName == "STYLE") {
                    const DRW_Textstyle* from =
                        sourceTextStyle(sourceReference);
                    const DRW_Textstyle* to = from == nullptr ? nullptr
                        : outputTextStyleByName(from->name);
                    if (from == nullptr || to == nullptr
                        || outputReference != to->handle)
                        unresolvedReferenceRole = roleName + " source="
                            + std::to_string(sourceReference) + " output="
                            + std::to_string(outputReference);
                    return from != nullptr && to != nullptr
                        && outputReference == to->handle;
                }
                const DRW_Block_Record* from =
                    sourceBlockRecord(sourceReference);
                const DRW_Block_Record* to = from == nullptr ? nullptr
                    : outputBlockRecordByName(from->name);
                if (from == nullptr || to == nullptr
                    || outputReference != to->handle)
                    unresolvedReferenceRole = roleName + " source="
                        + std::to_string(sourceReference) + " output="
                        + std::to_string(outputReference);
                return from != nullptr && to != nullptr
                    && outputReference == to->handle;
            };
            if (!matchesReference(
                    expectedOwner.style->leaderLineTypeHandle.ref,
                    actual.leaderLineTypeHandle.ref, "LTYPE")
                || !matchesReference(
                    expectedOwner.style->arrowHeadBlockHandle.ref,
                    actual.arrowHeadBlockHandle.ref, "BLOCK_RECORD")
                || !matchesReference(expectedOwner.style->textStyleHandle.ref,
                    actual.textStyleHandle.ref, "STYLE")
                || !matchesReference(expectedOwner.style->blockHandle.ref,
                    actual.blockHandle.ref, "BLOCK_RECORD")) {
                return fail("physical MLEADERSTYLE output reference role is unresolved: "
                    + unresolvedReferenceRole);
            }
            expected.leaderLineTypeHandle.ref =
                actual.leaderLineTypeHandle.ref;
            expected.arrowHeadBlockHandle.ref =
                actual.arrowHeadBlockHandle.ref;
            expected.textStyleHandle.ref = actual.textStyleHandle.ref;
            expected.blockHandle.ref = actual.blockHandle.ref;
            expected.reactorHandles.clear();
            for (const std::uint32_t reactor : expectedOwner.style->reactorHandles) {
                std::uint32_t mappedReactor = 0u;
                if (!mapHandle(reactor, mappedReactor))
                    return fail("physical MLEADERSTYLE reactor role is unmapped");
                expected.reactorHandles.push_back(mappedReactor);
            }
            bool eedMatches =
                actual.extData.size() == expectedOwner.style->extData.size();
            if (eedMatches) {
                for (std::size_t index = 0u;
                     index < actual.extData.size(); ++index) {
                    const DRW_Variant* sourceValue =
                        expectedOwner.style->extData[index];
                    const DRW_Variant* outputValue = actual.extData[index];
                    if (sourceValue == nullptr || outputValue == nullptr
                        || !sameEedValue(*sourceValue, *outputValue)) {
                        eedMatches = false;
                        break;
                    }
                }
            }
            if (!eedMatches) {
                const auto dumpEed = [](const char* label,
                                        const std::vector<DRW_Variant*>& values) {
                    std::cerr << label;
                    for (const DRW_Variant* value : values) {
                        if (value == nullptr) {
                            std::cerr << " <null>";
                            continue;
                        }
                        std::cerr << " [" << value->code() << ":"
                                  << value->type() << "=";
                        if (value->type() == DRW_Variant::STRING
                            && value->c_str() != nullptr)
                            std::cerr << value->c_str();
                        else if (value->type() == DRW_Variant::INTEGER)
                            std::cerr << value->i_val();
                        std::cerr << "]";
                    }
                    std::cerr << '\n';
                };
                std::vector<DRW_Variant*> expectedEed;
                for (DRW_Variant* value : expectedOwner.style->extData)
                    expectedEed.push_back(value);
                dumpEed("expected EED:", expectedEed);
                dumpEed("actual EED:", actual.extData);
            }
            bool eedAppIdsMatch = eedMatches;
            std::string eedAppIdFailure;
            for (const DRW_Variant* sourceValue :
                 expectedOwner.style->extData) {
                if (sourceValue == nullptr || sourceValue->code() != 1001)
                    continue;
                if (sourceValue->type() != DRW_Variant::STRING
                    || sourceValue->c_str() == nullptr) {
                    eedAppIdsMatch = false;
                    break;
                }
                const std::string& appIdName = *sourceValue->content.s;
                const DRW_AppId* sourceAppId = nullptr;
                const DRW_AppId* outputAppId = nullptr;
                for (const DRW_AppId& value : source.appIds)
                    if (value.name == appIdName) {
                        if (sourceAppId != nullptr)
                            eedAppIdsMatch = false;
                        sourceAppId = &value;
                    }
                for (const DRW_AppId& value : output.appIds)
                    if (value.name == appIdName) {
                        if (outputAppId != nullptr)
                            eedAppIdsMatch = false;
                        outputAppId = &value;
                    }
                std::uint32_t expectedAppIdHandle = 0u;
                if (!eedAppIdsMatch) {
                    eedAppIdFailure = "duplicate APPID name";
                    break;
                }
                if (sourceAppId == nullptr) {
                    eedAppIdFailure = "source APPID is absent";
                    eedAppIdsMatch = false;
                    break;
                }
                if (outputAppId == nullptr) {
                    eedAppIdFailure = "output APPID is absent";
                    eedAppIdsMatch = false;
                    break;
                }
                const auto emittedAppId =
                    writer.emittedSourceTableHandles.find(sourceAppId->handle);
                if (emittedAppId == writer.emittedSourceTableHandles.end()) {
                    eedAppIdFailure = "source APPID table binding is absent";
                    eedAppIdsMatch = false;
                    break;
                }
                expectedAppIdHandle = emittedAppId->second;
                if (outputAppId->handle != expectedAppIdHandle) {
                    eedAppIdFailure = "APPID output handle mismatch source="
                        + std::to_string(sourceAppId->handle) + " expected="
                        + std::to_string(expectedAppIdHandle) + " actual="
                        + std::to_string(outputAppId->handle);
                    eedAppIdsMatch = false;
                    break;
                }
            }
            if (actual.handle != mappedHandle
                || actual.tType != expectedOwner.style->tType
                || actual.name != expectedOwner.style->name
                || actual.flags != expectedOwner.style->flags
                || actual.parentHandle != outputOwnerHandle
                || actual.parentHandle != mappedParent
                || actual.xDictHandle != mappedXdict
                || actual.reactorHandles != expected.reactorHandles
                || !reactorAppDataMatches(actual,
                    expected.reactorHandles)
                || !eedMatches || !eedAppIdsMatch
                || actual.hasDataStorageBinaryData()
                || actual.hasDwgCommonLinkTail()
                || !actual.pendingAppIdResolutions.empty()
                || !actual.pendingLayerRefResolutions.empty()
                || !samePayload(expected, actual)) {
                return fail("physical MLEADERSTYLE admitted fields/common links changed on readback handle="
                    + std::to_string(sourceHandle) + " payload="
                    + (samePayload(expected, actual) ? "same" : "different")
                    + " parts="
                    + (payloadParts(expected, actual)[0] ? "b" : "-")
                    + (payloadParts(expected, actual)[1] ? "s" : "-")
                    + (payloadParts(expected, actual)[2] ? "h" : "-")
                    + " parent=" + std::to_string(actual.parentHandle) + "/"
                    + std::to_string(mappedParent) + " xdict="
                    + std::to_string(actual.xDictHandle) + "/"
                    + std::to_string(mappedXdict) + " reactors="
                    + std::to_string(actual.reactorHandles.size()) + "/"
                    + std::to_string(expected.reactorHandles.size()) + " extras="
                    + std::to_string(actual.appData.size()) + "/"
                    + std::to_string(actual.extData.size()) + "/"
                    + std::to_string(actual.hasDataStorageBinaryData()) + "/"
                    + std::to_string(actual.hasDwgCommonLinkTail()) + "/"
                    + std::to_string(actual.pendingAppIdResolutions.size()) + "/"
                    + std::to_string(actual.pendingLayerRefResolutions.size())
                    + " eed=" + std::to_string(eedMatches)
                    + " eedAppId=" + std::to_string(eedAppIdsMatch) + " ("
                    + eedAppIdFailure + ")");
            }

            const auto sourceKey = std::find_if(sourceOwner.m_entries.begin(),
                sourceOwner.m_entries.end(), [&expectedOwner](
                    const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == expectedOwner.key;
                });
            const auto outputKey = std::find_if(outputOwner.m_entries.begin(),
                outputOwner.m_entries.end(), [&expectedOwner](
                    const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == expectedOwner.key;
                });
            if (sourceKey == sourceOwner.m_entries.end()
                || sourceKey->m_handle != sourceHandle
                || outputKey == outputOwner.m_entries.end()
                || std::count_if(outputOwner.m_entries.begin(),
                    outputOwner.m_entries.end(), [&expectedOwner](
                        const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == expectedOwner.key;
                    }) != 1
                || outputKey->m_handle != mappedHandle)
                return fail("physical MLEADERSTYLE dictionary key does not bind its staged identity");
        }
        const auto mleaderClass = std::find_if(output.dxfClasses.begin(),
            output.dxfClasses.end(), [](const DRW_Class& value) {
                return value.recName == "MLEADERSTYLE"
                    && value.className == "AcDbMLeaderStyle";
            });
        const std::size_t mleaderClassCount = static_cast<std::size_t>(
            std::count_if(output.dxfClasses.begin(), output.dxfClasses.end(),
                [](const DRW_Class& value) {
                    return value.recName == "MLEADERSTYLE"
                        && value.className == "AcDbMLeaderStyle";
                }));
        if (outputIdentities.size() != sourceOwners.size()
            || outputIdentities.size() != outputByHandle.size()
            || mleaderClassCount != 1u
            || mleaderClass == output.dxfClasses.end()
            || mleaderClass->instanceCount
                != static_cast<int>(sourceOwners.size()))
            return fail("physical MLEADERSTYLE identity or CLASS instance census changed");

        std::cerr << "Physical MLEADERSTYLE "
                  << (binary ? "binary" : "ASCII")
                  << " readback passed: " << outputIdentities.size()
                  << " identities, ACAD_MLEADERSTYLE keys, "
                     "typed fields, LTYPE/BLOCK_RECORD/STYLE roles, CLASS count, "
                     "atomic refusal and same-adapter retry.\n";
        return true;
    };
    return outputEncoding(false) && outputEncoding(true);
}
}
