#line 29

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
bool physicalSortEntsOutputReadback(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || (source.sourceVersion != DRW::AC1021
            && source.sourceVersion != DRW::AC1024)
        || source.sortEntsTables.size() != 1u)
        return fail("physical SORTENTSTABLE source is outside the single-record census");
    if (source.sourceVersion == DRW::AC1024) {
        std::uint32_t controlHandle = 0u;
        std::uint32_t dictionaryHandle = 0u;
        if (!source.getLayerTableControlExtensionDictionary(
                controlHandle, dictionaryHandle)
            || (dictionaryHandle != 0u
                && !DxIfaceStandardDwgCaptureTestAccess::
                    hasCurrentDwgLayerControlSourceProof(
                        sourceReader, source)))
            return fail("physical AC1024 SORTENTSTABLE source has no matching LAYER_CONTROL session proof: seen="
                + std::to_string(DxIfaceStandardDwgCaptureTestAccess::
                    layerControlPublicationSeen(source))
                + " flag=" + std::to_string(DxIfaceStandardDwgCaptureTestAccess::
                    layerControlXDictFlag(source))
                + " captureFailed=" + std::to_string(
                    DxIfaceStandardDwgCaptureTestAccess::
                        layerControlCaptureFailed(source))
                + " sessionCaptureFailed=" + std::to_string(
                    DxIfaceStandardDwgCaptureTestAccess::
                        layerControlSessionCaptureFailed(sourceReader))
                + " control="
                + std::to_string(controlHandle) + " dictionary="
                + std::to_string(dictionaryHandle) + " members="
                + std::to_string(DxIfaceStandardDwgCaptureTestAccess::
                    layerControlPublishedMemberCount(source)));
    }
    if (source.sourceVersion == DRW::AC1021) {
        const DRW_SortEntsTable& table = source.sortEntsTables.front();
        const DRW_DwgSortEntsMembership* membership =
            source.dwgSortEntsMemberships.size() == 1u
                ? &source.dwgSortEntsMemberships.front() : nullptr;
        const auto dictionary = std::find_if(
            source.dictionaries.begin(), source.dictionaries.end(),
            [&table](const DRW_Dictionary& row) {
                return row.handle == table.parentHandle;
            });
        const auto blockOwner = std::find_if(
            source.blockRecords.begin(), source.blockRecords.end(),
            [&table](const DRW_Block_Record& row) {
                return row.handle == table.m_blockOwnerHandle;
            });
        const DRW_UnsupportedObject* sourceFrame =
            DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
                source, source.importGeneration, table.handle);
        const DRW_UnsupportedObject* dictionaryFrame =
            dictionary == source.dictionaries.end() ? nullptr
            : DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
                source, source.importGeneration, dictionary->handle);
        std::vector<const DRW_Entity*> sourceModelEntities;
        if (source.mBlock != nullptr)
            for (const DRW_Entity* entity : source.mBlock->ent)
                if (entity != nullptr && entity->space == DRW::ModelSpace)
                    sourceModelEntities.push_back(entity);
        if (membership == nullptr || table.handle != 0x2DFu
            || table.parentHandle != 0x1CEu
            || table.m_blockOwnerHandle != 0x1Fu
            || table.m_entityHandles.size() != 1266u
            || table.m_sortHandles.size() != 1266u
            || !table.hasCompleteDwgEntries()
            || table.xDictHandle != 0u
            || table.reactorHandles
                != std::vector<std::uint32_t>{table.parentHandle}
            || membership->m_version != DRW::AC1021
            || membership->m_tableHandle != table.handle
            || membership->m_recordName != "SORTENTSTABLE"
            || membership->m_className != "AcDbSortentsTable"
            || !membership->m_complete
            || !membership->m_hasSourceLocation
            || !membership->m_classStreamOrdinal.has_value()
            || membership->m_blockOwnerHandle != table.m_blockOwnerHandle
            || membership->m_entries.size() != table.m_entityHandles.size()
            || sourceFrame == nullptr
            || sourceFrame->m_objectType != 522
            || sourceFrame->m_version != DRW::AC1021
            || sourceFrame->m_handle != table.handle
            || !sourceFrame->m_isCustomClass
            || sourceFrame->m_isEntity
            || sourceFrame->m_recordName != "SORTENTSTABLE"
            || sourceFrame->m_className != "AcDbSortentsTable"
            || dictionary == source.dictionaries.end()
            || dictionary->parentHandle != table.m_blockOwnerHandle
            || dictionary->m_entries.size() != 1u
            || dictionary->m_entries.front().m_name != "ACAD_SORTENTS"
            || dictionary->m_entries.front().m_handle != table.handle
            || dictionary->reactorHandles.size() != 0u
            || dictionaryFrame == nullptr
            || dictionaryFrame->m_objectType != 42
            || dictionaryFrame->m_version != DRW::AC1021
            || dictionaryFrame->m_handle != dictionary->handle
            || dictionaryFrame->m_isEntity
            || dictionaryFrame->m_isCustomClass
            || blockOwner == source.blockRecords.end()
            || blockOwner->name != "*Model_Space"
            || blockOwner->layoutHandle != 0x22u
            || blockOwner->xDictHandle != dictionary->handle
            || sourceModelEntities.size() != 1431u)
            return fail("physical AC1021 SORTENTSTABLE model-space source graph changed");

        std::unordered_map<std::uint32_t, std::uint32_t> sourceSortKeys;
        sourceSortKeys.reserve(membership->m_entries.size());
        for (std::size_t index = 0u;
             index < membership->m_entries.size(); ++index) {
            const auto& entry = membership->m_entries[index];
            if (entry.m_ordinal != index
                || entry.m_entityHandle != table.m_entityHandles[index]
                || entry.m_sortHandle != table.m_sortHandles[index]
                || entry.m_entityHandle == 0u
                || entry.m_entityHandle == DRW::NoHandle
                || !sourceSortKeys.emplace(
                    entry.m_entityHandle, entry.m_sortHandle).second)
                return fail("physical AC1021 SORTENTSTABLE membership pairs are duplicate or inconsistent");
        }
        for (const std::uint32_t handle : table.m_entityHandles)
            if (std::none_of(sourceModelEntities.begin(),
                             sourceModelEntities.end(), [handle](
                    const DRW_Entity* entity) {
                        return entity->handle == handle;
                    }))
                return fail("physical AC1021 SORTENTSTABLE target is outside ModelSpace");

        for (const bool binary : {false, true}) {
            const auto nonce = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            const std::filesystem::path outputPath =
                std::filesystem::temp_directory_path()
                / ("libdxfrw-sortents-ac1021-physical-"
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
                "preserve physical AC1021 SORTENTSTABLE destination\n";
            {
                std::ofstream existing(outputPath, std::ios::binary | std::ios::trunc);
                if (!existing || !(existing << sentinel))
                    return fail("could not seed physical AC1021 SORTENTSTABLE destination");
            }
            dx_iface writer;
            const auto exportPartial = [&]() {
                return writer.fileExport(
                    outputPath.string(), DRW::AC1021, binary, &source,
                    false, false,
                    dx_dxfSourceTextPolicy::RequireValidSource,
                    DRW::DxfTextWritePolicy::RequireLossless,
                    dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                    dx_dwgReadCompletenessPolicy::AllowPartial);
            };
            DRW_SortEntsTable& mutableTable = source.sortEntsTables.front();
            const std::uint32_t originalFirstEntity =
                mutableTable.m_entityHandles.front();
            const std::size_t qualificationsBeforeFailure =
                DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                    source);
            mutableTable.m_entityHandles.front() = DRW::NoHandle;
            const bool invalidGraphRejected = !exportPartial();
            std::ifstream refused(outputPath, std::ios::binary);
            const std::string refusedContents{
                std::istreambuf_iterator<char>{refused}, {}};
            mutableTable.m_entityHandles.front() = originalFirstEntity;
            if (!invalidGraphRejected || refusedContents != sentinel
                || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                    source) != qualificationsBeforeFailure)
                return fail("invalid physical AC1021 SORTENTSTABLE target was not refused atomically");
            if (!exportPartial())
                return fail("corrected physical AC1021 SORTENTSTABLE could not retry on the same adapter");
            if (!DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration, table.handle)
                || !DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration, dictionary->handle))
                return fail("physical AC1021 SORTENTSTABLE or owner DICTIONARY output was not source-qualified");

            dx_iface outputReader;
            dx_data output;
            if (!outputReader.fileImport(outputPath.string(), &output, false)
                || output.sourceFormat != dx_source_format::DXF
                || output.sourceVersion != DRW::AC1021
                || output.sortEntsTables.size() != 1u
                || output.rawSortEntsTables.size() != 1u
                || output.sortEntsCaptureFailed)
                return fail("physical AC1021 SORTENTSTABLE output failed fresh typed/raw readback");
            const DRW_SortEntsTable& emitted = output.sortEntsTables.front();
            const auto outputDictionary = std::find_if(
                output.dictionaries.begin(), output.dictionaries.end(),
                [&emitted](const DRW_Dictionary& row) {
                    return row.handle == emitted.parentHandle;
                });
            const auto outputBlockOwner = std::find_if(
                output.blockRecords.begin(), output.blockRecords.end(),
                [&emitted](const DRW_Block_Record& row) {
                    return row.handle == emitted.m_blockOwnerHandle;
                });
            std::vector<const DRW_Entity*> outputModelEntities;
            if (output.mBlock != nullptr)
                for (const DRW_Entity* entity : output.mBlock->ent)
                    if (entity != nullptr && entity->space == DRW::ModelSpace)
                        outputModelEntities.push_back(entity);
            if (emitted.handle != table.handle
                || emitted.parentHandle != table.parentHandle
                || emitted.m_blockOwnerHandle != table.m_blockOwnerHandle
                || emitted.m_entityHandles.size() != sourceModelEntities.size()
                || emitted.m_sortHandles.size() != sourceModelEntities.size()
                || outputModelEntities.size() != sourceModelEntities.size()
                || outputDictionary == output.dictionaries.end()
                || outputDictionary->parentHandle != emitted.m_blockOwnerHandle
                || outputDictionary->m_entries.size() != 1u
                || outputDictionary->m_entries.front().m_name != "ACAD_SORTENTS"
                || outputDictionary->m_entries.front().m_handle != emitted.handle
                || outputBlockOwner == output.blockRecords.end()
                || outputBlockOwner->name != "*Model_Space"
                || outputBlockOwner->xDictHandle != outputDictionary->handle
                || emitted.reactorHandles
                    != std::vector<std::uint32_t>{outputDictionary->handle})
                return fail("physical AC1021 SORTENTSTABLE output owner graph or completed pair count changed");
            for (std::size_t index = 0u;
                 index < sourceModelEntities.size(); ++index) {
                const DRW_Entity* sourceEntity = sourceModelEntities[index];
                const DRW_Entity* outputEntity = outputModelEntities[index];
                const auto explicitKey = sourceSortKeys.find(sourceEntity->handle);
                const std::uint32_t expectedKey = explicitKey
                    == sourceSortKeys.end() ? sourceEntity->handle
                                            : explicitKey->second;
                if (outputEntity->eType != sourceEntity->eType
                    || outputEntity->space != sourceEntity->space
                    || outputEntity->layer != sourceEntity->layer
                    || emitted.m_entityHandles[index] != outputEntity->handle
                    || emitted.m_sortHandles[index] != expectedKey)
                    return fail("physical AC1021 SORTENTSTABLE changed source draw order or implicit self-handle sorting at index "
                        + std::to_string(index) + " source-entity="
                        + std::to_string(sourceEntity->handle)
                        + " output-entity="
                        + std::to_string(outputEntity->handle)
                        + " emitted-entity="
                        + std::to_string(emitted.m_entityHandles[index])
                        + " expected-sort=" + std::to_string(expectedKey)
                        + " actual-sort="
                        + std::to_string(emitted.m_sortHandles[index]));
            }
            std::cerr << "Physical AC1021 SORTENTSTABLE "
                      << (binary ? "binary" : "ASCII")
                      << " readback passed: 1266 physical mappings, 165 implicit self-handle mappings, "
                         "1431 ordered ModelSpace targets, source-frame qualification, atomic refusal and retry.\n";
        }
        return true;
    }
    if (source.dwgSortEntsMemberships.size() != 1u
        || source.sortEntsCaptureFailed
        || source.dwgSortEntsMemberships.front().m_version != DRW::AC1024
        || source.dwgSortEntsMemberships.front().m_tableHandle != 0x354u
        || source.dwgSortEntsMemberships.front().m_recordName != "SORTENTSTABLE"
        || source.dwgSortEntsMemberships.front().m_className != "AcDbSortentsTable")
        return fail("physical AC1024 SORTENTSTABLE source is not the admitted single-record profile");

    const DRW_SortEntsTable& sourceTable = source.sortEntsTables.front();
    const DRW_DwgSortEntsMembership& sourceMembership =
        source.dwgSortEntsMemberships.front();
    const auto sourceDictionary = std::find_if(
        source.dictionaries.begin(), source.dictionaries.end(),
        [&sourceTable](const DRW_Dictionary& dictionary) {
            return dictionary.handle == sourceTable.parentHandle;
        });
    const auto sourceBlockOwner = std::find_if(
        source.blockRecords.begin(), source.blockRecords.end(),
        [&sourceTable](const DRW_Block_Record& record) {
            return record.handle == sourceTable.m_blockOwnerHandle;
        });
    const DRW_UnsupportedObject* sourceDictionaryFrame =
        sourceDictionary == source.dictionaries.end()
        ? nullptr
        : DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
            source, source.importGeneration, sourceDictionary->handle);
    const bool hasUniqueSourceSortEntry =
        sourceDictionary != source.dictionaries.end()
        && std::count_if(sourceDictionary->m_entries.begin(),
                         sourceDictionary->m_entries.end(), [&sourceTable](
                const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_SORTENTS"
                        && entry.m_handle == sourceTable.handle;
                }) == 1;
    if (sourceTable.handle != 0x354u
        || !sourceTable.hasCompleteDwgEntries()
        || sourceTable.m_entityHandles.size() != 88u
        || sourceTable.m_sortHandles.size() != sourceTable.m_entityHandles.size()
        || sourceMembership.m_tableHandle != sourceTable.handle
        || !sourceMembership.m_complete
        || sourceMembership.m_blockOwnerHandle
            != sourceTable.m_blockOwnerHandle
        || sourceMembership.m_entries.size() != sourceTable.m_entityHandles.size()
        || sourceDictionary == source.dictionaries.end()
        || !hasUniqueSourceSortEntry
        || sourceDictionary->m_entries.size() != 2u
        || sourceDictionary->m_entries[0].m_name != "ACAD_ASSOCNETWORK"
        || sourceDictionary->m_entries[1].m_name != "ACAD_SORTENTS"
        || sourceDictionary->m_entries[1].m_handle != sourceTable.handle
        || sourceTable.parentHandle != sourceDictionary->handle
        || sourceDictionaryFrame == nullptr
        || sourceDictionaryFrame->m_objectType != 42
        || sourceDictionaryFrame->m_handle != sourceDictionary->handle
        || sourceDictionaryFrame->m_version != DRW::AC1024
        || sourceDictionaryFrame->m_isEntity
        || sourceDictionaryFrame->m_isCustomClass
        || !sourceDictionaryFrame->m_recordName.empty()
        || !sourceDictionaryFrame->m_className.empty()
        || sourceTable.reactorHandles
            != std::vector<std::uint32_t>{sourceDictionary->handle}
        || sourceBlockOwner == source.blockRecords.end()
        || sourceBlockOwner->xDictHandle != sourceDictionary->handle)
        return fail("physical SORTENTSTABLE source membership, owner dictionary or block-owner roles are incomplete");
    const auto ownerEntities = [](const dx_data& data,
                                  const DRW_Block_Record& blockOwner) {
        std::vector<const DRW_Entity*> result;
        const bool mainModel = blockOwner.name == "*Model_Space";
        const bool mainPaper = blockOwner.name == "*Paper_Space"
            || blockOwner.name == "*Paper_Space0";
        if (mainModel || mainPaper) {
            if (data.mBlock != nullptr) {
                const DRW::Space expectedSpace = mainPaper
                    ? DRW::PaperSpace : DRW::ModelSpace;
                for (const DRW_Entity* entity : data.mBlock->ent)
                    if (entity != nullptr && entity->space == expectedSpace)
                        result.push_back(entity);
            }
        } else {
            const auto found = std::find_if(data.blocks.begin(),
                data.blocks.end(), [&blockOwner](const dx_ifaceBlock* block) {
                    return block != nullptr && block->name == blockOwner.name
                        && block->parentHandle == blockOwner.handle;
                });
            if (found != data.blocks.end())
                for (const DRW_Entity* entity : (*found)->ent)
                    if (entity != nullptr)
                        result.push_back(entity);
        }
        return result;
    };
    const std::vector<const DRW_Entity*> sourceOwnerEntities =
        ownerEntities(source, *sourceBlockOwner);
    if (sourceOwnerEntities.empty())
        return fail("physical SORTENTSTABLE owner has no retained ordered entities");
    const auto findNetwork = [](const std::vector<DRW_AssociativeObject>& records,
                                std::uint32_t handle)
            -> const DRW_AssociativeObject* {
        const DRW_AssociativeObject* result = nullptr;
        for (const DRW_AssociativeObject& record : records) {
            if (record.handle != handle
                || record.m_recordName != "ACDBASSOCNETWORK")
                continue;
            if (result != nullptr)
                return nullptr;
            result = &record;
        }
        return result;
    };
    const auto sourceNestedDictionaryEntry = std::find_if(
        sourceDictionary->m_entries.begin(), sourceDictionary->m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_ASSOCNETWORK";
        });
    const auto sourceNamedNetworkEntry = std::find_if(
        source.namedObjectDictionary.m_entries.begin(),
        source.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_ASSOCNETWORK";
        });
    const auto sourceNestedDictionary = sourceNestedDictionaryEntry
            == sourceDictionary->m_entries.end()
        ? source.dictionaries.end()
        : std::find_if(source.dictionaries.begin(), source.dictionaries.end(),
            [&sourceNestedDictionaryEntry](const DRW_Dictionary& dictionary) {
                return dictionary.handle == sourceNestedDictionaryEntry->m_handle;
            });
    const auto sourceRootDictionary = sourceNamedNetworkEntry
            == source.namedObjectDictionary.m_entries.end()
        ? source.dictionaries.end()
        : std::find_if(source.dictionaries.begin(), source.dictionaries.end(),
            [&sourceNamedNetworkEntry](const DRW_Dictionary& dictionary) {
                return dictionary.handle == sourceNamedNetworkEntry->m_handle;
            });
    const DRW_AssociativeObject* sourceChildNetwork =
        sourceNestedDictionary == source.dictionaries.end()
            || sourceNestedDictionary->m_entries.size() != 1u
            || sourceNestedDictionary->m_entries.front().m_name
                != "ACAD_ASSOCNETWORK"
        ? nullptr : findNetwork(source.dwgAssociativeObjects,
            sourceNestedDictionary->m_entries.front().m_handle);
    const DRW_AssociativeObject* sourceRootNetwork = sourceChildNetwork == nullptr
        ? nullptr : findNetwork(source.dwgAssociativeObjects,
            sourceChildNetwork->m_owningNetworkHandle);
    const std::size_t sourceNetworkCount = static_cast<std::size_t>(
        std::count_if(source.dwgAssociativeObjects.begin(),
            source.dwgAssociativeObjects.end(), [](
                const DRW_AssociativeObject& record) {
                    return record.m_recordName == "ACDBASSOCNETWORK";
                }));
    if (sourceNetworkCount != 2u
        || sourceNestedDictionaryEntry == sourceDictionary->m_entries.end()
        || std::count_if(sourceDictionary->m_entries.begin(),
                         sourceDictionary->m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_ASSOCNETWORK";
            }) != 1
        || sourceNamedNetworkEntry
            == source.namedObjectDictionary.m_entries.end()
        || std::count_if(source.namedObjectDictionary.m_entries.begin(),
                         source.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_ASSOCNETWORK";
            }) != 1
        || sourceNestedDictionary == source.dictionaries.end()
        || sourceRootDictionary == source.dictionaries.end()
        || sourceChildNetwork == nullptr || sourceRootNetwork == nullptr
        || sourceNestedDictionary->parentHandle != sourceDictionary->handle
        || sourceNestedDictionary->reactorHandles
            != std::vector<std::uint32_t>{sourceDictionary->handle}
        || sourceRootDictionary->parentHandle
            != source.namedObjectDictionary.handle
        || sourceRootNetwork->parentHandle != sourceRootDictionary->handle
        || sourceRootNetwork->reactorHandles
            != std::vector<std::uint32_t>{sourceRootDictionary->handle}
        || sourceChildNetwork->parentHandle != sourceNestedDictionary->handle
        || sourceChildNetwork->reactorHandles
            != std::vector<std::uint32_t>{sourceNestedDictionary->handle}
        || sourceChildNetwork->m_owningNetworkHandle
            != sourceRootNetwork->handle
        || !sourceRootNetwork->m_networkFieldsParsed
        || !sourceChildNetwork->m_networkFieldsParsed
        || std::count_if(sourceRootNetwork->m_actions.begin(),
                         sourceRootNetwork->m_actions.end(),
            [sourceChildNetwork](const DRW_AssociativeHandleRef& action) {
                return !action.m_isOwned
                    && action.m_handle == sourceChildNetwork->handle;
            }) != 1)
        return fail("physical SORTENTSTABLE associative-network sibling source graph is not uniquely closed");

    for (std::size_t index = 0;
         index < sourceMembership.m_entries.size(); ++index) {
        const auto& receipt = sourceMembership.m_entries[index];
        if (receipt.m_ordinal != index
            || receipt.m_entityHandle != sourceTable.m_entityHandles[index]
            || receipt.m_sortHandle != sourceTable.m_sortHandles[index]
            || receipt.m_sortFallsBackToEntity
                != (receipt.m_sortHandle == DRW::NoHandle))
            return fail("physical SORTENTSTABLE typed pairs differ from parser-owned source membership receipt");
    }

    for (const bool binary : {false, true}) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-sortents-physical-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel = "preserve physical SORTENTSTABLE destination\n";
        {
            std::ofstream existing(outputPath, std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not seed physical SORTENTSTABLE destination sentinel");
        }
        dx_iface& writer = sourceReader;
        const auto exportPartial = [&]() {
            return writer.fileExport(
                outputPath.string(), DRW::AC1024, binary, &source, false, true,
                dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        DRW_SortEntsTable& mutableTable = source.sortEntsTables.front();
        const std::size_t qualificationsBeforeFailure =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                source);
        const bool tableQualifiedBeforeFailure =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceTable.handle);
        const bool dictionaryQualifiedBeforeFailure =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceDictionary->handle);
        const std::uint32_t originalFirstEntity =
            mutableTable.m_entityHandles.front();
        mutableTable.m_entityHandles.front() = DRW::NoHandle;
        const bool invalidGraphRejected = !exportPartial();
        std::ifstream invalidOutput(outputPath, std::ios::binary);
        const std::string invalidDestination{
            std::istreambuf_iterator<char>{invalidOutput}, {}};
        mutableTable.m_entityHandles.front() = originalFirstEntity;
        if (!invalidGraphRejected || invalidDestination != sentinel
            || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                source) != qualificationsBeforeFailure
            || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceTable.handle)
                != tableQualifiedBeforeFailure
            || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceDictionary->handle)
                != dictionaryQualifiedBeforeFailure)
            return fail("invalid physical SORTENTSTABLE target was not refused atomically");
        if (!exportPartial()) {
            const auto& retryMembership = source.dwgSortEntsMemberships.front();
            std::size_t mismatchCount = 0u;
            std::size_t firstMismatch = mutableTable.m_entityHandles.size();
            for (std::size_t index = 0u;
                 index < retryMembership.m_entries.size()
                    && index < mutableTable.m_entityHandles.size()
                    && index < mutableTable.m_sortHandles.size(); ++index) {
                const auto& entry = retryMembership.m_entries[index];
                if (entry.m_entityHandle != mutableTable.m_entityHandles[index]
                    || entry.m_sortHandle != mutableTable.m_sortHandles[index]) {
                    if (firstMismatch == mutableTable.m_entityHandles.size())
                        firstMismatch = index;
                    ++mismatchCount;
                }
            }
            return fail("corrected physical SORTENTSTABLE could not retry on the same adapter: table-pairs="
                + std::to_string(mutableTable.m_entityHandles.size()) + "/"
                + std::to_string(mutableTable.m_sortHandles.size()) + " receipt="
                + std::to_string(retryMembership.m_entries.size()) + " first-entity="
                + std::to_string(mutableTable.m_entityHandles.empty() ? 0u
                    : mutableTable.m_entityHandles.front()) + "/"
                + std::to_string(retryMembership.m_entries.empty() ? 0u
                    : retryMembership.m_entries.front().m_entityHandle) + " first-sort="
                + std::to_string(mutableTable.m_sortHandles.empty() ? 0u
                    : mutableTable.m_sortHandles.front()) + "/"
                + std::to_string(retryMembership.m_entries.empty() ? 0u
                    : retryMembership.m_entries.front().m_sortHandle)
                + " owner=" + std::to_string(mutableTable.m_blockOwnerHandle)
                + "/" + std::to_string(retryMembership.m_blockOwnerHandle)
                + " receipt-handle=" + std::to_string(retryMembership.m_tableHandle)
                + " mismatch-count=" + std::to_string(mismatchCount)
                + " first-mismatch=" + std::to_string(firstMismatch));
        }
        if (!DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceTable.handle)
            || !DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceDictionary->handle))
            return fail("physical SORTENTSTABLE output did not qualify its matched owner DICTIONARY callback");

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1024
            || output.sortEntsTables.size() != 1u
            || output.rawSortEntsTables.size() != 1u
            || output.dictionaryCaptureFailed
            || output.sortEntsCaptureFailed)
            return fail("physical SORTENTSTABLE output readback mismatch: imported="
                + std::to_string(output.sourceFormat == dx_source_format::DXF)
                + " version=" + std::to_string(output.sourceVersion)
                + " typed=" + std::to_string(output.sortEntsTables.size())
                + " raw=" + std::to_string(output.rawSortEntsTables.size())
                + " dictFailed=" + std::to_string(output.dictionaryCaptureFailed)
                + " typedFailed=" + std::to_string(output.sortEntsCaptureFailed));

        const DRW_SortEntsTable& outputTable = output.sortEntsTables.front();
        const DRW_RawDxfObject& outputRaw = output.rawSortEntsTables.front();
        const auto outputDictionary = std::find_if(
            output.dictionaries.begin(), output.dictionaries.end(),
            [&outputTable](const DRW_Dictionary& dictionary) {
                return dictionary.handle == outputTable.parentHandle;
            });
        const auto outputBlockOwner = std::find_if(
            output.blockRecords.begin(), output.blockRecords.end(),
            [&sourceBlockOwner](const DRW_Block_Record& record) {
                return record.name == sourceBlockOwner->name;
            });
        const std::vector<const DRW_Entity*> outputOwnerEntities =
            outputBlockOwner == output.blockRecords.end()
                ? std::vector<const DRW_Entity*>{}
                : ownerEntities(output, *outputBlockOwner);
        if (outputOwnerEntities.size() != sourceOwnerEntities.size())
            return fail("physical SORTENTSTABLE owner entity count changed on readback");

        const auto outputNestedDictionaryEntry =
            std::find_if(outputDictionary->m_entries.begin(),
                         outputDictionary->m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_ASSOCNETWORK";
                });
        const auto outputNamedNetworkEntry =
            std::find_if(output.namedObjectDictionary.m_entries.begin(),
                         output.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_ASSOCNETWORK";
                });
        const auto outputNestedDictionary = outputNestedDictionaryEntry
                == outputDictionary->m_entries.end()
            ? output.dictionaries.end()
            : std::find_if(output.dictionaries.begin(), output.dictionaries.end(),
                [&outputNestedDictionaryEntry](const DRW_Dictionary& dictionary) {
                    return dictionary.handle
                        == outputNestedDictionaryEntry->m_handle;
                });
        const auto outputRootDictionary = outputNamedNetworkEntry
                == output.namedObjectDictionary.m_entries.end()
            ? output.dictionaries.end()
            : std::find_if(output.dictionaries.begin(), output.dictionaries.end(),
                [&outputNamedNetworkEntry](const DRW_Dictionary& dictionary) {
                    return dictionary.handle
                        == outputNamedNetworkEntry->m_handle;
                });
        const DRW_AssociativeObject* outputChildNetwork =
            outputNestedDictionary == output.dictionaries.end()
                || outputNestedDictionary->m_entries.size() != 1u
                || outputNestedDictionary->m_entries.front().m_name
                    != "ACAD_ASSOCNETWORK"
            ? nullptr : findNetwork(output.associativeObjects,
                outputNestedDictionary->m_entries.front().m_handle);
        const DRW_AssociativeObject* outputRootNetwork =
            outputChildNetwork == nullptr ? nullptr
            : findNetwork(output.associativeObjects,
                outputChildNetwork->m_owningNetworkHandle);
        const auto sameNetwork = [](const DRW_AssociativeObject& expected,
                                    const DRW_AssociativeObject& actual) {
            if (expected.handle != actual.handle
                || expected.m_recordName != actual.m_recordName
                || expected.parentHandle != actual.parentHandle
                || expected.reactorHandles != actual.reactorHandles
                || expected.xDictHandle != actual.xDictHandle
                || expected.m_classVersion != actual.m_classVersion
                || expected.m_geometryStatus != actual.m_geometryStatus
                || expected.m_owningNetworkHandle
                    != actual.m_owningNetworkHandle
                || expected.m_actionBodyHandle != actual.m_actionBodyHandle
                || expected.m_actionIndex != actual.m_actionIndex
                || expected.m_maxDependencyIndex
                    != actual.m_maxDependencyIndex
                || expected.m_networkVersion != actual.m_networkVersion
                || expected.m_networkActionIndex
                    != actual.m_networkActionIndex
                || !actual.m_networkFieldsParsed
                || expected.m_dependencies.size()
                    != actual.m_dependencies.size()
                || expected.m_actions.size() != actual.m_actions.size()
                || expected.m_ownedParams != actual.m_ownedParams
                || expected.m_ownedActions != actual.m_ownedActions)
                return false;
            for (std::size_t index = 0;
                 index < expected.m_dependencies.size(); ++index)
                if (expected.m_dependencies[index].m_isOwned
                        != actual.m_dependencies[index].m_isOwned
                    || expected.m_dependencies[index].m_handle
                        != actual.m_dependencies[index].m_handle)
                    return false;
            for (std::size_t index = 0;
                 index < expected.m_actions.size(); ++index)
                if (expected.m_actions[index].m_isOwned
                        != actual.m_actions[index].m_isOwned
                    || expected.m_actions[index].m_handle
                        != actual.m_actions[index].m_handle)
                    return false;
            return true;
        };
        const std::size_t outputNetworkCount = static_cast<std::size_t>(
            std::count_if(output.associativeObjects.begin(),
                output.associativeObjects.end(), [](
                    const DRW_AssociativeObject& record) {
                        return record.m_recordName == "ACDBASSOCNETWORK";
                    }));
        if (!output.hasNamedObjectDictionary || outputNetworkCount != 2u
            || outputNestedDictionaryEntry == outputDictionary->m_entries.end()
            || std::count_if(outputDictionary->m_entries.begin(),
                             outputDictionary->m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_ASSOCNETWORK";
                }) != 1
            || outputNamedNetworkEntry
                == output.namedObjectDictionary.m_entries.end()
            || std::count_if(output.namedObjectDictionary.m_entries.begin(),
                             output.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_ASSOCNETWORK";
                }) != 1
            || outputNestedDictionary == output.dictionaries.end()
            || outputRootDictionary == output.dictionaries.end()
            || outputChildNetwork == nullptr || outputRootNetwork == nullptr
            || outputRootDictionary->parentHandle
                != output.namedObjectDictionary.handle
            || outputRootNetwork->parentHandle != outputRootDictionary->handle
            || outputRootNetwork->reactorHandles
                != std::vector<std::uint32_t>{outputRootDictionary->handle}
            || outputNestedDictionary->parentHandle != outputDictionary->handle
            || outputNestedDictionary->reactorHandles
                != std::vector<std::uint32_t>{outputDictionary->handle}
            || outputChildNetwork->parentHandle
                != outputNestedDictionary->handle
            || outputChildNetwork->reactorHandles
                != std::vector<std::uint32_t>{outputNestedDictionary->handle}
            || outputChildNetwork->m_owningNetworkHandle
                != outputRootNetwork->handle
            || !sameNetwork(*sourceRootNetwork, *outputRootNetwork)
            || !sameNetwork(*sourceChildNetwork, *outputChildNetwork)
            || std::count_if(outputRootNetwork->m_actions.begin(),
                             outputRootNetwork->m_actions.end(),
                [outputChildNetwork](const DRW_AssociativeHandleRef& action) {
                    return !action.m_isOwned
                        && action.m_handle == outputChildNetwork->handle;
                }) != 1)
            return fail("physical SORTENTSTABLE output did not retain the exact root/child associative-network dictionary and action roles");

        if (sourceOwnerEntities.size() != outputOwnerEntities.size())
            return fail("physical SORTENTSTABLE owner entity census changed across output: source="
                + std::to_string(sourceOwnerEntities.size()) + " output="
                + std::to_string(outputOwnerEntities.size()) + " owner="
                + sourceBlockOwner->name + " sourceVersion="
                + std::to_string(static_cast<int>(source.sourceVersion)));
        std::map<std::uint32_t, std::uint32_t> sourceToOutputEntity;
        for (std::size_t index = 0; index < sourceOwnerEntities.size(); ++index) {
            const DRW_Entity* sourceEntity = sourceOwnerEntities[index];
            const DRW_Entity* outputEntity = outputOwnerEntities[index];
            const auto isConstraintLayer = [](const std::string& layer) {
                return layer == "*LayerNameForDynamicConstraint"
                    || layer == "*ADSK_CONSTRAINTS";
            };
            const bool constraintDimensionProjection =
                dynamic_cast<const DRW_Dimension*>(sourceEntity) != nullptr
                && dynamic_cast<const DRW_Dimension*>(outputEntity) != nullptr
                && isConstraintLayer(sourceEntity->layer)
                && isConstraintLayer(outputEntity->layer);
            if ((sourceEntity->eType != outputEntity->eType
                 && !constraintDimensionProjection)
                || !sourceToOutputEntity.emplace(
                    sourceEntity->handle, outputEntity->handle).second)
                return fail("physical SORTENTSTABLE owner entity order/type is not stable across output at index "
                    + std::to_string(index) + " source-handle="
                    + std::to_string(sourceOwnerEntities[index]->handle)
                    + " output-handle="
                    + std::to_string(outputOwnerEntities[index]->handle)
                    + " source-type="
                    + std::to_string(static_cast<int>(sourceOwnerEntities[index]->eType))
                    + " output-type="
                    + std::to_string(static_cast<int>(outputOwnerEntities[index]->eType))
                    + " source-dimension-flags="
                    + std::to_string(dynamic_cast<const DRW_Dimension*>(
                        sourceOwnerEntities[index]) != nullptr
                        ? dynamic_cast<const DRW_Dimension*>(
                            sourceOwnerEntities[index])->type : -1)
                    + " output-dimension-flags="
                    + std::to_string(dynamic_cast<const DRW_Dimension*>(
                        outputOwnerEntities[index]) != nullptr
                        ? dynamic_cast<const DRW_Dimension*>(
                            outputOwnerEntities[index])->type : -1)
                    + " source-layer=" + sourceOwnerEntities[index]->layer
                    + " output-layer=" + outputOwnerEntities[index]->layer
                    + " owner=" + sourceBlockOwner->name);
        }
        if (outputTable.handle != sourceTable.handle
            || outputTable.parentHandle != sourceTable.parentHandle
            || outputTable.m_blockOwnerHandle != sourceTable.m_blockOwnerHandle
            || outputTable.reactorHandles != sourceTable.reactorHandles
            || outputTable.m_sortHandles.size() != sourceMembership.m_entries.size()
            || outputDictionary == output.dictionaries.end()
            || outputBlockOwner == output.blockRecords.end()
            || outputBlockOwner->xDictHandle != outputDictionary->handle
            || outputDictionary->parentHandle != outputBlockOwner->handle
            || outputDictionary->m_entries.size() != sourceDictionary->m_entries.size())
            return fail("physical SORTENTSTABLE identity/owner readback mismatch: table="
                + std::to_string(outputTable.handle) + "/"
                + std::to_string(sourceTable.handle)
                + " parent=" + std::to_string(outputTable.parentHandle) + "/"
                + std::to_string(sourceTable.parentHandle)
                + " blockOwner=" + std::to_string(outputTable.m_blockOwnerHandle) + "/"
                + std::to_string(sourceTable.m_blockOwnerHandle)
                + " reactors=" + std::to_string(outputTable.reactorHandles.size()) + "/"
                + std::to_string(sourceTable.reactorHandles.size()) + " eq="
                + std::to_string(outputTable.reactorHandles == sourceTable.reactorHandles)
                + " entities=" + std::to_string(outputTable.m_entityHandles.size()) + "/"
                + std::to_string(sourceTable.m_entityHandles.size())
                + " first=" + std::to_string(outputTable.m_entityHandles.empty()
                    ? 0u : outputTable.m_entityHandles.front())
                + "/" + std::to_string(sourceTable.m_entityHandles.empty()
                    ? 0u : sourceTable.m_entityHandles.front())
                + " sorts=" + std::to_string(outputTable.m_sortHandles.size()) + "/"
                + std::to_string(sourceMembership.m_entries.size())
                + " dictionary=" + std::to_string(outputDictionary != output.dictionaries.end())
                + " outputBlock=" + std::to_string(outputBlockOwner != output.blockRecords.end())
                + " xdict=" + std::to_string(outputBlockOwner == output.blockRecords.end()
                    ? 0u : outputBlockOwner->xDictHandle)
                + "/" + std::to_string(outputDictionary == output.dictionaries.end()
                    ? 0u : outputDictionary->handle)
                + " dictParent=" + std::to_string(outputDictionary == output.dictionaries.end()
                    ? 0u : outputDictionary->parentHandle)
                + " dictOwner=" + std::to_string(outputBlockOwner == output.blockRecords.end()
                    ? 0u : outputBlockOwner->handle)
                + " entries=" + std::to_string(outputDictionary == output.dictionaries.end()
                    ? 0u : outputDictionary->m_entries.size())
                + "/" + std::to_string(sourceDictionary->m_entries.size()));
        for (std::size_t index = 0;
             index < sourceDictionary->m_entries.size(); ++index) {
            const DRW_Dictionary::Entry& expected =
                sourceDictionary->m_entries[index];
            const DRW_Dictionary::Entry& actual =
                outputDictionary->m_entries[index];
            if (actual.m_name != expected.m_name
                || actual.m_handle != expected.m_handle)
                return fail("physical SORTENTSTABLE owner dictionary ordered entries changed on readback");
        }
        std::map<std::uint32_t, std::vector<std::uint32_t>> sortKeysBySourceEntity;
        for (std::size_t index = 0;
             index < sourceMembership.m_entries.size(); ++index) {
            const auto& receipt = sourceMembership.m_entries[index];
            if (sourceToOutputEntity.count(receipt.m_entityHandle) == 0u)
                return fail("physical SORTENTSTABLE source target has no output entity identity binding");
            const std::uint32_t expectedSortKey = receipt.m_sortFallsBackToEntity
                ? receipt.m_entityHandle : receipt.m_sortHandle;
            sortKeysBySourceEntity[receipt.m_entityHandle].push_back(
                expectedSortKey);
        }
        std::vector<std::uint32_t> expectedOutputEntities;
        std::vector<std::uint32_t> expectedOutputSortKeys;
        for (const DRW_Entity* sourceEntity : sourceOwnerEntities) {
            const auto mapped = sourceToOutputEntity.find(sourceEntity->handle);
            if (mapped == sourceToOutputEntity.end())
                return fail("physical SORTENTSTABLE owner entity identity binding disappeared");
            const auto keys = sortKeysBySourceEntity.find(sourceEntity->handle);
            if (keys == sortKeysBySourceEntity.end()) {
                expectedOutputEntities.push_back(mapped->second);
                expectedOutputSortKeys.push_back(sourceEntity->handle);
                continue;
            }
            for (const std::uint32_t key : keys->second) {
                expectedOutputEntities.push_back(mapped->second);
                expectedOutputSortKeys.push_back(key);
            }
        }
        if (outputTable.m_entityHandles != expectedOutputEntities
            || outputTable.m_sortHandles != expectedOutputSortKeys)
            return fail("physical SORTENTSTABLE mapped ordered output pairs or null-sort fallback keys changed");
        if (outputRaw.name != "SORTENTSTABLE"
            || outputRaw.handle != outputTable.handle
            || outputRaw.parentHandle != outputTable.parentHandle)
            return fail("physical SORTENTSTABLE raw companion identity changed on readback");

        std::cerr << "Physical SORTENTSTABLE "
                  << (binary ? "binary" : "ASCII")
                  << " readback passed: 88 ordered pairs, source membership, "
                     "owner/dictionary roles, null-sort fallback, atomic "
                     "refusal and same-adapter retry.\n";
    }
    return true;
}

