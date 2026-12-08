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
