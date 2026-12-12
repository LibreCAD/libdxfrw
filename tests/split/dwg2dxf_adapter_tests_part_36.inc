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
bool physicalAssociativeVariableOutputReadback(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024)
        return fail("physical associative source did not import as AC1024 DWG");

    using AssocByHandle =
        std::map<std::uint32_t, const DRW_AssociativeObject*>;
    const auto indexAssociative = [](const auto& objects,
                                     AssocByHandle& indexed) {
        for (const DRW_AssociativeObject& object : objects)
            if (object.handle == 0u || object.handle == DRW::NoHandle
                || !indexed.emplace(object.handle, &object).second)
                return false;
        return true;
    };
    AssocByHandle sourceByHandle;
    if (!indexAssociative(source.dwgAssociativeObjects, sourceByHandle))
        return fail("physical associative source handles are ambiguous");

    std::map<std::string, const DRW_AssociativeObject*> sourceVariables;
    std::map<std::uint32_t, const DRW_AssociativeObject*> sourceNetworks;
    std::map<std::uint32_t, const DRW_AssociativeObject*> sourceChildren;
    std::size_t sourceValueDependencyCount = 0u;
    for (const DRW_AssociativeObject& object : source.dwgAssociativeObjects) {
        if (object.m_recordName == "ACDBASSOCVARIABLE") {
            if (!sourceVariables.emplace(object.m_variableName, &object).second
                || !object.m_associativeVariableFieldsParsed
                || !object.m_associativeVariableWireComplete
                || !object.m_variableOwnedDependenciesParsed
                || !object.m_variableValueParsed
                || object.m_variableOwnedDependencies.size() > 1u
                || object.m_variableSuffixMarkerPresent
                    != !object.m_variableOwnedDependencies.empty())
                return fail("physical ACDBASSOCVARIABLE fields or suffix form are incomplete");
            for (const DRW_AssociativeHandleRef& childRef :
                 object.m_variableOwnedDependencies) {
                const auto child = sourceByHandle.find(childRef.m_handle);
                if (!childRef.m_isOwned || child == sourceByHandle.end()
                    || child->second->m_recordName
                        != "ACDBASSOCVALUEDEPENDENCY"
                    || child->second->parentHandle != object.handle
                    || !sourceChildren.emplace(childRef.m_handle,
                                               child->second).second)
                    return fail("physical variable-owned value-dependency edge is ambiguous");
            }
        } else if (object.m_recordName == "ACDBASSOCNETWORK") {
            if (!object.m_networkFieldsParsed
                || !sourceNetworks.emplace(object.handle, &object).second)
                return fail("physical associative network fields are incomplete");
        } else if (object.m_recordName == "ACDBASSOCVALUEDEPENDENCY") {
            ++sourceValueDependencyCount;
        }
    }
    if (sourceVariables.size() != 17u || sourceNetworks.size() != 2u
        || sourceChildren.size() != 13u
        || !source.hasNamedObjectDictionary)
        return fail("physical associative source census differs from 17 variables, 2 networks, and 13 owned children");

    const auto findAssoc = [](const AssocByHandle& indexed,
                              std::uint32_t handle)
            -> const DRW_AssociativeObject* {
        const auto found = indexed.find(handle);
        return found == indexed.end() ? nullptr : found->second;
    };
    const auto findDictionary = [](const dx_data& data,
                                   std::uint32_t handle)
            -> const DRW_Dictionary* {
        const DRW_Dictionary* result = nullptr;
        std::size_t matches = 0u;
        if (data.hasNamedObjectDictionary
            && data.namedObjectDictionary.handle == handle) {
            result = &data.namedObjectDictionary;
            ++matches;
        }
        for (const DRW_Dictionary& dictionary : data.dictionaries)
            if (dictionary.handle == handle) {
                result = &dictionary;
                ++matches;
            }
        return matches == 1u ? result : nullptr;
    };
    const auto rootNetwork = [&findAssoc, &findDictionary](
            const dx_data& data, const AssocByHandle& indexed)
            -> const DRW_AssociativeObject* {
        const DRW_Dictionary::Entry* rootEntry = nullptr;
        for (const DRW_Dictionary::Entry& entry :
             data.namedObjectDictionary.m_entries) {
            if (entry.m_name != "ACAD_ASSOCNETWORK")
                continue;
            if (rootEntry != nullptr)
                return nullptr;
            rootEntry = &entry;
        }
        if (rootEntry == nullptr)
            return nullptr;
        const DRW_Dictionary* rootDictionary =
            findDictionary(data, rootEntry->m_handle);
        if (rootDictionary == nullptr)
            return nullptr;
        const DRW_Dictionary::Entry* networkEntry = nullptr;
        for (const DRW_Dictionary::Entry& entry :
             rootDictionary->m_entries) {
            if (entry.m_name != "ACAD_ASSOCNETWORK")
                continue;
            if (networkEntry != nullptr)
                return nullptr;
            networkEntry = &entry;
        }
        if (networkEntry == nullptr)
            return nullptr;
        const DRW_AssociativeObject* network =
            findAssoc(indexed, networkEntry->m_handle);
        return network != nullptr
                && network->m_recordName == "ACDBASSOCNETWORK"
            ? network : nullptr;
    };
    const DRW_AssociativeObject* sourceRoot =
        rootNetwork(source, sourceByHandle);
    if (sourceRoot == nullptr)
        return fail("physical NOD ACAD_ASSOCNETWORK root is missing or ambiguous");

    const auto runOutputEncoding = [&](bool binary) {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path outputPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-assocvariable-physical-" + std::to_string(nonce)
           + (binary ? "-binary.dxf" : "-ascii.dxf"));
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{outputPath};
    const std::string sentinel = "existing physical associative destination\n";
    const auto destinationEquals = [&outputPath](const std::string& expected) {
        std::ifstream input(outputPath, std::ios::binary);
        if (!input)
            return false;
        const std::string actual{std::istreambuf_iterator<char>(input), {}};
        return actual == expected;
    };
    {
        std::ofstream existing(outputPath, std::ios::binary | std::ios::trunc);
        if (!existing || !(existing << sentinel))
            return fail("could not seed physical associative output sentinel");
    }

    class LateVariableMutation final : public dx_iface {
    public:
        bool mutateAfterObjects{false};
        std::uint32_t targetHandle{0u};
        void writeObjects() override {
            dx_iface::writeObjects();
            if (!mutateAfterObjects || cData == nullptr)
                return;
            for (DRW_AssociativeObject& object : cData->dwgAssociativeObjects) {
                if (object.handle != targetHandle
                    || object.m_recordName != "ACDBASSOCVARIABLE")
                    continue;
                object.m_variableDescription += " late mutation";
                return;
            }
        }
    } writer;
    const DRW_AssociativeObject& firstSourceVariable =
        *sourceVariables.begin()->second;
    const UTF8STRING originalDescription =
        firstSourceVariable.m_variableDescription;
    writer.targetHandle = firstSourceVariable.handle;
    writer.mutateAfterObjects = true;
    const auto exportPartial = [&]() {
        return writer.fileExport(
            outputPath.string(), DRW::AC1024, binary, &source, false, true,
            dx_dxfSourceTextPolicy::RequireValidSource,
            DRW::DxfTextWritePolicy::RequireLossless,
            dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
            dx_dwgReadCompletenessPolicy::AllowPartial);
    };
    if (exportPartial() || !destinationEquals(sentinel))
        return fail("late physical associative mutation did not refuse atomically");
    auto mutableVariable = std::find_if(
        source.dwgAssociativeObjects.begin(), source.dwgAssociativeObjects.end(),
        [&firstSourceVariable](const DRW_AssociativeObject& object) {
            return object.handle == firstSourceVariable.handle;
        });
    if (mutableVariable == source.dwgAssociativeObjects.end())
        return fail("physical associative mutation target disappeared");
    mutableVariable->m_variableDescription = originalDescription;
    writer.mutateAfterObjects = false;
    if (!exportPartial())
        return fail("corrected physical associative graph could not retry on the same adapter");

    dx_iface outputReader;
    dx_data output;
    if (!outputReader.fileImport(outputPath.string(), &output, false)
        || output.sourceFormat != dx_source_format::DXF
        || output.sourceVersion != DRW::AC1024)
        return fail("physical associative DXF did not reimport as AC1024");

    AssocByHandle outputByHandle;
    if (!indexAssociative(output.associativeObjects, outputByHandle))
        return fail("physical associative DXF handles are ambiguous");
    std::map<std::string, const DRW_AssociativeObject*> outputVariables;
    std::map<std::uint32_t, const DRW_AssociativeObject*> outputNetworks;
    std::map<std::uint32_t, const DRW_AssociativeObject*> outputChildren;
    for (const DRW_AssociativeObject& object : output.associativeObjects) {
        if (object.m_recordName == "ACDBASSOCVARIABLE") {
            if (!outputVariables.emplace(object.m_variableName, &object).second)
                return fail("physical output variable names are ambiguous");
        } else if (object.m_recordName == "ACDBASSOCNETWORK") {
            if (!outputNetworks.emplace(object.handle, &object).second)
                return fail("physical output network handles are ambiguous");
        } else if (object.m_recordName == "ACDBASSOCVALUEDEPENDENCY") {
            if (!outputChildren.emplace(object.handle, &object).second)
                return fail("physical output value-dependency handles are ambiguous");
        }
    }
    if (outputVariables.size() != sourceVariables.size()
        || outputNetworks.size() != sourceNetworks.size()
        || outputChildren.size() != sourceValueDependencyCount)
        return fail("physical associative output record counts changed on readback: variables="
            + std::to_string(outputVariables.size()) + "/"
            + std::to_string(sourceVariables.size()) + " networks="
            + std::to_string(outputNetworks.size()) + "/"
            + std::to_string(sourceNetworks.size()) + " value-dependencies="
            + std::to_string(outputChildren.size()) + "/"
            + std::to_string(sourceValueDependencyCount));

    std::map<std::uint32_t, std::uint32_t> networkHandleMap;
    const DRW_AssociativeObject* outputRoot =
        rootNetwork(output, outputByHandle);
    if (outputRoot == nullptr
        || !networkHandleMap.emplace(sourceRoot->handle,
                                     outputRoot->handle).second)
        return fail("physical output NOD network root is missing");
    for (std::size_t pass = 0u; pass < sourceNetworks.size(); ++pass) {
        bool added = false;
        for (const auto& sourceNetworkEntry : sourceNetworks) {
            const DRW_AssociativeObject& sourceNetwork =
                *sourceNetworkEntry.second;
            if (networkHandleMap.count(sourceNetwork.handle) != 0u)
                continue;
            const auto parent = networkHandleMap.find(
                sourceNetwork.m_owningNetworkHandle);
            if (parent == networkHandleMap.end())
                continue;
            const DRW_AssociativeObject* sourceParent =
                findAssoc(sourceByHandle,
                          sourceNetwork.m_owningNetworkHandle);
            const DRW_AssociativeObject* outputParent =
                findAssoc(outputByHandle, parent->second);
            if (sourceParent == nullptr || outputParent == nullptr
                || outputParent->m_actions.size()
                    != sourceParent->m_actions.size())
                return fail("physical nested network action list changed on readback");
            std::size_t matches = 0u;
            std::uint32_t outputChildHandle = 0u;
            for (std::size_t index = 0u;
                 index < sourceParent->m_actions.size(); ++index) {
                const DRW_AssociativeHandleRef& sourceAction =
                    sourceParent->m_actions[index];
                const DRW_AssociativeObject* sourceTarget =
                    findAssoc(sourceByHandle, sourceAction.m_handle);
                if (sourceTarget == nullptr
                    || sourceTarget->m_recordName != "ACDBASSOCNETWORK"
                    || sourceTarget->handle != sourceNetwork.handle)
                    continue;
                const DRW_AssociativeHandleRef& outputAction =
                    outputParent->m_actions[index];
                const DRW_AssociativeObject* outputTarget =
                    findAssoc(outputByHandle, outputAction.m_handle);
                if (outputTarget != nullptr
                    && outputTarget->m_recordName == "ACDBASSOCNETWORK"
                    && sourceAction.m_isOwned == outputAction.m_isOwned) {
                    outputChildHandle = outputTarget->handle;
                    ++matches;
                }
            }
            if (matches != 1u
                || !networkHandleMap.emplace(sourceNetwork.handle,
                                              outputChildHandle).second)
                return fail("physical nested network identity is not uniquely reachable");
            added = true;
        }
        if (!added)
            break;
    }
    if (networkHandleMap.size() != sourceNetworks.size())
        return fail("physical network ancestry did not close on readback");

    std::map<std::uint32_t, std::uint32_t> dictionaryHandleMap;
    for (const auto& sourceNetworkEntry : sourceNetworks) {
        const DRW_AssociativeObject& sourceNetwork =
            *sourceNetworkEntry.second;
        const auto outputNetworkHandle =
            networkHandleMap.find(sourceNetwork.handle);
        const DRW_AssociativeObject* outputNetwork = outputNetworkHandle
                == networkHandleMap.end()
            ? nullptr : findAssoc(outputByHandle, outputNetworkHandle->second);
        if (outputNetwork == nullptr || sourceNetwork.parentHandle == 0u
            || sourceNetwork.parentHandle >
                (std::numeric_limits<std::uint32_t>::max)())
            return fail("physical network owner dictionary is missing on readback");
        const std::uint32_t sourceDictionaryHandle =
            static_cast<std::uint32_t>(sourceNetwork.parentHandle);
        const DRW_Dictionary* sourceDictionary =
            findDictionary(source, sourceDictionaryHandle);
        const DRW_Dictionary* outputDictionary =
            findDictionary(output, static_cast<std::uint32_t>(
                outputNetwork->parentHandle));
        if (sourceDictionary == nullptr || outputDictionary == nullptr
            || sourceDictionary->m_entries.size()
                != outputDictionary->m_entries.size()
            || sourceDictionary->hardOwner != outputDictionary->hardOwner)
            return fail("physical network dictionary fields changed on readback");
        const auto inserted = dictionaryHandleMap.emplace(
            sourceDictionaryHandle, outputDictionary->handle);
        if (!inserted.second
            && inserted.first->second != outputDictionary->handle)
            return fail("physical source dictionary mapped to multiple output dictionaries");
        if (outputNetwork->parentHandle != outputDictionary->handle)
            return fail("physical output network lost its dictionary owner role");
        for (std::size_t index = 0u;
             index < sourceDictionary->m_entries.size(); ++index) {
            const DRW_Dictionary::Entry& sourceEntry =
                sourceDictionary->m_entries[index];
            const DRW_Dictionary::Entry& outputEntry =
                outputDictionary->m_entries[index];
            const auto target = networkHandleMap.find(sourceEntry.m_handle);
            const auto sourceCode = sourceEntry.m_dxfHandleCode
                    == DRW_Dictionary::Entry::DxfHandleCode::Unspecified
                ? (sourceDictionary->hardOwner
                    ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                    : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner)
                : sourceEntry.m_dxfHandleCode;
            if (target == networkHandleMap.end()
                || sourceEntry.m_name != "ACAD_ASSOCNETWORK"
                || outputEntry.m_name != sourceEntry.m_name
                || outputEntry.m_handle != target->second
                || outputEntry.m_dxfHandleCode != sourceCode)
                return fail("physical associative dictionary key, target or reference role changed");
        }
    }
    if (dictionaryHandleMap.size() != sourceNetworks.size())
        return fail("physical network dictionaries are not uniquely mapped");

    for (const auto& sourceNetworkEntry : sourceNetworks) {
        const DRW_AssociativeObject& expected = *sourceNetworkEntry.second;
        const DRW_AssociativeObject* actual = findAssoc(
            outputByHandle, networkHandleMap.at(expected.handle));
        const auto expectedParent = networkHandleMap.find(
            expected.m_owningNetworkHandle);
        const std::uint32_t mappedParent = expected.m_owningNetworkHandle == 0u
            ? 0u : (expectedParent == networkHandleMap.end()
                ? static_cast<std::uint32_t>(DRW::NoHandle)
                : expectedParent->second);
        if (actual == nullptr || !actual->m_networkFieldsParsed
            || actual->m_classVersion != expected.m_classVersion
            || actual->m_geometryStatus != expected.m_geometryStatus
            || actual->m_actionIndex != expected.m_actionIndex
            || actual->m_maxDependencyIndex != expected.m_maxDependencyIndex
            || actual->m_networkVersion != expected.m_networkVersion
            || actual->m_networkActionIndex != expected.m_networkActionIndex
            || actual->m_owningNetworkHandle != mappedParent
            || actual->m_actions.size() != expected.m_actions.size()
            || actual->reactorHandles.size() != expected.reactorHandles.size())
            return fail("physical associative network fields or references changed on readback");
        for (std::size_t index = 0u; index < expected.m_actions.size(); ++index) {
            const DRW_AssociativeHandleRef& expectedAction =
                expected.m_actions[index];
            const DRW_AssociativeObject* target =
                findAssoc(sourceByHandle, expectedAction.m_handle);
            if (target == nullptr)
                return fail("physical source network action target is missing");
            const DRW_AssociativeObject* outputTarget = findAssoc(
                outputByHandle, actual->m_actions[index].m_handle);
            if (outputTarget == nullptr
                || outputTarget->m_recordName != target->m_recordName
                || actual->m_actions[index].m_isOwned
                    != expectedAction.m_isOwned)
                return fail("physical network action output target type or ownership role changed");
            if (target->m_recordName == "ACDBASSOCNETWORK") {
                const auto mapped = networkHandleMap.find(target->handle);
                if (mapped == networkHandleMap.end())
                    return fail("physical network action target has no output binding");
                if (outputTarget->handle != mapped->second)
                    return fail("physical nested network action identity changed on readback");
            } else if (target->m_recordName == "ACDBASSOCVARIABLE") {
                const auto mapped = outputVariables.find(target->m_variableName);
                if (mapped == outputVariables.end())
                    return fail("physical variable action target is missing on readback");
                if (outputTarget->handle != mapped->second->handle)
                    return fail("physical variable action identity changed on readback");
            }
        }
    }

    std::size_t outputOwnedChildren = 0u;
    for (const auto& sourceVariableEntry : sourceVariables) {
        const DRW_AssociativeObject& expected = *sourceVariableEntry.second;
        const auto outputEntry = outputVariables.find(sourceVariableEntry.first);
        if (outputEntry == outputVariables.end())
            return fail("physical variable identity is missing on readback");
        const DRW_AssociativeObject& actual = *outputEntry->second;
        const auto network = networkHandleMap.find(
            expected.m_owningNetworkHandle);
        if (network == networkHandleMap.end()
            || actual.handle == 0u || actual.m_recordName != expected.m_recordName
            || actual.parentHandle != network->second
            || actual.m_owningNetworkHandle != network->second
            || actual.m_classVersion != expected.m_classVersion
            || actual.m_geometryStatus != expected.m_geometryStatus
            || actual.m_actionIndex != expected.m_actionIndex
            || actual.m_maxDependencyIndex != expected.m_maxDependencyIndex
            || !actual.m_associativeVariableFieldsParsed
            || !actual.m_variableValueParsed
            || actual.m_variableClassVersion != expected.m_variableClassVersion
            || actual.m_variableName != expected.m_variableName
            || actual.m_variableExpression != expected.m_variableExpression
            || actual.m_variableEvaluator != expected.m_variableEvaluator
            || actual.m_variableDescription != expected.m_variableDescription
            || actual.m_variableValueCode != expected.m_variableValueCode
            || actual.m_variableValueKind != expected.m_variableValueKind
            || actual.m_variableValueInt32 != expected.m_variableValueInt32
            || std::memcmp(&actual.m_variableValueReal,
                           &expected.m_variableValueReal,
                           sizeof(double)) != 0
            || std::signbit(actual.m_variableValueReal)
                != std::signbit(expected.m_variableValueReal)
            || actual.m_variableHasT78 != expected.m_variableHasT78
            || actual.m_variableT78 != expected.m_variableT78
            || actual.m_variableB290 != expected.m_variableB290
            || actual.reactorHandles.size() != expected.reactorHandles.size())
            return fail("physical variable owner, fields, value or references changed on readback");

        for (const DRW_AssociativeHandleRef& childRef :
             expected.m_variableOwnedDependencies) {
            const DRW_AssociativeObject* sourceChild =
                findAssoc(sourceByHandle, childRef.m_handle);
            const DRW_AssociativeObject* outputChild = nullptr;
            for (const auto& outputChildEntry : outputChildren) {
                if (outputChildEntry.second->parentHandle != actual.handle)
                    continue;
                if (outputChild != nullptr)
                    return fail("physical variable has multiple output dependency children");
                outputChild = outputChildEntry.second;
            }
            if (sourceChild == nullptr || outputChild == nullptr
                || outputChild->m_recordName != sourceChild->m_recordName
                || outputChild->parentHandle != actual.handle
                || !outputChild->m_dependencyFieldsParsed
                || !outputChild->m_dependencyWireComplete
                || outputChild->m_classVersion != sourceChild->m_classVersion
                || outputChild->m_status != sourceChild->m_status
                || outputChild->m_dependencyIsRead
                    != sourceChild->m_dependencyIsRead
                || outputChild->m_dependencyIsWrite
                    != sourceChild->m_dependencyIsWrite
                || outputChild->m_dependencyIsAttachedToObject
                    != sourceChild->m_dependencyIsAttachedToObject
                || outputChild->m_dependencyIsDelegatingToOwningAction
                    != sourceChild->m_dependencyIsDelegatingToOwningAction
                || outputChild->m_dependencyOrder
                    != sourceChild->m_dependencyOrder
                || outputChild->m_dependencyNamePresent
                    != sourceChild->m_dependencyNamePresent
                || outputChild->m_dependencyName
                    != sourceChild->m_dependencyName
                || outputChild->m_valueDependencyFieldsParsed
                    != sourceChild->m_valueDependencyFieldsParsed
                || outputChild->m_valueDependencyClassVersion
                    != sourceChild->m_valueDependencyClassVersion
                || outputChild->m_valueDependencyName
                    != sourceChild->m_valueDependencyName
                || outputChild->m_valueDependencyValueCode
                    != sourceChild->m_valueDependencyValueCode
                || outputChild->m_valueDependencyValueKind
                    != sourceChild->m_valueDependencyValueKind
                || outputChild->m_valueDependencyValueInt32
                    != sourceChild->m_valueDependencyValueInt32
                || std::memcmp(&outputChild->m_valueDependencyValueReal,
                               &sourceChild->m_valueDependencyValueReal,
                               sizeof(double)) != 0
                || outputChild->reactorHandles.size()
                    != sourceChild->reactorHandles.size())
                return fail("physical optional dependency child lost its identity or owner on readback");
            const auto sourceTarget = sourceByHandle.find(
                sourceChild->m_dependencyHandle);
            const auto outputTarget = sourceTarget == sourceByHandle.end()
                    || sourceTarget->second->m_recordName
                        != "ACDBASSOCVARIABLE"
                ? outputVariables.end()
                : outputVariables.find(
                    sourceTarget->second->m_variableName);
            if (sourceTarget == sourceByHandle.end()
                || outputTarget == outputVariables.end()
                || outputChild->m_dependencyHandle
                    != outputTarget->second->handle)
                return fail("physical owned dependency target identity changed on readback");
            ++outputOwnedChildren;
        }

        const auto raw = std::find_if(
            output.rawAssociativeObjects.begin(),
            output.rawAssociativeObjects.end(), [&actual](
                    const DRW_RawDxfObject& candidate) {
                return candidate.handle == actual.handle
                    && candidate.name == "ACDBASSOCVARIABLE";
            });
        if (raw == output.rawAssociativeObjects.end()
            || std::count_if(output.rawAssociativeObjects.begin(),
                output.rawAssociativeObjects.end(), [&actual](
                    const DRW_RawDxfObject& candidate) {
                    return candidate.handle == actual.handle
                        && candidate.name == "ACDBASSOCVARIABLE";
                }) != 1
            || raw->parentHandle != actual.parentHandle
            || raw->m_version != DRW::AC1024)
            return fail("physical variable raw identity or owner is missing on reimport");
    }
    if (outputOwnedChildren != sourceChildren.size())
        return fail("physical optional dependency child count changed on readback");

    std::cerr << "Physical ACDBASSOCVARIABLE "
                 << (binary ? "binary" : "ASCII")
                 << " readback passed: 17 variables, "
                 "2 networks, 2 dictionary roles, 13 owned children, typed "
                 "fields, atomic refusal and same-adapter retry.\n";
    return true;
    };
    return runOutputEncoding(false) && runOutputEncoding(true);
}