bool physicalSortEntsOwnerScopeQualification(
        const std::filesystem::path& sourcePath) {
    const std::vector<std::uint32_t> expectedTables = {
        0x00F3u, 0x106Au, 0x111Cu, 0x121Du
    };
    for (const bool binary : {false, true}) {
        dx_iface sourceReader;
        dx_data source;
        if (!sourceReader.fileImport(sourcePath.string(), &source, false)
            || source.sourceFormat != dx_source_format::DWG
            || source.sourceVersion != DRW::AC1024
            || source.sortEntsTables.size() != expectedTables.size())
            return fail("physical owner-scope source is not the four-table AC1024 profile");

        std::uint32_t eligibleTable = 0u;
        for (const std::uint32_t expectedTable : expectedTables) {
            const auto table = std::find_if(source.sortEntsTables.begin(),
                source.sortEntsTables.end(), [expectedTable](
                    const DRW_SortEntsTable& candidate) {
                        return candidate.handle == expectedTable;
                    });
            if (table == source.sortEntsTables.end())
                return fail("physical owner-scope SORTENTSTABLE identity is missing");
            const auto owner = std::find_if(source.blockRecords.begin(),
                source.blockRecords.end(), [&table](
                    const DRW_Block_Record& candidate) {
                        return candidate.handle == table->m_blockOwnerHandle;
                    });
            if (owner == source.blockRecords.end()
                || ((owner->name == "*Model_Space"
                     || owner->name == "*Paper_Space")
                    != (expectedTable == 0x00F3u)))
                return fail("physical owner-scope SORTENTSTABLE owner role changed");
            if (owner->name == "*Model_Space"
                || owner->name == "*Paper_Space")
                eligibleTable = table->handle;
        }
        if (eligibleTable != 0x00F3u)
            return fail("physical owner-scope source has an unexpected DXF-space table");

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-sortents-owner-scope-"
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
        if (!writer.fileExport(outputPath.string(), DRW::AC1024, binary,
                &source, false, true,
                dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::AllowPartial))
            return fail("physical owner-scope partial output failed");
        dx_data emitted;
        dx_iface emittedReader;
        if (!emittedReader.fileImport(outputPath.string(), &emitted, false)
            || emitted.sortEntsTables.size() != 1u
            || emitted.sortEntsTables.front().handle != eligibleTable)
            return fail("physical owner-scope output contains an ineligible table");
        for (const DRW_Block_Record& block : emitted.blockRecords) {
            if (block.xDictHandle == 0u)
                continue;
            const auto dictionary = std::find_if(emitted.dictionaries.begin(),
                emitted.dictionaries.end(), [&block](
                    const DRW_Dictionary& candidate) {
                        return candidate.handle == block.xDictHandle;
                    });
            if (dictionary == emitted.dictionaries.end())
                return fail("owner-scope omission left a dangling BLOCK_RECORD extension-dictionary handle");
            for (const DRW_Dictionary::Entry& entry : dictionary->m_entries)
                if (entry.m_name == "ACAD_SORTENTS"
                    && entry.m_handle != eligibleTable
                    && std::none_of(emitted.sortEntsTables.begin(),
                        emitted.sortEntsTables.end(), [&entry](
                            const DRW_SortEntsTable& table) {
                                return table.handle == entry.m_handle;
                            }))
                    return fail("owner-scope omission left an orphaned SORTENTSTABLE dictionary entry");
        }
        for (const std::uint32_t expectedTable : expectedTables) {
            const bool qualified =
                DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration, expectedTable);
            if (qualified != (expectedTable == eligibleTable))
                return fail("physical SORTENTSTABLE output qualification exceeded the documented space-owner scope");
        }
        std::cerr << "Physical SORTENTSTABLE "
                  << (binary ? "binary" : "ASCII")
                  << " owner-scope qualification passed: one Model/Paper Space "
                     "table qualified; named block tables remain unqualified.\n";
    }
    return true;
}

