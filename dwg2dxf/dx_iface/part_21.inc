/******************************************************************************
**  dwg2dxf - Program to convert dwg/dxf to dxf(ascii & binary)              **
**                                                                           **
**  Copyright (C) 2015 José F. Soriano, rallazz@gmail.com                    **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#include <iostream>
#include <algorithm>
#include <charconv>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include "../dx_iface.h"
#include "../dx_partial_dwg_integrity.h"
#include "intern/dwgreader.h"
#include "intern/dwg_table_model.h"
#include "../dwg_table_projection_ac1018_candidate.h"
#include "../dx_ac1024_byblock_material_wire.h"
#include "../dx_ac1024_material_eed_wire.h"
#include "../dx_ac1024_aerial_appid_wire.h"
#include "../dx_ac1024_aerial_tile_wire.h"
#include "../dx_ac1024_mechanical_tile_wire.h"
#include "../dx_ac1024_aerial_fbxasset_wire.h"
#include "../dx_ac1024_aerial_advmaterial_wire.h"
#include "../dx_ac1014_dictionaryvar_wire.h"
#include "../dx_legacy_mlinestyle_wire.h"
#include "../dx_ac1021_dictionaryvar_wire.h"
#include "../dx_ac1024_dictionaryvar_wire.h"
#include "../dx_current_tablestyle_reference.h"
#include "../dx_ac1024_mentalray_wire.h"
#include "../dx_ac1024_mleaderstyle_wire.h"
#include "../dx_ac1024_mlinestyle_wire.h"
#include "../dx_ac1024_renderglobal_wire.h"
#include "../dx_ac1024_tablestyle_wire.h"
#include "../dx_ac1024_visualstyle_wire.h"
#include "../dx_ac1027_plotstyle_wire.h"
#include "../dx_ac1027_material_wire.h"
#include "../dx_ac1027_layer_wire.h"
#include "../dx_wide_dictionary_source.h"
#include "../dx_raster_dwg_wire.h"
#include "../dx_layerstates_dwg_wire.h"
#include "../dx_mline_dictionary_source_live.h"
#include "../dx_sunstudy_dxf_profile.h"
#include "../dx_mline_layer_source_live.h"
#include "intern/dwg_ac1024_oda_line_source.h"
#include "../dx_mline_ltype_source_live.h"
#include "../dx_legacy_blockref_source_relation.h"
#include "../dx_layout_associations.h"
#include "../dx_legacy_layout_wire.h"
#include "../dx_legacy_block_record_wire.h"
#include "../dx_standard_output.h"
#include "../dx_material_body.h"
#include "../dx_legacy_identity_join.h"
#include "../dx_legacy_attribute_compound_join.h"
#include "../dx_raster_output.h"
#include "../dx_symbol_output.h"
#include "../dx_symbol_name_key.h"
#include "libdwgr.h"
#include "libdxfrw.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/drw_dbg.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/sabheader.h"
#include "intern/dwgreader.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfmleadercolor.h"
bool dx_iface::hasUnchangedDwgDynamicBlockOutputGraphSet() const noexcept {
    if (!m_dwgDynamicBlockOutputPrepared)
        return m_dwgDynamicBlockOutputSources.empty()
            && m_dwgDynamicAssociativeDependencies.empty()
            && m_dwgDynamicAssociativeGroups.empty()
            && m_dwgDynamicAssociativeOutputProofs.empty()
            && m_dwgDynamicBlockSourceFrameSnapshots.empty()
            && m_dwgDynamicBlockEntityOutputSources.empty()
            && m_dwgDynamicBlockOutputDictionaries.empty()
            && m_dwgDynamicBlockOutputBlocks.empty()
            && m_dwgDynamicBlockOutputOwners.empty()
            && m_dwgDynamicBlockOutputSourceOwner == nullptr
            && m_dwgDynamicBlockOutputGeneration == 0u;
    if (cData == nullptr || dxfW == nullptr
        || cData != m_dwgDynamicBlockOutputSourceOwner
        || cData->importGeneration != m_dwgDynamicBlockOutputGeneration
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024
        || !cData->dwgReadOutcome.attempted
        || cData->acdsHistoryDwgFrameCaptureFailed
        || cData->dynamicBlockCaptureFailed
        || !hasCompleteAc1024DynamicBlockGraphSet(*cData)
        || m_dwgDynamicBlockOutputOwners.empty()
        || m_dwgDynamicBlockOutputOwners.size()
            != cData->evaluationGraphs.size()
        || m_dwgDynamicBlockOutputSources.size()
            != cData->evaluationGraphs.size()
                + cData->dynamicBlockObjects.size()
        || m_dwgDynamicBlockSourceFrameSnapshots.size()
            != m_dwgDynamicBlockOutputSources.size())
        return false;
    try {
        std::unordered_set<std::uint32_t> expectedDictionaries;
        std::unordered_set<std::uint32_t> expectedBlocks;
        std::unordered_set<std::uint32_t> expectedOutputObjects;
        expectedDictionaries.reserve(m_dwgDynamicBlockOutputOwners.size() * 2u);
        expectedBlocks.reserve(m_dwgDynamicBlockOutputOwners.size());
        expectedOutputObjects.reserve(m_dwgDynamicBlockOutputSources.size());
        const auto findEntry = [](const DRW_Dictionary* dictionary,
                                  std::string_view key,
                                  std::uint32_t handle)
                -> const DRW_Dictionary::Entry* {
            if (dictionary == nullptr)
                return nullptr;
            const auto found = std::find_if(
                dictionary->m_entries.begin(), dictionary->m_entries.end(),
                [key, handle](const DRW_Dictionary::Entry& entry) {
                    return layoutSymbolKey(entry.m_name) == key
                        && entry.m_handle == handle;
                });
            return found == dictionary->m_entries.end() ? nullptr : &*found;
        };
        for (const auto& root : m_dwgDynamicBlockOutputOwners) {
            const std::uint32_t dictionaryHandle = root.first;
            const DwgDynamicBlockOwnerOutputSource& route = root.second;
            const DRW_Dictionary* dictionary = nullptr;
            const DRW_Block_Record* block = nullptr;
            const DRW_EvaluationGraph* graph = nullptr;
            std::size_t dictionaryMatches = 0u;
            std::size_t blockMatches = 0u;
            std::size_t graphMatches = 0u;
            for (const DRW_Dictionary& candidate : cData->dictionaries)
                if (candidate.handle == dictionaryHandle) {
                    dictionary = &candidate;
                    ++dictionaryMatches;
                }
            for (const DRW_Block_Record& candidate : cData->blockRecords)
                if (candidate.handle == route.blockHandle) {
                    block = &candidate;
                    ++blockMatches;
                }
            for (const DRW_EvaluationGraph& candidate :
                 cData->evaluationGraphs)
                if (candidate.handle == route.graphHandle) {
                    graph = &candidate;
                    ++graphMatches;
                }
            const DRW_Dictionary::Entry* graphEntry = findEntry(
                dictionary, "ACAD_ENHANCEDBLOCK", route.graphHandle);
            const bool hasSortEntry = dictionary != nullptr
                && std::any_of(dictionary->m_entries.begin(),
                    dictionary->m_entries.end(),
                    [](const DRW_Dictionary::Entry& entry) {
                        return layoutSymbolKey(entry.m_name)
                            == "ACAD_SORTENTS";
                    });
            const DRW_Dictionary::Entry* sortEntry =
                route.sortEntsHandle == 0u ? nullptr
                    : findEntry(dictionary, "ACAD_SORTENTS",
                        route.sortEntsHandle);
            const DRW_Dictionary::Entry* purgeEntry = findEntry(
                dictionary, "ACDBDYNAMICBLOCKROUNDTRIPPURGEPREVENTER",
                route.purgeHandle);
            if (dictionaryMatches != 1u || dictionary == nullptr
                || blockMatches != 1u || block == nullptr
                || graphMatches != 1u || graph == nullptr
                || route.blockName != block->name
                || dictionary->parentHandle != block->handle
                || block->xDictHandle != dictionary->handle
                || !hasAc1024DynamicBlockOwnerDictionary(
                    *cData, dictionary->handle)
                || graph->parentHandle != dictionary->handle
                || graphEntry == nullptr
                || ((route.sortEntsHandle == 0u) == hasSortEntry)
                || (route.sortEntsHandle != 0u && sortEntry == nullptr)
                || purgeEntry == nullptr
                || m_dwgDynamicBlockOutputDictionaries.count(
                    dictionary->handle) != 1u
                || m_dwgDynamicBlockOutputDictionaries.at(
                    dictionary->handle) != block->handle
                || m_dwgDynamicBlockOutputBlocks.count(block->handle) != 1u
                || m_dwgDynamicBlockOutputBlocks.at(block->handle)
                    != block->name
                || !expectedDictionaries.insert(dictionary->handle).second
                || !expectedBlocks.insert(block->handle).second)
                return false;
            const DRW_Dictionary::Entry* networkEntry = nullptr;
            for (const DRW_Dictionary::Entry& entry : dictionary->m_entries)
                if (layoutSymbolKey(entry.m_name) == "ACAD_ASSOCNETWORK")
                    networkEntry = &entry;
            if ((networkEntry == nullptr)
                    != (route.nestedNetworkDictionaryHandle == 0u))
                return false;
            if (networkEntry != nullptr) {
                if (networkEntry->m_handle
                        != route.nestedNetworkDictionaryHandle)
                    return false;
                const auto nested = std::find_if(
                    cData->dictionaries.begin(), cData->dictionaries.end(),
                    [&route](const DRW_Dictionary& candidate) {
                        return candidate.handle
                            == route.nestedNetworkDictionaryHandle;
                    });
                if (nested == cData->dictionaries.end()
                    || nested->parentHandle != dictionary->handle
                    || m_dwgDynamicBlockOutputDictionaries.count(
                        nested->handle) != 1u
                    || m_dwgDynamicBlockOutputDictionaries.at(nested->handle)
                        != dictionary->handle
                    || !expectedDictionaries.insert(nested->handle).second)
                    return false;
            }
            const auto graphSource = m_dwgDynamicBlockOutputSources.find(
                graph->handle);
            if (graphSource == m_dwgDynamicBlockOutputSources.end()
                || graphSource->second.recordName != "ACAD_EVALUATION_GRAPH"
                || graphSource->second.ownerHandle != graph->parentHandle
                || !expectedOutputObjects.insert(graph->handle).second)
                return false;
        }
        if (expectedDictionaries.size()
                != m_dwgDynamicBlockOutputDictionaries.size()
            || expectedBlocks.size() != m_dwgDynamicBlockOutputBlocks.size())
            return false;

        for (const DRW_DynamicBlockObject& object :
             cData->dynamicBlockObjects) {
            const auto source = m_dwgDynamicBlockOutputSources.find(
                object.handle);
            if (source == m_dwgDynamicBlockOutputSources.end()
                || source->second.recordName != object.m_recordName
                || source->second.ownerHandle != object.parentHandle
                || !expectedOutputObjects.insert(object.handle).second)
                return false;
            std::vector<DRW_Variant> currentGroups;
            if (!makeDwgDynamicOutputGroups(object, *dxfW, currentGroups)
                || currentGroups.size() != source->second.groups.size())
                return false;
            for (std::size_t index = 0u; index < currentGroups.size(); ++index)
                if (!retainedVariantEqual(
                        currentGroups[index], source->second.groups[index]))
                    return false;
        }
        for (const DRW_EvaluationGraph& graph : cData->evaluationGraphs) {
            const auto source = m_dwgDynamicBlockOutputSources.find(
                graph.handle);
            if (source == m_dwgDynamicBlockOutputSources.end())
                return false;
            std::vector<DRW_Variant> currentGroups;
            if (!makeDwgDynamicOutputGroups(graph, *dxfW, currentGroups)
                || currentGroups.size() != source->second.groups.size())
                return false;
            for (std::size_t index = 0u; index < currentGroups.size(); ++index)
                if (!retainedVariantEqual(
                        currentGroups[index], source->second.groups[index]))
                    return false;
        }
        if (expectedOutputObjects.size()
            != m_dwgDynamicBlockOutputSources.size())
            return false;

        for (const auto& snapshot : m_dwgDynamicBlockSourceFrameSnapshots) {
            const dx_data::StandardDwgFrameKey key{
                cData->importGeneration, snapshot.first};
            if (snapshot.first == 0u || snapshot.first == DRW::NoHandle
                || snapshot.second.m_handle != snapshot.first
                || cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u)
                return false;
            const DRW_UnsupportedObject* current = nullptr;
            std::size_t matches = 0u;
            if (snapshot.second.m_recordName == "ACAD_EVALUATION_GRAPH") {
                for (const DRW_UnsupportedObject& frame :
                     cData->acdsHistoryDwgFrames) {
                    if (frame.m_handle != snapshot.first)
                        continue;
                    current = &frame;
                    ++matches;
                }
            } else {
                const auto frame = cData->m_opaqueDwgSourceFrames.find(key);
                if (frame != cData->m_opaqueDwgSourceFrames.end()) {
                    current = &frame->second;
                    matches = 1u;
                }
            }
            if (matches != 1u || current == nullptr
                || !sameOpaqueDwgSourceFrame(snapshot.second, *current))
                return false;
        }

        std::unordered_map<std::uint32_t,
            DwgDynamicBlockEntityOutputSource> expectedEntities;
        for (const DRW_DynamicBlockObject& object :
             cData->dynamicBlockObjects) {
            if (object.m_kind
                    != DRW_DynamicBlockObject::Kind::VisibilityParameter)
                continue;
            const auto root = std::find_if(
                m_dwgDynamicBlockOutputOwners.begin(),
                m_dwgDynamicBlockOutputOwners.end(),
                [&object](const auto& item) {
                    return item.second.graphHandle == object.parentHandle;
                });
            if (root == m_dwgDynamicBlockOutputOwners.end())
                return false;
            const auto addExpected = [&](std::uint32_t handle) {
                if (handle == 0u || handle == DRW::NoHandle)
                    return false;
                const DRW_Entity* entity = nullptr;
                std::size_t matches = 0u;
                const auto inspect = [&](const std::list<DRW_Entity*>& list,
                                         std::uint32_t ownerBlock) {
                    for (const DRW_Entity* candidate : list) {
                        if (candidate == nullptr)
                            return false;
                        if (candidate->handle != handle)
                            continue;
                        if (ownerBlock != root->second.blockHandle)
                            return false;
                        entity = candidate;
                        ++matches;
                    }
                    return true;
                };
                if ((cData->mBlock != nullptr
                        && !inspect(cData->mBlock->ent,
                                    cData->mBlock->parentHandle)))
                    return false;
                for (const dx_ifaceBlock* block : cData->blocks)
                    if (block == nullptr
                        || !inspect(block->ent, block->parentHandle))
                        return false;
                if (matches != 1u || entity == nullptr)
                    return false;
                const char* recordName = commonReferenceRecordName(*entity);
                if (recordName == nullptr)
                    return false;
                DwgDynamicBlockEntityOutputSource row{
                    handle, root->second.blockHandle, recordName};
                const auto inserted = expectedEntities.emplace(handle, row);
                return inserted.second
                    || (inserted.first->second.ownerBlockHandle
                            == row.ownerBlockHandle
                        && inserted.first->second.recordName == row.recordName);
            };
            for (const std::uint32_t handle : object.m_blockHandles)
                if (!addExpected(handle))
                    return false;
            for (const auto& state : object.m_stateBlockHandles)
                for (const std::uint32_t handle : state)
                    if (!addExpected(handle))
                        return false;
        }
        if (expectedEntities.size()
            != m_dwgDynamicBlockEntityOutputSources.size())
            return false;
        for (const DwgDynamicBlockEntityOutputSource& source :
             m_dwgDynamicBlockEntityOutputSources) {
            const auto expected = expectedEntities.find(source.handle);
            if (expected == expectedEntities.end()
                || expected->second.ownerBlockHandle != source.ownerBlockHandle
                || expected->second.recordName != source.recordName)
                return false;
        }
        return hasUnchangedDwgDynamicAssociativeSources();
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectDwgDynamicBlockOutput(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    m_dwgDynamicBlockOutputInspected = false;
    if (!m_dwgDynamicBlockOutputPrepared)
        return true;
    if (!m_dwgDynamicBlockOutputOwners.empty())
        return inspectDwgDynamicBlockOutputGraphSet(view, debug);
    const auto reject = [debug](const char* stage) {
        if (debug)
            std::cerr << "dynamic-block staged output rejected: " << stage
                      << '\n';
        return false;
    };
    if (dxfW == nullptr || cData == nullptr || view.version != DRW::AC1024
        || !hasUnchangedDwgDynamicBlockOutputSources())
        return reject("source snapshot/version");
    try {
        const DRW_WritingContext* context = dxfW->getWritingContext();
        if (context == nullptr)
            return reject("source/entity output registry");
        const auto mapObjectHandle = [this, context](
                std::uint32_t source, std::uint32_t& emitted) {
            emitted = 0u;
            if (source == 0u || source == DRW::NoHandle
                || context->ambiguousSourceHandles.count(source) != 0u)
                return false;
            emitted = dxfW->remapHandle(source);
            bool bound = emitted != source;
            for (const auto* aliases : {
                    &context->sourceHandleToWrittenTableMap,
                    &context->sourceHandleToWrittenObjectMap,
                    &context->sourceHandleToMintedMap}) {
                const auto found = aliases->find(source);
                if (found == aliases->end())
                    continue;
                if (bound && emitted != found->second)
                    return false;
                emitted = found->second;
                bound = true;
            }
            return emitted != 0u && emitted != DRW::NoHandle;
        };
        const std::uint32_t emittedBlock =
            dxfW->getBlockRecordHandleToWrite("Title_Block-ARCH");
        std::uint32_t emittedDictionary = 0u;
        if (!mapObjectHandle(m_dwgDynamicBlockOutputDictionary,
                             emittedDictionary))
            return reject("source owner dictionary mapping");
        if (emittedDictionary == 0u || emittedDictionary == DRW::NoHandle
            || emittedBlock == 0u || emittedBlock == DRW::NoHandle
            || dxfW->dxfWriteRecordHandleCount(emittedDictionary) != 1u
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedDictionary, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(emittedDictionary, emittedBlock)
            || dxfW->dxfWriteRecordHandleCount(emittedBlock) != 1u
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedBlock, "BLOCK_RECORD", "TABLES"))
            return reject("owner DICTIONARY/BLOCK_RECORD output roles");

        struct Expected {
            std::uint32_t source{0u};
            std::uint32_t emitted{0u};
            std::uint32_t owner{0u};
            std::string recordName;
            const std::vector<DRW_Variant>* groups{nullptr};
        };
        std::map<std::uint32_t, Expected> byEmitted;
        std::set<std::uint32_t> identities;
        std::unordered_map<std::uint32_t, std::uint32_t>
            emittedHandleBySource;
        emittedHandleBySource.reserve(
            m_dwgDynamicBlockOutputSources.size()
                + m_dwgDynamicBlockEntityOutputSources.size() + 2u);
        emittedHandleBySource.emplace(m_dwgDynamicBlockOutputDictionary,
                                      emittedDictionary);
        emittedHandleBySource.emplace(m_dwgDynamicBlockOutputBlock,
                                      emittedBlock);
        for (const auto& source : m_dwgDynamicBlockOutputSources) {
            Expected expected;
            expected.source = source.first;
            if (!mapObjectHandle(source.first, expected.emitted)
                || !mapObjectHandle(source.second.ownerHandle,
                                    expected.owner))
                return reject("dynamic object source handle mapping");
            expected.recordName = source.second.recordName;
            expected.groups = &source.second.groups;
            if (expected.emitted == 0u
                || expected.emitted == DRW::NoHandle
                || expected.owner == 0u || expected.owner == DRW::NoHandle
                || !identities.insert(expected.emitted).second
                || !byEmitted.emplace(expected.emitted, expected).second
                || dxfW->dxfWriteRecordHandleCount(expected.emitted) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(
                    expected.emitted, expected.recordName, "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(
                    expected.emitted, expected.owner)
                || !emittedHandleBySource.emplace(
                    source.first, expected.emitted).second)
                return reject("dynamic object identity/owner roles");
        }
        if (byEmitted.size() != 6u)
            return reject("expected six source object identities");

        std::unordered_set<std::uint32_t> emittedEntityHandles;
        emittedEntityHandles.reserve(
            m_dwgDynamicBlockEntityOutputSources.size());
        const std::uint32_t emittedEntityOwner = emittedBlock;
        for (const DwgDynamicBlockEntityOutputSource& source :
             m_dwgDynamicBlockEntityOutputSources) {
            const std::uint32_t emitted =
                dxfW->remapEntityHandle(source.handle);
            const auto binding = context->sourceHandleToMintedMap.find(
                source.handle);
            if (emitted == 0u || emitted == DRW::NoHandle
                || !emittedEntityHandles.insert(emitted).second
                || context->ambiguousSourceHandles.count(source.handle) != 0u
                || context->writtenSourceEntityHandles.count(source.handle)
                    != 1u
                || binding == context->sourceHandleToMintedMap.end()
                || binding->second != emitted
                || dxfW->dxfWriteRecordHandleCount(emitted) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, source.recordName, "BLOCKS")
                || !dxfW->dxfWriteRecordHasOwner(
                    emitted, emittedEntityOwner)
                || !emittedHandleBySource.emplace(
                    source.handle, emitted).second)
                return reject("visibility parameter entity target identity/owner");
        }
        if (emittedEntityHandles.size() != 117u)
            return reject("visibility parameter flat target cardinality");

        std::set<std::uint32_t> seen;
        const auto sourceRecordNameMatches = [&byEmitted](
                std::string_view name, std::uint32_t handle) {
            const auto expected = byEmitted.find(handle);
            if (expected != byEmitted.end())
                return name == expected->second.recordName;
            return std::any_of(
                byEmitted.begin(), byEmitted.end(),
                [name](const auto& item) {
                    return std::string_view(
                               item.second.recordName.data(),
                               item.second.recordName.size()) == name;
                });
        };
        const char* stagedFailure =
            "exact graph/dynamic-block field and reference transport";
        std::uint32_t failedSourceHandle = 0u;
        std::size_t failedBodyBytes = 0u;
        std::string failedRecordName;
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            sourceRecordNameMatches,
            [&](const auto& shape, std::string_view body) {
                const auto expected = byEmitted.find(shape.handle);
                if (expected == byEmitted.end()
                    || expected->second.recordName.empty()
                    || !seen.insert(expected->second.source).second) {
                    stagedFailure = "duplicate or unbound dynamic output identity";
                    return false;
                }
                const bool equal = dx_standard_output::rawScalarTransportEqual(
                    *expected->second.groups, body, view,
                    [&emittedHandleBySource](
                            std::uint32_t source,
                            std::uint32_t& emitted) {
                        const auto mapped =
                            emittedHandleBySource.find(source);
                        if (mapped == emittedHandleBySource.end())
                            return false;
                        emitted = mapped->second;
                        return emitted != 0u && emitted != DRW::NoHandle;
                    });
                if (!equal) {
                    failedSourceHandle = expected->second.source;
                    failedBodyBytes = body.size();
                    failedRecordName = expected->second.recordName;
                    stagedFailure = "exact graph/dynamic-block field and reference transport";
                }
                return equal;
            });
        if (!inspected || seen.size() != m_dwgDynamicBlockOutputSources.size())
        {
            if (debug && failedSourceHandle != 0u)
                std::cerr << "dynamic-block output mismatch: source=0x"
                          << std::hex << failedSourceHandle << std::dec
                          << " record=" << failedRecordName
                          << " expected-groups="
                          << m_dwgDynamicBlockOutputSources.at(
                                 failedSourceHandle).groups.size()
                          << " body-bytes=" << failedBodyBytes << '\n';
            return reject(stagedFailure);
        }

        m_dwgDynamicBlockOutputInspected = true;
        return true;
    } catch (...) {
        return reject("bounded staged output inspection");
    }
}

bool dx_iface::inspectDwgDynamicAssociativeOutput(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    m_dwgDynamicAssociativeOutputProofs.clear();
    if (m_dwgDynamicAssociativeDependencies.empty())
        return m_dwgDynamicAssociativeGroups.empty();
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "dynamic-block associative output rejected: "
                      << reason << '\n';
        return false;
    };
    if (dxfW == nullptr || cData == nullptr
        || view.version != DRW::AC1024
        || !hasUnchangedDwgDynamicAssociativeSources())
        return reject("source snapshot/version");
    try {
        struct Expected {
            std::uint32_t source{0u};
            std::string recordName;
            bool group{false};
        };
        std::map<std::uint32_t, Expected> byEmitted;
        std::map<std::uint32_t, std::string_view> recordNames;
        for (const auto& group : m_dwgDynamicAssociativeGroups) {
            const std::uint32_t emitted = dxfW->remapHandle(group.first);
            if (emitted == 0u || emitted == DRW::NoHandle
                || !byEmitted.emplace(emitted, Expected{
                        group.first, "ACDBASSOC2DCONSTRAINTGROUP", true})
                        .second)
                return reject("constraint-group output handle mapping");
        }
        for (const auto& dependency : m_dwgDynamicAssociativeDependencies) {
            const std::uint32_t emitted = dxfW->remapHandle(
                dependency.first);
            if (emitted == 0u || emitted == DRW::NoHandle
                || !byEmitted.emplace(emitted, Expected{
                        dependency.first, "ACDBASSOCDEPENDENCY", false})
                        .second)
                return reject("dependency output handle mapping");
        }
        const auto mapHandle = [this](std::uint32_t source,
                                      std::uint32_t& emitted) {
            emitted = source == 0u ? 0u : dxfW->remapHandle(source);
            return source == 0u
                || (emitted != 0u && emitted != DRW::NoHandle
                    && dxfW->dxfWriteRecordHandleCount(emitted) == 1u);
        };
        bool namesMatch = true;
        std::unordered_set<std::uint32_t> visited;
        visited.reserve(byEmitted.size());
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&byEmitted, &recordNames, &namesMatch](
                    std::string_view name, std::uint32_t handle) {
                const auto expected = byEmitted.find(handle);
                if (expected == byEmitted.end())
                    return false;
                if (!recordNames.emplace(handle, name).second)
                    namesMatch = false;
                if (name != expected->second.recordName)
                    namesMatch = false;
                return true;
            },
            [this, &byEmitted, &recordNames, &mapHandle, &visited,
             &debug, &view](const auto& shape, std::string_view body) {
                const auto expected = byEmitted.find(shape.handle);
                const auto name = recordNames.find(shape.handle);
                if (expected == byEmitted.end()
                    || name == recordNames.end()
                    || name->second != expected->second.recordName
                    || !visited.insert(shape.handle).second)
                    return false;
                dx_standard_output::Decoder decoder(view);
                if (!decoder.good())
                    return false;
                if (expected->second.group) {
                    const auto source =
                        m_dwgDynamicAssociativeGroups.find(
                            expected->second.source);
                    if (source == m_dwgDynamicAssociativeGroups.end())
                        return false;
                    return decoder.decodeAssociativeRecord(
                        "ACDBASSOC2DCONSTRAINTGROUP", body,
                        [&source, &mapHandle, &debug](
                                const DRW_AssociativeObject& actual) {
                            DRW_AssociativeObject expectedGroup =
                                source->second;
                            // The AC1024 writer emits the witnessed DXF
                            // version 2 after parsing DWG group version 0.
                            expectedGroup.m_constraintGroupVersion = 2;
                            std::vector<std::uint32_t> references;
                            dx_standard_output::NoLayerReferences noLayers;
                            const bool common =
                                dx_standard_output::commonEqual(
                                    source->second, actual,
                                    dx_standard_output::Family::Other,
                                    mapHandle, references, noLayers);
                            const bool typed =
                                associativeConstraintGroupTypedEqual(
                                    expectedGroup, actual, mapHandle, false);
                            if (debug && (!common || !typed))
                                std::cerr << "dynamic associative constraint group field mismatch: source=0x"
                                          << std::hex << source->first
                                          << " output=0x" << actual.handle
                                          << std::dec << " common=" << common
                                          << " typed=" << typed << '\n';
                            return common && typed;
                        }, debug);
                }
                const auto source =
                    m_dwgDynamicAssociativeDependencies.find(
                        expected->second.source);
                if (source == m_dwgDynamicAssociativeDependencies.end())
                    return false;
                return decoder.decodeAssociativeRecord(
                    "ACDBASSOCDEPENDENCY", body,
                    [&source, &mapHandle, &debug](
                            const DRW_AssociativeObject& actual) {
                        const DRW_AssociativeObject& original =
                            source->second.dependency;
                        std::vector<std::uint32_t> references;
                        dx_standard_output::NoLayerReferences noLayers;
                        const bool common = dx_standard_output::commonEqual(
                            original, actual,
                            dx_standard_output::Family::Other,
                            mapHandle, references, noLayers);
                        std::uint32_t target = 0u, read = 0u, node = 0u,
                            dependencyBody = 0u;
                        const bool mapped =
                            mapHandle(original.m_dependencyHandle, target)
                            && mapHandle(original.m_readDependencyHandle, read)
                            && mapHandle(original.m_dependencyNodeHandle, node)
                            && mapHandle(original.m_dependencyBodyHandle,
                                         dependencyBody);
                        const bool fields = mapped
                            && actual.m_recordName == "ACDBASSOCDEPENDENCY"
                            && actual.m_dependencyFieldsParsed
                            && actual.m_dependencyWireComplete
                            && actual.m_classVersion == original.m_classVersion
                            && actual.m_status == original.m_status
                            && actual.m_dependencyIsRead
                                == original.m_dependencyIsRead
                            && actual.m_dependencyIsWrite
                                == original.m_dependencyIsWrite
                            && actual.m_dependencyIsAttachedToObject
                                == original.m_dependencyIsAttachedToObject
                            && actual.m_dependencyIsDelegatingToOwningAction
                                == original.m_dependencyIsDelegatingToOwningAction
                            && actual.m_dependencyOrder
                                == original.m_dependencyOrder
                            && actual.m_dependencyNamePresent
                                == original.m_dependencyNamePresent
                            && actual.m_dependencyName
                                == original.m_dependencyName
                            && actual.m_dependencyHandle == target
                            && actual.m_readDependencyHandle == read
                            && actual.m_dependencyNodeHandle == node
                            && actual.m_writeDependencyHandle == node
                            && actual.m_dependencyBodyHandle
                                == dependencyBody
                            && actual.m_dependencyBodyId
                                == original.m_dependencyBodyId;
                        if (debug && (!common || !fields))
                            std::cerr << "dynamic associative dependency field mismatch: source=0x"
                                      << std::hex << original.handle
                                      << " output=0x" << actual.handle
                                      << std::dec << " common=" << common
                                      << " fields=" << fields
                                      << " target=" << actual.m_dependencyHandle
                                      << "/" << target << " body="
                                      << actual.m_dependencyBodyHandle << "/"
                                      << dependencyBody << '\n';
                        return common && fields;
                    }, debug);
            });
        if (!inspected || !namesMatch
            || recordNames.size() != byEmitted.size()
            || visited.size() != byEmitted.size())
            return reject("exact staged dependency/group record selection");

        std::unordered_set<std::uint32_t> seenGroups;
        std::unordered_set<std::uint32_t> seenDependencies;
        for (const auto& identity : byEmitted) {
            const Expected& expected = identity.second;
            if (expected.group) {
                if (!seenGroups.insert(expected.source).second)
                    return reject("duplicate staged constraint-group identity");
            } else if (!seenDependencies.insert(expected.source).second) {
                return reject("duplicate staged dependency identity");
            }
        }
        if (seenGroups.size() != m_dwgDynamicAssociativeGroups.size()
            || seenDependencies.size()
                != m_dwgDynamicAssociativeDependencies.size())
            return reject("staged group/dependency cardinality");

        m_dwgDynamicAssociativeOutputProofs.reserve(
            m_dwgDynamicAssociativeDependencies.size());
        for (const auto& entry : m_dwgDynamicAssociativeDependencies) {
            const DwgDynamicAssociativeDependencySource& source =
                entry.second;
            const std::uint32_t sourceGroup =
                static_cast<std::uint32_t>(source.dependency.parentHandle);
            DwgDynamicAssociativeOutputProof proof;
            proof.sourceDependency = source.dependency.handle;
            proof.emittedDependency = dxfW->remapHandle(
                source.dependency.handle);
            proof.sourceGroup = sourceGroup;
            proof.emittedGroup = dxfW->remapHandle(sourceGroup);
            proof.sourceBody = source.dependencyBodyHandle;
            proof.emittedBody = dxfW->remapHandle(source.dependencyBodyHandle);
            proof.sourceParameter = source.parameterHandle;
            proof.emittedParameter = dxfW->remapHandle(source.parameterHandle);
            if (proof.emittedDependency == 0u
                || proof.emittedGroup == 0u || proof.emittedBody == 0u
                || proof.emittedParameter == 0u
                || proof.emittedDependency == DRW::NoHandle
                || proof.emittedGroup == DRW::NoHandle
                || proof.emittedBody == DRW::NoHandle
                || proof.emittedParameter == DRW::NoHandle)
                return reject("source-to-output associative handle binding");
            m_dwgDynamicAssociativeOutputProofs.push_back(proof);
        }
        if (debug)
            std::cerr << "dynamic ACDBASSOC physical output proof: source-groups="
                      << seenGroups.size() << " staged-groups="
                      << seenGroups.size() << " source-dependencies="
                      << seenDependencies.size() << " staged-dependencies="
                      << seenDependencies.size() << " format="
                      << (view.binary ? "binary" : "ascii") << '\n';
        return true;
    } catch (...) {
        m_dwgDynamicAssociativeOutputProofs.clear();
        return reject("bounded staged associative inspection");
    }
}

bool dx_iface::inspectDwgDynamicBlockOutputGraphSet(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    m_dwgDynamicBlockOutputInspected = false;
    const auto reject = [debug](const char* stage) {
        if (debug)
            std::cerr << "dynamic-block graph-set output rejected: "
                      << stage << '\n';
        return false;
    };
    if (dxfW == nullptr || cData == nullptr || view.version != DRW::AC1024
        || !hasUnchangedDwgDynamicBlockOutputGraphSet())
        return reject("source snapshot/version");
    try {
        const DRW_WritingContext* context = dxfW->getWritingContext();
        if (context == nullptr)
            return reject("source/output handle registry");
        const auto mapObjectHandle = [this, context](
                std::uint32_t source, std::uint32_t& emitted) {
            emitted = 0u;
            if (source == 0u || source == DRW::NoHandle
                || context->ambiguousSourceHandles.count(source) != 0u)
                return false;
            emitted = dxfW->remapHandle(source);
            bool bound = emitted != source;
            for (const auto* aliases : {
                    &context->sourceHandleToWrittenTableMap,
                    &context->sourceHandleToWrittenObjectMap,
                    &context->sourceHandleToMintedMap}) {
                const auto found = aliases->find(source);
                if (found == aliases->end())
                    continue;
                if (bound && emitted != found->second)
                    return false;
                emitted = found->second;
                bound = true;
            }
            return bound && emitted != 0u && emitted != DRW::NoHandle;
        };
        std::unordered_set<std::uint32_t> entitySources;
        entitySources.reserve(m_dwgDynamicBlockEntityOutputSources.size());
        for (const DwgDynamicBlockEntityOutputSource& source :
             m_dwgDynamicBlockEntityOutputSources)
            if (!entitySources.insert(source.handle).second)
                return reject("unique source entity handles");
        std::unordered_map<std::uint32_t, std::uint32_t>
            emittedHandleBySource;
        emittedHandleBySource.reserve(
            m_dwgDynamicBlockOutputSources.size()
                + m_dwgDynamicBlockEntityOutputSources.size()
                + m_dwgDynamicBlockOutputDictionaries.size()
                + m_dwgDynamicBlockOutputBlocks.size()
                + cData->dwgAssociativeObjects.size());
        const auto mapEntityHandle = [this, context, &entitySources](
                std::uint32_t source, std::uint32_t& emitted) {
            emitted = 0u;
            if (entitySources.count(source) != 1u
                || context->ambiguousSourceHandles.count(source) != 0u)
                return false;
            emitted = dxfW->remapEntityHandle(source);
            const auto binding = context->sourceHandleToMintedMap.find(source);
            return emitted != 0u && emitted != DRW::NoHandle
                && context->writtenSourceEntityHandles.count(source) == 1u
                && binding != context->sourceHandleToMintedMap.end()
                && binding->second == emitted;
        };
        const auto mapReference = [&] (
                std::uint32_t source, std::uint32_t& emitted) {
            if (entitySources.count(source) == 1u)
                return mapEntityHandle(source, emitted);
            return mapObjectHandle(source, emitted);
        };
        const auto isProjectedEmptyNamedSortTable =
            [this](std::uint32_t handle) {
            if (cData == nullptr || handle == 0u
                || handle == DRW::NoHandle)
                return false;
            const DRW_SortEntsTable* table = nullptr;
            for (const DRW_SortEntsTable& candidate :
                 cData->sortEntsTables) {
                if (candidate.handle != handle)
                    continue;
                if (table != nullptr)
                    return false;
                table = &candidate;
            }
            if (table == nullptr || !table->m_entityHandles.empty()
                || !table->m_sortHandles.empty())
                return false;
            const auto owner = std::find_if(
                cData->blockRecords.begin(), cData->blockRecords.end(),
                [table](const DRW_Block_Record& record) {
                    return record.handle == table->m_blockOwnerHandle;
                });
            if (owner == cData->blockRecords.end()
                || owner->xDictHandle != table->parentHandle
                || table->parentHandle == 0u
                || table->parentHandle == DRW::NoHandle
                || static_cast<std::uint64_t>(table->parentHandle)
                    > std::numeric_limits<std::uint32_t>::max()
                || (!table->reactorHandles.empty()
                    && table->reactorHandles
                        != std::vector<std::uint32_t>{
                            static_cast<std::uint32_t>(
                                table->parentHandle)}))
                return false;
            const std::string ownerName = layoutSymbolKey(owner->name);
            if (ownerName == "*MODEL_SPACE"
                || ownerName == "*PAPER_SPACE")
                return false;
            const auto projection = m_sortDictionaryOutputs.find(
                static_cast<std::uint32_t>(table->parentHandle));
            if (projection == m_sortDictionaryOutputs.end())
                return false;
            return std::none_of(
                projection->second.m_entries.begin(),
                projection->second.m_entries.end(), [](
                    const DRW_Dictionary::Entry& entry) {
                    return layoutSymbolKey(entry.m_name) == "ACAD_SORTENTS";
                });
        };
        const auto rememberHandle = [&emittedHandleBySource, &mapReference,
                                     &isProjectedEmptyNamedSortTable,
                                     &debug](
                std::uint32_t source) {
            if (source == 0u || source == DRW::NoHandle)
                return true;
            std::uint32_t emitted = 0u;
            if (!mapReference(source, emitted)) {
                if (isProjectedEmptyNamedSortTable(source))
                    return true;
                if (debug)
                    std::cerr << "dynamic-block unmapped source reference: 0x"
                              << std::hex << source << std::dec << '\n';
                return false;
            }
            const auto inserted = emittedHandleBySource.emplace(source, emitted);
            return inserted.second || inserted.first->second == emitted;
        };

        std::unordered_map<std::uint32_t, std::uint32_t> emittedBlocks;
        emittedBlocks.reserve(m_dwgDynamicBlockOutputBlocks.size());
        for (const auto& block : m_dwgDynamicBlockOutputBlocks) {
            std::uint32_t emitted = 0u;
            const bool mapped = mapObjectHandle(block.first, emitted);
            const std::uint32_t blockRecordHandle =
                dxfW->getBlockRecordHandleToWrite(block.second);
            const std::size_t recordCount =
                dxfW->dxfWriteRecordHandleCount(emitted);
            const bool identity = dxfW->dxfWriteRecordHasIdentity(
                emitted, "BLOCK_RECORD", "TABLES");
            if (!mapped || blockRecordHandle != emitted
                || recordCount != 1u || !identity) {
                if (debug)
                {
                    const auto table = context->sourceHandleToWrittenTableMap.find(
                        block.first);
                    const auto object = context->sourceHandleToWrittenObjectMap.find(
                        block.first);
                    const auto entity = context->sourceHandleToMintedMap.find(
                        block.first);
                    std::cerr << "dynamic-block root BLOCK_RECORD details: source=0x"
                              << std::hex << block.first << " emitted=0x"
                              << emitted << " context-handle=0x"
                              << blockRecordHandle << std::dec
                              << " name=" << block.second
                              << " mapped=" << mapped
                              << " ambiguous="
                              << (context->ambiguousSourceHandles.count(
                                      block.first) != 0u)
                              << " table="
                              << (table == context->sourceHandleToWrittenTableMap.end()
                                      ? 0u : table->second)
                              << " object="
                              << (object == context->sourceHandleToWrittenObjectMap.end()
                                      ? 0u : object->second)
                              << " entity="
                              << (entity == context->sourceHandleToMintedMap.end()
                                      ? 0u : entity->second)
                              << " record-count="
                              << dxfW->dxfWriteRecordHandleCount(blockRecordHandle)
                              << " table-identity="
                              << dxfW->dxfWriteRecordHasIdentity(
                                     blockRecordHandle, "BLOCK_RECORD", "TABLES")
                              << " registry-count=" << recordCount
                              << " identity=" << identity << '\n';
                }
                return reject("root BLOCK_RECORD output identity");
            }
            if (!emittedBlocks.emplace(block.first, emitted).second
                || !rememberHandle(block.first))
                return reject("root BLOCK_RECORD output identity");
        }
        for (const auto& dictionary :
             m_dwgDynamicBlockOutputDictionaries) {
            std::uint32_t emitted = 0u;
            std::uint32_t emittedOwner = 0u;
            if (!mapObjectHandle(dictionary.first, emitted)
                || !mapReference(dictionary.second, emittedOwner)
                || dxfW->dxfWriteRecordHandleCount(emitted) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, "DICTIONARY", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, emittedOwner)
                || !rememberHandle(dictionary.first)
                || !rememberHandle(dictionary.second))
                return reject("root/nested DICTIONARY output owner role");
        }

        struct Expected {
            std::uint32_t source{0u};
            std::uint32_t emitted{0u};
            std::uint32_t owner{0u};
            std::string recordName;
            const std::vector<DRW_Variant>* groups{nullptr};
        };
        std::map<std::uint32_t, Expected> byEmitted;
        std::set<std::uint32_t> identities;
        for (const auto& source : m_dwgDynamicBlockOutputSources) {
            Expected expected;
            expected.source = source.first;
            if (!mapObjectHandle(source.first, expected.emitted)
                || !mapReference(source.second.ownerHandle, expected.owner))
                return reject("dynamic object/owner source handle mapping");
            expected.recordName = source.second.recordName;
            expected.groups = &source.second.groups;
            if (expected.emitted == 0u
                || expected.emitted == DRW::NoHandle
                || expected.owner == 0u || expected.owner == DRW::NoHandle
                || !identities.insert(expected.emitted).second
                || !byEmitted.emplace(expected.emitted, expected).second
                || dxfW->dxfWriteRecordHandleCount(expected.emitted) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(
                    expected.emitted, expected.recordName, "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(
                    expected.emitted, expected.owner)
                || !rememberHandle(source.first)
                || !rememberHandle(source.second.ownerHandle))
                return reject("dynamic object identity/owner roles");
        }
        if (byEmitted.size() != m_dwgDynamicBlockOutputSources.size())
            return reject("dynamic source output identity cardinality");

        std::unordered_set<std::uint32_t> emittedEntityHandles;
        emittedEntityHandles.reserve(
            m_dwgDynamicBlockEntityOutputSources.size());
        for (const DwgDynamicBlockEntityOutputSource& source :
             m_dwgDynamicBlockEntityOutputSources) {
            std::uint32_t emitted = 0u;
            const auto ownerBlock = emittedBlocks.find(
                source.ownerBlockHandle);
            if (ownerBlock == emittedBlocks.end()
                || !mapEntityHandle(source.handle, emitted)
                || !emittedEntityHandles.insert(emitted).second
                || dxfW->dxfWriteRecordHandleCount(emitted) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(
                    emitted, source.recordName, "BLOCKS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, ownerBlock->second)
                || !rememberHandle(source.handle)
                || !rememberHandle(source.ownerBlockHandle))
                return reject("visibility entity output identity/owner");
        }
        if (emittedEntityHandles.size()
            != m_dwgDynamicBlockEntityOutputSources.size())
            return reject("visibility entity output cardinality");

        const auto rememberObjectReferences = [&rememberHandle](
                const DRW_DynamicBlockObject& object) {
            if (!rememberHandle(object.parentHandle)
                || !rememberHandle(object.xDictHandle)
                || !rememberHandle(object.m_valueHandle)
                || !rememberHandle(object.m_purgeBlockHandle)
                || !rememberHandle(object.m_constraintDependencyHandle))
                return false;
            for (const std::uint32_t handle : object.reactorHandles)
                if (!rememberHandle(handle))
                    return false;
            for (const std::uint32_t handle : object.m_dependencyHandles)
                if (!rememberHandle(handle))
                    return false;
            for (const std::uint32_t handle : object.m_handleReferenceHandles)
                if (!rememberHandle(handle))
                    return false;
            for (const std::uint32_t handle : object.m_blockHandles)
                if (!rememberHandle(handle))
                    return false;
            for (const auto& state : object.m_stateBlockHandles)
                for (const std::uint32_t handle : state)
                    if (!rememberHandle(handle))
                        return false;
            for (const auto& state : object.m_stateParameterHandles)
                for (const std::uint32_t handle : state)
                    if (!rememberHandle(handle))
                        return false;
            for (const DRW_Variant* value : object.extData) {
                if (value == nullptr || value->code() != 1005)
                    continue;
                if (value->type() != DRW_Variant::STRING
                    || value->c_str() == nullptr)
                    return false;
                const std::string_view text(value->c_str());
                std::uint64_t parsed = 0u;
                const std::from_chars_result result = std::from_chars(
                    text.data(), text.data() + text.size(), parsed, 16);
                if (result.ec != std::errc()
                    || result.ptr != text.data() + text.size()
                    || parsed > std::numeric_limits<std::uint32_t>::max()
                    || !rememberHandle(static_cast<std::uint32_t>(parsed)))
                    return false;
            }
            return true;
        };
        for (const DRW_DynamicBlockObject& object :
             cData->dynamicBlockObjects)
            if (!rememberObjectReferences(object))
                return reject("dynamic-block reference role/mapping closure");
        for (const DRW_EvaluationGraph& graph : cData->evaluationGraphs) {
            if (!rememberHandle(graph.parentHandle)
                || !rememberHandle(graph.xDictHandle))
                return reject("EvaluationGraph owner/reference mapping");
            for (const std::uint32_t handle : graph.reactorHandles)
                if (!rememberHandle(handle))
                    return reject("EvaluationGraph reactor mapping");
            for (const DRW_EvaluationGraphNode& node : graph.m_nodes)
                if (!rememberHandle(node.m_expressionHandle))
                    return reject("EvaluationGraph expression mapping");
        }
        for (const auto& root : m_dwgDynamicBlockOutputOwners) {
            if (!rememberHandle(root.second.sortEntsHandle)
                || !rememberHandle(root.second.purgeHandle)
                || !rememberHandle(root.first)
                || !rememberHandle(root.second.blockHandle))
                return reject("dynamic-block owner-route reference mapping");
        }

        const auto sourceRecordNameMatches = [&byEmitted](
                std::string_view name, std::uint32_t handle) {
            const auto expected = byEmitted.find(handle);
            if (expected != byEmitted.end())
                return name == expected->second.recordName;
            return std::any_of(byEmitted.begin(), byEmitted.end(),
                [name](const auto& item) {
                    return std::string_view(
                        item.second.recordName.data(),
                        item.second.recordName.size()) == name;
                });
        };
        std::set<std::uint32_t> seen;
        const bool inspected = dx_standard_output::inspectSelected(
            view, sourceRecordNameMatches,
            [&byEmitted, &seen, &emittedHandleBySource, &view, &debug](
                    const auto& shape, std::string_view body) {
                const auto expected = byEmitted.find(shape.handle);
                if (expected == byEmitted.end()
                    || expected->second.recordName.empty()
                    || !seen.insert(expected->second.source).second)
                    return false;
                std::size_t mismatchIndex = 0u;
                const bool equal = dx_standard_output::rawScalarTransportEqual(
                    *expected->second.groups, body, view,
                    [&emittedHandleBySource](
                            std::uint32_t source,
                            std::uint32_t& emitted) {
                        const auto found = emittedHandleBySource.find(source);
                        if (found == emittedHandleBySource.end())
                            return false;
                        emitted = found->second;
                        return emitted != 0u && emitted != DRW::NoHandle;
                    }, false, DRW::kMaxDxfBinaryPayloadBytes, false,
                    dx_standard_output::RawHandleTransport::Translate,
                    false, &mismatchIndex);
                if (!equal && debug) {
                    std::string actualValue;
                    dx_standard_output::RecordCursor cursor(body, view);
                    dx_standard_output::RecordCursor::Token token;
                    for (std::size_t index = 0u;
                         index <= mismatchIndex && !cursor.done(); ++index) {
                        if (!cursor.next(token))
                            break;
                        if (index == mismatchIndex)
                            actualValue.assign(token.text.data(),
                                               token.text.size());
                    }
                    std::string expectedValue;
                    if (mismatchIndex < expected->second.groups->size()) {
                        const auto& expectedGroup =
                            (*expected->second.groups)[mismatchIndex];
                        if (expectedGroup.type() == DRW_Variant::STRING
                            && expectedGroup.c_str() != nullptr)
                            expectedValue = expectedGroup.c_str();
                    }
                    std::cerr << "dynamic-block staged field mismatch: source=0x"
                              << std::hex << expected->second.source
                              << " emitted=0x" << shape.handle << std::dec
                              << " record=" << expected->second.recordName
                              << " groups=" << expected->second.groups->size()
                              << " mismatch-index=" << mismatchIndex
                              << (mismatchIndex < expected->second.groups->size()
                                  ? " code=" + std::to_string(
                                        (*expected->second.groups)[mismatchIndex].code())
                                  : std::string(" trailing-data"))
                              << " expected-value=" << expectedValue
                              << " actual-value=" << actualValue
                              << " body-bytes=" << body.size() << '\n';
                }
                return equal;
            });
        if (!inspected || seen.size() != m_dwgDynamicBlockOutputSources.size())
            return reject("exact staged graph/object fields and references");
        if (!inspectDwgDynamicAssociativeOutput(view, debug))
            return reject("ACDBASSOC dependency/group source and output binding");
        m_dwgDynamicBlockOutputInspected = true;
        return true;
    } catch (...) {
        return reject("bounded staged graph-set inspection");
    }
}

bool dx_iface::finalizeDwgDynamicBlockOutput() const noexcept {
    if (!m_dwgDynamicBlockOutputPrepared)
        return true;
    if (!m_dwgDynamicBlockOutputOwners.empty())
        return finalizeDwgDynamicBlockOutputGraphSet();
    if (!m_dwgDynamicBlockOutputInspected || dxfW == nullptr
        || !hasUnchangedDwgDynamicBlockOutputSources())
        return false;
    const DRW_WritingContext* context = dxfW->getWritingContext();
    if (context == nullptr)
        return false;
    const auto mapObjectHandle = [this, context](
            std::uint32_t source, std::uint32_t& emitted) {
        emitted = 0u;
        if (source == 0u || source == DRW::NoHandle
            || context->ambiguousSourceHandles.count(source) != 0u)
            return false;
        emitted = dxfW->remapHandle(source);
        bool bound = emitted != source;
        for (const auto* aliases : {
                &context->sourceHandleToWrittenTableMap,
                &context->sourceHandleToWrittenObjectMap,
                &context->sourceHandleToMintedMap}) {
            const auto found = aliases->find(source);
            if (found == aliases->end())
                continue;
            if (bound && emitted != found->second)
                return false;
            emitted = found->second;
            bound = true;
        }
        return bound && emitted != 0u && emitted != DRW::NoHandle;
    };
    const DRW_Block_Record* sourceBlock = nullptr;
    for (const DRW_Block_Record& block : cData->blockRecords) {
        if (block.handle != m_dwgDynamicBlockOutputBlock)
            continue;
        if (sourceBlock != nullptr)
            return false;
        sourceBlock = &block;
    }
    const std::uint32_t emittedBlock = sourceBlock == nullptr
        ? 0u : dxfW->getBlockRecordHandleToWrite(sourceBlock->name);
    if (emittedBlock == 0u || emittedBlock == DRW::NoHandle)
        return false;
    for (const auto& source : m_dwgDynamicBlockOutputSources) {
        std::uint32_t emitted = 0u, owner = 0u;
        if (!mapObjectHandle(source.first, emitted)
            || !mapObjectHandle(source.second.ownerHandle, owner)
            || !dxfW->dxfWriteSourceObjectHasIdentity(
                source.first, emitted, source.second.recordName, "OBJECTS",
                owner))
            return false;
    }
    if (m_dwgDynamicAssociativeOutputProofs.size()
            != m_dwgDynamicAssociativeDependencies.size()
        || m_dwgDynamicAssociativeGroups.empty()
            != m_dwgDynamicAssociativeDependencies.empty())
        return false;
    for (const DwgDynamicAssociativeOutputProof& proof :
         m_dwgDynamicAssociativeOutputProofs) {
        const auto dependency = m_dwgDynamicAssociativeDependencies.find(
            proof.sourceDependency);
        const auto group = m_dwgDynamicAssociativeGroups.find(
            proof.sourceGroup);
        if (dependency == m_dwgDynamicAssociativeDependencies.end()
            || group == m_dwgDynamicAssociativeGroups.end()
            || proof.sourceBody
                != dependency->second.dependencyBodyHandle
            || proof.sourceParameter
                != dependency->second.parameterHandle
            || proof.sourceGroup
                != static_cast<std::uint32_t>(
                    dependency->second.dependency.parentHandle))
            return false;
        std::uint32_t emittedDependency = 0u, emittedGroup = 0u,
            emittedGroupOwner = 0u, emittedBody = 0u,
            emittedParameter = 0u, emittedParameterOwner = 0u;
        const auto parameterSource = m_dwgDynamicBlockOutputSources.find(
            proof.sourceParameter);
        const auto bodySource = m_dwgDynamicBlockOutputSources.find(
            proof.sourceBody);
        if (parameterSource == m_dwgDynamicBlockOutputSources.end()
            || bodySource == m_dwgDynamicBlockOutputSources.end()
            || !mapObjectHandle(proof.sourceDependency,
                                emittedDependency)
            || !mapObjectHandle(proof.sourceGroup, emittedGroup)
            || !mapObjectHandle(static_cast<std::uint32_t>(
                    group->second.parentHandle), emittedGroupOwner)
            || !mapObjectHandle(proof.sourceBody, emittedBody)
            || !mapObjectHandle(proof.sourceParameter, emittedParameter)
            || !mapObjectHandle(parameterSource->second.ownerHandle,
                                emittedParameterOwner)
            || emittedDependency != proof.emittedDependency
            || emittedGroup != proof.emittedGroup
            || emittedBody != proof.emittedBody
            || emittedParameter != proof.emittedParameter
            || !dxfW->dxfWriteSourceObjectHasIdentity(
                proof.sourceDependency, emittedDependency,
                "ACDBASSOCDEPENDENCY", "OBJECTS", emittedGroup)
            || !dxfW->dxfWriteSourceObjectHasIdentity(
                proof.sourceGroup, emittedGroup,
                "ACDBASSOC2DCONSTRAINTGROUP", "OBJECTS",
                emittedGroupOwner)
            || !dxfW->dxfWriteSourceObjectHasIdentity(
                proof.sourceBody, emittedBody,
                "BLOCKPARAMDEPENDENCYBODY", "OBJECTS",
                emittedDependency)
            || !dxfW->dxfWriteSourceObjectHasIdentity(
                proof.sourceParameter, emittedParameter,
                parameterSource->second.recordName, "OBJECTS",
                emittedParameterOwner)
            || !dxfW->dxfWriteRecordHasOwner(
                emittedDependency, emittedGroup)
            || !dxfW->dxfWriteRecordHasOwner(
                emittedBody, emittedDependency)
            || !dxfW->dxfWriteRecordHasOwner(
                emittedGroup, emittedGroupOwner)
            || dxfW->dxfWriteRecordHandleCount(emittedDependency) != 1u
            || dxfW->dxfWriteRecordHandleCount(emittedGroup) != 1u
            || dxfW->dxfWriteRecordHandleCount(emittedBody) != 1u
            || dxfW->dxfWriteRecordHandleCount(emittedParameter) != 1u)
            return false;
    }
    for (const DwgDynamicBlockEntityOutputSource& source :
         m_dwgDynamicBlockEntityOutputSources) {
        const std::uint32_t emitted =
            dxfW->remapEntityHandle(source.handle);
        if (emitted == 0u || emitted == DRW::NoHandle
            || !dxfW->dxfWriteSourceEntityHasIdentity(
                source.handle, emitted, source.recordName, "BLOCKS",
                emittedBlock))
            return false;
    }
    return true;
}

bool dx_iface::finalizeDwgDynamicBlockOutputGraphSet() const noexcept {
    if (!m_dwgDynamicBlockOutputInspected || dxfW == nullptr
        || cData == nullptr
        || !hasUnchangedDwgDynamicBlockOutputGraphSet())
        return false;
    const DRW_WritingContext* context = dxfW->getWritingContext();
    if (context == nullptr)
        return false;
    const auto mapObjectHandle = [this, context](
            std::uint32_t source, std::uint32_t& emitted) {
        emitted = 0u;
        if (source == 0u || source == DRW::NoHandle
            || context->ambiguousSourceHandles.count(source) != 0u)
            return false;
        emitted = dxfW->remapHandle(source);
        bool bound = emitted != source;
        for (const auto* aliases : {
                &context->sourceHandleToWrittenTableMap,
                &context->sourceHandleToWrittenObjectMap,
                &context->sourceHandleToMintedMap}) {
            const auto found = aliases->find(source);
            if (found == aliases->end())
                continue;
            if (bound && emitted != found->second)
                return false;
            emitted = found->second;
            bound = true;
        }
        return bound && emitted != 0u && emitted != DRW::NoHandle;
    };
    for (const auto& block : m_dwgDynamicBlockOutputBlocks) {
        std::uint32_t emitted = 0u;
        if (!mapObjectHandle(block.first, emitted)
            || dxfW->getBlockRecordHandleToWrite(block.second) != emitted
            || !dxfW->dxfWriteRecordHasIdentity(
                emitted, "BLOCK_RECORD", "TABLES"))
            return false;
    }
    for (const auto& dictionary : m_dwgDynamicBlockOutputDictionaries) {
        std::uint32_t emitted = 0u, emittedOwner = 0u;
        if (!mapObjectHandle(dictionary.first, emitted)
            || !mapObjectHandle(dictionary.second, emittedOwner)
            || !dxfW->dxfWriteRecordHasIdentity(
                emitted, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(emitted, emittedOwner))
            return false;
    }
    for (const auto& source : m_dwgDynamicBlockOutputSources) {
        std::uint32_t emitted = 0u, owner = 0u;
        if (!mapObjectHandle(source.first, emitted)
            || !mapObjectHandle(source.second.ownerHandle, owner)
            || !dxfW->dxfWriteSourceObjectHasIdentity(
                source.first, emitted, source.second.recordName, "OBJECTS",
                owner))
            return false;
    }
    for (const DwgDynamicBlockEntityOutputSource& source :
         m_dwgDynamicBlockEntityOutputSources) {
        const auto owner = m_dwgDynamicBlockOutputBlocks.find(
            source.ownerBlockHandle);
        if (owner == m_dwgDynamicBlockOutputBlocks.end())
            return false;
        const std::uint32_t emitted =
            dxfW->remapEntityHandle(source.handle);
        const std::uint32_t emittedOwner =
            dxfW->getBlockRecordHandleToWrite(owner->second);
        if (emitted == 0u || emitted == DRW::NoHandle
            || emittedOwner == 0u || emittedOwner == DRW::NoHandle
            || !dxfW->dxfWriteSourceEntityHasIdentity(
                source.handle, emitted, source.recordName, "BLOCKS",
                emittedOwner))
            return false;
    }
    return true;
}

bool dx_iface::hasUnchangedDwgSortEntsOutputSources() const noexcept {
    if (m_dwgSortEntsOutputSources.empty()
        && m_dwgOmittedSortEntsOutputSources.empty())
        return m_dwgSortEntsOutputSourceOwner == nullptr
            && m_dwgSortEntsOutputGeneration == 0u;
    if (cData == nullptr || cData != m_dwgSortEntsOutputSourceOwner
        || cData->importGeneration != m_dwgSortEntsOutputGeneration
        || cData->sourceFormat != dx_source_format::DWG
        || (cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024)
        || !cData->dwgReadOutcome.attempted
        || cData->sortEntsCaptureFailed
        || m_sortEmissionTables.size()
            != m_dwgSortEntsOutputSources.size()
        || cData->sortEntsTables.size()
            != cData->dwgSortEntsMemberships.size()
        || m_dwgSortEntsOutputSources.size()
                + m_dwgOmittedSortEntsOutputSources.size()
            > cData->sortEntsTables.size())
        return false;
    const DRW::Version sourceVersion = cData->sourceVersion;
    try {
        const auto tableEqual = [](const DRW_SortEntsTable& left,
                                   const DRW_SortEntsTable& right,
                                   DRW::Version version) {
            return standardDwgCommonEqual(left, right, version)
                && left.m_blockOwnerHandle == right.m_blockOwnerHandle
                && left.m_entityHandles == right.m_entityHandles
                && left.m_sortHandles == right.m_sortHandles;
        };
        std::unordered_map<std::uint32_t, const DRW_SortEntsTable*> tables;
        std::unordered_map<std::uint32_t, const DRW_DwgSortEntsMembership*>
            memberships;
        std::unordered_map<std::uint32_t, const DRW_SortEntsTable*> emissions;
        std::unordered_map<std::uint32_t, const DRW_Dictionary*> dictionaries;
        std::unordered_map<std::uint32_t, const DRW_Block_Record*> blocks;
        tables.reserve(cData->sortEntsTables.size());
        memberships.reserve(cData->dwgSortEntsMemberships.size());
        emissions.reserve(m_sortEmissionTables.size());
        dictionaries.reserve(cData->dictionaries.size());
        blocks.reserve(cData->blockRecords.size());
        for (const DRW_SortEntsTable& table : cData->sortEntsTables)
            if (!tables.emplace(table.handle, &table).second)
                return false;
        for (const DRW_DwgSortEntsMembership& membership :
             cData->dwgSortEntsMemberships)
            if (!memberships.emplace(membership.m_tableHandle, &membership)
                     .second)
                return false;
        for (const DRW_SortEntsTable& emission : m_sortEmissionTables)
            if (!emissions.emplace(emission.handle, &emission).second)
                return false;
        for (const DRW_Dictionary& dictionary : cData->dictionaries)
            if (!dictionaries.emplace(dictionary.handle, &dictionary).second)
                return false;
        for (const DRW_Block_Record& block : cData->blockRecords)
            if (!blocks.emplace(block.handle, &block).second)
                return false;

        for (const auto& item : m_dwgSortEntsOutputSources) {
            const DwgSortEntsOutputSource& source = item.second;
            const auto currentIt = tables.find(source.table.handle);
            const auto membershipIt = memberships.find(source.table.handle);
            const auto emissionIt = emissions.find(source.table.handle);
            if (item.first != source.table.handle || currentIt == tables.end()
                || membershipIt == memberships.end()
                || emissionIt == emissions.end())
                return false;
            const DRW_SortEntsTable& current = *currentIt->second;
            const DRW_DwgSortEntsMembership& membership =
                *membershipIt->second;
            const DRW_SortEntsTable& currentEmission = *emissionIt->second;
            const auto currentDictionaryIt =
                dictionaries.find(source.ownerDictionary.handle);
            const auto currentBlockIt = blocks.find(source.ownerBlock.handle);
            const DRW_Dictionary* currentDictionary =
                currentDictionaryIt == dictionaries.end()
                    ? nullptr : currentDictionaryIt->second;
            const DRW_Block_Record* currentBlock =
                currentBlockIt == blocks.end() ? nullptr
                                               : currentBlockIt->second;
            if (current.handle != source.table.handle
                || !tableEqual(source.table, current, sourceVersion)
                || !tableEqual(source.emission, currentEmission,
                               sourceVersion)
                || membership.m_version != source.membership.m_version
                || membership.m_tableHandle != source.membership.m_tableHandle
                || membership.m_sourceOffset
                    != source.membership.m_sourceOffset
                || membership.m_sourceMapOrdinal
                    != source.membership.m_sourceMapOrdinal
                || membership.m_sourceOffsetSpace
                    != source.membership.m_sourceOffsetSpace
                || membership.m_hasSourceLocation
                    != source.membership.m_hasSourceLocation
                || membership.m_complete != source.membership.m_complete
                || membership.m_encodedType != source.membership.m_encodedType
                || membership.m_resolvedType
                    != source.membership.m_resolvedType
                || membership.m_recordName != source.membership.m_recordName
                || membership.m_className != source.membership.m_className
                || membership.m_classStreamOrdinal
                    != source.membership.m_classStreamOrdinal
                || membership.m_blockOwnerHandle
                    != source.membership.m_blockOwnerHandle
                || membership.m_entries.size()
                    != source.membership.m_entries.size()
                || currentDictionary == nullptr
                || !standardDwgModelsEqual(source.ownerDictionary,
                    *currentDictionary, sourceVersion,
                    dwgObjType::DICTIONARY)
                || currentBlock == nullptr
                || !standardDwgCommonEqual(source.ownerBlock, *currentBlock,
                                            sourceVersion)
                || source.ownerBlock.xDictHandle
                    != currentBlock->xDictHandle
                || source.ownerBlock.handle != source.table.m_blockOwnerHandle
                || source.ownerDictionary.handle != source.table.parentHandle
                || source.ownerDictionary.parentHandle
                    != source.ownerBlock.handle
                || source.ownerBlock.xDictHandle
                    != source.ownerDictionary.handle)
                return false;
            const auto ownerFrame = cData->m_standardDwgObjectFrames.find(
                {cData->importGeneration, source.ownerDictionary.handle});
            const DRW_Dictionary* ownerFrameBaseline =
                ownerFrame != cData->m_standardDwgObjectFrames.end()
                    && ownerFrame->second.typedBaseline
                ? dynamic_cast<const DRW_Dictionary*>(
                    ownerFrame->second.typedBaseline.get())
                : nullptr;
            if (ownerFrame == cData->m_standardDwgObjectFrames.end()
                || ownerFrame->second.generation != cData->importGeneration
                || !ownerFrame->second.payloadMatched
                || ownerFrameBaseline == nullptr
                || ownerFrame->second.raw.m_handle
                    != source.ownerDictionary.handle
                || ownerFrame->second.raw.m_objectType
                    != dwgObjType::DICTIONARY
                || ownerFrame->second.raw.m_version != sourceVersion
                || ownerFrame->second.raw.m_isEntity
                || ownerFrame->second.raw.m_isCustomClass
                || !ownerFrame->second.raw.m_recordName.empty()
                || !ownerFrame->second.raw.m_className.empty()
                || !standardDwgModelsEqual(
                    *ownerFrameBaseline, source.ownerDictionary,
                    sourceVersion, dwgObjType::DICTIONARY))
                return false;
            for (std::size_t index = 0u;
                 index < source.membership.m_entries.size(); ++index) {
                const auto& left = source.membership.m_entries[index];
                const auto& right = membership.m_entries[index];
                if (left.m_entityHandle != right.m_entityHandle
                    || left.m_sortHandle != right.m_sortHandle
                    || left.m_ordinal != right.m_ordinal
                    || left.m_sortFallsBackToEntity
                        != right.m_sortFallsBackToEntity)
                    return false;
            }
            const auto frame = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, source.table.handle});
            if (source.objectType != source.membership.m_resolvedType
                || !source.membership.m_classStreamOrdinal.has_value()
                || !asciiIdentifierEquals(source.recordName,
                                          "SORTENTSTABLE")
                || source.className != "AcDbSortentsTable"
                || frame == cData->m_opaqueDwgSourceFrames.end()
                || frame->second.m_handle != source.table.handle
                || frame->second.m_objectType != source.objectType
                || frame->second.m_version != sourceVersion
                || !asciiIdentifierEquals(frame->second.m_recordName,
                                          source.recordName)
                || frame->second.m_className != source.className)
                return false;
        }
        for (const auto& item : m_dwgOmittedSortEntsOutputSources) {
            const DwgOmittedSortEntsOutputSource& source = item.second;
            const auto currentIt = tables.find(source.table.handle);
            const auto membershipIt = memberships.find(source.table.handle);
            const auto dictionaryIt =
                dictionaries.find(source.ownerDictionary.handle);
            const auto blockIt = blocks.find(source.ownerBlock.handle);
            const auto projectionIt = m_sortDictionaryOutputs.find(
                source.ownerDictionary.handle);
            if (item.first != source.table.handle
                || currentIt == tables.end()
                || membershipIt == memberships.end()
                || dictionaryIt == dictionaries.end()
                || blockIt == blocks.end()
                || projectionIt == m_sortDictionaryOutputs.end())
                return false;
            const DRW_SortEntsTable& current = *currentIt->second;
            const DRW_DwgSortEntsMembership& membership =
                *membershipIt->second;
            const DRW_Dictionary& currentDictionary = *dictionaryIt->second;
            const DRW_Block_Record& currentBlock = *blockIt->second;
            const auto dictionaryFrame =
                cData->m_standardDwgObjectFrames.find(
                    {cData->importGeneration,
                     source.ownerDictionary.handle});
            const DRW_Dictionary* dictionaryBaseline =
                dictionaryFrame != cData->m_standardDwgObjectFrames.end()
                    && dictionaryFrame->second.typedBaseline
                ? dynamic_cast<const DRW_Dictionary*>(
                    dictionaryFrame->second.typedBaseline.get())
                : nullptr;
            const auto tableFrame = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, source.table.handle});
            const std::string ownerName = layoutSymbolKey(
                currentBlock.name);
            const std::size_t sortEntryCount = std::count_if(
                source.ownerDictionary.m_entries.begin(),
                source.ownerDictionary.m_entries.end(),
                [&source](const DRW_Dictionary::Entry& entry) {
                    return layoutSymbolKey(entry.m_name) == "ACAD_SORTENTS"
                        && entry.m_handle == source.table.handle;
                });
            const std::size_t allSortEntryCount = std::count_if(
                source.ownerDictionary.m_entries.begin(),
                source.ownerDictionary.m_entries.end(), [](
                    const DRW_Dictionary::Entry& entry) {
                    return layoutSymbolKey(entry.m_name) == "ACAD_SORTENTS";
                });
            DRW_Dictionary expectedProjection = source.ownerDictionary;
            expectedProjection.m_entries.erase(std::remove_if(
                expectedProjection.m_entries.begin(),
                expectedProjection.m_entries.end(), [](
                    const DRW_Dictionary::Entry& entry) {
                    return layoutSymbolKey(entry.m_name) == "ACAD_SORTENTS";
                }), expectedProjection.m_entries.end());
            const bool sourceProjectionMatches =
                sortEntryCount == 1u && allSortEntryCount == 1u
                && standardDwgModelsEqual(
                    expectedProjection, source.projectedOwnerDictionary,
                    sourceVersion, dwgObjType::DICTIONARY)
                && standardDwgModelsEqual(
                    expectedProjection, projectionIt->second,
                    sourceVersion, dwgObjType::DICTIONARY);
            if (!tableEqual(source.table, current, sourceVersion)
                || !current.m_entityHandles.empty()
                || !current.m_sortHandles.empty()
                || current.m_blockOwnerHandle
                    != source.ownerBlock.handle
                || current.parentHandle
                    != source.ownerDictionary.handle
                || current.xDictHandle != 0u
                || !current.extData.empty()
                || !current.appData.empty()
                || (!current.reactorHandles.empty()
                    && current.reactorHandles
                        != std::vector<std::uint32_t>{
                            source.ownerDictionary.handle})
                || !membership.m_complete
                || !membership.m_hasSourceLocation
                || !membership.m_classStreamOrdinal.has_value()
                || !source.membership.m_complete
                || !source.membership.m_hasSourceLocation
                || !source.membership.m_classStreamOrdinal.has_value()
                || membership.m_version != sourceVersion
                || membership.m_version != source.membership.m_version
                || membership.m_tableHandle != source.table.handle
                || membership.m_tableHandle
                    != source.membership.m_tableHandle
                || membership.m_sourceOffset
                    != source.membership.m_sourceOffset
                || membership.m_sourceMapOrdinal
                    != source.membership.m_sourceMapOrdinal
                || membership.m_sourceOffsetSpace
                    != source.membership.m_sourceOffsetSpace
                || membership.m_hasSourceLocation
                    != source.membership.m_hasSourceLocation
                || membership.m_complete != source.membership.m_complete
                || membership.m_encodedType
                    != source.membership.m_encodedType
                || membership.m_resolvedType
                    != source.membership.m_resolvedType
                || membership.m_classStreamOrdinal
                    != source.membership.m_classStreamOrdinal
                || membership.m_recordName != "SORTENTSTABLE"
                || membership.m_recordName
                    != source.membership.m_recordName
                || membership.m_className != "AcDbSortentsTable"
                || membership.m_className != source.membership.m_className
                || membership.m_blockOwnerHandle
                    != source.ownerBlock.handle
                || membership.m_blockOwnerHandle
                    != source.membership.m_blockOwnerHandle
                || !membership.m_entries.empty()
                || !source.membership.m_entries.empty()
                || !sourceProjectionMatches
                || !standardDwgModelsEqual(
                    source.ownerDictionary, currentDictionary,
                    sourceVersion, dwgObjType::DICTIONARY)
                || !standardDwgCommonEqual(
                    source.ownerBlock, currentBlock, sourceVersion)
                || currentBlock.xDictHandle
                    != source.ownerDictionary.handle
                || currentDictionary.parentHandle
                    != currentBlock.handle
                || source.ownerBlock.handle
                    != source.table.m_blockOwnerHandle
                || source.ownerDictionary.handle
                    != source.table.parentHandle
                || source.ownerDictionary.parentHandle
                    != source.ownerBlock.handle
                || source.ownerBlock.xDictHandle
                    != source.ownerDictionary.handle
                || source.objectType != membership.m_resolvedType
                || !asciiIdentifierEquals(source.recordName,
                                          "SORTENTSTABLE")
                || source.className != "AcDbSortentsTable"
                || ownerName.empty() || ownerName == "*MODEL_SPACE"
                || ownerName == "*PAPER_SPACE"
                || dictionaryBaseline == nullptr
                || dictionaryFrame == cData->m_standardDwgObjectFrames.end()
                || dictionaryFrame->second.generation
                    != cData->importGeneration
                || !dictionaryFrame->second.payloadMatched
                || dictionaryFrame->second.raw.m_handle
                    != source.ownerDictionary.handle
                || dictionaryFrame->second.raw.m_objectType
                    != dwgObjType::DICTIONARY
                || dictionaryFrame->second.raw.m_version != sourceVersion
                || dictionaryFrame->second.raw.m_isEntity
                || dictionaryFrame->second.raw.m_isCustomClass
                || !dictionaryFrame->second.raw.m_recordName.empty()
                || !dictionaryFrame->second.raw.m_className.empty()
                || !standardDwgModelsEqual(
                    *dictionaryBaseline, source.ownerDictionary,
                    sourceVersion, dwgObjType::DICTIONARY)
                || tableFrame == cData->m_opaqueDwgSourceFrames.end()
                || tableFrame->second.m_handle != source.table.handle
                || tableFrame->second.m_objectType != source.objectType
                || tableFrame->second.m_version != sourceVersion
                || !asciiIdentifierEquals(
                    tableFrame->second.m_recordName, source.recordName)
                || tableFrame->second.m_className != source.className)
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectDwgSortEntsOutput(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    m_dwgSortEntsOutputInspected = false;
    if (m_dwgSortEntsOutputSources.empty()
        && m_dwgOmittedSortEntsOutputSources.empty())
        return true;
    if (dxfW == nullptr || cData == nullptr
        || (cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024)
        || view.version != cData->sourceVersion
        || !hasUnchangedDwgSortEntsOutputSources()) {
        if (debug)
            std::cerr << "SORTENTSTABLE output binding rejected: source snapshot"
                      << '\n';
        return false;
    }
    try {
        const auto reject = [debug](const char* stage) {
            if (debug)
                std::cerr << "SORTENTSTABLE output binding rejected: "
                          << stage << '\n';
            return false;
        };
        struct ExpectedOutput {
            std::uint32_t sourceHandle{0u};
            std::uint32_t emittedTable{0u};
            std::uint32_t emittedDictionary{0u};
            std::uint32_t emittedBlock{0u};
            DRW_SortEntsTable table;
            DRW_Dictionary dictionary;
        };
        const auto mapHandle = [this](std::uint32_t source,
                                      std::uint32_t& emitted) {
            emitted = 0u;
            if (source == 0u)
                return true;
            const DRW_WritingContext* context = dxfW->getWritingContext();
            if (source == DRW::NoHandle || context == nullptr
                || context->ambiguousSourceHandles.count(source) != 0u)
                return false;
            emitted = dxfW->remapHandle(source);
            bool bound = emitted != source;
            for (const auto* aliases : {
                    &context->sourceHandleToWrittenTableMap,
                    &context->sourceHandleToWrittenObjectMap,
                    &context->sourceHandleToMintedMap}) {
                const auto found = aliases->find(source);
                if (found == aliases->end())
                    continue;
                if (bound && emitted != found->second)
                    return false;
                emitted = found->second;
                bound = true;
            }
            return emitted != 0u && emitted != DRW::NoHandle;
        };

        const auto mapBlockOwner = [this](
                const DRW_Block_Record& source,
                std::uint32_t& emitted) {
            if (asciiIdentifierEquals(source.name, "*MODEL_SPACE")) {
                emitted = DRW::DxfModelSpaceBlockRecordHandle;
                return true;
            }
            if (asciiIdentifierEquals(source.name, "*PAPER_SPACE")) {
                emitted = DRW::DxfPaperSpaceBlockRecordHandle;
                return true;
            }
            emitted = dxfW->getBlockRecordHandleToWrite(source.name);
            return emitted != 0u && emitted != DRW::NoHandle;
        };
        std::vector<ExpectedOutput> expected;
        std::unordered_map<std::uint32_t, std::size_t> tableIndices;
        std::unordered_map<std::uint32_t, std::size_t> dictionaryIndices;
        std::unordered_set<std::uint32_t> emittedIdentities;
        const std::size_t sourceCount =
            m_dwgSortEntsOutputSources.size();
        expected.reserve(sourceCount);
        tableIndices.reserve(sourceCount);
        dictionaryIndices.reserve(sourceCount);
        emittedIdentities.reserve(sourceCount * 3u);
        for (const auto& item : m_dwgSortEntsOutputSources) {
            const DwgSortEntsOutputSource& source = item.second;
            ExpectedOutput output;
            output.sourceHandle = source.table.handle;
            if (item.first != source.table.handle
                || !mapHandle(source.table.handle, output.emittedTable)
                || !mapHandle(source.table.parentHandle,
                              output.emittedDictionary)
                || source.ownerBlock.handle
                    != source.table.m_blockOwnerHandle
                || !mapBlockOwner(source.ownerBlock, output.emittedBlock))
                return reject("source handle remapping");
            const bool tableIdentity = dxfW->dxfWriteRecordHasIdentity(
                output.emittedTable, "SORTENTSTABLE", "OBJECTS");
            const bool tableOwner = dxfW->dxfWriteRecordHasOwner(
                output.emittedTable, output.emittedDictionary);
            const bool dictionaryIdentity = dxfW->dxfWriteRecordHasIdentity(
                output.emittedDictionary, "DICTIONARY", "OBJECTS");
            const bool dictionaryOwner = dxfW->dxfWriteRecordHasOwner(
                output.emittedDictionary, output.emittedBlock);
            const bool blockIdentity = dxfW->dxfWriteRecordHasIdentity(
                output.emittedBlock, "BLOCK_RECORD", "TABLES");
            const bool tableUnique = dxfW->dxfWriteRecordHandleCount(
                output.emittedTable) == 1u;
            const bool dictionaryUnique = dxfW->dxfWriteRecordHandleCount(
                output.emittedDictionary) == 1u;
            const bool blockUnique = dxfW->dxfWriteRecordHandleCount(
                output.emittedBlock) == 1u;
            const bool uniqueIdentities =
                output.emittedTable != output.emittedDictionary
                && output.emittedTable != output.emittedBlock
                && output.emittedDictionary != output.emittedBlock
                && emittedIdentities.insert(output.emittedTable).second
                && emittedIdentities.insert(
                    output.emittedDictionary).second
                && emittedIdentities.insert(output.emittedBlock).second;
            if (!uniqueIdentities || !tableIdentity || !tableOwner
                || !dictionaryIdentity || !dictionaryOwner || !blockIdentity
                || !tableUnique || !dictionaryUnique || !blockUnique) {
                if (debug)
                    std::cerr << "SORTENTSTABLE staged roles: source="
                              << output.sourceHandle << " emitted=("
                              << output.emittedTable << ','
                              << output.emittedDictionary << ','
                              << output.emittedBlock << ") identity=("
                              << tableIdentity << ',' << dictionaryIdentity
                              << ',' << blockIdentity << ") owner=("
                              << tableOwner << ',' << dictionaryOwner
                              << ") unique=(" << tableUnique << ','
                              << dictionaryUnique << ',' << blockUnique
                              << ',' << uniqueIdentities << ")\n";
                return reject(
                    "emitted SORTENTSTABLE, DICTIONARY or BLOCK_RECORD identity/owner");
            }

            output.table = source.emission;
            if (!mapHandle(output.table.handle, output.table.handle)
                || !mapHandle(output.table.parentHandle,
                              output.table.parentHandle)
                || !mapBlockOwner(source.ownerBlock,
                                  output.table.m_blockOwnerHandle)
                || output.table.handle != output.emittedTable
                || output.table.parentHandle != output.emittedDictionary
                || output.table.m_blockOwnerHandle != output.emittedBlock)
                return reject("projected SORTENTSTABLE identity mapping");
            for (std::uint32_t& reactor : output.table.reactorHandles)
                if (!mapHandle(reactor, reactor))
                    return reject("SORTENTSTABLE reactor mapping");
            for (std::uint32_t& handle : output.table.m_entityHandles) {
                handle = dxfW->remapEntityHandle(handle);
                if (handle == 0u || handle == DRW::NoHandle
                    || dxfW->dxfWriteRecordHandleCount(handle) != 1u
                    || !dxfW->dxfWriteRecordHasOwner(
                        handle, output.emittedBlock))
                    return reject("SORTENTSTABLE target identity/owner");
            }
            output.table.setDwgCommonObjectState(0, 0u, false);
            output.table.setDwgCommonLinkTailValidated(false);
            if (!output.table.reactorHandles.empty()) {
                std::list<DRW_Variant> reactors;
                reactors.emplace_back(102, UTF8STRING("ACAD_REACTORS"));
                for (const std::uint32_t handle :
                     output.table.reactorHandles)
                    reactors.emplace_back(330,
                        UTF8STRING(proxyHandleString(handle)));
                reactors.emplace_back(102, UTF8STRING("}"));
                output.table.appData.push_front(std::move(reactors));
            }

            output.dictionary = source.ownerDictionary;
            if (m_selectedDwgAssociativeSource == cData) {
                const auto projection =
                    m_selectedDwgAssociativeDictionaryOutputs.find(
                        output.dictionary.handle);
                if (projection
                    != m_selectedDwgAssociativeDictionaryOutputs.end())
                    output.dictionary = projection->second;
            }
            if (!mapHandle(output.dictionary.handle,
                           output.dictionary.handle)
                || output.dictionary.parentHandle
                    != source.ownerBlock.handle)
                return reject(
                    "SORTENTSTABLE owner DICTIONARY identity mapping");
            output.dictionary.parentHandle = output.emittedBlock;
            if (output.dictionary.xDictHandle != 0u
                && !mapHandle(output.dictionary.xDictHandle,
                              output.dictionary.xDictHandle))
                return reject(
                    "SORTENTSTABLE owner DICTIONARY xdictionary mapping");
            for (std::uint32_t& reactor : output.dictionary.reactorHandles)
                if (!mapHandle(reactor, reactor))
                    return reject(
                        "SORTENTSTABLE owner DICTIONARY reactor mapping");
            for (DRW_Dictionary::Entry& entry :
                 output.dictionary.m_entries) {
                if (!mapHandle(entry.m_handle, entry.m_handle))
                    return reject(
                        "SORTENTSTABLE owner DICTIONARY entry mapping");
                if (entry.m_dxfHandleCode
                    == DRW_Dictionary::Entry::DxfHandleCode::Unspecified)
                    entry.m_dxfHandleCode = output.dictionary.hardOwner
                        ? DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                        : DRW_Dictionary::Entry::DxfHandleCode::SoftOwner;
            }
            if (output.dictionary.handle != output.emittedDictionary)
                return reject(
                    "SORTENTSTABLE owner DICTIONARY mapped identity");
            output.dictionary.setDwgCommonObjectState(0, 0u, false);
            output.dictionary.setDwgCommonLinkTailValidated(false);
            if (!output.dictionary.reactorHandles.empty()) {
                std::list<DRW_Variant> reactors;
                reactors.emplace_back(102, UTF8STRING("ACAD_REACTORS"));
                for (const std::uint32_t handle :
                     output.dictionary.reactorHandles)
                    reactors.emplace_back(330,
                        UTF8STRING(proxyHandleString(handle)));
                reactors.emplace_back(102, UTF8STRING("}"));
                output.dictionary.appData.push_front(std::move(reactors));
            }

            const std::size_t index = expected.size();
            if (!tableIndices.emplace(output.emittedTable, index).second
                || !dictionaryIndices.emplace(
                    output.emittedDictionary, index).second)
                return reject(
                    "duplicate emitted SORTENTSTABLE owner identities");
            expected.push_back(std::move(output));
        }

        std::vector<std::size_t> tableSeen(expected.size(), 0u);
        std::vector<std::size_t> dictionarySeen(expected.size(), 0u);
        dx_standard_output::Decoder decoder(view);
        bool namesMatch = true;
        const char* failingStage = "selected output record inventory";
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&](std::string_view name, std::uint32_t handle) {
                const auto table = tableIndices.find(handle);
                const auto dictionary = dictionaryIndices.find(handle);
                if ((table != tableIndices.end()
                        && !asciiIdentifierEquals(name, "SORTENTSTABLE"))
                    || (dictionary != dictionaryIndices.end()
                        && !asciiIdentifierEquals(name, "DICTIONARY")))
                    namesMatch = false;
                return table != tableIndices.end()
                    || dictionary != dictionaryIndices.end();
            },
            [&](const dx_standard_output::Shape& shape,
                std::string_view body) {
                const auto table = tableIndices.find(shape.handle);
                if (table != tableIndices.end()) {
                    failingStage = "SORTENTSTABLE output body";
                    const std::size_t index = table->second;
                    if (++tableSeen[index] != 1u
                        || shape.kind != dx_standard_output::Family::Other)
                        return false;
                    return decoder.decodeRecord<DRW_SortEntsTable>(
                        body, [&](const DRW_SortEntsTable& actual) {
                            const DRW_SortEntsTable& expectedTable =
                                expected[index].table;
                            const bool commonEqual =
                                standardDwgCommonEqual(
                                    expectedTable, actual,
                                    cData->sourceVersion);
                            const bool ownerEqual = commonEqual
                                && actual.m_blockOwnerHandle
                                    == expectedTable.m_blockOwnerHandle;
                            const bool entitiesEqual = ownerEqual
                                && actual.m_entityHandles
                                    == expectedTable.m_entityHandles;
                            const bool sortsEqual = entitiesEqual
                                && actual.m_sortHandles
                                    == expectedTable.m_sortHandles;
                            if (debug && !sortsEqual)
                                std::cerr
                                    << "SORTENTSTABLE body comparison: common="
                                    << commonEqual
                                    << " owner=" << ownerEqual
                                    << " entities=" << entitiesEqual
                                    << " sorts=" << sortsEqual
                                    << " source="
                                    << expected[index].sourceHandle
                                    << " expected=(" << expectedTable.handle
                                    << ',' << expectedTable.parentHandle << ','
                                    << expectedTable.m_blockOwnerHandle << ','
                                    << expectedTable.m_entityHandles.size()
                                    << ',' << expectedTable.m_sortHandles.size()
                                    << ") actual=(" << actual.handle << ','
                                    << actual.parentHandle << ','
                                    << actual.m_blockOwnerHandle << ','
                                    << actual.m_entityHandles.size() << ','
                                    << actual.m_sortHandles.size() << ")\n";
                            return sortsEqual;
                        });
                }

                const auto dictionary =
                    dictionaryIndices.find(shape.handle);
                if (dictionary == dictionaryIndices.end())
                    return false;
                failingStage = "SORTENTSTABLE owner DICTIONARY output body";
                const std::size_t index = dictionary->second;
                if (++dictionarySeen[index] != 1u
                    || shape.kind
                        != dx_standard_output::Family::Dictionary)
                    return false;
                return decoder.decodeRecord<DRW_Dictionary>(body,
                    [&](const DRW_Dictionary& actual) {
                        if (!standardDwgModelsEqual(
                                expected[index].dictionary, actual,
                                cData->sourceVersion,
                                dwgObjType::DICTIONARY))
                            return false;
                        std::size_t sortEntries = 0u;
                        for (const DRW_Dictionary::Entry& entry :
                             actual.m_entries) {
                            if (layoutSymbolKey(entry.m_name)
                                != "ACAD_SORTENTS")
                                continue;
                            if (entry.m_handle
                                != expected[index].emittedTable)
                                return false;
                            ++sortEntries;
                        }
                        return sortEntries == 1u;
                    });
            });
        if (!inspected || !namesMatch)
            return reject(failingStage);
        for (std::size_t index = 0u; index < expected.size(); ++index)
            if (tableSeen[index] != 1u || dictionarySeen[index] != 1u)
                return reject(
                    "selected SORTENTSTABLE/DICTIONARY output count");
        const DRW_WritingContext* context = dxfW->getWritingContext();
        if (context == nullptr)
            return reject("omitted SORTENTSTABLE output context");
        std::unordered_set<std::uint32_t> omittedTables;
        std::unordered_set<std::uint32_t> omittedDictionaries;
        omittedTables.reserve(m_dwgOmittedSortEntsOutputSources.size());
        omittedDictionaries.reserve(
            m_dwgOmittedSortEntsOutputSources.size());
        for (auto& item : m_dwgOmittedSortEntsOutputSources) {
            DwgOmittedSortEntsOutputSource& source = item.second;
            source.emittedTable = 0u;
            source.emittedDictionary = 0u;
            source.emittedBlock = 0u;
            std::uint32_t omittedTable = 0u;
            std::uint32_t emittedDictionary = 0u;
            std::uint32_t emittedBlock = 0u;
            if (item.first != source.table.handle
                || context->ambiguousSourceHandles.count(
                    source.table.handle) != 0u
                || !mapHandle(source.table.handle, omittedTable)
                || !mapHandle(source.ownerDictionary.handle,
                              emittedDictionary)
                || !mapBlockOwner(source.ownerBlock, emittedBlock)
                || !omittedTables.insert(omittedTable).second
                || !omittedDictionaries.insert(
                    emittedDictionary).second)
                return reject("omitted SORTENTSTABLE source/output mapping");
            const bool tableAbsent =
                dxfW->dxfWriteRecordHandleCount(omittedTable) == 0u;
            const bool dictionaryPresent =
                dxfW->dxfWriteRecordHandleCount(emittedDictionary) == 1u
                && dxfW->dxfWriteRecordHasIdentity(
                    emittedDictionary, "DICTIONARY", "OBJECTS")
                && dxfW->dxfWriteRecordHasOwner(
                    emittedDictionary, emittedBlock);
            const bool blockPresent =
                dxfW->dxfWriteRecordHandleCount(emittedBlock) == 1u
                && dxfW->dxfWriteRecordHasIdentity(
                    emittedBlock, "BLOCK_RECORD", "TABLES");
            if (!tableAbsent || !dictionaryPresent || !blockPresent) {
                if (debug)
                    std::cerr
                        << "SORTENTSTABLE no-op output roles: source="
                        << source.table.handle << " omitted=" << omittedTable
                        << " dictionary=" << emittedDictionary
                        << " block=" << emittedBlock << " absent="
                        << tableAbsent << " dictionary-role="
                        << dictionaryPresent << " block-role=" << blockPresent
                        << '\n';
                return reject("empty named-block table omission/owner output roles");
            }
            source.emittedTable = omittedTable;
            source.emittedDictionary = emittedDictionary;
            source.emittedBlock = emittedBlock;
        }
        m_dwgSortEntsOutputInspected = true;
        return true;
    } catch (...) {
        m_dwgSortEntsOutputInspected = false;
        if (debug)
            std::cerr << "SORTENTSTABLE output binding rejected: exception"
                      << '\n';
        return false;
    }
}

bool dx_iface::hasAc1024ReactorPlotStyleSource(const dx_data& data,
        const DRW_DictionaryWithDefault& dictionary,
        const DRW_AcDbPlaceholder& placeholder) noexcept {
    const dx_data::StandardDwgFrameKey dictionaryKey{data.importGeneration, dictionary.handle};
    const dx_data::StandardDwgFrameKey placeholderKey{data.importGeneration, placeholder.handle};
    const auto dictFrame = data.m_opaqueDwgSourceFrames.find(dictionaryKey);
    const auto placeFrame = data.m_opaqueDwgSourceFrames.find(placeholderKey);
    return data.importGeneration != 0u
        && dictionary.reactorCount() == 1 && placeholder.reactorCount() == 1
        && dictionary.extensionDictionaryFlag() == 1u
        && placeholder.extensionDictionaryFlag() == 1u
        && !dictionary.hasDataStorageBinaryData()
        && !placeholder.hasDataStorageBinaryData()
        && dictionary.pendingAppIdResolutions.empty()
        && dictionary.pendingLayerRefResolutions.empty()
        && placeholder.pendingAppIdResolutions.empty()
        && placeholder.pendingLayerRefResolutions.empty()
        && dictionary.cloning == 1 && dictionary.hardOwner == 0
        && dictFrame != data.m_opaqueDwgSourceFrames.end()
        && placeFrame != data.m_opaqueDwgSourceFrames.end()
        && data.m_opaqueDwgSourceFrameIdentities.count(dictionaryKey) == 1u
        && data.m_opaqueDwgSourceFrameIdentities.count(placeholderKey) == 1u
        && dictFrame->second.m_handle == dictionary.handle
        && placeFrame->second.m_handle == placeholder.handle
        && dictFrame->second.m_objectOffset != placeFrame->second.m_objectOffset
        && exactModernClassSourceMatches(data, dictFrame->second,
            "ACDBDICTIONARYWDFLT", "AcDbDictionaryWithDefault", 1, DRW::AC1024)
        && exactAc1027ClassFrameCensus(data.m_opaqueDwgSourceFrames,
            data.importGeneration, dictFrame->second, 1u)
        && ((dx_ac1024_plotstyle_wire::matchesOneReactor(dictFrame->second, true,
                data.namedObjectDictionary.handle, placeholder.handle)
             && dx_ac1024_plotstyle_wire::matchesOneReactor(placeFrame->second, false,
                dictionary.handle, placeholder.handle))
            || (dx_ac1024_plotstyle_wire::matchesAbsoluteOneReactor(dictFrame->second, true,
                data.namedObjectDictionary.handle, placeholder.handle)
             && dx_ac1024_plotstyle_wire::matchesAbsoluteOneReactor(placeFrame->second, false,
                dictionary.handle, placeholder.handle)));
}

bool dx_iface::hasUnchangedDwgDictionaryDefaultOutputSources() const noexcept {
    if (m_dwgDictionaryDefaultOutputSources.empty())
        return m_dwgDictionaryDefaultOutputSourceOwner == nullptr
            && m_dwgDictionaryDefaultOutputSourceVersion == DRW::UNKNOWNV
            && m_dwgDictionaryDefaultOutputGeneration == 0u;
    if (cData == nullptr
        || cData != m_dwgDictionaryDefaultOutputSourceOwner
        || cData->importGeneration
            != m_dwgDictionaryDefaultOutputGeneration
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion
            != m_dwgDictionaryDefaultOutputSourceVersion
        || (m_dwgDictionaryDefaultOutputSourceVersion != DRW::AC1015
            && m_dwgDictionaryDefaultOutputSourceVersion != DRW::AC1018
            && m_dwgDictionaryDefaultOutputSourceVersion != DRW::AC1021
            && m_dwgDictionaryDefaultOutputSourceVersion != DRW::AC1024
            && m_dwgDictionaryDefaultOutputSourceVersion != DRW::AC1027)
        || !cData->hasSingleSuccessfulDictionaryDefaultImport()
        || !cData->hasNamedObjectDictionary
        || m_dwgDictionaryDefaultOutputSources.size() != 1u
        || cData->dictionaryWithDefaults.size() != 1u
        || cData->placeholders.size() != 1u
        || m_extensionDictionaryWithDefaultHandles.size() != 1u
        || m_extensionPlaceholderHandles.size() != 1u)
        return false;
    try {
        const auto& source =
            *m_dwgDictionaryDefaultOutputSources.begin();
        const DwgDictionaryDefaultOutputSource& proof = source.second;
        const bool ac1024NoReactors =
            m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1024
            && proof.dictionary.reactorHandles.empty()
            && proof.placeholder.reactorHandles.empty();
        if (source.first != proof.dictionary.handle
            || m_extensionDictionaryWithDefaultHandles.front()
                != proof.dictionary.handle
            || m_extensionPlaceholderHandles.front()
                != proof.placeholder.handle
            || proof.dictionary.m_defaultEntryHandle
                != proof.placeholder.handle
            || !standardDwgModelsEqual(
                proof.dictionary, cData->dictionaryWithDefaults.front(),
                m_dwgDictionaryDefaultOutputSourceVersion,
                dwgObjType::DICTIONARY)
            || proof.dictionary.m_defaultEntryHandle
                != cData->dictionaryWithDefaults.front()
                    .m_defaultEntryHandle
            || !standardDwgCommonEqual(
                proof.placeholder, cData->placeholders.front(),
                m_dwgDictionaryDefaultOutputSourceVersion)
            || !standardDwgModelsEqual(
                proof.namedObjectDictionary,
                cData->namedObjectDictionary,
                m_dwgDictionaryDefaultOutputSourceVersion,
                dwgObjType::DICTIONARY))
            return false;

        const auto rootMatches = static_cast<std::size_t>(std::count_if(
            cData->namedObjectDictionary.m_entries.begin(),
            cData->namedObjectDictionary.m_entries.end(),
            [&proof](const DRW_Dictionary::Entry& entry) {
                return layoutSymbolKey(entry.m_name)
                        == "ACAD_PLOTSTYLENAME"
                    && entry.m_handle == proof.dictionary.handle;
            }));
        if (rootMatches != 1u
            || proof.dictionary.parentHandle
                != proof.namedObjectDictionary.handle
            || proof.dictionary.m_entries.size() != 1u
            || proof.dictionary.m_entries.front().m_name != "Normal"
            || proof.dictionary.m_entries.front().m_handle
                != proof.placeholder.handle
            || proof.placeholder.parentHandle != proof.dictionary.handle
            || ((m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1027 || ac1024NoReactors)
                ? !proof.dictionary.reactorHandles.empty()
                : proof.dictionary.reactorHandles != std::vector<std::uint32_t>{proof.namedObjectDictionary.handle})
            || ((m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1027 || ac1024NoReactors)
                ? !proof.placeholder.reactorHandles.empty()
                : proof.placeholder.reactorHandles != std::vector<std::uint32_t>{proof.dictionary.handle}))
            return false;

        const auto frameMatches = [this](
                std::uint32_t handle, int objectType,
                const std::string& recordName,
                const std::string& className, bool customClass) {
            const auto found = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, handle});
            return found != cData->m_opaqueDwgSourceFrames.end()
                && found->second.m_handle == handle
                && found->second.m_objectType == objectType
                && found->second.m_version
                    == m_dwgDictionaryDefaultOutputSourceVersion
                && found->second.m_isCustomClass == customClass
                && !found->second.m_isEntity
                && found->second.m_recordName == recordName
                && found->second.m_className == className;
        };
        if (m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1027) {
            const auto dictFrame = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, proof.dictionary.handle});
            const auto placeFrame = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, proof.placeholder.handle});
            if (dictFrame == cData->m_opaqueDwgSourceFrames.end()
                || placeFrame == cData->m_opaqueDwgSourceFrames.end()
                || proof.dictionary.cloning != 1 || proof.dictionary.hardOwner != 0
                || !exactAc1027ClassSourceMatches(*cData, dictFrame->second,
                    "ACDBDICTIONARYWDFLT", "AcDbDictionaryWithDefault", 1)
                || !exactAc1027ClassFrameCensus(cData->m_opaqueDwgSourceFrames,
                    cData->importGeneration, dictFrame->second, 1u)
                || !dx_ac1027_plotstyle_wire::matches(dictFrame->second, true,
                    proof.namedObjectDictionary.handle, proof.placeholder.handle)
                || !dx_ac1027_plotstyle_wire::matches(placeFrame->second, false,
                    proof.dictionary.handle, proof.placeholder.handle))
                return false;
        }
        if (ac1024NoReactors) {
            const auto dictFrame = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, proof.dictionary.handle});
            const auto placeFrame = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, proof.placeholder.handle});
            if (dictFrame == cData->m_opaqueDwgSourceFrames.end()
                || placeFrame == cData->m_opaqueDwgSourceFrames.end()
                || proof.dictionary.reactorCount() != 0 || proof.placeholder.reactorCount() != 0
                || proof.dictionary.extensionDictionaryFlag() != 1u
                || proof.placeholder.extensionDictionaryFlag() != 1u
                || proof.dictionary.hasDataStorageBinaryData()
                || proof.placeholder.hasDataStorageBinaryData()
                || proof.dictionary.cloning != 1 || proof.dictionary.hardOwner != 0
                || !exactModernClassSourceMatches(*cData, dictFrame->second,
                    "ACDBDICTIONARYWDFLT", "AcDbDictionaryWithDefault", 1, DRW::AC1024)
                || !exactAc1027ClassFrameCensus(cData->m_opaqueDwgSourceFrames,
                    cData->importGeneration, dictFrame->second, 1u)
                || !dx_ac1024_plotstyle_wire::matches(dictFrame->second, true,
                    proof.namedObjectDictionary.handle, proof.placeholder.handle)
                || !dx_ac1024_plotstyle_wire::matches(placeFrame->second, false,
                    proof.dictionary.handle, proof.placeholder.handle))
                return false;
        }
        if (proof.ac1024OneReactorWireProof
            && !hasAc1024ReactorPlotStyleSource(*cData, proof.dictionary, proof.placeholder))
            return false;
        return (proof.objectType == 500
                || (m_dwgDictionaryDefaultOutputSourceVersion == DRW::AC1027
                    && proof.objectType >= 500)
                || (ac1024NoReactors && proof.objectType >= 500)
                || (proof.ac1024OneReactorWireProof && proof.objectType >= 500)
                || exactAc1021GeneratedDictionaryDefaultClass(
                    *cData, proof.objectType, "ACDBDICTIONARYWDFLT",
                    "AcDbDictionaryWithDefault"))
            && asciiIdentifierEquals(proof.recordName,
                                     "ACDBDICTIONARYWDFLT")
            && proof.className == "AcDbDictionaryWithDefault"
            && frameMatches(proof.dictionary.handle, proof.objectType,
                            proof.recordName, proof.className, true)
            && proof.placeholderObjectType == 80
            && proof.placeholderRecordName.empty()
            && proof.placeholderClassName.empty()
            && frameMatches(proof.placeholder.handle,
                            proof.placeholderObjectType,
                            proof.placeholderRecordName,
                            proof.placeholderClassName, false);
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectDwgBlockRepresentationDataOutput(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    m_extensionBlockRepresentationDataOutputInspected = false;
    m_extensionBlockRepresentationDataOutputDebug = debug;
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "BLOCKREPRESENTATIONDATA output proof rejected: "
                      << reason << '\n';
        return false;
    };
    if (m_extensionBlockRepresentationDataHandles.empty())
        return m_extensionBlockRepresentationDataSources.empty()
            || reject("empty selected handles with nonempty snapshots");
    const bool dwgSource = cData != nullptr
        && cData->sourceFormat == dx_source_format::DWG;
    const bool dxfSource = cData != nullptr
        && cData->sourceFormat == dx_source_format::DXF;
    if (dxfW == nullptr || cData == nullptr
        || (!dwgSource && !dxfSource)
        || cData->sourceVersion != DRW::AC1024
        || view.version != DRW::AC1024
        || m_extensionBlockRepresentationDataHandles.size()
            != m_extensionBlockRepresentationDataSources.size())
        return reject("invalid source, target version or selected-source cardinality");
    try {
        const DRW_WritingContext* context = dxfW->getWritingContext();
        if (context == nullptr)
            return reject("source-object output registry is unavailable");
        const auto matchesSourceClassTable = [this](
                const DRW_UnsupportedObject& raw) {
            if (cData->dwgClassCoverage.m_status
                    != DRW_DwgClassCoverageStatus::FinalizedComplete
                || !cData->dwgClassCoverage.m_complete)
                return false;
            std::size_t matches = 0u;
            for (const DRW_DwgClassCoverageEntry& entry :
                 cData->dwgClassCoverage.m_entries) {
                if (entry.m_classNumber
                        != static_cast<std::uint16_t>(raw.m_objectType)
                    || entry.m_recordName != raw.m_recordName
                    || entry.m_className != raw.m_className)
                    continue;
                if (entry.m_state
                    != DRW_DwgClassCoverageState::Published)
                    return false;
                ++matches;
            }
            return matches == 1u;
        };
        const auto stagedObjectHandle = [context](std::uint32_t source,
                                                   std::uint32_t& emitted) {
            emitted = 0u;
            if (source == 0u || source == DRW::NoHandle
                || context->ambiguousSourceHandles.count(source) != 0u
                || context->writtenSourceEntityHandles.count(source) != 0u
                || context->sourceHandleToWrittenTableMap.count(source) != 0u
                || context->sourceHandleToMintedMap.count(source) != 0u)
                return false;
            const auto found = context->sourceHandleToWrittenObjectMap.find(
                source);
            if (found == context->sourceHandleToWrittenObjectMap.end()
                || found->second == 0u || found->second == DRW::NoHandle)
                return false;
            emitted = found->second;
            return true;
        };
        std::unordered_set<std::uint32_t> observedSources;
        observedSources.reserve(
            m_extensionBlockRepresentationDataSources.size());
        dx_standard_output::Decoder decoder(view);
        if (!decoder.good())
            return reject("could not initialize the staged OBJECTS decoder");

        for (std::size_t index = 0u;
             index < m_extensionBlockRepresentationDataSources.size();
             ++index) {
            const DRW_BlockRepresentationData& source =
                m_extensionBlockRepresentationDataSources[index];
            if (source.handle
                    != m_extensionBlockRepresentationDataHandles[index])
                return reject("selected source handle changed");
            const DRW_BlockRepresentationData* current = nullptr;
            std::size_t currentMatches = 0u;
            for (const DRW_BlockRepresentationData& candidate :
                 cData->blockRepresentationData) {
                if (candidate.handle != source.handle)
                    continue;
                current = &candidate;
                ++currentMatches;
            }
            if (currentMatches != 1u || current == nullptr
                || !standardDwgCommonEqual(source, *current,
                                           DRW::AC1024)
                || source.m_flag != current->m_flag
                || source.m_blockHandle != current->m_blockHandle
                || source.bodyFullyDecoded()
                    != current->bodyFullyDecoded()
                || !current->bodyFullyDecoded()
                || current->parentHandle == 0u
                || current->parentHandle == DRW::NoHandle
                || current->xDictHandle != 0u
                || (dwgSource && !current->appData.empty())
                || (dxfSource
                    && !hasConsistentDxfCommonAppData(*current))
                || !current->extData.empty()
                || current->hasDataStorageBinaryData()
                || current->reactorHandles
                    != std::vector<std::uint32_t>{
                        static_cast<std::uint32_t>(current->parentHandle)})
                return reject("typed callback changed or has invalid common/body fields");

            if (dwgSource) {
                const dx_data::StandardDwgFrameKey sourceKey{
                    cData->importGeneration, source.handle};
                const auto raw = cData->m_opaqueDwgSourceFrames.find(
                    sourceKey);
                if (raw == cData->m_opaqueDwgSourceFrames.end()
                    || raw->second.m_handle != source.handle
                    || raw->second.m_version != DRW::AC1024
                    || !raw->second.m_isCustomClass
                    || raw->second.m_recordName
                        != "ACDB_BLOCKREPRESENTATION_DATA"
                    || raw->second.m_className
                        != "AcDbBlockRepresentationData"
                    || raw->second.m_objectType < 500
                    || raw->second.m_objectType
                        > std::numeric_limits<std::uint16_t>::max()
                    || !matchesSourceClassTable(raw->second)
                    || raw->second.m_parentHandle
                        != current->parentHandle)
                    return reject(
                        "captured source class/frame identity changed");
            } else if (!hasCompleteDxfDynamicBlockCarrierPairs(*cData)) {
                return reject("captured DXF source carrier identity changed");
            }
        }

        std::size_t outputRecords = 0u;
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [](std::string_view name, std::uint32_t) {
                return name == "ACDB_BLOCKREPRESENTATION_DATA";
            },
            [&](const auto& shape, std::string_view body) {
                bool decoded = false;
                const auto failBody = [debug, &shape](const char* reason) {
                    if (debug)
                        std::cerr << "BLOCKREPRESENTATIONDATA body mismatch: handle="
                                  << shape.handle << " reason=" << reason
                                  << '\n';
                    return false;
                };
                const bool valid = decoder.decodeRecord<
                    DRW_BlockRepresentationData>(body,
                    [&](const DRW_BlockRepresentationData& actual) {
                        decoded = true;
                        if (shape.handle != actual.handle)
                            return failBody("record framing handle differs from typed handle");

                        const DRW_BlockRepresentationData* source = nullptr;
                        const DRW_BlockRepresentationData* current = nullptr;
                        std::uint32_t expectedHandle = 0u;
                        for (std::size_t index = 0u;
                             index < m_extensionBlockRepresentationDataSources.size();
                             ++index) {
                            const DRW_BlockRepresentationData& candidate =
                                m_extensionBlockRepresentationDataSources[index];
                            std::uint32_t mapped = 0u;
                            if (!stagedObjectHandle(candidate.handle, mapped)
                                || mapped != actual.handle)
                                continue;
                            if (source != nullptr)
                                return failBody("multiple source identities bind to staged record");
                            source = &candidate;
                            expectedHandle = mapped;
                            for (const DRW_BlockRepresentationData& live :
                                 cData->blockRepresentationData) {
                                if (live.handle == candidate.handle) {
                                    if (current != nullptr)
                                        return failBody("duplicate live typed source identity");
                                    current = &live;
                                }
                            }
                        }
                        if (source == nullptr || current == nullptr)
                            return failBody("staged identity has no unique source-object binding");
                        if (!observedSources.insert(source->handle).second)
                            return failBody("source identity emitted more than once");
                        if (actual.m_flag != source->m_flag
                            || actual.m_flag != current->m_flag
                            || !actual.bodyFullyDecoded())
                            return failBody("flag or typed body differs from source snapshot");
                        const bool commonFieldsValid =
                            actual.parentHandle != 0u
                            && actual.parentHandle != DRW::NoHandle
                            && static_cast<std::uint64_t>(actual.parentHandle)
                                <= std::numeric_limits<std::uint32_t>::max()
                            && actual.xDictHandle == 0u
                            && actual.appData.size() == 1u
                            && actual.extData.empty()
                            && !actual.hasDataStorageBinaryData()
                            && actual.reactorHandles
                                == std::vector<std::uint32_t>{
                                    static_cast<std::uint32_t>(
                                        actual.parentHandle)};
                        bool canonicalReactorGroup = false;
                        if (commonFieldsValid) {
                            const auto& group = actual.appData.front();
                            if (group.size() == 3u) {
                                auto item = group.cbegin();
                                const DRW_Variant& opener = *item++;
                                const DRW_Variant& reactor = *item++;
                                const DRW_Variant& closer = *item;
                                canonicalReactorGroup =
                                    opener.code() == 102
                                    && opener.type() == DRW_Variant::STRING
                                    && opener.content.s != nullptr
                                    && *opener.content.s == "ACAD_REACTORS"
                                    && reactor.code() == 330
                                    && reactor.type() == DRW_Variant::STRING
                                    && reactor.content.s != nullptr
                                    && closer.code() == 102
                                    && closer.type() == DRW_Variant::STRING
                                    && closer.content.s != nullptr
                                    && *closer.content.s == "}";
                            }
                        }
                        if (!commonFieldsValid || !canonicalReactorGroup) {
                            if (debug)
                                std::cerr << "BLOCKREPRESENTATIONDATA common fields: source-owner="
                                          << current->parentHandle << " output-owner="
                                          << actual.parentHandle << " reactors="
                                          << actual.reactorHandles.size() << " xdict="
                                          << actual.xDictHandle << " appdata-groups="
                                          << actual.appData.size() << " xdata="
                                          << actual.extData.size() << " storage="
                                          << actual.hasDataStorageBinaryData()
                                          << " canonical-reactors="
                                          << canonicalReactorGroup << '\n';
                            return failBody("common owner/reactor or excluded payload fields differ");
                        }
                        std::uint32_t expectedOwner = 0u;
                        if (!stagedObjectHandle(
                                static_cast<std::uint32_t>(
                                    current->parentHandle),
                                expectedOwner)
                            || actual.parentHandle != expectedOwner
                            || dxfW->dxfWriteRecordHandleCount(expectedHandle)
                                != 1u
                            || !dxfW->dxfWriteRecordHasIdentity(
                                expectedHandle,
                                "ACDB_BLOCKREPRESENTATION_DATA", "OBJECTS")
                            || !dxfW->dxfWriteRecordHasOwner(
                                expectedHandle, expectedOwner)
                            || dxfW->dxfWriteRecordHandleCount(expectedOwner)
                                != 1u
                            || !dxfW->dxfWriteRecordHasIdentity(
                                expectedOwner, "DICTIONARY", "OBJECTS"))
                            return failBody("source object or owner DICTIONARY output identity/edge is absent");

                        const DRW_Block_Record* blockSource = nullptr;
                        for (const DRW_Block_Record& candidate :
                             cData->blockRecords) {
                            if (candidate.handle != current->m_blockHandle)
                                continue;
                            if (blockSource != nullptr)
                                return failBody("source block target is ambiguous");
                            blockSource = &candidate;
                        }
                        if (blockSource == nullptr || blockSource->name.empty())
                            return failBody("source block target record is missing");
                        const std::uint32_t emittedBlock =
                            dxfW->getBlockRecordHandleToWrite(
                                blockSource->name);
                        if (emittedBlock == 0u
                            || emittedBlock == DRW::NoHandle
                            || actual.m_blockHandle != emittedBlock
                            || dxfW->dxfWriteRecordHandleCount(emittedBlock)
                                != 1u
                            || !dxfW->dxfWriteRecordHasIdentity(
                                emittedBlock, "BLOCK_RECORD", "TABLES")
                            || !dxfW->dxfWriteRecordHasOwner(
                                emittedBlock, 1u))
                        {
                            if (debug)
                                std::cerr << "BLOCKREPRESENTATIONDATA block target mismatch: source="
                                          << current->m_blockHandle << " name="
                                          << blockSource->name << " emitted="
                                          << emittedBlock << " actual="
                                          << actual.m_blockHandle << " count="
                                          << dxfW->dxfWriteRecordHandleCount(
                                                 emittedBlock)
                                          << " identity="
                                          << dxfW->dxfWriteRecordHasIdentity(
                                                 emittedBlock,
                                                 "BLOCK_RECORD", "TABLES")
                                          << " owner="
                                          << dxfW->dxfWriteRecordHasOwner(
                                                 emittedBlock, 1u) << '\n';
                            return false;
                        }
                        ++outputRecords;
                        return true;
                    });
                if (!valid && debug)
                    std::cerr << "BLOCKREPRESENTATIONDATA staged body failed: handle="
                              << shape.handle << " decoded=" << decoded << '\n';
                return valid;
            });
        if (!inspected
            || outputRecords
                != m_extensionBlockRepresentationDataSources.size()
            || observedSources.size()
                != m_extensionBlockRepresentationDataSources.size())
            return reject("staged record fields, source identity, owner, or BLOCK_RECORD target did not match");

        if (dwgSource) {
            for (const DRW_BlockRepresentationData& source :
                 m_extensionBlockRepresentationDataSources) {
                if (!recordOpaqueDwgOutputQualification(source.handle))
                    return reject("opaque source-frame output qualification could not be recorded");
            }
        }
        m_extensionBlockRepresentationDataOutputInspected = true;
        return true;
    } catch (...) {
        return reject("unexpected exception while checking staged records");
    }
}