bool physicalAssociativeDimensionDependencyOutputReadback(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024)
        return fail("physical dependency source did not import as AC1024 DWG");

    using AssocByHandle =
        std::map<std::uint32_t, const DRW_AssociativeObject*>;
    const auto indexAssociative = [](const auto& objects,
                                     AssocByHandle& indexed) {
        for (const DRW_AssociativeObject& object : objects)
            if (object.handle == 0u || object.handle == DRW::NoHandle
                || !indexed.emplace(object.handle, &object).second)
                return false;
        return true;
    };
    const auto indexDimensions = [](const dx_data& data,
            std::map<std::uint32_t, const DRW_Entity*>& indexed) {
        const auto visit = [&indexed](const dx_ifaceBlock* block) {
            if (block == nullptr)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (entity == nullptr || entity->handle == 0u
                    || entity->handle == DRW::NoHandle)
                    continue;
                if (!indexed.emplace(entity->handle, entity).second)
                    return false;
            }
            return true;
        };
        if (!visit(data.mBlock))
            return false;
        for (const dx_ifaceBlock* block : data.blocks)
            if (!visit(block))
                return false;
        return true;
    };
    const auto isDimension = [](const DRW_Entity* entity) {
        return entity != nullptr
            && (entity->eType == DRW::DIMLINEAR
                || entity->eType == DRW::DIMDIAMETRIC);
    };
    AssocByHandle sourceByHandle;
    std::map<std::string, const DRW_AssociativeObject*> sourceDependencies;
    std::map<std::uint32_t, const DRW_AssociativeObject*> sourceGroups;
    std::map<std::uint32_t, const DRW_AssociativeObject*> sourceBodies;
    std::map<std::uint32_t, const DRW_Entity*> sourceDimensions;
    if (!indexAssociative(source.dwgAssociativeObjects, sourceByHandle)
        || !indexDimensions(source, sourceDimensions))
        return fail("physical dependency source handles are ambiguous");
    for (const DRW_AssociativeObject& dependency :
         source.dwgAssociativeObjects) {
        if (dependency.m_recordName != "ACDBASSOCDEPENDENCY")
            continue;
        const auto body = sourceByHandle.find(
            dependency.m_dependencyBodyHandle);
        const auto group = sourceByHandle.find(
            static_cast<std::uint32_t>(dependency.parentHandle));
        const auto dimension = sourceDimensions.find(
            dependency.m_dependencyHandle);
        if (dependency.handle == 0u || !dependency.m_dependencyFieldsParsed
            || !dependency.m_dependencyWireComplete
            || dependency.m_classVersion != 1u
            || dependency.m_dependencyIsRead
            || !dependency.m_dependencyIsWrite
            || !dependency.m_dependencyIsAttachedToObject
            || !dependency.m_dependencyIsDelegatingToOwningAction
            || dependency.m_dependencyOrder != 0
            || dependency.m_dependencyNamePresent
            || !dependency.m_dependencyName.empty()
            || dependency.m_readDependencyHandle != 0u
            || dependency.m_dependencyNodeHandle != 0u
            || dependency.m_writeDependencyHandle != 0u
            || body == sourceByHandle.end()
            || (body->second->m_recordName
                    != "ASSOCDIMDEPENDENCYBODY"
                && body->second->m_recordName
                    != "ACDBASSOCDIMDEPENDENCYBODY")
            || body->second->parentHandle != dependency.handle
            || !body->second->m_dimensionDependencyBodyParsed
            || body->second->m_dependencyBodyVersion != 1u
            || body->second->m_dimBaseVersion != 1u
            || body->second->m_classVersion != 1u
            || body->second->name.empty()
            || !sourceDependencies.emplace(
                body->second->name, &dependency).second
            || !sourceBodies.emplace(body->second->handle,
                                     body->second).second
            || group == sourceByHandle.end()
            || group->second->m_recordName
                != "ACDBASSOC2DCONSTRAINTGROUP"
            || !group->second->m_constraintGroupBodyParsed
            || !group->second->m_constraintActionsParsed
            || std::count(group->second->m_constraintActions.begin(),
                group->second->m_constraintActions.end(), dependency.handle)
                != 1
            || dimension == sourceDimensions.end()
            || !isDimension(dimension->second)
            || std::count(dimension->second->reactorHandles.begin(),
                dimension->second->reactorHandles.end(), dependency.handle)
                != 1)
            return fail("physical dependency/body source profile or linked roles are incomplete");
        sourceGroups.emplace(group->second->handle, group->second);
    }
    if (sourceDependencies.size() != 17u || sourceBodies.size() != 17u
        || sourceGroups.empty())
        return fail("physical dependency source census differs from 17 linked pairs");

    std::size_t dimensionNodesBound = 0u;
    std::size_t valueNodesBound = 0u;
    std::set<std::uint32_t> dimensionNodeValueDependencyHandles;
    std::set<std::uint32_t> dimensionNodeVariableHandles;
    for (const auto& entry : sourceDependencies) {
        const DRW_AssociativeObject& dependency = *entry.second;
        const auto groupEntry = sourceByHandle.find(
            static_cast<std::uint32_t>(dependency.parentHandle));
        if (groupEntry == sourceByHandle.end())
            return fail("dimension dependency lost its source constraint group");
        const DRW_AssociativeObject& group = *groupEntry->second;
        const DRW_AssociativeConstraintNode* matchedNode = nullptr;
        for (const DRW_AssociativeConstraintNode& node :
             group.m_constraintNodes) {
            if (node.m_hasDimensionDependencyHandle
                && node.m_dimensionDependencyHandle == dependency.handle) {
                if (matchedNode != nullptr)
                    return fail("dimension dependency is referenced by multiple source constraint nodes");
                matchedNode = &node;
            }
        }
        if (matchedNode == nullptr
            || (matchedNode->m_dataKind
                    != DRW_AssociativeConstraintNode::DataKind::Distance
                && matchedNode->m_dataKind
                    != DRW_AssociativeConstraintNode::DataKind::RadiusDiameter)
            || !matchedNode->m_hasValueDependencyHandle
            || matchedNode->m_dimensionDependencyCode != DRW::DwgHardPointer
            || matchedNode->m_valueDependencyCode != DRW::DwgHardPointer)
            return fail("dimension dependency has no unique admitted source Distance/RadiusDiameter node and value edge");
        ++dimensionNodesBound;
        const auto valueDependency = sourceByHandle.find(
            static_cast<std::uint32_t>(
                matchedNode->m_valueDependencyHandle));
        if (valueDependency == sourceByHandle.end()
            || valueDependency->second->m_recordName
                != "ACDBASSOCVALUEDEPENDENCY"
            || valueDependency->second->parentHandle != group.handle
            || !valueDependency->second->m_dependencyWireComplete
            || !valueDependency->second->m_valueDependencyFieldsParsed
            || !dimensionNodeValueDependencyHandles.insert(
                valueDependency->second->handle).second
            || std::count(group.m_constraintActions.begin(),
                group.m_constraintActions.end(),
                valueDependency->second->handle) != 1)
            return fail("dimension constraint node value edge is not a unique typed group action");
        const auto target = sourceByHandle.find(
            valueDependency->second->m_dependencyHandle);
        if (target == sourceByHandle.end()
            || target->second->m_recordName != "ACDBASSOCVARIABLE"
            || !target->second->m_associativeVariableFieldsParsed
            || !target->second->m_associativeVariableWireComplete
            || !target->second->m_variableValueParsed
            || !dimensionNodeVariableHandles.insert(
                target->second->handle).second)
            return fail("dimension value dependency target is not a typed associative variable");
        ++valueNodesBound;
    }
    if (dimensionNodesBound != sourceDependencies.size()
        || valueNodesBound != sourceDependencies.size()
        || dimensionNodeValueDependencyHandles.size()
            != sourceDependencies.size()
        || dimensionNodeVariableHandles.size() != sourceDependencies.size())
        return fail("dimension constraint node/dependency closure count changed");

    const auto sameCoord = [](const DRW_Coord& left,
                              const DRW_Coord& right) {
        return std::memcmp(&left.x, &right.x, sizeof(double)) == 0
            && std::memcmp(&left.y, &right.y, sizeof(double)) == 0
            && std::memcmp(&left.z, &right.z, sizeof(double)) == 0;
    };
    const auto sameConstraintNode = [&sameCoord](
            const DRW_AssociativeConstraintNode& left,
            const DRW_AssociativeConstraintNode& right) {
        return left.m_className == right.m_className
            && left.m_nodeId == right.m_nodeId
            && left.m_connections == right.m_connections
            && left.m_dataKind == right.m_dataKind
            && left.m_ownerId == right.m_ownerId
            && left.m_isImplied == right.m_isImplied
            && left.m_hasActiveFlag == right.m_hasActiveFlag
            && left.m_isActive == right.m_isActive
            && left.m_hasDatumLineIndex == right.m_hasDatumLineIndex
            && left.m_datumLineIndex == right.m_datumLineIndex
            && left.m_hasGeometryDependency
                == right.m_hasGeometryDependency
            && left.m_geometryDependencyCode
                == right.m_geometryDependencyCode
            && left.m_geometryDependencyHandle
                == right.m_geometryDependencyHandle
            && left.m_hasValueDependencyHandle
                == right.m_hasValueDependencyHandle
            && left.m_valueDependencyCode == right.m_valueDependencyCode
            && left.m_valueDependencyHandle
                == right.m_valueDependencyHandle
            && left.m_hasDimensionDependencyHandle
                == right.m_hasDimensionDependencyHandle
            && left.m_dimensionDependencyCode
                == right.m_dimensionDependencyCode
            && left.m_dimensionDependencyHandle
                == right.m_dimensionDependencyHandle
            && left.m_geometryNodeId == right.m_geometryNodeId
            && left.m_hasPoint == right.m_hasPoint
            && sameCoord(left.m_point, right.m_point)
            && sameCoord(left.m_center, right.m_center)
            && sameCoord(left.m_normal, right.m_normal)
            && sameCoord(left.m_direction, right.m_direction)
            && left.m_isRay == right.m_isRay
            && left.m_radius == right.m_radius
            && left.m_startParameter == right.m_startParameter
            && left.m_endParameter == right.m_endParameter
            && left.m_directionType == right.m_directionType
            && left.m_radiusDiameterMode == right.m_radiusDiameterMode
            && left.m_hasDistance == right.m_hasDistance
            && sameCoord(left.m_distance, right.m_distance)
            && left.m_hasReserved == right.m_hasReserved
            && left.m_reserved == right.m_reserved
            && sameCoord(left.m_startPoint, right.m_startPoint)
            && sameCoord(left.m_endPoint, right.m_endPoint)
            && left.m_pointType == right.m_pointType
            && left.m_pointIndex == right.m_pointIndex
            && left.m_curveNodeId == right.m_curveNodeId
            && left.m_classDataParsed == right.m_classDataParsed
            && left.m_hasRigidSetReservedFlag
                == right.m_hasRigidSetReservedFlag
            && left.m_rigidSetReservedFlag == right.m_rigidSetReservedFlag
            && left.m_hasRigidSetTransform == right.m_hasRigidSetTransform
            && left.m_rigidSetTransform == right.m_rigidSetTransform
            && left.m_rigidSetGeometryIds == right.m_rigidSetGeometryIds;
    };
    const auto sameConstraintGroup = [&sameCoord, &sameConstraintNode](
            const DRW_AssociativeObject& expected,
            const DRW_AssociativeObject& actual) {
        if (expected.handle != actual.handle
            || expected.parentHandle != actual.parentHandle
            || expected.reactorHandles != actual.reactorHandles
            || expected.m_recordName != actual.m_recordName
            || expected.m_classVersion != actual.m_classVersion
            || expected.m_constraintGroupBodyParsed
                != actual.m_constraintGroupBodyParsed
            || actual.m_constraintGroupVersion != 2
            || expected.m_constraintGroupFlag != actual.m_constraintGroupFlag
            || expected.m_constraintGroupReference
                != actual.m_constraintGroupReference
            || expected.m_constraintActionCount
                != actual.m_constraintActionCount
            || expected.m_constraintActionsParsed
                != actual.m_constraintActionsParsed
            || expected.m_constraintActions != actual.m_constraintActions
            || expected.m_constraintNextNodeIdRead
                != actual.m_constraintNextNodeIdRead
            || expected.m_constraintNextNodeId
                != actual.m_constraintNextNodeId
            || expected.m_constraintNodeCount
                != actual.m_constraintNodeCount
            || expected.m_constraintNodesParsed
                != actual.m_constraintNodesParsed
            || expected.m_constraintNodes.size()
                != actual.m_constraintNodes.size()
            || expected.m_status != actual.m_status
            || expected.m_geometryStatus != actual.m_geometryStatus
            || expected.m_owningNetworkHandle
                != actual.m_owningNetworkHandle
            || expected.m_actionBodyHandle != actual.m_actionBodyHandle
            || expected.m_actionIndex != actual.m_actionIndex
            || expected.m_maxDependencyIndex
                != actual.m_maxDependencyIndex
            || expected.m_constraintGroupVersion != 0)
            return false;
        for (std::size_t index = 0u;
             index < expected.m_constraintWorkplane.size(); ++index)
            if (!sameCoord(expected.m_constraintWorkplane[index],
                           actual.m_constraintWorkplane[index]))
                return false;
        for (std::size_t index = 0u;
             index < expected.m_constraintNodes.size(); ++index)
            if (!sameConstraintNode(expected.m_constraintNodes[index],
                                    actual.m_constraintNodes[index]))
                return false;
        return true;
    };

    const auto runOutputEncoding = [&](bool binary) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-assocdependency-physical-"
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
            "existing physical dependency destination\n";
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
                return fail("could not seed physical dependency destination sentinel");
        }
        class LateDependencyMutation final : public dx_iface {
        public:
            bool failAfterObjects{false};
            bool mutateAfterObjects{false};
            std::uint32_t targetBody{0u};
            bool mutateConstraintNodeAfterObjects{false};
            std::uint32_t targetConstraintGroup{0u};
            std::size_t targetConstraintNode{0u};
            bool mutateValueDependencyAfterObjects{false};
            std::uint32_t targetValueDependency{0u};
            void writeObjects() override {
                dx_iface::writeObjects();
                if (cData == nullptr)
                    return;
                if (failAfterObjects) {
                    failAfterObjects = false;
                    throw std::bad_alloc();
                }
                if (mutateAfterObjects) {
                    for (DRW_AssociativeObject& object :
                         cData->dwgAssociativeObjects) {
                        if (object.handle == targetBody
                            && (object.m_recordName
                                    == "ASSOCDIMDEPENDENCYBODY"
                                || object.m_recordName
                                    == "ACDBASSOCDIMDEPENDENCYBODY")) {
                            object.name += " late mutation";
                            break;
                        }
                    }
                }
                if (mutateConstraintNodeAfterObjects) {
                    for (DRW_AssociativeObject& object :
                         cData->dwgAssociativeObjects) {
                        if (object.handle == targetConstraintGroup
                            && object.m_recordName
                                == "ACDBASSOC2DCONSTRAINTGROUP"
                            && targetConstraintNode
                                < object.m_constraintNodes.size()) {
                            ++object.m_constraintNodes[
                                targetConstraintNode].m_nodeId;
                            break;
                        }
                    }
                }
                if (mutateValueDependencyAfterObjects) {
                    for (DRW_AssociativeObject& object :
                         cData->dwgAssociativeObjects) {
                        if (object.handle != targetValueDependency
                            || object.m_recordName
                                != "ACDBASSOCVALUEDEPENDENCY")
                            continue;
                        if (object.m_valueDependencyValueCode == 90)
                            ++object.m_valueDependencyValueInt32;
                        else if (object.m_valueDependencyValueCode == 40)
                            object.m_valueDependencyValueReal += 1.0;
                        break;
                    }
                }
            }
        } writer;
        const DRW_AssociativeObject& firstBody =
            *sourceBodies.begin()->second;
        const UTF8STRING originalName = firstBody.name;
        writer.targetBody = firstBody.handle;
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
            return fail("late physical dependency/body mutation did not refuse atomically");
        const auto restored = std::find_if(
            source.dwgAssociativeObjects.begin(),
            source.dwgAssociativeObjects.end(),
            [&firstBody](const DRW_AssociativeObject& object) {
                return object.handle == firstBody.handle;
            });
        if (restored == source.dwgAssociativeObjects.end())
            return fail("physical dependency/body mutation target disappeared");
        restored->name = originalName;
        writer.mutateAfterObjects = false;
        if (!exportPartial())
            return fail("corrected physical dependency graph could not retry on the same adapter");

        if (sourceGroups.begin()->second->m_constraintNodes.empty())
            return fail("physical constraint group has no typed nodes to mutate");
        const DRW_AssociativeObject& firstGroup = *sourceGroups.begin()->second;
        const std::int32_t originalNodeId =
            firstGroup.m_constraintNodes.front().m_nodeId;
        if (originalNodeId == std::numeric_limits<std::int32_t>::max())
            return fail("physical constraint node ID cannot be safely mutated");
        {
            std::ofstream existing(outputPath,
                                   std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not reseed physical group refusal sentinel");
        }
        writer.targetConstraintGroup = firstGroup.handle;
        writer.targetConstraintNode = 0u;
        writer.mutateConstraintNodeAfterObjects = true;
        if (exportPartial() || !destinationEquals(sentinel))
            return fail("late physical constraint-node mutation did not refuse atomically");
        const auto restoredGroup = std::find_if(
            source.dwgAssociativeObjects.begin(),
            source.dwgAssociativeObjects.end(),
            [&firstGroup](const DRW_AssociativeObject& object) {
                return object.handle == firstGroup.handle;
            });
        if (restoredGroup == source.dwgAssociativeObjects.end()
            || restoredGroup->m_constraintNodes.empty())
            return fail("physical constraint-group mutation target disappeared");
        restoredGroup->m_constraintNodes.front().m_nodeId = originalNodeId;
        writer.mutateConstraintNodeAfterObjects = false;
        if (!exportPartial())
            return fail("corrected physical constraint group could not retry on the same adapter");

        const std::uint32_t valueDependencyHandle =
            *dimensionNodeValueDependencyHandles.begin();
        DRW_AssociativeObject* valueDependency = nullptr;
        for (DRW_AssociativeObject& object : source.dwgAssociativeObjects)
            if (object.handle == valueDependencyHandle
                && object.m_recordName == "ACDBASSOCVALUEDEPENDENCY") {
                valueDependency = &object;
                break;
            }
        if (valueDependency == nullptr
            || (valueDependency->m_valueDependencyValueCode != 40
                && valueDependency->m_valueDependencyValueCode != 90))
            return fail("physical constraint value dependency is unavailable for mutation control");
        const double originalValueReal =
            valueDependency->m_valueDependencyValueReal;
        const std::int32_t originalValueInt32 =
            valueDependency->m_valueDependencyValueInt32;
        if (valueDependency->m_valueDependencyValueCode == 90
            && originalValueInt32 == std::numeric_limits<std::int32_t>::max())
            return fail("physical constraint integer value cannot be safely mutated");
        {
            std::ofstream existing(outputPath,
                                   std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not reseed physical value dependency refusal sentinel");
        }
        writer.targetValueDependency = valueDependencyHandle;
        writer.mutateValueDependencyAfterObjects = true;
        if (exportPartial() || !destinationEquals(sentinel))
            return fail("late physical value-dependency mutation did not refuse atomically");
        valueDependency->m_valueDependencyValueReal = originalValueReal;
        valueDependency->m_valueDependencyValueInt32 = originalValueInt32;
        writer.mutateValueDependencyAfterObjects = false;
        if (!exportPartial())
            return fail("corrected physical value dependency could not retry on the same adapter");

        {
            std::ofstream existing(outputPath,
                                   std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not seed physical callback allocation sentinel");
        }
        writer.failAfterObjects = true;
        if (exportPartial() || !destinationEquals(sentinel))
            return fail("physical OBJECTS callback bad_alloc did not roll back destination");
        if (!exportPartial())
            return fail("physical associative graph did not retry after callback bad_alloc");

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1024)
            return fail("physical dependency DXF did not reimport as AC1024");
        AssocByHandle outputByHandle;
        std::map<std::string, const DRW_AssociativeObject*> outputBodies;
        std::map<std::string, const DRW_AssociativeObject*> outputDependencies;
        std::map<std::uint32_t, const DRW_AssociativeObject*>
            outputValueDependencies;
        std::map<std::uint32_t, const DRW_AssociativeObject*>
            outputVariables;
        std::map<std::uint32_t, const DRW_Entity*> outputDimensions;
        if (!indexAssociative(output.associativeObjects, outputByHandle)
            || !indexDimensions(output, outputDimensions))
            return fail("physical dependency output handles are ambiguous");
        for (const DRW_AssociativeObject& object : output.associativeObjects) {
            if (object.m_recordName == "ASSOCDIMDEPENDENCYBODY") {
                if (!object.m_dimensionDependencyBodyParsed
                    || !outputBodies.emplace(object.name, &object).second)
                    return fail("physical output dimension bodies are not typed or unique");
            } else if (object.m_recordName == "ACDBASSOCDEPENDENCY") {
                const auto body = outputByHandle.find(
                    object.m_dependencyBodyHandle);
                if (!object.m_dependencyFieldsParsed
                    || !object.m_dependencyWireComplete
                    || body == outputByHandle.end()
                    || body->second->m_recordName
                        != "ASSOCDIMDEPENDENCYBODY"
                    || !outputDependencies.emplace(
                        body->second->name, &object).second)
                    return fail("physical output dependencies are not typed or uniquely paired");
            } else if (object.m_recordName
                           == "ACDBASSOCVALUEDEPENDENCY") {
                if (!object.m_dependencyWireComplete
                    || !object.m_valueDependencyFieldsParsed
                    || !outputValueDependencies.emplace(
                        object.handle, &object).second)
                    return fail("physical output value dependencies are not typed or unique");
            } else if (object.m_recordName == "ACDBASSOCVARIABLE") {
                if (!object.m_associativeVariableFieldsParsed
                    || !object.m_variableValueParsed
                    || !outputVariables.emplace(object.handle, &object).second) {
                    std::cerr << "output variable handle=" << object.handle
                              << " parsed="
                              << object.m_associativeVariableFieldsParsed
                              << " value=" << object.m_variableValueParsed
                              << " code=" << object.m_variableValueCode
                              << " kind=" << static_cast<int>(
                                  object.m_variableValueKind)
                              << " name=" << object.m_variableName << '\n';
                    return fail("physical output associative variables are not typed or unique");
                }
            }
        }
        if (outputBodies.size() != sourceBodies.size()
            || outputDependencies.size() != sourceDependencies.size())
            return fail("physical dependency/body counts changed on readback");

        std::size_t verifiedPairs = 0u;
        std::set<std::uint32_t> outputDimensionNodeValueDependencyHandles;
        std::set<std::uint32_t> outputDimensionNodeVariableHandles;
        for (const auto& entry : sourceDependencies) {
            const DRW_AssociativeObject& expectedDependency = *entry.second;
            const DRW_AssociativeObject& expectedBody =
                *sourceByHandle.at(
                    expectedDependency.m_dependencyBodyHandle);
            const auto actualBodyEntry = outputBodies.find(entry.first);
            const auto actualDependencyEntry =
                outputDependencies.find(entry.first);
            if (actualBodyEntry == outputBodies.end()
                || actualDependencyEntry == outputDependencies.end())
                return fail("physical source dependency/body identity is missing on readback");
            const DRW_AssociativeObject& actualBody =
                *actualBodyEntry->second;
            const DRW_AssociativeObject& actualDependency =
                *actualDependencyEntry->second;
            const DRW_AssociativeObject& expectedGroup = *sourceByHandle.at(
                static_cast<std::uint32_t>(expectedDependency.parentHandle));
            const auto expectedNode = std::find_if(
                expectedGroup.m_constraintNodes.begin(),
                expectedGroup.m_constraintNodes.end(),
                [&expectedDependency](
                    const DRW_AssociativeConstraintNode& node) {
                    return node.m_hasDimensionDependencyHandle
                        && node.m_dimensionDependencyHandle
                            == expectedDependency.handle;
                });
            if (expectedNode == expectedGroup.m_constraintNodes.end())
                return fail("physical source dimension node disappeared before output readback");
            const auto expectedValueDependency = sourceByHandle.find(
                static_cast<std::uint32_t>(
                    expectedNode->m_valueDependencyHandle));
            if (expectedValueDependency == sourceByHandle.end())
                return fail("physical source value dependency disappeared before output readback");
            const auto actualValueDependency = outputValueDependencies.find(
                expectedValueDependency->second->handle);
            if (actualValueDependency == outputValueDependencies.end())
                return fail("physical output value dependency is missing or untyped");
            const DRW_AssociativeObject& expectedVariable =
                *sourceByHandle.at(
                    expectedValueDependency->second->m_dependencyHandle);
            const auto actualVariable = outputVariables.find(
                expectedVariable.handle);
            if (actualVariable == outputVariables.end()
                || !outputDimensionNodeValueDependencyHandles.insert(
                    actualValueDependency->second->handle).second
                || !outputDimensionNodeVariableHandles.insert(
                    actualVariable->second->handle).second
                || actualValueDependency->second->parentHandle
                    != expectedValueDependency->second->parentHandle
                || actualValueDependency->second->m_dependencyHandle
                    != expectedValueDependency->second->m_dependencyHandle
                || actualValueDependency->second->m_valueDependencyClassVersion
                    != expectedValueDependency->second->m_valueDependencyClassVersion
                || actualValueDependency->second->m_valueDependencyName
                    != expectedValueDependency->second->m_valueDependencyName
                || actualValueDependency->second->m_valueDependencyValueCode
                    != expectedValueDependency->second->m_valueDependencyValueCode
                || actualValueDependency->second->m_valueDependencyValueKind
                    != expectedValueDependency->second->m_valueDependencyValueKind
                || actualValueDependency->second->m_valueDependencyValueReal
                    != expectedValueDependency->second->m_valueDependencyValueReal
                || actualValueDependency->second->m_valueDependencyValueInt32
                    != expectedValueDependency->second->m_valueDependencyValueInt32
                || actualVariable->second->m_variableName
                    != expectedVariable.m_variableName
                || actualVariable->second->m_variableExpression
                    != expectedVariable.m_variableExpression
                || actualVariable->second->m_variableEvaluator
                    != expectedVariable.m_variableEvaluator
                || actualVariable->second->m_variableDescription
                    != expectedVariable.m_variableDescription
                || actualVariable->second->m_variableValueCode
                    != expectedVariable.m_variableValueCode
                || actualVariable->second->m_variableValueKind
                    != expectedVariable.m_variableValueKind
                || actualVariable->second->m_variableValueReal
                    != expectedVariable.m_variableValueReal
                || actualVariable->second->m_variableValueInt32
                    != expectedVariable.m_variableValueInt32)
                return fail("physical value dependency or associative variable fields changed on readback");
            if (actualBody.name != expectedBody.name
                || actualBody.m_dependencyBodyVersion
                    != expectedBody.m_dependencyBodyVersion
                || actualBody.m_dimBaseVersion != expectedBody.m_dimBaseVersion
                || actualBody.m_classVersion != expectedBody.m_classVersion
                || actualBody.parentHandle != actualDependency.handle
                || actualDependency.m_recordName != "ACDBASSOCDEPENDENCY"
                || actualDependency.m_classVersion
                    != expectedDependency.m_classVersion
                || actualDependency.m_status != expectedDependency.m_status
                || actualDependency.m_dependencyFieldsParsed
                    != expectedDependency.m_dependencyFieldsParsed
                || actualDependency.m_dependencyWireComplete
                    != expectedDependency.m_dependencyWireComplete
                || actualDependency.m_dependencyIsRead
                    != expectedDependency.m_dependencyIsRead
                || actualDependency.m_dependencyIsWrite
                    != expectedDependency.m_dependencyIsWrite
                || actualDependency.m_dependencyIsAttachedToObject
                    != expectedDependency.m_dependencyIsAttachedToObject
                || actualDependency.m_dependencyIsDelegatingToOwningAction
                    != expectedDependency.m_dependencyIsDelegatingToOwningAction
                || actualDependency.m_dependencyOrder
                    != expectedDependency.m_dependencyOrder
                || actualDependency.m_dependencyNamePresent
                    != expectedDependency.m_dependencyNamePresent
                || actualDependency.m_dependencyName
                    != expectedDependency.m_dependencyName
                || actualDependency.m_dependencyBodyId
                    != expectedDependency.m_dependencyBodyId
                || actualDependency.m_dependencyBodyHandle
                    != actualBody.handle
                || actualDependency.m_readDependencyHandle != 0u
                || actualDependency.m_dependencyNodeHandle != 0u
                || actualDependency.m_writeDependencyHandle != 0u)
                return fail("physical dependency/body fields or pair references changed on readback");

            const auto sourceGroup = sourceByHandle.find(
                static_cast<std::uint32_t>(expectedDependency.parentHandle));
            const auto actualGroup = outputByHandle.find(
                static_cast<std::uint32_t>(actualDependency.parentHandle));
            if (sourceGroup == sourceByHandle.end()
                || actualGroup == outputByHandle.end()
                || sourceGroup->second->m_recordName
                    != "ACDBASSOC2DCONSTRAINTGROUP"
                || actualGroup->second->m_recordName
                    != "ACDBASSOC2DCONSTRAINTGROUP"
                || std::count(actualGroup->second->m_constraintActions.begin(),
                    actualGroup->second->m_constraintActions.end(),
                    actualDependency.handle) != 1) {
                std::cerr << "dependency group readback: source-group="
                          << (sourceGroup == sourceByHandle.end()
                              ? 0u : sourceGroup->first)
                          << " output-group="
                          << (actualGroup == outputByHandle.end()
                              ? 0u : actualGroup->first)
                          << " dependency=" << actualDependency.handle;
                if (sourceGroup != sourceByHandle.end())
                    std::cerr << " source-type="
                              << sourceGroup->second->m_recordName
                              << " source-actions="
                              << sourceGroup->second->m_constraintActions.size();
                if (actualGroup != outputByHandle.end())
                    std::cerr << " output-type="
                              << actualGroup->second->m_recordName
                              << " parsed="
                              << actualGroup->second->m_constraintGroupBodyParsed
                              << "/"
                              << actualGroup->second->m_constraintActionsParsed
                              << " actions="
                              << actualGroup->second->m_constraintActions.size()
                              << " matching="
                              << std::count(
                                  actualGroup->second->m_constraintActions.begin(),
                                  actualGroup->second->m_constraintActions.end(),
                                  actualDependency.handle);
                std::cerr << '\n';
                return fail("physical constraint-group owner/action role changed on readback");
            }
            if (!sameConstraintGroup(*sourceGroup->second,
                                     *actualGroup->second))
                return fail("physical constraint-group fields or inline node bodies changed on fresh readback");

            const auto actualDimension = outputDimensions.find(
                actualDependency.m_dependencyHandle);
            if (actualDimension == outputDimensions.end()
                || !isDimension(actualDimension->second)
                || std::count(actualDimension->second->reactorHandles.begin(),
                    actualDimension->second->reactorHandles.end(),
                    actualDependency.handle) != 1)
                return fail("physical dimension target or reactor backlink changed on readback");
            ++verifiedPairs;
        }
        if (verifiedPairs != 17u
            || outputDimensionNodeValueDependencyHandles.size() != 17u
            || outputDimensionNodeVariableHandles.size() != 17u)
            return fail("physical dependency/body readback did not close all 17 pairs");
        std::cerr << "Physical ACDBASSOCDEPENDENCY "
                  << (binary ? "binary" : "ASCII")
                  << " readback passed: 17 linked dependency/body pairs and all "
                  << sourceGroups.begin()->second->m_constraintNodes.size()
                  << " constraint nodes, group and dimension roles, atomic refusal and same-adapter retry.\n";
        return true;
    };
    return runOutputEncoding(false) && runOutputEncoding(true);
}