bool physicalEmptyNamedSortEntsNoopOutputReadback(
        const std::filesystem::path& sourcePath) {
    struct ExpectedSource {
        std::uint32_t table;
        std::uint32_t dictionary;
        std::uint32_t owner;
    };
    const std::array<ExpectedSource, 6> expected{{
        {0x1BB9u, 0x110Eu, 0x110Du},
        {0x1BBAu, 0x1146u, 0x1145u},
        {0x1F66u, 0x1F65u, 0x1F57u},
        {0x1FB3u, 0x1FB2u, 0x1FA4u},
        {0x2037u, 0x2032u, 0x201Eu},
        {0x2090u, 0x208Bu, 0x2077u}
    }};
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024
        || !source.dwgReadOutcome.operationSucceeded
        || source.dwgReadOutcome.opaqueViewCallbacks != 490u)
        return fail("empty named SORTENTSTABLE source is not the pinned complete AC1024 profile");

    for (const ExpectedSource& profile : expected) {
        const auto table = std::find_if(source.sortEntsTables.begin(),
            source.sortEntsTables.end(), [&profile](
                    const DRW_SortEntsTable& candidate) {
                return candidate.handle == profile.table;
            });
        const auto dictionary = std::find_if(source.dictionaries.begin(),
            source.dictionaries.end(), [&profile](
                    const DRW_Dictionary& candidate) {
                return candidate.handle == profile.dictionary;
            });
        const auto owner = std::find_if(source.blockRecords.begin(),
            source.blockRecords.end(), [&profile](
                    const DRW_Block_Record& candidate) {
                return candidate.handle == profile.owner;
            });
        const auto membership = std::find_if(
            source.dwgSortEntsMemberships.begin(),
            source.dwgSortEntsMemberships.end(), [&profile](
                    const DRW_DwgSortEntsMembership& candidate) {
                return candidate.m_tableHandle == profile.table;
            });
        const std::size_t sortEntryCount =
            dictionary == source.dictionaries.end() ? 0u
            : static_cast<std::size_t>(std::count_if(
                dictionary->m_entries.begin(), dictionary->m_entries.end(),
                [&profile](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_SORTENTS"
                        && entry.m_handle == profile.table;
                }));
        if (table == source.sortEntsTables.end()
            || table->parentHandle != profile.dictionary
            || table->m_blockOwnerHandle != profile.owner
            || !table->m_entityHandles.empty()
            || !table->m_sortHandles.empty()
            || table->xDictHandle != 0u
            || (table->reactorHandles
                != std::vector<std::uint32_t>{profile.dictionary})
            || dictionary == source.dictionaries.end()
            || dictionary->parentHandle != profile.owner
            || sortEntryCount != 1u
            || owner == source.blockRecords.end()
            || owner->xDictHandle != profile.dictionary
            || owner->name == "*Model_Space"
            || owner->name == "*Paper_Space"
            || membership == source.dwgSortEntsMemberships.end()
            || !membership->m_complete
            || !membership->m_hasSourceLocation
            || !membership->m_classStreamOrdinal.has_value()
            || membership->m_recordName != "SORTENTSTABLE"
            || membership->m_className != "AcDbSortentsTable"
            || !membership->m_entries.empty())
            return fail("empty named SORTENTSTABLE source identity/owner/membership changed");
    }

    for (const bool binary : {false, true}) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-empty-named-sortents-"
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
            "preserve empty named SORTENTSTABLE destination\n";
        const auto seedDestination = [&]() {
            std::ofstream output(outputPath,
                std::ios::binary | std::ios::trunc);
            return output && static_cast<bool>(output << sentinel);
        };
        const auto destinationIsSentinel = [&]() {
            std::ifstream input(outputPath, std::ios::binary);
            const std::string contents{
                std::istreambuf_iterator<char>(input), {}};
            return contents == sentinel;
        };
        dx_iface writer;
        const auto exportStrict = [&]() {
            return writer.fileExport(outputPath.string(), DRW::AC1024,
                binary, &source, false, true,
                dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete);
        };
        const auto table = std::find_if(source.sortEntsTables.begin(),
            source.sortEntsTables.end(), [](const DRW_SortEntsTable& value) {
                return value.handle == 0x1BB9u;
            });
        if (table == source.sortEntsTables.end() || !seedDestination())
            return fail("could not seed the physical empty-table refusal control");
        const std::size_t qualifiedBefore =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                source);
        const bool tableQualifiedBefore =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, 0x1BB9u);
        const std::vector<std::uint32_t> originalReactors =
            table->reactorHandles;
        DRW_SortEntsTable& mutableTable = *table;
        mutableTable.reactorHandles = {0xDEADu};
        const bool malformedRejected = !exportStrict();
        mutableTable.reactorHandles = originalReactors;
        if (!malformedRejected || !destinationIsSentinel()
            || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                source) != qualifiedBefore
            || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, 0x1BB9u)
                != tableQualifiedBefore)
            return fail("malformed empty-table reactor was not refused atomically");
        if (!exportStrict())
            return fail("corrected empty named SORTENTSTABLE could not retry on the same adapter");
        if (DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                source) != source.dwgReadOutcome.opaqueViewCallbacks)
            return fail("strict retry did not qualify every captured opaque callback");
        for (const ExpectedSource& profile : expected)
            if (!DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration, profile.table)
                || !DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    source, source.importGeneration, profile.dictionary))
                return fail("strict retry did not qualify an omitted table and its owner dictionary");

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1024
            || output.dictionaryCaptureFailed
            || output.sortEntsCaptureFailed)
            return fail("strict empty-table output failed fresh DXF import");
        for (const ExpectedSource& profile : expected) {
            const auto sourceOwner = std::find_if(source.blockRecords.begin(),
                source.blockRecords.end(), [&profile](
                        const DRW_Block_Record& candidate) {
                    return candidate.handle == profile.owner;
                });
            if (sourceOwner == source.blockRecords.end())
                return fail("source BLOCK_RECORD disappeared before readback comparison");
            const auto outputOwner = std::find_if(output.blockRecords.begin(),
                output.blockRecords.end(), [&sourceOwner](
                        const DRW_Block_Record& candidate) {
                    return candidate.name == sourceOwner->name;
                });
            if (outputOwner == output.blockRecords.end()
                || outputOwner->xDictHandle == 0u)
                return fail("strict readback lost the named-block extension-dictionary owner");
            const auto sourceDictionary = std::find_if(
                source.dictionaries.begin(), source.dictionaries.end(),
                [&profile](const DRW_Dictionary& candidate) {
                    return candidate.handle == profile.dictionary;
                });
            const auto outputDictionary = std::find_if(
                output.dictionaries.begin(), output.dictionaries.end(),
                [&outputOwner](const DRW_Dictionary& candidate) {
                    return candidate.handle == outputOwner->xDictHandle;
                });
            if (sourceDictionary == source.dictionaries.end()
                || outputDictionary == output.dictionaries.end()
                || outputDictionary->parentHandle != outputOwner->handle)
                return fail("strict readback lost the projected owner dictionary");
            std::vector<std::string> expectedEntryNames;
            for (const DRW_Dictionary::Entry& entry :
                 sourceDictionary->m_entries) {
                if (entry.m_name == "ACAD_SORTENTS"
                    && entry.m_handle == profile.table)
                    continue;
                expectedEntryNames.push_back(entry.m_name);
            }
            if (expectedEntryNames.size() != outputDictionary->m_entries.size())
                return fail("strict readback changed unrelated owner-dictionary membership");
            for (std::size_t index = 0u;
                 index < expectedEntryNames.size(); ++index)
                if (outputDictionary->m_entries[index].m_name
                        != expectedEntryNames[index]
                    || outputDictionary->m_entries[index].m_handle == 0u
                    || outputDictionary->m_entries[index].m_handle
                        == DRW::NoHandle)
                    return fail("strict readback changed projected dictionary order or target identity");
            for (const DRW_SortEntsTable& outputTable : output.sortEntsTables)
                if (outputTable.m_blockOwnerHandle == outputOwner->handle)
                    return fail("strict readback emitted a named-block SORTENTSTABLE no-op");
        }
        std::cerr << "Physical AC1024 empty named-block SORTENTSTABLE "
                  << (binary ? "binary" : "ASCII")
                  << " strict output passed: six omitted tables, projected "
                     "dictionary readback, all callbacks qualified, atomic "
                     "refusal and same-adapter retry.\n";
    }
    return true;
}