bool visualStyleRawCaptureLimitsFailClosed() {
    DRW_RawDxfObject raw;
    raw.name = "VISUALSTYLE";
    raw.handle = 0x5A7101u;
    raw.parentHandle = 0x5A7102u;
    raw.groups.emplace_back(2, UTF8STRING("Generated style"));
    raw.groups.emplace_back(90, static_cast<std::int32_t>(3));
    raw.rawValues.emplace_back("Generated style");
    raw.rawValues.emplace_back("3");
    const std::size_t expectedBytes = sizeof(DRW_RawDxfObject)
        + raw.name.size() + 1u
        + raw.groups.size() * sizeof(DRW_Variant)
        + raw.rawValues.size() * sizeof(UTF8STRING)
        + UTF8STRING("Generated style").size() + 1u
        + raw.rawValues[0].size() + 1u
        + raw.rawValues[1].size() + 1u
        + 2u * sizeof(void*);

    dx_data data;
    data.sourceFormat = dx_source_format::DXF;
    data.importGeneration = 1;
    data.visualStyleImport.generation = 1;
    dx_iface iface;
    iface.cData = &data;
    iface.addRawDxfObject(raw);
    if (data.rawVisualStyleCaptureFailed
        || data.rawVisualStyleObjects.size() != 1u
        || data.rawVisualStyleRetainedRecords != 1u
        || data.rawVisualStyleRawGroups != raw.groups.size()
        || data.rawVisualStyleRetainedBytes != expectedBytes
        || data.visualStyleImport.rawGroupCount != raw.groups.size()
        || data.visualStyleImport.rawRetainedBytes != expectedBytes) {
        return fail("VISUALSTYLE raw companion was not bounded and accounted");
    }

    const auto rejected = [&raw](const std::string& label,
                                 std::size_t retainedBytes,
                                 std::size_t retainedRecords,
                                 std::size_t rawGroups,
                                 bool verifyExport) {
        dx_data rejectedData;
        rejectedData.sourceFormat = dx_source_format::DXF;
        rejectedData.importGeneration = 1;
        rejectedData.visualStyleImport.generation = 1;
        rejectedData.rawVisualStyleRetainedBytes = retainedBytes;
        rejectedData.rawVisualStyleRetainedRecords = retainedRecords;
        rejectedData.rawVisualStyleRawGroups = rawGroups;
        dx_iface rejectedIface;
        rejectedIface.cData = &rejectedData;
        rejectedIface.addRawDxfObject(raw);
        if (!rejectedData.rawVisualStyleCaptureFailed
            || !rejectedData.visualStyleImport.resourceLimitExceeded
            || rejectedData.visualStyleImport.captureFailed
            || !rejectedData.rawVisualStyleObjects.empty())
            return fail("VISUALSTYLE " + label + " limit did not refuse copy");
        if (!verifyExport)
            return true;

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-visual-style-raw-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("VISUALSTYLE guard output path unexpectedly exists");
        if (rejectedIface.fileExport(output.string(), DRW::AC1027, false,
                                     &rejectedData, true))
            return fail("export passed after VISUALSTYLE raw capture rejection");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected VISUALSTYLE capture published a DXF");
    };

    if (!rejected("bytes", DRW::kMaxDxfBinaryPayloadBytes, 0u, 0u, true)
        || !rejected("records", 0u, 100000u, 0u, false)
        || !rejected("groups", 0u, 0u, 4000000u, false))
        return false;
    return true;
}

bool dictionaryDefaultRawCaptureLimitsFailClosed() {
    DRW_RawDxfObject dictionaryWithDefault;
    dictionaryWithDefault.name = "DICTIONARYWDFLT";
    dictionaryWithDefault.handle = 0x5A7201u;
    dictionaryWithDefault.parentHandle = 0x5A7202u;
    dictionaryWithDefault.groups.emplace_back(100,
                                                UTF8STRING("AcDbDictionary"));
    dictionaryWithDefault.groups.emplace_back(340, UTF8STRING("11"));
    dictionaryWithDefault.rawValues.emplace_back("AcDbDictionary");
    dictionaryWithDefault.rawValues.emplace_back("11");

    DRW_RawDxfObject placeholder;
    placeholder.name = "ACDBPLACEHOLDER";
    placeholder.handle = 0x5A7203u;
    placeholder.parentHandle = 0x5A7201u;
    placeholder.groups.emplace_back(330, UTF8STRING("5A7201"));
    placeholder.rawValues.emplace_back("5A7201");

    const auto retainedBytes = [](const DRW_RawDxfObject& raw) {
        std::size_t bytes = sizeof(DRW_RawDxfObject)
            + raw.name.size() + 1u
            + raw.groups.size() * sizeof(DRW_Variant)
            + raw.rawValues.size() * sizeof(UTF8STRING);
        for (const DRW_Variant& value : raw.groups) {
            if (value.type() == DRW_Variant::STRING && value.c_str() != nullptr)
                bytes += std::char_traits<char>::length(value.c_str()) + 1u;
        }
        for (const UTF8STRING& value : raw.rawValues)
            bytes += value.size() + 1u;
        return bytes + 2u * sizeof(void*);
    };
    const std::size_t expectedBytes = retainedBytes(dictionaryWithDefault)
        + retainedBytes(placeholder);

    dx_data captured;
    captured.sourceFormat = dx_source_format::DXF;
    captured.importGeneration = 1;
    captured.dictionaryDefaultImport.generation = 1;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addRawDxfObject(dictionaryWithDefault);
    captureIface.addRawDxfObject(placeholder);
    if (captured.rawDictionaryDefaultCaptureFailed
        || captured.rawDictionaryWithDefaults.size() != 1u
        || captured.rawPlaceholders.size() != 1u
        || captured.rawDictionaryDefaultRetainedRecords != 2u
        || captured.rawDictionaryDefaultRawGroups
            != dictionaryWithDefault.groups.size() + placeholder.groups.size()
        || captured.rawDictionaryDefaultRetainedBytes != expectedBytes
        || captured.dictionaryDefaultImport.rawCallbacks != 2u
        || captured.dictionaryDefaultImport.rawGroupCount
            != dictionaryWithDefault.groups.size() + placeholder.groups.size()
        || captured.dictionaryDefaultImport.retainedBytes != expectedBytes)
        return fail("dictionary-default raw companions were not bounded and accounted");

    const auto rejected = [](const std::string& label,
                             std::size_t retainedBytes,
                             std::size_t retainedRecords,
                             std::size_t rawGroups,
                             bool verifyExport) {
        DRW_RawDxfObject raw;
        raw.name = "DICTIONARYWDFLT";
        raw.handle = 0x5A7210u;
        raw.parentHandle = 0x5A7211u;
        raw.groups.emplace_back(340, UTF8STRING("11"));
        dx_data data;
        data.sourceFormat = dx_source_format::DXF;
        data.importGeneration = 1;
        data.dictionaryDefaultImport.generation = 1;
        data.rawDictionaryDefaultRetainedBytes = retainedBytes;
        data.rawDictionaryDefaultRetainedRecords = retainedRecords;
        data.rawDictionaryDefaultRawGroups = rawGroups;
        dx_iface iface;
        iface.cData = &data;
        iface.addRawDxfObject(raw);
        if (!data.rawDictionaryDefaultCaptureFailed
            || data.rawDictionaryWithDefaults.size() != 0u
            || data.rawPlaceholders.size() != 0u)
            return fail("dictionary-default " + label + " limit did not refuse copy");
        const bool isResourceLimit = label != "stale-generation";
        if (isResourceLimit
            && (!data.dictionaryDefaultImport.resourceLimitExceeded
                || data.dictionaryDefaultImport.captureFailed))
            return fail("dictionary-default " + label
                        + " limit was not classified as a resource refusal");
        if (!isResourceLimit
            && !data.dictionaryDefaultImport.captureFailed)
            return fail("stale dictionary-default capture was not classified as incomplete");
        if (!verifyExport)
            return true;

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dictionary-default-raw-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("dictionary-default guard output path unexpectedly exists");
        if (iface.fileExport(output.string(), DRW::AC1027, false, &data, true))
            return fail("export passed after dictionary-default raw capture rejection");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected dictionary-default capture published a DXF");
    };

    if (!rejected("bytes", DRW::kMaxDxfBinaryPayloadBytes, 0u, 0u, true)
        || !rejected("records", 0u, 100000u, 0u, false)
        || !rejected("groups", 0u, 0u, 4000000u, false))
        return false;

    dx_data stale;
    stale.sourceFormat = dx_source_format::DXF;
    stale.importGeneration = 2;
    stale.dictionaryDefaultImport.generation = 1;
    dx_iface staleIface;
    staleIface.cData = &stale;
    staleIface.addRawDxfObject(dictionaryWithDefault);
    stale.dictionaryDefaultImport.generation = 2;
    staleIface.addRawDxfObject(dictionaryWithDefault);
    if (!stale.rawDictionaryDefaultCaptureFailed
        || !stale.dictionaryDefaultImport.captureFailed
        || !stale.rawDictionaryWithDefaults.empty())
        return fail("stale dictionary-default capture did not remain sticky on retry");
    return true;
}