// The AC1018 ET witness uses an unnamed SHX shape style at DF. Keep
// the shape and vertical bits distinct when isolating other object graphs.
DRW_Textstyle* etShapeStyle(dx_data& source) {
    DRW_Textstyle* result = nullptr;
    for (auto& style : source.textStyles) {
        if (!style.name.empty()) continue;
        if (result || style.handle != 0xDFu || style.font != "ltypeshp.shx"
            || !style.bigFont.empty() || (style.flags & 0x05) != 0x01)
            return nullptr;
        result = &style;
    }
    return result;
}

// The four ET object tests select a subset of the imported graph. Verify
// the entire excluded named-block sort edge before removing it and its
// dictionary baseline together. Neither object earns output evidence.
// DICTIONARYVAR exercises the inactive-gradient refusal and retry itself.
bool selectEtObjects(dx_data& source, const char* styleName, bool keepStops = false) {
    auto* shape = etShapeStyle(source);
    if (!shape || source.sourceVersion != DRW::AC1018
        || source.sortEntsTables.size() != 1u || source.dwgSortEntsMemberships.size() != 1u)
        return false;
    const auto& table = source.sortEntsTables.front();
    const auto& receipt = source.dwgSortEntsMemberships.front();
    const auto dict = std::find_if(source.dictionaries.begin(), source.dictionaries.end(),
        [](const DRW_Dictionary& row) { return row.handle == 0x2CDu; });
    const auto block = std::find_if(source.blockRecords.begin(), source.blockRecords.end(),
        [](const DRW_Block_Record& row) { return row.handle == 0x24Cu; });
    if (block == source.blockRecords.end() || block->name != "ET Border block"
        || block->xDictHandle != 0x2CDu || dict == source.dictionaries.end()
        || dict->parentHandle != block->handle || dict->m_entries.size() != 1u
        || dict->m_entries.front().m_name != "ACAD_SORTENTS"
        || dict->m_entries.front().m_handle != 0x2CEu || table.handle != 0x2CEu
        || table.parentHandle != dict->handle || table.m_blockOwnerHandle != block->handle
        || !table.hasCompleteDwgEntries() || table.m_entityHandles.size() != 109u
        || table.m_sortHandles.size() != 109u || !receipt.m_complete
        || receipt.m_entries.size() != 109u || receipt.m_version != source.sourceVersion
        || receipt.m_blockOwnerHandle != block->handle || receipt.m_tableHandle != table.handle)
        return false;
    for (std::size_t i = 0; i < receipt.m_entries.size(); ++i) {
        const auto& pair = receipt.m_entries[i];
        if (pair.m_ordinal != i || pair.m_entityHandle != table.m_entityHandles[i]
            || pair.m_sortHandle != table.m_sortHandles[i])
            return false;
    }
    DRW_Hatch* hatch = nullptr;
    for (const auto* owner : source.blocks) {
        if (!owner) return false;
        for (auto* entity : owner->ent) {
            auto* candidate = dynamic_cast<DRW_Hatch*>(entity);
            if (!candidate) continue;
            if (hatch || entity->handle != 0x2BAu || entity->parentHandle != block->handle)
                return false;
            hatch = candidate;
        }
    }
    if (!hatch || hatch->gradColors.size() != 2u || hatch->gradName != "INVCURVED"
        || hatch->isGradient != 0 || hatch->name != "SOLID"
        || hatch->gradColors[0].value != 0.0 || hatch->gradColors[1].value != 1.0
        || !DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
            source, source.importGeneration, dict->handle))
        return false;
    if (!keepStops) hatch->gradColors.clear();
    shape->name = styleName;
    DxIfaceStandardDwgCaptureTestAccess::eraseStandardObjectFrame(source, dict->handle);
    block->xDictHandle = 0u;
    source.dictionaries.erase(dict);
    source.dwgSortEntsMemberships.clear();
    source.sortEntsTables.clear();
    return true;
}

bool physicalDictionaryDefaultOutputReadback(
        const std::filesystem::path& sourcePath,
        bool requireAc1018 = false,
        bool sameVersionAc1021 = false,
        bool ac1018PulleyProfile = false) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || (source.sourceVersion != DRW::AC1015
            && source.sourceVersion != DRW::AC1021
            && source.sourceVersion != DRW::AC1024
            && source.sourceVersion != DRW::AC1018)
        || (requireAc1018 && source.sourceVersion != DRW::AC1018)
        || (sameVersionAc1021 && source.sourceVersion != DRW::AC1021)
        || (ac1018PulleyProfile
            && source.sourceVersion != DRW::AC1018)
        || !source.hasSingleSuccessfulDictionaryDefaultImport()
        || !source.hasNamedObjectDictionary
        || source.dictionaryWithDefaults.size() != 1u
        || source.placeholders.size() != 1u
        || !source.rawDictionaryWithDefaults.empty()
        || !source.rawPlaceholders.empty()
        || source.dictionaryWithDefaults.front().handle
            != (ac1018PulleyProfile ? 0x242Cu : 0x0eu)
        || source.placeholders.front().handle
            != (ac1018PulleyProfile ? 0x242Du : 0x0fu))
        return fail("physical dictionary-default source is not the admitted AC1015/AC1018/AC1021/AC1024 typed pair");

    const DRW::Version targetVersion = ac1018PulleyProfile
        ? DRW::AC1018
        : sameVersionAc1021 ? DRW::AC1021 : DRW::AC1024;

    const std::uint32_t sourceDictionaryHandle =
        source.dictionaryWithDefaults.front().handle;
    const std::uint32_t sourcePlaceholderHandle =
        source.placeholders.front().handle;
    const DRW_UnsupportedObject* dictionaryFrame =
        DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
            source, source.importGeneration, sourceDictionaryHandle);
    const DRW_UnsupportedObject* placeholderFrame =
        DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
            source, source.importGeneration, sourcePlaceholderHandle);
    if (sourceDictionaryHandle
            != (ac1018PulleyProfile ? 0x242Cu : 0x0eu)
        || sourcePlaceholderHandle
            != (ac1018PulleyProfile ? 0x242Du : 0x0fu)
        || dictionaryFrame == nullptr || placeholderFrame == nullptr
        || dictionaryFrame->m_objectType != 500
        || dictionaryFrame->m_handle != sourceDictionaryHandle
        || dictionaryFrame->m_version != source.sourceVersion
        || dictionaryFrame->m_recordName != "ACDBDICTIONARYWDFLT"
        || dictionaryFrame->m_className != "AcDbDictionaryWithDefault"
        || !dictionaryFrame->m_isCustomClass
        || dictionaryFrame->m_isEntity
        || placeholderFrame->m_objectType != 80
        || placeholderFrame->m_handle != sourcePlaceholderHandle
        || placeholderFrame->m_version != source.sourceVersion
        || !placeholderFrame->m_recordName.empty()
        || !placeholderFrame->m_className.empty()
        || placeholderFrame->m_isCustomClass
        || placeholderFrame->m_isEntity)
        return fail("physical dictionary-default callbacks do not match their source-bound object identities");

    if (source.sourceVersion == DRW::AC1018
        && !ac1018PulleyProfile) {
        if (source.dwgReadOutcome.opaqueViewCallbacks != 23u)
            return fail("physical AC1018 dictionary-default source callback census changed");
        if (!selectEtObjects(source, "ET_DICTIONARY_DEFAULT_PROFILE_ISOLATION"))
            return fail("physical AC1018 ET object selection profile changed");
    }

    const DRW_DictionaryWithDefault& sourceDictionary =
        source.dictionaryWithDefaults.front();
    const DRW_AcDbPlaceholder& sourcePlaceholder = source.placeholders.front();
    const auto sourceRootEntry = std::find_if(
        source.namedObjectDictionary.m_entries.begin(),
        source.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_PLOTSTYLENAME";
        });
    if (sourceRootEntry == source.namedObjectDictionary.m_entries.end()
        || std::count_if(source.namedObjectDictionary.m_entries.begin(),
                         source.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_PLOTSTYLENAME";
            }) != 1
        || sourceRootEntry->m_handle != sourceDictionary.handle
        || sourceDictionary.parentHandle
            != source.namedObjectDictionary.handle
        || !sourceDictionary.hasCompleteDwgEntries()
        || sourceDictionary.cloning != 1
        || sourceDictionary.hardOwner != 0
        || sourceDictionary.m_entries.size() != 1u
        || sourceDictionary.m_entries.front().m_name != "Normal"
        || sourceDictionary.m_entries.front().m_handle
            != sourcePlaceholder.handle
        || sourceDictionary.m_defaultEntryHandle != sourcePlaceholder.handle
        || sourcePlaceholder.parentHandle != sourceDictionary.handle
        || sourceDictionary.xDictHandle != 0u
        || sourceDictionary.reactorHandles
            != std::vector<std::uint32_t>{source.namedObjectDictionary.handle}
        || !sourceDictionary.appData.empty()
        || !sourceDictionary.extData.empty()
        || sourcePlaceholder.xDictHandle != 0u
        || sourcePlaceholder.reactorHandles
            != std::vector<std::uint32_t>{sourceDictionary.handle}
        || !sourcePlaceholder.appData.empty()
        || !sourcePlaceholder.extData.empty())
        return fail("physical plot-style dictionary/default/owner roles are not uniquely closed");

    dx_data selectedSource;
    dx_data* outputSource = &source;
    if (source.sourceVersion == DRW::AC1021) {
        if (!DxIfaceStandardDwgCaptureTestAccess::
                selectPhysicalDictionaryDefaultGraph(source, selectedSource))
            return fail("physical AC1021 dictionary-default graph could not be projected from its source-bound records");
        outputSource = &selectedSource;
    }

    const auto parseHandle = [](const DRW_Variant& value,
                                std::uint32_t& result) {
        if (value.type() == DRW_Variant::INTEGER) {
            if (value.i_val() < 0
                || static_cast<std::uint64_t>(value.i_val())
                    > std::numeric_limits<std::uint32_t>::max())
                return false;
            result = static_cast<std::uint32_t>(value.i_val());
            return true;
        }
        if (value.type() != DRW_Variant::STRING || value.c_str() == nullptr)
            return false;
        const std::string text(value.c_str());
        std::uint64_t parsed = 0u;
        const auto conversion = std::from_chars(
            text.data(), text.data() + text.size(), parsed, 16);
        if (conversion.ec != std::errc{}
            || conversion.ptr != text.data() + text.size()
            || parsed > std::numeric_limits<std::uint32_t>::max())
            return false;
        result = static_cast<std::uint32_t>(parsed);
        return true;
    };

    const auto outputClassCount = [](const dx_data& data,
                                     const std::string& recordName) {
        const auto found = std::find_if(
            data.dxfClasses.begin(), data.dxfClasses.end(),
            [&recordName](const DRW_Class& value) {
                return value.recName == recordName;
            });
        return found == data.dxfClasses.end() ? -1 : found->instanceCount;
    };
    const auto reactorAppDataMatches = [&parseHandle](
            const DRW_TableEntry& record,
            const std::vector<std::uint32_t>& expectedReactors) {
        if (expectedReactors.empty())
            return record.appData.empty();
        if (record.appData.size() != 1u)
            return false;
        const std::list<DRW_Variant>& group = record.appData.front();
        if (group.size() != expectedReactors.size() + 2u)
            return false;
        auto field = group.begin();
        if (field->code() != 102 || field->type() != DRW_Variant::STRING
            || field->c_str() == nullptr
            || std::string(field->c_str()) != "ACAD_REACTORS")
            return false;
        ++field;
        for (const std::uint32_t expected : expectedReactors) {
            std::uint32_t actual = 0u;
            if (field == group.end() || field->code() != 330
                || !parseHandle(*field, actual) || actual != expected)
                return false;
            ++field;
        }
        return field != group.end() && field->code() == 102
            && field->type() == DRW_Variant::STRING
            && field->c_str() != nullptr
            && std::string(field->c_str()) == "}";
    };

    for (const bool binary : {false, true}) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dictionary-default-physical-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel = "preserve physical dictionary-default destination\n";
        {
            std::ofstream existing(outputPath, std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not seed physical dictionary-default destination sentinel");
        }

        dx_iface writer;
        const auto exportPartial = [&]() {
            return writer.fileExport(
                outputPath.string(), targetVersion, binary, outputSource, false, true,
                dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        DRW_AcDbPlaceholder& mutablePlaceholder =
            outputSource->placeholders.front();
        const std::size_t qualificationsBeforeFailure =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                *outputSource);
        const bool dictionaryQualifiedBeforeFailure =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                *outputSource, outputSource->importGeneration,
                sourceDictionaryHandle);
        const bool placeholderQualifiedBeforeFailure =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                *outputSource, outputSource->importGeneration,
                sourcePlaceholderHandle);
        const std::vector<std::uint32_t> sourceReactors =
            mutablePlaceholder.reactorHandles;
        mutablePlaceholder.reactorHandles = {DRW::NoHandle};
        const bool invalidGraphRejected = !exportPartial();
        std::ifstream invalidOutput(outputPath, std::ios::binary);
        const std::string invalidDestination{
            std::istreambuf_iterator<char>{invalidOutput}, {}};
        mutablePlaceholder.reactorHandles = sourceReactors;
        if (!invalidGraphRejected || invalidDestination != sentinel
            || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                *outputSource) != qualificationsBeforeFailure
            || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                *outputSource, outputSource->importGeneration,
                sourceDictionaryHandle)
                != dictionaryQualifiedBeforeFailure
            || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                *outputSource, outputSource->importGeneration,
                sourcePlaceholderHandle)
                != placeholderQualifiedBeforeFailure)
            return fail("invalid physical PLACEHOLDER owner-reactor edge was not refused atomically");
        if (!exportPartial())
            return fail("corrected physical dictionary-default graph could not retry on the same adapter");
        if (!DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                *outputSource, outputSource->importGeneration,
                sourceDictionaryHandle)
            || !DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                *outputSource, outputSource->importGeneration,
                sourcePlaceholderHandle))
            return fail("successful physical dictionary-default output did not qualify both source callbacks");

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != targetVersion
            || !output.hasSingleSuccessfulDictionaryDefaultImport()
            || !output.hasNamedObjectDictionary
            || output.dictionaryWithDefaults.size() != 1u
            || output.rawDictionaryWithDefaults.size() != 1u
            || !output.placeholders.empty()
            || output.rawPlaceholders.size() != 1u)
            return fail("physical dictionary-default output did not freshly reimport as one complete typed/raw pair");

        const DRW_DictionaryWithDefault& outputDictionary =
            output.dictionaryWithDefaults.front();
        const DRW_RawDxfObject& outputPlaceholder =
            output.rawPlaceholders.front();
        const auto outputRootEntry = std::find_if(
            output.namedObjectDictionary.m_entries.begin(),
            output.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_PLOTSTYLENAME";
            });
        if (std::count_if(output.namedObjectDictionary.m_entries.begin(),
                          output.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_PLOTSTYLENAME";
                }) != 1
            || outputRootEntry == output.namedObjectDictionary.m_entries.end()
            || outputRootEntry->m_handle != outputDictionary.handle
            || output.namedObjectDictionary.parentHandle != 0u
            || outputDictionary.parentHandle
                != output.namedObjectDictionary.handle
            || outputDictionary.cloning != sourceDictionary.cloning
            || outputDictionary.hardOwner != sourceDictionary.hardOwner
            || outputDictionary.xDictHandle != 0u
            || outputDictionary.reactorHandles
                != std::vector<std::uint32_t>{
                    output.namedObjectDictionary.handle}
            || !reactorAppDataMatches(outputDictionary,
                {output.namedObjectDictionary.handle})
            || !outputDictionary.extData.empty()
            || outputDictionary.m_entries.size()
                != sourceDictionary.m_entries.size()
            || outputDictionary.m_entries.front().m_name
                != sourceDictionary.m_entries.front().m_name
            || outputDictionary.m_entries.front().m_handle
                != outputPlaceholder.handle
            || outputDictionary.m_defaultEntryHandle
                != outputPlaceholder.handle
            || outputPlaceholder.parentHandle != outputDictionary.handle
            || outputClassCount(output, source.sourceVersion == DRW::AC1015
                ? "ACDBDICTIONARYWDFLT" : "DICTIONARYWDFLT") != 1
            || outputClassCount(output, "ACDBPLACEHOLDER") != 1)
            return fail("physical dictionary-default readback mismatch: root="
                + std::to_string(outputRootEntry == output.namedObjectDictionary.m_entries.end()
                    ? static_cast<std::uint32_t>(DRW::NoHandle)
                    : outputRootEntry->m_handle)
                + "/" + std::to_string(outputDictionary.handle)
                + " parent=" + std::to_string(outputDictionary.parentHandle)
                + "/" + std::to_string(output.namedObjectDictionary.handle)
                + " cloning=" + std::to_string(outputDictionary.cloning)
                + "/" + std::to_string(sourceDictionary.cloning)
                + " hardOwner=" + std::to_string(outputDictionary.hardOwner)
                + "/" + std::to_string(sourceDictionary.hardOwner)
                + " entries=" + std::to_string(outputDictionary.m_entries.size())
                + "/" + std::to_string(sourceDictionary.m_entries.size())
                + " default=" + std::to_string(outputDictionary.m_defaultEntryHandle)
                + "/" + std::to_string(outputPlaceholder.handle)
                + " placeholderOwner=" + std::to_string(outputPlaceholder.parentHandle)
                + " entryName=" + std::string(outputDictionary.m_entries.empty()
                    ? "<empty>" : outputDictionary.m_entries.front().m_name.c_str())
                + "/" + std::string(sourceDictionary.m_entries.front().m_name.c_str())
                + " entryTarget=" + std::to_string(outputDictionary.m_entries.empty()
                    ? static_cast<std::uint32_t>(DRW::NoHandle)
                    : outputDictionary.m_entries.front().m_handle)
                + "/" + std::to_string(outputPlaceholder.handle)
                + " nodParent=" + std::to_string(output.namedObjectDictionary.parentHandle)
                + " xdict=" + std::to_string(outputDictionary.xDictHandle)
                + " reactors=" + std::to_string(outputDictionary.reactorHandles.size())
                + " app/ext=" + std::to_string(outputDictionary.appData.size())
                + "/" + std::to_string(outputDictionary.extData.size())
                + " classes=" + std::to_string(outputClassCount(output,
                    source.sourceVersion == DRW::AC1015 ? "ACDBDICTIONARYWDFLT" : "DICTIONARYWDFLT"))
                + "/" + std::to_string(outputClassCount(output, "ACDBPLACEHOLDER")));

        std::vector<std::uint32_t> placeholderOwners;
        std::vector<std::uint32_t> placeholderReactors;
        bool inReactors = false;
        for (const DRW_Variant& group : outputPlaceholder.groups) {
            if (group.code() == 102 && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr) {
                const std::string marker(group.c_str());
                if (marker == "{ACAD_REACTORS" && !inReactors)
                    inReactors = true;
                else if (marker == "}" && inReactors)
                    inReactors = false;
                else
                    return fail("physical PLACEHOLDER has an unbalanced or duplicate reactor scope");
            } else if (group.code() == 330) {
                std::uint32_t handle = 0u;
                if (!parseHandle(group, handle))
                    return fail("physical PLACEHOLDER contains a malformed owner/reactor handle");
                (inReactors ? placeholderReactors : placeholderOwners)
                    .push_back(handle);
            } else if (group.code() != 5) {
                return fail("physical PLACEHOLDER contains an unadmitted output field");
            }
        }
        if (inReactors
            || placeholderOwners
                != std::vector<std::uint32_t>{outputDictionary.handle}
            || placeholderReactors
                != std::vector<std::uint32_t>{outputDictionary.handle})
            return fail("physical PLACEHOLDER owner and reactor roles changed on readback");

        const std::size_t expectedQualified = ac1018PulleyProfile
            ? 2u : 21u;
        const std::size_t expectedCallbacks = ac1018PulleyProfile
            ? 20u : 23u;
        if (source.sourceVersion == DRW::AC1018
            && (DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                    source) != expectedQualified
                || source.dwgReadOutcome.opaqueViewCallbacks
                    != expectedCallbacks))
            return fail("AC1018 composed output qualification census mismatch: qualified="
                + std::to_string(DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(source))
                + " callbacks="
                + std::to_string(source.dwgReadOutcome.opaqueViewCallbacks));

    }
    std::cerr << "Physical DICTIONARYWDFLT/PLACEHOLDER ASCII and binary output, "
                 "source identity, root/default/owner/reactor roles, readback, "
                 "atomic refusal and same-adapter retry passed.\n";
    return true;
}