bool dictionaryDefaultTypedCaptureLimitsFailClosed() {
    constexpr std::size_t kMaxRecords = 100000u;
    constexpr std::size_t kMaxItems = 1000000u;
    const std::size_t kMaxBytes = DRW::kMaxDxfBinaryPayloadBytes;

    DRW_DictionaryWithDefault dictionary;
    dictionary.name = "generated-dictionary-with-default";
    dictionary.handle = 0x5A7401u;
    dictionary.parentHandle = 0x5A7402u;
    dictionary.reactorHandles.push_back(0x5A7403u);
    dictionary.m_entries.push_back({"generated-default-a", 0x5A7411u});
    dictionary.m_entries.push_back({"generated-default-b", 0x5A7412u});

    DRW_AcDbPlaceholder placeholder;
    placeholder.name = "generated-placeholder";
    placeholder.handle = 0x5A7421u;
    placeholder.parentHandle = dictionary.handle;
    placeholder.reactorHandles.push_back(0x5A7422u);

    // The source records intentionally leave appData, extData and pending
    // reference vectors empty; account for every populated dynamic member.
    const auto tableEntryBytes = [](const DRW_TableEntry& entry) {
        return entry.name.size() + 1u
            + entry.reactorHandles.size() * sizeof(std::uint32_t);
    };
    const std::size_t dictionaryBytes = sizeof(DRW_DictionaryWithDefault)
        + tableEntryBytes(dictionary)
        + dictionary.m_entries.size() * sizeof(DRW_Dictionary::Entry)
        + dictionary.m_entries[0].m_name.size() + 1u
        + dictionary.m_entries[1].m_name.size() + 1u
        + 2u * sizeof(void*);
    const std::size_t placeholderBytes = sizeof(DRW_AcDbPlaceholder)
        + tableEntryBytes(placeholder)
        + 2u * sizeof(void*);
    const std::size_t totalBytes = dictionaryBytes + placeholderBytes;
    const std::size_t dictionaryItems = dictionary.m_entries.size();

    dx_data captured;
    captured.sourceFormat = dx_source_format::DXF;
    captured.importGeneration = 1u;
    captured.dictionaryDefaultImport.generation = 1u;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addDictionaryWithDefault(dictionary);
    captureIface.addAcDbPlaceholder(placeholder);
    if (captured.dictionaryDefaultTypedCaptureFailed
        || captured.dictionaryWithDefaults.size() != 1u
        || captured.placeholders.size() != 1u
        || captured.dictionaryDefaultTypedRetainedRecords != 2u
        || captured.dictionaryDefaultTypedRetainedItems != dictionaryItems
        || captured.dictionaryDefaultTypedRetainedBytes != totalBytes
        || captured.dictionaryDefaultImport.captureFailed
        || captured.dictionaryDefaultImport.resourceLimitExceeded)
        return fail("typed dictionary-default callbacks were not bounded and accounted");

    DRW_DictionaryWithDefault mutatedDictionary = dictionary;
    DRW_AcDbPlaceholder mutatedPlaceholder = placeholder;
    mutatedDictionary.name = "mutated-dictionary";
    mutatedDictionary.m_entries[0].m_name = "mutated-entry";
    mutatedPlaceholder.name = "mutated-placeholder";
    mutatedPlaceholder.reactorHandles[0] = 0x5A74FFu;
    if (captured.dictionaryWithDefaults.front().name
            != "generated-dictionary-with-default"
        || captured.dictionaryWithDefaults.front().m_entries[0].m_name
            != "generated-default-a"
        || captured.placeholders.front().name != "generated-placeholder"
        || captured.placeholders.front().reactorHandles.front() != 0x5A7422u)
        return fail("typed dictionary-default callback did not retain deep copies");

    dx_data exact;
    exact.sourceFormat = dx_source_format::DXF;
    exact.importGeneration = 1u;
    exact.dictionaryDefaultImport.generation = 1u;
    exact.dictionaryDefaultTypedRetainedRecords = kMaxRecords - 2u;
    exact.dictionaryDefaultTypedRetainedItems = kMaxItems - dictionaryItems;
    exact.dictionaryDefaultTypedRetainedBytes = kMaxBytes - totalBytes;
    dx_iface exactIface;
    exactIface.cData = &exact;
    exactIface.addDictionaryWithDefault(dictionary);
    exactIface.addAcDbPlaceholder(placeholder);
    if (exact.dictionaryDefaultTypedCaptureFailed
        || exact.dictionaryDefaultTypedRetainedRecords != kMaxRecords
        || exact.dictionaryDefaultTypedRetainedItems != kMaxItems
        || exact.dictionaryDefaultTypedRetainedBytes != kMaxBytes
        || exact.dictionaryWithDefaults.size() != 1u
        || exact.placeholders.size() != 1u)
        return fail("typed dictionary-default exact aggregate limits were not admitted");

    dx_data records;
    records.sourceFormat = dx_source_format::DXF;
    records.importGeneration = 1u;
    records.dictionaryDefaultImport.generation = 1u;
    records.dictionaryDefaultTypedRetainedRecords = kMaxRecords - 1u;
    dx_iface recordsIface;
    recordsIface.cData = &records;
    recordsIface.addDictionaryWithDefault(dictionary);
    recordsIface.addAcDbPlaceholder(placeholder);
    if (!records.dictionaryDefaultTypedCaptureFailed
        || !records.dictionaryDefaultImport.resourceLimitExceeded
        || records.dictionaryDefaultImport.captureFailed
        || records.dictionaryWithDefaults.size() != 1u
        || !records.placeholders.empty()
        || records.dictionaryDefaultTypedRetainedRecords != kMaxRecords
        || records.dictionaryDefaultTypedRetainedItems != dictionaryItems
        || records.dictionaryDefaultTypedRetainedBytes != dictionaryBytes)
        return fail("typed dictionary-default record limit was not sticky and bounded");

    dx_data items;
    items.sourceFormat = dx_source_format::DXF;
    items.importGeneration = 1u;
    items.dictionaryDefaultImport.generation = 1u;
    items.dictionaryDefaultTypedRetainedItems = kMaxItems - dictionaryItems + 1u;
    dx_iface itemsIface;
    itemsIface.cData = &items;
    itemsIface.addDictionaryWithDefault(dictionary);
    itemsIface.addAcDbPlaceholder(placeholder);
    if (!items.dictionaryDefaultTypedCaptureFailed
        || !items.dictionaryDefaultImport.resourceLimitExceeded
        || items.dictionaryDefaultImport.captureFailed
        || !items.dictionaryWithDefaults.empty()
        || !items.placeholders.empty()
        || items.dictionaryDefaultTypedRetainedItems
            != kMaxItems - dictionaryItems + 1u
        || items.dictionaryDefaultTypedRetainedRecords != 0u
        || items.dictionaryDefaultTypedRetainedBytes != 0u)
        return fail("typed dictionary-default item limit was not sticky and bounded");

    dx_data bytes;
    bytes.sourceFormat = dx_source_format::DXF;
    bytes.importGeneration = 1u;
    bytes.dictionaryDefaultImport.generation = 1u;
    bytes.dictionaryDefaultTypedRetainedBytes = kMaxBytes - dictionaryBytes + 1u;
    dx_iface bytesIface;
    bytesIface.cData = &bytes;
    bytesIface.addDictionaryWithDefault(dictionary);
    bytesIface.addAcDbPlaceholder(placeholder);
    if (!bytes.dictionaryDefaultTypedCaptureFailed
        || !bytes.dictionaryDefaultImport.resourceLimitExceeded
        || bytes.dictionaryDefaultImport.captureFailed
        || !bytes.dictionaryWithDefaults.empty()
        || !bytes.placeholders.empty()
        || bytes.dictionaryDefaultTypedRetainedBytes
            != kMaxBytes - dictionaryBytes + 1u
        || bytes.dictionaryDefaultTypedRetainedRecords != 0u
        || bytes.dictionaryDefaultTypedRetainedItems != 0u)
        return fail("typed dictionary-default byte limit was not sticky and bounded");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dictionary-default-typed-limit-"
           + std::to_string(nonce) + ".dxf");
    if (std::filesystem::exists(output))
        return fail("typed dictionary-default guard output path unexpectedly exists");
    struct OutputCleanup {
        std::filesystem::path path;
        ~OutputCleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{output};
    const std::string sentinel = "existing destination must survive\n";
    {
        std::ofstream existing(output, std::ios::binary | std::ios::trunc);
        existing << sentinel;
        if (!existing)
            return fail("could not create typed dictionary-default destination sentinel");
    }
    std::ostringstream diagnostics;
    struct CerrRestore {
        std::streambuf* previous;
        explicit CerrRestore(std::streambuf* replacement)
            : previous(std::cerr.rdbuf(replacement)) {}
        ~CerrRestore() { std::cerr.rdbuf(previous); }
    };
    bool exported = false;
    {
        CerrRestore cerrRestore(diagnostics.rdbuf());
        exported = bytesIface.fileExport(
            output.string(), DRW::AC1027, false, &bytes, true);
    }
    if (exported
        || diagnostics.str().find(
            "DICTIONARYWDFLT/PLACEHOLDER typed capture incomplete or over budget")
            == std::string::npos)
        return fail("typed dictionary-default rejection did not stop at export preflight");
    std::ifstream preservedInput(output, std::ios::binary);
    const std::string preserved{
        std::istreambuf_iterator<char>(preservedInput),
        std::istreambuf_iterator<char>()};
    if (preserved != sentinel)
        return fail("typed dictionary-default refusal replaced the destination");

    dx_data stale;
    stale.sourceFormat = dx_source_format::DXF;
    stale.importGeneration = 2u;
    stale.dictionaryDefaultImport.generation = 1u;
    dx_iface staleIface;
    staleIface.cData = &stale;
    staleIface.addDictionaryWithDefault(dictionary);
    stale.dictionaryDefaultImport.generation = 2u;
    staleIface.addAcDbPlaceholder(placeholder);
    if (!stale.dictionaryDefaultTypedCaptureFailed
        || !stale.dictionaryDefaultImport.captureFailed
        || stale.dictionaryDefaultImport.resourceLimitExceeded
        || !stale.dictionaryWithDefaults.empty()
        || !stale.placeholders.empty()
        || stale.dictionaryDefaultTypedRetainedRecords != 0u
        || stale.dictionaryDefaultTypedRetainedItems != 0u
        || stale.dictionaryDefaultTypedRetainedBytes != 0u)
        return fail("stale typed dictionary-default capture was not sticky on retry");
    return true;
}

bool renderBackgroundSunRawCaptureLimitsFailClosed() {
    const auto makeRaw = [](const std::string& name, std::uint32_t handle) {
        DRW_RawDxfObject raw;
        raw.name = name;
        raw.handle = handle;
        raw.parentHandle = 0x5A7301u;
        raw.groups.emplace_back(100, UTF8STRING("AcDbObject"));
        raw.groups.emplace_back(1, UTF8STRING("generated carrier"));
        raw.rawValues.emplace_back("AcDbObject");
        raw.rawValues.emplace_back("generated carrier");
        raw.hasRawValues = true;
        return raw;
    };
    const std::array<DRW_RawDxfObject, 3> rawObjects{{
        makeRaw("RAPIDRTRENDERSETTINGS", 0x5A7311u),
        makeRaw("SOLID_BACKGROUND", 0x5A7312u),
        makeRaw("ACDBSUN", 0x5A7313u)}};
    const auto retainedBytes = [](const DRW_RawDxfObject& raw) {
        std::size_t bytes = sizeof(DRW_RawDxfObject)
            + raw.name.size() + 1u
            + raw.groups.size() * sizeof(DRW_Variant)
            + raw.rawValues.size() * sizeof(UTF8STRING);
        for (const DRW_Variant& value : raw.groups) {
            if (value.type() == DRW_Variant::STRING && value.c_str() != nullptr)
                bytes += std::char_traits<char>::length(value.c_str()) + 1u;
        }
        for (const UTF8STRING& value : raw.rawValues)
            bytes += value.size() + 1u;
        return bytes + 2u * sizeof(void*);
    };

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    std::size_t expectedBytes = 0;
    std::size_t expectedGroups = 0;
    for (const DRW_RawDxfObject& raw : rawObjects) {
        captureIface.addRawDxfObject(raw);
        expectedBytes += retainedBytes(raw);
        expectedGroups += raw.groups.size();
    }
    if (captured.rawRenderCompanionCaptureFailed
        || captured.rawRenderSettingsObjects.size() != 1u
        || captured.rawBackgroundObjects.size() != 1u
        || captured.rawSunObjects.size() != 1u
        || captured.rawRenderCompanionRetainedRecords != rawObjects.size()
        || captured.rawRenderCompanionRawGroups != expectedGroups
        || captured.rawRenderCompanionRetainedBytes != expectedBytes)
        return fail("RenderSettings/Background/SUN raw companions were not accounted");

    const auto rejected = [&makeRaw](const std::string& label,
                             std::size_t retainedBytes,
                             std::size_t retainedRecords,
                             std::size_t rawGroups) {
        const DRW_RawDxfObject raw = makeRaw("SOLIDBACKGROUND", 0x5A7321u);
        dx_data data;
        data.rawRenderCompanionRetainedBytes = retainedBytes;
        data.rawRenderCompanionRetainedRecords = retainedRecords;
        data.rawRenderCompanionRawGroups = rawGroups;
        dx_iface iface;
        iface.cData = &data;
        iface.addRawDxfObject(raw);
        if (!data.rawRenderCompanionCaptureFailed
            || !data.rawBackgroundObjects.empty()
            || !data.rawRenderSettingsObjects.empty()
            || !data.rawSunObjects.empty())
            return fail("render-companion " + label + " limit did not refuse copy");

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-render-companion-raw-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("render-companion guard output path unexpectedly exists");
        if (iface.fileExport(output.string(), DRW::AC1027, false, &data, true))
            return fail("export passed after render-companion raw capture rejection");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected render-companion capture published a DXF");
    };

    if (!rejected("bytes", DRW::kMaxDxfBinaryPayloadBytes, 0u, 0u)
        || !rejected("records", 0u, 100000u, 0u)
        || !rejected("groups", 0u, 0u, 4000000u))
        return false;

    const DRW_RawDxfObject cellStyleMap =
        makeRaw("CELLSTYLEMAP", 0x5A7531u);
    const std::size_t cellStyleMapBytes = retainedBytes(cellStyleMap);
    const std::size_t cellStyleMapGroups = cellStyleMap.groups.size();
    if (cellStyleMapBytes > DRW::kMaxDxfBinaryPayloadBytes / 2u
        || cellStyleMapGroups > 4000000u / 2u)
        return fail("generated raw CELLSTYLEMAP exact-budget witness exceeds its resource ceiling");
    dx_data cellStyleMapExact;
    cellStyleMapExact.sourceFormat = dx_source_format::DXF;
    cellStyleMapExact.rawSortTableStyleRetainedRecords = 99998u;
    cellStyleMapExact.rawSortTableStyleRawGroups =
        4000000u - 2u * cellStyleMapGroups;
    cellStyleMapExact.rawSortTableStyleRetainedBytes =
        DRW::kMaxDxfBinaryPayloadBytes - 2u * cellStyleMapBytes;
    dx_iface cellStyleMapExactIface;
    cellStyleMapExactIface.cData = &cellStyleMapExact;
    cellStyleMapExactIface.addRawDxfObject(cellStyleMap);
    if (cellStyleMapExact.rawSortTableStyleCaptureFailed
        || cellStyleMapExact.rawCellStyleMaps.size() != 1u
        || cellStyleMapExact.rawSortTableStyleRetainedRecords != 100000u
        || cellStyleMapExact.rawSortTableStyleRawGroups != 4000000u
        || cellStyleMapExact.rawSortTableStyleRetainedBytes
            != DRW::kMaxDxfBinaryPayloadBytes)
        return fail("raw CELLSTYLEMAP carrier/baseline exact combined budget was not admitted");

    const auto rejectCellStyleMapBaselineOverrun =
        [&cellStyleMap](const std::string& label, std::size_t bytes,
                        std::size_t records, std::size_t groups) {
            dx_data data;
            data.sourceFormat = dx_source_format::DXF;
            data.rawSortTableStyleRetainedBytes = bytes;
            data.rawSortTableStyleRetainedRecords = records;
            data.rawSortTableStyleRawGroups = groups;
            dx_iface iface;
            iface.cData = &data;
            iface.addRawDxfObject(cellStyleMap);
            if (!data.rawSortTableStyleCaptureFailed
                || !data.rawCellStyleMaps.empty()
                || data.rawSortTableStyleRetainedBytes != bytes
                || data.rawSortTableStyleRetainedRecords != records
                || data.rawSortTableStyleRawGroups != groups)
                return fail("raw CELLSTYLEMAP " + label
                            + " baseline budget did not refuse atomically");
            return true;
        };
    if (!rejectCellStyleMapBaselineOverrun(
            "bytes-one-over",
            DRW::kMaxDxfBinaryPayloadBytes - 2u * cellStyleMapBytes + 1u,
            0u, 0u)
        || !rejectCellStyleMapBaselineOverrun(
            "records-one-over", 0u, 99999u, 0u)
        || !rejectCellStyleMapBaselineOverrun(
            "groups-one-over", 0u, 0u,
            4000000u - 2u * cellStyleMapGroups + 1u))
        return false;
    return true;
}