bool physicalMLineStyleOutputReadback(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || (source.sourceVersion != DRW::AC1015
            && source.sourceVersion != DRW::AC1018
            && source.sourceVersion != DRW::AC1024)
        || !source.hasSingleSuccessfulNamedResourceImport()
        || source.mLineStyleCaptureFailed
        || source.mLineStyles.size() != 1u
        || source.mLineStyles.front().handle != 0x18u
        || source.mLineStyles.front().name
            != (source.sourceVersion == DRW::AC1015
                ? "Standard" : "STANDARD")
        || source.mLineStyles.front().elements.size() != 2u)
        return fail("physical MLINESTYLE source is not an admitted AC1015/AC1018/AC1024 STANDARD sentinel profile");
    const DRW_MLineStyle& sourceStyle = source.mLineStyles.front();
    const DRW_UnsupportedObject* sourceStyleFrame =
        DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
            source, source.importGeneration, sourceStyle.handle);
    if (sourceStyleFrame == nullptr || sourceStyleFrame->m_objectType != 73
        || sourceStyleFrame->m_handle != sourceStyle.handle
        || sourceStyleFrame->m_isEntity
        || sourceStyleFrame->m_version != source.sourceVersion
        || sourceStyleFrame->m_hasDataStorage
        || (source.sourceVersion == DRW::AC1015
            && (sourceStyleFrame->m_parentHandle != 0u
                || sourceStyleFrame->m_commonLinkEvidence
                    != DRW_DwgCommonLinkEvidence::Unknown
                || !sourceStyleFrame->m_reactorHandles.empty()
                || sourceStyleFrame->m_numReactors != 0
                || sourceStyleFrame->m_xDictFlag != 0u
                || (sourceStyleFrame->m_xDictHandle != 0u
                    && sourceStyleFrame->m_xDictHandle != DRW::NoHandle))))
        return fail("physical MLINESTYLE opaque frame no longer matches its exact AC1015 empty-link projection");
    if (sourceStyle.elements[0].linetypeIndex != 32767
        || sourceStyle.elements[1].linetypeIndex != 32767
        || sourceStyle.elements[0].linetypeHandle != 0u
        || sourceStyle.elements[1].linetypeHandle != 0u)
        return fail("physical STANDARD MLINESTYLE linetype sentinels or reference roles changed");

    const DRW_Dictionary* sourceOwner = nullptr;
    for (const DRW_Dictionary& dictionary : source.dictionaries) {
        if (dictionary.handle != sourceStyle.parentHandle)
            continue;
        if (sourceOwner != nullptr)
            return fail("physical MLINESTYLE owner dictionary is ambiguous");
        sourceOwner = &dictionary;
    }
    const auto sourceRootEntry = std::find_if(
        source.namedObjectDictionary.m_entries.begin(),
        source.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_MLINESTYLE";
        });
    const DRW_UnsupportedObject* ownerFrame = sourceOwner == nullptr
        ? nullptr
        : DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
            source, source.importGeneration, sourceOwner->handle);
    if (sourceOwner == nullptr || sourceOwner->handle == 0u
        || sourceOwner->handle == DRW::NoHandle
        || sourceOwner->parentHandle != source.namedObjectDictionary.handle
        || sourceOwner->m_entries.size() != 1u
        || sourceOwner->m_entries.front().m_name != "Standard"
        || sourceOwner->m_entries.front().m_handle != sourceStyle.handle
        || sourceOwner->reactorHandles
            != std::vector<std::uint32_t>{source.namedObjectDictionary.handle}
        || sourceRootEntry == source.namedObjectDictionary.m_entries.end()
        || std::count_if(source.namedObjectDictionary.m_entries.begin(),
                         source.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MLINESTYLE";
            }) != 1
        || sourceRootEntry->m_handle != sourceOwner->handle
        || ownerFrame == nullptr
        || ownerFrame->m_objectType != 42
        || ownerFrame->m_handle != sourceOwner->handle
        || ownerFrame->m_version != source.sourceVersion
        || ownerFrame->m_isCustomClass || ownerFrame->m_isEntity
        || !ownerFrame->m_recordName.empty()
        || !ownerFrame->m_className.empty()
        || ((source.sourceVersion == DRW::AC1018
             || source.sourceVersion == DRW::AC1015)
            && sourceOwner->handle != 0x17u))
        return fail("physical MLINESTYLE source owner dictionary lacks its exact standard callback and rooted Standard entry");

    if (source.sourceVersion == DRW::AC1018) {
        if (!selectEtObjects(source, "ET_MLINESTYLE_PROFILE_ISOLATION"))
            return fail("physical AC1018 ET object selection profile changed");
    }

    for (const bool binary : {false, true}) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-mline-style-physical-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel = "preserve physical MLINESTYLE destination\n";
        {
            std::ofstream existing(outputPath, std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not seed physical MLINESTYLE destination sentinel");
        }
        // AC1024 LAYER_CONTROL source-frame proof belongs to the importing
        // adapter session, matching dwg2dxf's import-and-export flow.
        dx_iface& writer = sourceReader;
        const auto exportPartial = [&]() {
            return writer.fileExport(
                outputPath.string(), DRW::AC1024, binary, &source, false, true,
                dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        DRW_MLineStyle& mutableStyle = source.mLineStyles.front();
        const std::size_t qualificationsBeforeFailure =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                source);
        const bool qualifiedBeforeFailure =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceStyle.handle);
        const bool ownerQualifiedBeforeFailure =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceOwner->handle);
        const int originalIndex = mutableStyle.elements.front().linetypeIndex;
        mutableStyle.elements.front().linetypeIndex = 7;
        const bool unsupportedIndexRejected = !exportPartial();
        std::ifstream refusedOutput(outputPath, std::ios::binary);
        const std::string refusedContents{
            std::istreambuf_iterator<char>{refusedOutput}, {}};
        mutableStyle.elements.front().linetypeIndex = originalIndex;
        if (!unsupportedIndexRejected || refusedContents != sentinel
            || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                source) != qualificationsBeforeFailure
            || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceStyle.handle)
                != qualifiedBeforeFailure
            || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceOwner->handle)
                != ownerQualifiedBeforeFailure)
            return fail("unresolved physical MLINESTYLE linetype index was not refused atomically");
        if (!exportPartial())
            return fail("corrected physical MLINESTYLE could not retry on the same adapter: source-count="
                + std::to_string(
                    DxIfaceStandardDwgCaptureTestAccess::mlineStyleOutputSourceCount(writer))
                + " selected=" + std::to_string(
                    DxIfaceStandardDwgCaptureTestAccess::mlineStyleOutputHandleCount(writer))
                + " unchanged=" + std::to_string(
                    DxIfaceStandardDwgCaptureTestAccess::mlineStyleOutputSourcesUnchanged(writer)));
        const bool styleOutputQualified =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceStyle.handle);
        const bool ownerOutputQualified =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, sourceOwner->handle);
        if (!styleOutputQualified || !ownerOutputQualified) {
            return fail("physical MLINESTYLE output identity was not committed with the successful export: source-count="
                + std::to_string(
                    DxIfaceStandardDwgCaptureTestAccess::mlineStyleOutputSourceCount(writer))
                + " selected=" + std::to_string(
                    DxIfaceStandardDwgCaptureTestAccess::mlineStyleOutputHandleCount(writer))
                + " unchanged=" + std::to_string(
                    DxIfaceStandardDwgCaptureTestAccess::mlineStyleOutputSourcesUnchanged(writer))
                + " style-qualified=" + std::to_string(styleOutputQualified)
                + " owner-qualified=" + std::to_string(ownerOutputQualified));
        }
        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1024
            || output.mLineStyleCaptureFailed
            || output.mLineStyles.size() != 1u)
            return fail("physical MLINESTYLE output did not freshly reimport as one typed style");
        const DRW_MLineStyle& outputStyle = output.mLineStyles.front();
        // DWG CMC method bytes are source encoding metadata. The DXF ACI
        // projection carries BYLAYER as 256 and reads back with method zero.
        if (outputStyle.handle != sourceStyle.handle
            || outputStyle.name != sourceStyle.name
            || outputStyle.parentHandle != sourceStyle.parentHandle
            || outputStyle.flags != sourceStyle.flags
            || outputStyle.description != sourceStyle.description
            || outputStyle.fillColor != sourceStyle.fillColor
            || outputStyle.fillColor24 != sourceStyle.fillColor24
            || outputStyle.fillColorMethod != 0u
            || outputStyle.fillColorFlags != sourceStyle.fillColorFlags
            || outputStyle.fillColorName != sourceStyle.fillColorName
            || outputStyle.fillColorBookName != sourceStyle.fillColorBookName
            || outputStyle.fillColorDwgIndex != sourceStyle.fillColorDwgIndex
            || outputStyle.startAngle != sourceStyle.startAngle
            || outputStyle.endAngle != sourceStyle.endAngle
            || outputStyle.elements.size() != sourceStyle.elements.size())
            return fail("physical MLINESTYLE identity or admitted common fields changed on readback");
        const DRW_Dictionary* outputOwner = nullptr;
        for (const DRW_Dictionary& dictionary : output.dictionaries) {
            if (dictionary.handle != outputStyle.parentHandle)
                continue;
            if (outputOwner != nullptr)
                return fail("physical MLINESTYLE output owner dictionary is ambiguous");
            outputOwner = &dictionary;
        }
        const auto outputRootEntry = std::find_if(
            output.namedObjectDictionary.m_entries.begin(),
            output.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MLINESTYLE";
            });
        if (outputOwner == nullptr
            || outputOwner->parentHandle != output.namedObjectDictionary.handle
            || outputOwner->m_entries.size() != 1u
            || outputOwner->m_entries.front().m_name != "Standard"
            || outputOwner->m_entries.front().m_handle != outputStyle.handle
            || outputOwner->reactorHandles
                != std::vector<std::uint32_t>{output.namedObjectDictionary.handle}
            || outputStyle.reactorHandles
                != std::vector<std::uint32_t>{outputOwner->handle}
            || outputRootEntry == output.namedObjectDictionary.m_entries.end()
            || std::count_if(output.namedObjectDictionary.m_entries.begin(),
                             output.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_MLINESTYLE";
                }) != 1
            || outputRootEntry->m_handle != outputOwner->handle)
            return fail("physical MLINESTYLE output root, owner, reactor, or style reference changed on readback");
        for (std::size_t index = 0; index < sourceStyle.elements.size(); ++index) {
            const DRW_MLineElement& expected = sourceStyle.elements[index];
            const DRW_MLineElement& actual = outputStyle.elements[index];
            if (actual.offset != expected.offset
                || actual.color != expected.color
                || actual.color24 != expected.color24
                || actual.colorMethod != 0u
                || actual.colorFlags != expected.colorFlags
                || actual.colorName != expected.colorName
                || actual.colorBookName != expected.colorBookName
                || actual.linetype != "BYLAYER"
                || actual.linetypeHandle != 0u)
                return fail("physical MLINESTYLE element order, scalar fields or BYLAYER sentinel changed on readback");
        }
        std::cerr << "Physical "
                  << (source.sourceVersion == DRW::AC1015 ? "AC1015"
                      : source.sourceVersion == DRW::AC1018 ? "AC1018" : "AC1024")
                  << " MLINESTYLE " << (binary ? "binary" : "ASCII")
                  << " readback passed: style identity, two BYLAYER sentinel "
                     "elements, atomic refusal and same-adapter retry.\n";
    }
    return true;
}