bool fieldCarrierRawCaptureLimitsFailClosed() {
    const auto makeRaw = [](const std::string& name, std::uint32_t handle) {
        DRW_RawDxfObject raw;
        raw.name = name;
        raw.handle = handle;
        raw.parentHandle = 0x5A7401u;
        raw.groups.emplace_back(100, UTF8STRING("AcDbObject"));
        raw.groups.emplace_back(1, UTF8STRING("generated field carrier"));
        raw.rawValues.emplace_back("AcDbObject");
        raw.rawValues.emplace_back("generated field carrier");
        raw.hasRawValues = true;
        return raw;
    };
    const DRW_RawDxfObject field = makeRaw("FIELD", 0x5A7411u);
    const DRW_RawDxfObject fieldList = makeRaw("ACDBFIELDLIST", 0x5A7412u);
    const auto retainedBytes = [](const DRW_RawDxfObject& raw) {
        std::size_t bytes = sizeof(DRW_RawDxfObject)
            + raw.name.size() + 1u
            + raw.groups.size() * sizeof(DRW_Variant)
            + raw.rawValues.size() * sizeof(UTF8STRING);
        for (const DRW_Variant& value : raw.groups) {
            if (value.type() == DRW_Variant::STRING && value.c_str() != nullptr)
                bytes += std::char_traits<char>::length(value.c_str()) + 1u;
        }
        for (const UTF8STRING& value : raw.rawValues)
            bytes += value.size() + 1u;
        return bytes + 2u * sizeof(void*);
    };

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addRawDxfObject(field);
    captureIface.addRawDxfObject(fieldList);
    if (captured.rawFieldCarrierCaptureFailed
        || captured.rawFields.size() != 1u
        || captured.rawFieldLists.size() != 1u
        || captured.rawFieldCarrierRetainedRecords != 2u
        || captured.rawFieldCarrierRawGroups
            != field.groups.size() + fieldList.groups.size()
        || captured.rawFieldCarrierRetainedBytes
            != retainedBytes(field) + retainedBytes(fieldList))
        return fail("FIELD/FIELDLIST raw companions were not bounded and accounted");

    const auto rejected = [&makeRaw](const std::string& label,
                                     std::size_t retainedBytes,
                                     std::size_t retainedRecords,
                                     std::size_t rawGroups) {
        const DRW_RawDxfObject raw = makeRaw("FIELD", 0x5A7421u);
        dx_data data;
        data.sourceFormat = dx_source_format::DXF;
        data.importGeneration = 1u;
        data.fieldCarrierImport.generation = 1u;
        data.rawFieldCarrierRetainedBytes = retainedBytes;
        data.rawFieldCarrierRetainedRecords = retainedRecords;
        data.rawFieldCarrierRawGroups = rawGroups;
        dx_iface iface;
        iface.cData = &data;
        iface.addRawDxfObject(raw);
        if (!data.rawFieldCarrierCaptureFailed || !data.rawFields.empty()
            || !data.rawFieldLists.empty())
            return fail("FIELD/FIELDLIST " + label + " limit did not refuse copy");
        if (!data.fieldCarrierImport.resourceLimitExceeded
            || data.fieldCarrierImport.captureFailed)
            return fail("FIELD/FIELDLIST " + label
                        + " limit was not classified as a resource refusal");

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-field-carrier-raw-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("FIELD/FIELDLIST guard output path unexpectedly exists");
        if (iface.fileExport(output.string(), DRW::AC1027, false, &data, true))
            return fail("export passed after FIELD/FIELDLIST raw capture rejection");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected FIELD/FIELDLIST capture published a DXF");
    };
    if (!rejected("bytes", DRW::kMaxDxfBinaryPayloadBytes, 0u, 0u)
        || !rejected("records", 0u, 100000u, 0u)
        || !rejected("groups", 0u, 0u, 4000000u))
        return false;

    dx_data stale;
    stale.sourceFormat = dx_source_format::DXF;
    stale.importGeneration = 2u;
    stale.fieldCarrierImport.generation = 1u;
    dx_iface staleIface;
    staleIface.cData = &stale;
    staleIface.addRawDxfObject(field);
    stale.fieldCarrierImport.generation = 2u;
    staleIface.addRawDxfObject(field);
    if (!stale.rawFieldCarrierCaptureFailed
        || !stale.fieldCarrierImport.captureFailed
        || !stale.rawFields.empty())
        return fail("stale FIELD/FIELDLIST capture did not remain sticky on retry");
    return true;
}

bool sortTableStyleRawCaptureLimitsFailClosed() {
    const auto makeRaw = [](const std::string& name, std::uint32_t handle) {
        DRW_RawDxfObject raw;
        raw.name = name;
        raw.handle = handle;
        raw.parentHandle = 0x5A7501u;
        raw.groups.emplace_back(100, UTF8STRING("AcDbObject"));
        raw.groups.emplace_back(1, UTF8STRING("generated raw carrier"));
        raw.rawValues.emplace_back("AcDbObject");
        raw.rawValues.emplace_back("generated raw carrier");
        raw.hasRawValues = true;
        return raw;
    };
    const DRW_RawDxfObject sortTable =
        makeRaw("SORTENTSTABLE", 0x5A7511u);
    const DRW_RawDxfObject tableStyle = makeRaw("TABLESTYLE", 0x5A7512u);
    const auto retainedBytes = [](const DRW_RawDxfObject& raw) {
        std::size_t bytes = sizeof(DRW_RawDxfObject)
            + raw.name.size() + 1u
            + raw.groups.size() * sizeof(DRW_Variant)
            + raw.rawValues.size() * sizeof(UTF8STRING);
        for (const DRW_Variant& value : raw.groups) {
            if (value.type() == DRW_Variant::STRING && value.c_str() != nullptr)
                bytes += std::char_traits<char>::length(value.c_str()) + 1u;
        }
        for (const UTF8STRING& value : raw.rawValues)
            bytes += value.size() + 1u;
        return bytes + 2u * sizeof(void*);
    };

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addRawDxfObject(sortTable);
    captureIface.addRawDxfObject(tableStyle);
    if (captured.rawSortTableStyleCaptureFailed
        || captured.rawSortEntsTables.size() != 1u
        || captured.rawTableStyles.size() != 1u
        || captured.rawSortTableStyleRetainedRecords != 2u
        || captured.rawSortTableStyleRawGroups
            != sortTable.groups.size() + tableStyle.groups.size()
        || captured.rawSortTableStyleRetainedBytes
            != retainedBytes(sortTable) + retainedBytes(tableStyle))
        return fail("SORTENTSTABLE/TABLESTYLE raw carriers were not accounted");

    const auto rejected = [&makeRaw](const std::string& label,
                                     std::size_t retainedBytes,
                                     std::size_t retainedRecords,
                                     std::size_t rawGroups) {
        const DRW_RawDxfObject raw = makeRaw("SORTENTSTABLE", 0x5A7521u);
        dx_data data;
        data.rawSortTableStyleRetainedBytes = retainedBytes;
        data.rawSortTableStyleRetainedRecords = retainedRecords;
        data.rawSortTableStyleRawGroups = rawGroups;
        dx_iface iface;
        iface.cData = &data;
        iface.addRawDxfObject(raw);
        if (!data.rawSortTableStyleCaptureFailed
            || !data.rawSortEntsTables.empty()
            || !data.rawTableStyles.empty())
            return fail("SORTENTSTABLE/TABLESTYLE " + label
                        + " limit did not refuse copy");

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-sort-table-style-raw-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("SORTENTSTABLE/TABLESTYLE guard output path unexpectedly exists");
        if (iface.fileExport(output.string(), DRW::AC1027, false, &data, true))
            return fail("export passed after SORTENTSTABLE/TABLESTYLE capture rejection");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected SORTENTSTABLE/TABLESTYLE capture published a DXF");
    };
    if (!rejected("bytes", DRW::kMaxDxfBinaryPayloadBytes, 0u, 0u)
        || !rejected("records", 0u, 100000u, 0u)
        || !rejected("groups", 0u, 0u, 4000000u))
        return false;
    return true;
}

bool renderSettingsTypedCaptureLimitsFailClosed() {
    DRW_RenderSettings settings;
    settings.name = "generated-object-name";
    settings.m_name = "generated-preset";
    settings.m_environmentImageFilename = "generated-env.hdr";
    settings.m_description = "generated description";
    settings.m_longs = {1, 2};
    settings.m_strings = {"generated-preset", "generated-env.hdr",
                          "generated description"};
    settings.m_bools = {true, false};
    settings.m_shorts = {3};
    settings.m_bytes = {4};
    settings.m_doubles = {1.25};
    const std::size_t expectedValues = settings.m_longs.size()
        + settings.m_strings.size() + settings.m_bools.size()
        + settings.m_shorts.size() + settings.m_bytes.size()
        + settings.m_doubles.size();
    std::size_t expectedBytes = sizeof(DRW_RenderSettings)
        + settings.name.size() + 1u
        + settings.m_name.size() + 1u
        + settings.m_environmentImageFilename.size() + 1u
        + settings.m_description.size() + 1u
        + settings.m_longs.size() * sizeof(std::int32_t)
        + settings.m_bools.size() * sizeof(bool)
        + settings.m_shorts.size() * sizeof(std::int32_t)
        + settings.m_bytes.size() * sizeof(std::int32_t)
        + settings.m_doubles.size() * sizeof(double)
        + settings.m_strings.size() * sizeof(UTF8STRING);
    for (const UTF8STRING& value : settings.m_strings)
        expectedBytes += value.size() + 1u;
    expectedBytes += 2u * sizeof(void*);

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addRenderSettings(settings);
    if (captured.renderSettingsCaptureFailed
        || captured.renderSettings.size() != 1u
        || captured.renderSettingsRetainedRecords != 1u
        || captured.renderSettingsRetainedValues != expectedValues
        || captured.renderSettingsRetainedBytes != expectedBytes)
        return fail("typed RenderSettings callback copy was not bounded and accounted");

    if (expectedBytes > DRW::kMaxDxfBinaryPayloadBytes)
        return fail("typed RenderSettings generated estimate exceeds its budget");
    dx_data exact;
    exact.renderSettingsRetainedBytes =
        DRW::kMaxDxfBinaryPayloadBytes - expectedBytes;
    dx_iface exactIface;
    exactIface.cData = &exact;
    exactIface.addRenderSettings(settings);
    if (exact.renderSettingsCaptureFailed || exact.renderSettings.size() != 1u
        || exact.renderSettingsRetainedRecords != 1u
        || exact.renderSettingsRetainedValues != expectedValues
        || exact.renderSettingsRetainedBytes
            != DRW::kMaxDxfBinaryPayloadBytes)
        return fail("typed RenderSettings exact byte cap was not admitted");

    const auto rejected = [&settings](const std::string& label,
                                      std::size_t retainedBytes,
                                      std::size_t retainedRecords,
                                      std::size_t retainedValues) {
        dx_data data;
        data.renderSettingsRetainedBytes = retainedBytes;
        data.renderSettingsRetainedRecords = retainedRecords;
        data.renderSettingsRetainedValues = retainedValues;
        dx_iface iface;
        iface.cData = &data;
        iface.addRenderSettings(settings);
        iface.addRenderSettings(settings);
        if (!data.renderSettingsCaptureFailed || !data.renderSettings.empty()
            || data.renderSettingsRetainedRecords != retainedRecords
            || data.renderSettingsRetainedValues != retainedValues
            || data.renderSettingsRetainedBytes != retainedBytes)
            return fail("typed RenderSettings " + label
                        + " limit did not refuse copy and remain sticky");

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-render-settings-typed-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("typed RenderSettings guard output path unexpectedly exists");
        if (iface.fileExport(output.string(), DRW::AC1027, false, &data, true))
            return fail("export passed after typed RenderSettings capture rejection");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected typed RenderSettings capture published a DXF");
    };
    if (!rejected("bytes-one-over",
                  DRW::kMaxDxfBinaryPayloadBytes - expectedBytes + 1u,
                  0u, 0u)
        || !rejected("records", 0u, 100000u, 0u)
        || !rejected("values", 0u, 0u, 4000000u))
        return false;
    return true;
}

bool sortEntsTypedCaptureLimitsFailClosed() {
    DRW_SortEntsTable table;
    table.name = "generated-sort-table";
    table.m_sortHandles = {0x11u, 0x12u};
    table.m_entityHandles = {0x21u, 0x22u};
    const std::size_t expectedEntries = table.m_sortHandles.size()
        + table.m_entityHandles.size();
    const std::size_t expectedBytes = sizeof(DRW_SortEntsTable)
        + table.name.size() + 1u
        + table.m_sortHandles.size() * sizeof(std::uint32_t)
        + table.m_entityHandles.size() * sizeof(std::uint32_t)
        + 2u * sizeof(void*);

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addSortEntsTable(table);
    if (captured.sortEntsCaptureFailed
        || captured.sortEntsTables.size() != 1u
        || captured.sortEntsRetainedRecords != 1u
        || captured.sortEntsRetainedEntries != expectedEntries
        || captured.sortEntsRetainedBytes != expectedBytes)
        return fail("typed SORTENTSTABLE callback copy was not bounded and accounted");

    if (expectedBytes > DRW::kMaxDxfBinaryPayloadBytes)
        return fail("typed SORTENTSTABLE generated estimate exceeds its budget");
    dx_data exact;
    exact.sortEntsRetainedBytes =
        DRW::kMaxDxfBinaryPayloadBytes - expectedBytes;
    dx_iface exactIface;
    exactIface.cData = &exact;
    exactIface.addSortEntsTable(table);
    if (exact.sortEntsCaptureFailed || exact.sortEntsTables.size() != 1u
        || exact.sortEntsRetainedRecords != 1u
        || exact.sortEntsRetainedEntries != expectedEntries
        || exact.sortEntsRetainedBytes != DRW::kMaxDxfBinaryPayloadBytes)
        return fail("typed SORTENTSTABLE exact byte cap was not admitted");

    const auto rejected = [&table](const std::string& label,
                                   std::size_t retainedBytes,
                                   std::size_t retainedRecords,
                                   std::size_t retainedEntries) {
        dx_data data;
        data.sortEntsRetainedBytes = retainedBytes;
        data.sortEntsRetainedRecords = retainedRecords;
        data.sortEntsRetainedEntries = retainedEntries;
        dx_iface iface;
        iface.cData = &data;
        iface.addSortEntsTable(table);
        iface.addSortEntsTable(table);
        if (!data.sortEntsCaptureFailed || !data.sortEntsTables.empty()
            || data.sortEntsRetainedRecords != retainedRecords
            || data.sortEntsRetainedEntries != retainedEntries
            || data.sortEntsRetainedBytes != retainedBytes)
            return fail("typed SORTENTSTABLE " + label
                        + " limit did not refuse copy and remain sticky");

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-sortents-typed-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("typed SORTENTSTABLE guard output path unexpectedly exists");
        if (iface.fileExport(output.string(), DRW::AC1027, false, &data, true))
            return fail("export passed after typed SORTENTSTABLE capture rejection");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected typed SORTENTSTABLE capture published a DXF");
    };
    if (!rejected("bytes-one-over",
                  DRW::kMaxDxfBinaryPayloadBytes - expectedBytes + 1u,
                  0u, 0u)
        || !rejected("records", 0u, 100000u, 0u)
        || !rejected("entries", 0u, 0u, 1000000u))
        return false;
    return true;
}
}