bool physicalAc1032MLineStyleHandleSourceProfile(
        const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data data;
    if (!reader.fileImport(sourcePath.string(), &data, false)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1032
        || data.mLineStyles.size() != 1u)
        return fail("physical AC1032 MLINESTYLE source did not import as one typed style");

    const DRW_MLineStyle& style = data.mLineStyles.front();
    const auto& spans = style.getLinetypeHandleSpans();
    if (style.handle != 0x18u || style.parentHandle != 0x17u
        || style.reactorHandles != std::vector<std::uint32_t>{0x17u}
        || style.name != "STANDARD" || style.elements.size() != 2u
        || spans.size() != 2u)
        return fail("physical AC1032 MLINESTYLE identity, ownership or element count changed");

    const DRW_Dictionary* owner = nullptr;
    for (const DRW_Dictionary& dictionary : data.dictionaries) {
        if (dictionary.handle != style.parentHandle)
            continue;
        if (owner != nullptr)
            return fail("physical AC1032 MLINESTYLE owner dictionary is ambiguous");
        owner = &dictionary;
    }
    const auto rootEntry = std::find_if(
        data.namedObjectDictionary.m_entries.begin(),
        data.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_MLINESTYLE";
        });
    const auto linetype = std::find_if(
        data.lineTypes.begin(), data.lineTypes.end(),
        [](const DRW_LType& candidate) {
            return candidate.handle == 0x15u
                && candidate.name == "ByLayer";
        });
    if (data.namedObjectDictionary.handle == 0u
        || std::count_if(data.namedObjectDictionary.m_entries.begin(),
                         data.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MLINESTYLE";
            }) != 1
        || rootEntry == data.namedObjectDictionary.m_entries.end()
        || rootEntry->m_handle != 0x17u || owner == nullptr
        || owner->parentHandle != data.namedObjectDictionary.handle
        || owner->m_entries.size() != 1u
        || owner->m_entries.front().m_name != "Standard"
        || owner->m_entries.front().m_handle != style.handle
        || linetype == data.lineTypes.end())
        return fail("physical AC1032 MLINESTYLE NOD, owner-dictionary or LTYPE dependency graph changed");

    const std::array<double, 2> expectedOffsets{{0.5, -0.5}};
    for (std::size_t index = 0; index < spans.size(); ++index) {
        const DRW_DwgSubrecordRange& span = spans[index];
        const DRW_MLineElement& element = style.elements[index];
        if (element.offset != expectedOffsets[index]
            || element.linetypeHandle != 0x15u
            || span.m_name != "element[" + std::to_string(index)
                + "].linetypeHandle"
            || span.m_version != DRW::AC1032
            || span.m_startBit != 627u + 16u * index
            || span.m_bitSize != 16u
            || span.m_rawHandleCode != DRW::DwgHardPointer
            || !span.m_parseComplete
            || (index != 0u
                && spans[index - 1u].m_startBit + spans[index - 1u].m_bitSize
                    > span.m_startBit))
            return fail("physical AC1032 MLINESTYLE linetype handle role, target or span is not source-consistent");
        std::cerr << "physical MLINESTYLE handle span " << index
                  << ": start=" << span.m_startBit
                  << " bits=" << span.m_bitSize
                  << " role=" << static_cast<unsigned int>(span.m_rawHandleCode)
                  << " target=" << element.linetypeHandle << '\n';
    }
    DxIfaceStandardDwgCaptureTestAccess::setMLineStyleOutputHandle(
        reader, style.handle);
    if (!DxIfaceStandardDwgCaptureTestAccess::prepareMLineStyleOutputSource(
            reader, DRW::AC1032)
        || DxIfaceStandardDwgCaptureTestAccess::mLineStyleOutputSourceCount(
               reader) != 1u
        || !DxIfaceStandardDwgCaptureTestAccess::mLineStyleOutputSourcesUnchanged(
               reader))
        return fail("physical AC1032 MLINESTYLE source did not enter its exact output-source snapshot: namedImport="
            + std::to_string(data.hasSingleSuccessfulNamedResourceImport())
            + " captureFailed=" + std::to_string(data.mLineStyleCaptureFailed)
            + " sources=" + std::to_string(
                DxIfaceStandardDwgCaptureTestAccess::mLineStyleOutputSourceCount(
                    reader))
            + " unchanged=" + std::to_string(
                DxIfaceStandardDwgCaptureTestAccess::mLineStyleOutputSourcesUnchanged(
                    reader)));

    DRW_MLineStyle& mutableStyle = data.mLineStyles.front();
    const std::uint32_t originalHandle =
        mutableStyle.elements.front().linetypeHandle;
    mutableStyle.elements.front().linetypeHandle = 0x16u;
    const bool wrongTargetRejected =
        !DxIfaceStandardDwgCaptureTestAccess::mLineStyleOutputSourcesUnchanged(
            reader);
    mutableStyle.elements.front().linetypeHandle = originalHandle;
    if (!wrongTargetRejected
        || !DxIfaceStandardDwgCaptureTestAccess::mLineStyleOutputSourcesUnchanged(
            reader))
        return fail("physical AC1032 MLINESTYLE dependency mutation was not refused and recoverable");

    auto sourceLinetype = std::find_if(
        data.lineTypes.begin(), data.lineTypes.end(),
        [](const DRW_LType& candidate) { return candidate.handle == 0x15u; });
    if (sourceLinetype == data.lineTypes.end())
        return fail("physical AC1032 MLINESTYLE source LTYPE disappeared");
    const std::string originalName = sourceLinetype->name;
    sourceLinetype->name = "ByBlock";
    const bool renamedTargetRejected =
        !DxIfaceStandardDwgCaptureTestAccess::mLineStyleOutputSourcesUnchanged(
            reader);
    sourceLinetype->name = originalName;
    if (!renamedTargetRejected
        || !DxIfaceStandardDwgCaptureTestAccess::mLineStyleOutputSourcesUnchanged(
            reader))
        return fail("physical AC1032 MLINESTYLE LTYPE-name mutation was not refused and recoverable");
    std::cout << "Physical AC1032 MLINESTYLE rooted dictionary and LTYPE "
                 "dependency graph, source snapshot, mutation refusal, "
                 "handle roles and spans PASS\n";
    return true;
}

bool physicalAc1032AssociativeNetworkCandidateProfile(
        const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data data;
    if (!reader.fileImport(sourcePath.string(), &data, false)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1032)
        return fail("physical AC1032 associative-network source did not import as AC1032 DWG");

    const DRW_AssociativeObject* root = nullptr;
    const DRW_AssociativeObject* child = nullptr;
    for (const DRW_AssociativeObject& object :
         data.dwgAssociativeObjects) {
        if (object.m_recordName != "ACDBASSOCNETWORK")
            continue;
        if (object.handle == 0x390u)
            root = &object;
        else if (object.handle == 0x38Eu)
            child = &object;
    }
    const auto completePrefix = [](const DRW_AssociativeObject& object,
                                   DRW_AssociativePrefixStatus::Kind kind) {
        return std::count_if(object.m_prefixStatuses.begin(),
                             object.m_prefixStatuses.end(),
            [kind](const DRW_AssociativePrefixStatus& status) {
                return status.m_kind == kind
                    && status.m_status
                        == DRW_AssociativePrefixStatus::ParseStatus::Complete
                    && status.m_classVersion == 2u;
            }) == 1;
    };
    if (root == nullptr || child == nullptr
        || root->m_classVersion != 2u || child->m_classVersion != 2u
        || root->parentHandle != 0x38Fu || child->parentHandle != 0x38Du
        || root->m_owningNetworkHandle != 0u
        || child->m_owningNetworkHandle != root->handle
        || root->m_actionIndex != 0 || child->m_actionIndex != 1
        || root->m_networkVersion != 0 || child->m_networkVersion != 0
        || root->m_networkActionIndex != 1
        || child->m_networkActionIndex != 1
        || root->m_networkFieldsParsed || child->m_networkFieldsParsed
        || root->m_actions.size() != 1u || child->m_actions.size() != 1u
        || root->m_actions.front().m_isOwned
        || root->m_actions.front().m_handle != child->handle
        || !child->m_actions.front().m_isOwned
        || child->m_actions.front().m_handle != 0x391u
        || !completePrefix(*root,
            DRW_AssociativePrefixStatus::Kind::AcDbAssocAction)
        || !completePrefix(*root,
            DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork)
        || !completePrefix(*child,
            DRW_AssociativePrefixStatus::Kind::AcDbAssocAction)
        || !completePrefix(*child,
            DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork))
        return fail("AC1032 class-version-2 network values, ownership, action roles, or bounded prefix candidates changed");

    for (const DRW_AssociativeObject* object : {root, child}) {
        for (const DRW_AssociativePrefixStatus& status :
             object->m_prefixStatuses) {
            std::cerr << "AC1032 associative network " << object->handle
                      << " prefix=" << static_cast<unsigned>(status.m_kind)
                      << " start=" << status.m_startBit
                      << " bits=" << status.m_bitSize
                      << " classVersion=" << status.m_classVersion
                      << " status=" << static_cast<unsigned>(status.m_status)
                      << '\n';
        }
    }
    std::cout << "Physical AC1032 class-version-2 associative-network "
                 "candidate fields and owner/action graph PASS; "
                 "writer qualification remains false\n";
    return true;
}

bool physicalAc1027AssociativeNetworkCandidateProfile(
        const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data data;
    if (!reader.fileImport(sourcePath.string(), &data, false)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1027)
        return fail("physical AC1027 associative-network source did not import as AC1027 DWG");

    const DRW_AssociativeObject* nestedNetwork = nullptr;
    const DRW_AssociativeObject* rootNetwork = nullptr;
    for (const DRW_AssociativeObject& object : data.dwgAssociativeObjects) {
        if (object.m_recordName != "ACDBASSOCNETWORK")
            continue;
        if (object.handle == 0x3E0u)
            nestedNetwork = &object;
        else if (object.handle == 0x3E2u)
            rootNetwork = &object;
    }
    const auto completePrefix = [](const DRW_AssociativeObject& object,
                                   DRW_AssociativePrefixStatus::Kind kind) {
        return std::count_if(object.m_prefixStatuses.begin(),
                             object.m_prefixStatuses.end(),
            [kind](const DRW_AssociativePrefixStatus& status) {
                return status.m_kind == kind
                    && status.m_status
                        == DRW_AssociativePrefixStatus::ParseStatus::Complete
                    && status.m_classVersion == 2u;
            }) == 1;
    };
    if (nestedNetwork == nullptr || rootNetwork == nullptr
        || nestedNetwork->m_classVersion != 2u
        || rootNetwork->m_classVersion != 2u
        || nestedNetwork->parentHandle != 0x3DFu
        || rootNetwork->parentHandle != 0x3E1u
        || nestedNetwork->reactorHandles
            != std::vector<std::uint32_t>{0x3DFu}
        || rootNetwork->reactorHandles
            != std::vector<std::uint32_t>{0x3E1u}
        || nestedNetwork->m_owningNetworkHandle != rootNetwork->handle
        || rootNetwork->m_owningNetworkHandle != 0u
        || nestedNetwork->m_actionIndex != 1 || rootNetwork->m_actionIndex != 0
        || nestedNetwork->m_networkVersion != 0
        || rootNetwork->m_networkVersion != 0
        || nestedNetwork->m_networkActionIndex != 1
        || rootNetwork->m_networkActionIndex != 1
        || nestedNetwork->m_networkFieldsParsed
        || rootNetwork->m_networkFieldsParsed
        || nestedNetwork->m_actions.size() != 1u
        || rootNetwork->m_actions.size() != 1u
        || !nestedNetwork->m_actions.front().m_isOwned
        || nestedNetwork->m_actions.front().m_handle != 0x3E3u
        || rootNetwork->m_actions.front().m_isOwned
        || rootNetwork->m_actions.front().m_handle != nestedNetwork->handle
        || !completePrefix(*nestedNetwork,
            DRW_AssociativePrefixStatus::Kind::AcDbAssocAction)
        || !completePrefix(*nestedNetwork,
            DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork)
        || !completePrefix(*rootNetwork,
            DRW_AssociativePrefixStatus::Kind::AcDbAssocAction)
        || !completePrefix(*rootNetwork,
            DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork))
        return fail("AC1027 class-version-2 network candidates or owner/action roles changed");

    std::cout << "Physical AC1027 class-version-2 associative-network "
                 "candidate fields, base/network index separation, and "
                 "owner/action graph PASS; writer qualification remains false\n";
    return true;
}

bool physicalAc1032AssociativeGraphClosure(
        const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data data;
    if (!reader.fileImport(sourcePath.string(), &data, false)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1032)
        return fail("physical AC1032 associative graph did not import as AC1032 DWG");

    const auto dictionary = [&data](std::uint32_t handle)
            -> const DRW_Dictionary* {
        const auto found = std::find_if(data.dictionaries.begin(),
            data.dictionaries.end(), [handle](const DRW_Dictionary& value) {
                return value.handle == handle;
            });
        return found == data.dictionaries.end() ? nullptr : &*found;
    };
    const auto associative = [&data](std::uint32_t handle)
            -> const DRW_AssociativeObject* {
        const auto found = std::find_if(data.dwgAssociativeObjects.begin(),
            data.dwgAssociativeObjects.end(),
            [handle](const DRW_AssociativeObject& value) {
                return value.handle == handle;
            });
        return found == data.dwgAssociativeObjects.end() ? nullptr : &*found;
    };
    const auto dictionaryEdge = [](const DRW_Dictionary* source,
                                   const char* name,
                                   std::uint32_t target) {
        return source != nullptr && source->hasCompleteDwgEntries()
            && std::count_if(source->m_entries.begin(), source->m_entries.end(),
                [name, target](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == name && entry.m_handle == target;
                }) == 1;
    };
    const DRW_Dictionary* rootDictionary = dictionary(0x2A6u);
    const DRW_Dictionary* blockRecordDictionary = dictionary(0x1CEu);
    const DRW_Dictionary* modelSpaceDictionary = dictionary(0x2A4u);
    const DRW_AssociativeObject* root = associative(0x2A7u);
    const DRW_AssociativeObject* child = associative(0x2A5u);
    const DRW_AssociativeObject* constraintGroup = associative(0x2A8u);
    const DRW_AssociativeObject* firstDependency = associative(0x2A9u);
    const DRW_AssociativeObject* secondDependency = associative(0x2AAu);
    const auto actionEdge = [](const DRW_AssociativeObject* source,
                               bool owned, std::uint32_t target) {
        return source != nullptr && source->m_actions.size() == 1u
            && source->m_actions.front().m_isOwned == owned
            && source->m_actions.front().m_handle == target;
    };
    const bool constraintTargets = constraintGroup != nullptr
        && constraintGroup->m_constraintActionsParsed
        && constraintGroup->m_constraintActions.size() == 2u
        && std::count(constraintGroup->m_constraintActions.begin(),
                      constraintGroup->m_constraintActions.end(), 0x2A9u) == 1
        && std::count(constraintGroup->m_constraintActions.begin(),
                      constraintGroup->m_constraintActions.end(), 0x2AAu) == 1;
    const auto objectSummary = [](const DRW_AssociativeObject* object) {
        return object == nullptr ? std::string("missing")
            : "handle=" + std::to_string(object->handle)
                + " record=" + object->m_recordName
                + " owner=" + std::to_string(object->parentHandle)
                + " network=" + std::to_string(object->m_owningNetworkHandle)
                + " actions=" + std::to_string(object->m_actions.size())
                + " groupActions="
                + std::to_string(object->m_constraintActions.size());
    };
    if (blockRecordDictionary == nullptr
        || blockRecordDictionary->parentHandle != 0x1Fu
        || data.namedObjectDictionary.handle != 0xCu
        || !dictionaryEdge(&data.namedObjectDictionary,
                           "ACAD_ASSOCNETWORK", 0x2A6u)
        || rootDictionary == nullptr
        || rootDictionary->parentHandle != data.namedObjectDictionary.handle
        || !dictionaryEdge(rootDictionary, "ACAD_ASSOCNETWORK", 0x2A7u)
        || modelSpaceDictionary == nullptr
        || modelSpaceDictionary->parentHandle
            != blockRecordDictionary->handle
        || !dictionaryEdge(modelSpaceDictionary, "ACAD_ASSOCNETWORK", 0x2A5u)
        || root == nullptr || root->m_recordName != "ACDBASSOCNETWORK"
        || root->parentHandle != rootDictionary->handle
        || root->m_owningNetworkHandle != 0u
        || !actionEdge(root, false, 0x2A5u)
        || child == nullptr || child->m_recordName != "ACDBASSOCNETWORK"
        || child->parentHandle != modelSpaceDictionary->handle
        || child->m_owningNetworkHandle != root->handle
        || !actionEdge(child, true, 0x2A8u)
        || constraintGroup == nullptr
        || constraintGroup->m_recordName != "ACDBASSOC2DCONSTRAINTGROUP"
        || constraintGroup->parentHandle != child->handle
        || constraintGroup->m_owningNetworkHandle != child->handle
        || !constraintTargets
        || firstDependency == nullptr
        || firstDependency->m_recordName != "ACDBASSOCGEOMDEPENDENCY"
        || firstDependency->parentHandle != constraintGroup->handle
        || secondDependency == nullptr
        || secondDependency->m_recordName != "ACDBASSOCGEOMDEPENDENCY"
        || secondDependency->parentHandle != constraintGroup->handle
        || root->m_networkFieldsParsed || child->m_networkFieldsParsed
        || constraintGroup->m_constraintGroupBodyParsed
        || constraintGroup->m_constraintNodesParsed)
        return fail("AC1032 associative graph closure mismatch: nod="
            + std::to_string(data.namedObjectDictionary.handle)
            + " rootDictionary=" + (rootDictionary == nullptr
                ? std::string("missing") : std::to_string(rootDictionary->parentHandle))
            + " blockRecordDictionary=" + (blockRecordDictionary == nullptr
                ? std::string("missing") : std::to_string(blockRecordDictionary->parentHandle))
            + " modelDictionary=" + (modelSpaceDictionary == nullptr
                ? std::string("missing") : std::to_string(modelSpaceDictionary->parentHandle))
            + " root{" + objectSummary(root) + "} child{" + objectSummary(child)
            + "} group{" + objectSummary(constraintGroup) + "} deps={"
            + objectSummary(firstDependency) + "},{"
            + objectSummary(secondDependency) + "} targets="
            + std::to_string(constraintTargets));

    std::cout << "Physical AC1032 associative graph closure PASS: NOD -> "
                 "root dictionary -> root network -> model-space dictionary -> "
                 "child network -> constraint group -> two geometry dependencies; "
                 "network and constraint semantic/output gates remain closed\n";
    return true;
}
}
