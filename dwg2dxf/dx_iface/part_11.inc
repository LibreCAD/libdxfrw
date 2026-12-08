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
namespace {
template<class Frame>
bool completeAc1015DictionaryPayload(const Frame& frame) noexcept {
    return frame.raw.m_version == DRW::AC1015
        && frame.raw.m_objectType == dwgObjType::DICTIONARY
        && frame.payloadMatched && frame.membershipSeen
        && frame.dictionaryMembership.m_complete
        && frame.dictionaryMembership.m_version == frame.raw.m_version
        && frame.dictionaryMembership.m_dictionaryHandle == frame.raw.m_handle;
}
} // namespace

bool dx_iface::inspectStandardDwgTablesOutput(const dxfRW::DxfTablesWriteView& view) noexcept {
    if (!cData || !dxfW || m_standardDwgOutputNamesInspected) return false;
    m_standardDwgOutputNamesInspected = true;
    const auto fail = [this]() {
        m_standardDwgOutputNameProofs.clear(); m_standardDwgOutputNameBytes = 0u;
        return false;
    };
    try {
        using Proof = StandardDwgOutputNameProof;
        using NameKey = std::pair<bool, std::string>;
        auto& layerControl = m_standardDwgLayerControlOutputProof;
        layerControl = {};
        if (cData->sourceFormat == dx_source_format::DWG) {
            std::uint32_t sourceControl = 0u;
            std::uint32_t sourceDictionary = 0u;
            if (!cData->getLayerTableControlExtensionDictionary(
                    sourceControl, sourceDictionary))
                return fail();
            if (sourceDictionary != 0u) {
                const auto* context = dxfW->getWritingContext();
                if (sourceControl == 0u || sourceControl == DRW::NoHandle
                    || sourceDictionary == 0u
                    || sourceDictionary == DRW::NoHandle
                    || sourceControl == sourceDictionary
                    || cData->m_dwgLayerControlGeneration
                        != cData->importGeneration
                    || context == nullptr
                    || context->ambiguousSourceHandles.count(sourceControl) != 0u
                    || context->ambiguousSourceHandles.count(sourceDictionary) != 0u)
                    return fail();
                for (const auto* aliases : {
                        &context->sourceHandleToWrittenObjectMap,
                        &context->sourceHandleToWrittenTableMap,
                        &context->sourceHandleToMintedMap}) {
                    const auto alias = aliases->find(sourceControl);
                    if (alias != aliases->end() && alias->second != 2u)
                        return fail();
                }
                const std::uint32_t emittedDictionary =
                    dxfW->remapHandle(sourceDictionary);
                if (emittedDictionary == 0u
                    || emittedDictionary == DRW::NoHandle)
                    return fail();
                layerControl.generation = cData->importGeneration;
                layerControl.sourceControl = sourceControl;
                layerControl.sourceDictionary = sourceDictionary;
                layerControl.emittedDictionary = emittedDictionary;
                layerControl.inspected = true;
            }
        }
        std::map<std::uint32_t, Proof*> handles;
        std::map<NameKey, Proof*> names;
        const auto add = [&](const auto& frame, std::uint32_t handle, bool layer, const auto& sources) {
            const StandardDwgOutputNameKey key{frame.generation, handle};
            const auto source = sources.find(key);
            const char* page = frame.raw.m_version > DRW::AC1018 ? "UTF-16"
                : frame.sourceCodePageFieldPresent && frame.sourceCodePageRecognized
                    ? dwgCodePageName(frame.sourceCodePageId) : nullptr;
            if (source == sources.end() || !source->second || !source->second->hasUnchangedDwgSourceName()
                || source->second->dwgNameDecodeIssues() != 0u || source->second->name.empty()
                || !page || !source->second->hasBoundDwgNameProfile(frame.raw.m_version, page)) return true;
            const auto existing = m_standardDwgOutputNameProofs.find(key);
            if (existing != m_standardDwgOutputNameProofs.end()) return existing->second.layer == layer;
            const auto emitted = dxfW->dxfWriteEmittedSourceTableHandle(handle);
            if (emitted == 0u) return true;
            std::string nameKey;
            if (!dx_symbol_output::nameKey(source->second->name, nameKey)) return false;
            // Charge the persistent candidate AND both temporary ambiguity
            // indexes, including their one owned normalized name. No table-
            // sized inventory of unrelated rows or decoded models is retained.
            const auto cost = sizeof(std::pair<const StandardDwgOutputNameKey, Proof>)
                + sizeof(std::pair<const std::uint32_t, Proof*>)
                + sizeof(std::pair<const NameKey, Proof*>) + 12u * sizeof(void*);
            const auto keyBytes = nameKey.size() + 1u; // same terminator charge as other string owners
            if (m_standardDwgOutputNameProofs.size() >= StandardDwgObjectCaptureMaxRecords
                || !standardDwgCaptureFits(m_standardDwgOutputNameBytes, cost)
                || !standardDwgCaptureFits(m_standardDwgOutputNameBytes + cost, keyBytes)) return false;
            m_standardDwgOutputNameBytes += cost + keyBytes;
            auto inserted = m_standardDwgOutputNameProofs.emplace(key, Proof{});
            auto& proof = inserted.first->second;
            proof.generation = frame.generation; proof.source = handle;
            proof.emitted = emitted; proof.layer = layer;
            const auto byHandle = handles.emplace(emitted, &proof);
            if (!byHandle.second) {
                proof.eligible = false;
                if (byHandle.first->second) byHandle.first->second->eligible = false;
                byHandle.first->second = nullptr;
            }
            const auto byName = names.emplace(NameKey{layer, std::move(nameKey)}, &proof);
            if (!byName.second) {
                proof.eligible = false;
                if (byName.first->second) byName.first->second->eligible = false;
                byName.first->second = nullptr;
            }
            return true;
        };
        for (const auto& source : cData->m_standardDwgObjectFrames) {
            const auto& frame = source.second;
            if (!frame.payloadMatched || !frame.typedBaseline || frame.opaquePayload
                || !frame.hasNoObservedTextDecodeIssues()
                || !(drwDwgCommonLinkEvidenceValidated(frame.raw.m_commonLinkEvidence)
                     || completeAc1015DictionaryPayload(frame))
                || (frame.sourceCodePageFieldPresent && !frame.sourceCodePageRecognized)) continue;
            for (const auto handle : frame.appIdDependencies)
                if (!add(frame, handle, false, cData->m_standardDwgAppIdSources)) return fail();
            for (const auto handle : frame.layerDependencies) {
                if (handle == 0u || handle > (std::numeric_limits<std::uint32_t>::max)()) continue;
                if (!add(frame, static_cast<std::uint32_t>(handle), true, cData->m_standardDwgLayerSources)) return fail();
            }
        }
        for (const auto& source : cData->m_dwgPlotSettingsSources) {
            if (source.first.first != cData->importGeneration)
                continue;
            const auto addPlotName = [this, &handles, &names](
                    std::uint32_t handle, bool layer) {
                const StandardDwgOutputNameKey key{
                    cData->importGeneration, handle};
                const auto addFailure = [this]() {
                    m_standardDwgOutputNameProofs.clear();
                    m_standardDwgOutputNameBytes = 0u;
                    return false;
                };
                if (handle == 0u || handle == DRW::NoHandle)
                    return addFailure();
                const DRW_TableEntry* sourceName = nullptr;
                bool sourceNameUnchanged = false;
                std::uint32_t sourceNameIssues = 0u;
                if (layer) {
                    const auto found = cData->m_standardDwgLayerSources.find(key);
                    if (found != cData->m_standardDwgLayerSources.end()) {
                        sourceName = found->second.get();
                        sourceNameUnchanged = found->second
                            && found->second->hasUnchangedDwgSourceName();
                        sourceNameIssues = found->second
                            ? found->second->dwgNameDecodeIssues() : 0u;
                    }
                } else {
                    const auto found = cData->m_standardDwgAppIdSources.find(key);
                    if (found != cData->m_standardDwgAppIdSources.end()) {
                        sourceName = found->second.get();
                        sourceNameUnchanged = found->second
                            && found->second->hasUnchangedDwgSourceName();
                        sourceNameIssues = found->second
                            ? found->second->dwgNameDecodeIssues() : 0u;
                    }
                }
                if (sourceName == nullptr
                    || !sourceNameUnchanged || sourceNameIssues != 0u
                    || sourceName->name.empty()
                    || !isAsciiPlotSettingsText(sourceName->name))
                    return addFailure();
                const auto existing = m_standardDwgOutputNameProofs.find(key);
                if (existing != m_standardDwgOutputNameProofs.end())
                    return existing->second.layer == layer;
                const std::uint32_t emitted =
                    dxfW->dxfWriteEmittedSourceTableHandle(handle);
                if (emitted == 0u || emitted == DRW::NoHandle)
                    return addFailure();
                std::string nameKey;
                if (!dx_symbol_output::nameKey(sourceName->name, nameKey))
                    return addFailure();
                const auto cost = sizeof(std::pair<
                        const StandardDwgOutputNameKey,
                        StandardDwgOutputNameProof>)
                    + sizeof(std::pair<const std::uint32_t,
                                       StandardDwgOutputNameProof*>)
                    + sizeof(std::pair<const NameKey,
                                       StandardDwgOutputNameProof*>)
                    + 12u * sizeof(void*);
                const auto keyBytes = nameKey.size() + 1u;
                if (m_standardDwgOutputNameProofs.size()
                        >= StandardDwgObjectCaptureMaxRecords
                    || !standardDwgCaptureFits(
                        m_standardDwgOutputNameBytes, cost)
                    || !standardDwgCaptureFits(
                        m_standardDwgOutputNameBytes + cost, keyBytes))
                    return addFailure();
                m_standardDwgOutputNameBytes += cost + keyBytes;
                auto inserted = m_standardDwgOutputNameProofs.emplace(
                    key, StandardDwgOutputNameProof{});
                auto& proof = inserted.first->second;
                proof.generation = cData->importGeneration;
                proof.source = handle;
                proof.emitted = emitted;
                proof.layer = layer;
                const auto byHandle = handles.emplace(emitted, &proof);
                if (!byHandle.second) {
                    proof.eligible = false;
                    if (byHandle.first->second)
                        byHandle.first->second->eligible = false;
                    byHandle.first->second = nullptr;
                }
                const auto byName = names.emplace(
                    NameKey{layer, std::move(nameKey)}, &proof);
                if (!byName.second) {
                    proof.eligible = false;
                    if (byName.first->second)
                        byName.first->second->eligible = false;
                    byName.first->second = nullptr;
                }
                return true;
            };
            for (const auto& reference :
                 source.second.typedBaseline.dwgEedAppIdReferences)
                if (!addPlotName(reference.handleRef, false))
                    return fail();
            for (const auto& reference :
                 source.second.typedBaseline.dwgEedLayerReferences)
                if (!addPlotName(reference.handleRef, true))
                    return fail();
        }
        if (!dx_symbol_output::inspect(view, [&](const dx_symbol_output::NameRecord& row) {
            if (layerControl.inspected
                && row.type == dx_symbol_output::Kind::Layer) {
                if (!row.qualified || row.tableHandle != 2u
                    || row.tableDictionaryHandle
                        != layerControl.emittedDictionary)
                    return false;
                layerControl.emittedTable = row.tableHandle;
                layerControl.matched = true;
            }
            if (row.type==dx_symbol_output::Kind::LineType) return true;
            const bool layer = row.type == dx_symbol_output::Kind::Layer;
            std::string nameKey;
            if (!dx_symbol_output::nameKey(row.name, nameKey)) return false;
            const auto byName = names.find({layer, std::move(nameKey)});
            const auto byHandle = handles.find(row.handle);
            if (byName != names.end() && byName->second)
                byName->second->nameRows = (std::min)(2u, byName->second->nameRows + 1u);
            if (byHandle != handles.end() && byHandle->second) {
                auto& proof = *byHandle->second;
                proof.handleRows = (std::min)(2u, proof.handleRows + 1u);
                if (row.qualified && layer == proof.layer && byName != names.end()
                    && byName->second == &proof) {
                    // Name equality is exact, not merely ASCII symbol folding.
                    // Keep the immutable source spelling authoritative.
                    const StandardDwgOutputNameKey key{proof.generation, proof.source};
                    const auto& original = layer ? cData->m_standardDwgLayerSources.at(key)->name
                        : cData->m_standardDwgAppIdSources.at(key)->name;
                    proof.matched = row.name == original;
                    proof.table = row.tableHandle;
                }
            }
            return true;
        })) return fail();
        if (layerControl.inspected && !layerControl.matched) return fail();
        for (auto current = m_standardDwgOutputNameProofs.begin(); current != m_standardDwgOutputNameProofs.end();) {
            const auto& proof = current->second;
            if (!proof.eligible || !proof.matched || proof.nameRows != 1u || proof.handleRows != 1u)
                current = m_standardDwgOutputNameProofs.erase(current);
            else ++current;
        }
        return true;
    } catch (...) { return fail(); }
}

bool dx_iface::inspectDwgPlotSettingsOutput(
        const dxfRW::DxfObjectsWriteView& view) noexcept {
    if (cData == nullptr || dxfW == nullptr
        || m_dwgPlotSettingsOutputInspected)
        return false;
    m_dwgPlotSettingsOutputInspected = true;
    if (cData->sourceFormat != dx_source_format::DWG
        || !cData->dwgReadOutcome.attempted)
        return true;
    if (!hasUnchangedDwgPlotSettingsSources())
        return false;

    try {
        using SourceFrame = dx_data::DwgPlotSettingsSourceFrame;
        std::map<std::uint32_t, const SourceFrame*> expected;
        const auto* context = dxfW->getWritingContext();
        if (context == nullptr) {
            DRW_DBG("PlotSettings output writing context unavailable\n");
            return false;
        }

        for (const auto& row : cData->m_dwgPlotSettingsSources) {
            if (row.first.first != cData->importGeneration)
                continue;
            const auto& frame = row.second;
            const auto& source = frame.typedBaseline;
            if (!isSupportedDwgPlotSettingsSourceProfile(
                    source, frame.publication.m_version))
                return false;
            if (!cData->hasCompleteDwgDictionaryEntry(
                    source.parentHandle, source.pageSetupName.c_str(),
                    source.handle))
                return false;

            const bool commonValidated =
                drwDwgCommonLinkEvidenceValidated(
                    frame.publication.m_commonLinkEvidence);
            if (!commonValidated
                && (frame.publication.m_commonLinkEvidence
                        != DRW_DwgCommonLinkEvidence::Unknown
                    || !source.reactorHandles.empty()
                    || source.xDictHandle != 0u
                    || source.extensionDictionaryFlag() != 0u
                    || source.reactorCount() != 0
                    || !source.appData.empty())) {
                return false;
            }

            const std::uint32_t emitted = dxfW->remapHandle(source.handle);
            const std::uint32_t owner =
                dxfW->remapHandle(source.parentHandle);
            if (emitted == 0u || emitted == DRW::NoHandle
                || owner == 0u || owner == DRW::NoHandle
                || context->ambiguousSourceHandles.count(source.handle) != 0u
                || context->ambiguousSourceHandles.count(
                    source.parentHandle) != 0u
                || !expected.emplace(emitted, &frame).second)
                return false;
        }

        if (expected.empty())
            return true;
        const bool needsTableNameProof = std::any_of(
            expected.begin(), expected.end(), [](const auto& source) {
                const DRW_PlotSettings& plot =
                    source.second->typedBaseline;
                return !plot.dwgEedAppIdReferences.empty()
                    || !plot.dwgEedLayerReferences.empty();
            });
        if (needsTableNameProof && !m_standardDwgOutputNamesInspected)
            return false;

        const auto validateEedDependencies = [this](
                const DRW_PlotSettings& source, std::uint64_t generation,
                std::vector<std::uint32_t>& references) {
            std::set<std::size_t> appIndexes;
            std::set<std::size_t> layerIndexes;
            const auto tableProof = [this, generation](
                    std::uint32_t handle, bool layer,
                    const DRW_TableEntry*& sourceTable,
                    const StandardDwgOutputNameProof*& outputProof) {
                const StandardDwgOutputNameKey key{generation, handle};
                if (layer) {
                    const auto row = cData->m_standardDwgLayerSources.find(key);
                    if (row == cData->m_standardDwgLayerSources.end()
                        || !row->second)
                        return false;
                    sourceTable = row->second.get();
                } else {
                    const auto row = cData->m_standardDwgAppIdSources.find(key);
                    if (row == cData->m_standardDwgAppIdSources.end()
                        || !row->second)
                        return false;
                    sourceTable = row->second.get();
                }
                const auto proof = m_standardDwgOutputNameProofs.find(key);
                if (proof == m_standardDwgOutputNameProofs.end()
                    || proof->second.generation != generation
                    || proof->second.source != handle
                    || proof->second.layer != layer || !proof->second.matched
                    || !proof->second.eligible
                    || dxfW->dxfWriteEmittedSourceTableHandle(handle)
                        != proof->second.emitted)
                    return false;
                outputProof = &proof->second;
                return true;
            };
            for (const auto& reference : source.dwgEedAppIdReferences) {
                if (reference.indexInExtData >= source.extData.size()
                    || reference.handleRef == 0u
                    || reference.handleRef == DRW::NoHandle
                    || !appIndexes.insert(reference.indexInExtData).second)
                    return false;
                const DRW_Variant* value =
                    source.extData[reference.indexInExtData];
                const DRW_TableEntry* appId = nullptr;
                const StandardDwgOutputNameProof* output = nullptr;
                if (value == nullptr || value->code() != 1001
                    || value->type() != DRW_Variant::STRING
                    || !value->content.s
                    || !tableProof(reference.handleRef, false, appId,
                                   output)
                    || *value->content.s != appId->name
                    || references.size()
                        >= StandardDwgObjectCaptureMaxEntries)
                    return false;
                references.push_back(output->emitted);
            }
            for (const auto& reference : source.dwgEedLayerReferences) {
                if (reference.indexInExtData >= source.extData.size()
                    || reference.handleRef == 0u
                    || reference.handleRef == DRW::NoHandle
                    || !layerIndexes.insert(reference.indexInExtData).second)
                    return false;
                const DRW_Variant* value =
                    source.extData[reference.indexInExtData];
                const DRW_TableEntry* layer = nullptr;
                const StandardDwgOutputNameProof* output = nullptr;
                if (value == nullptr || value->code() != 1003
                    || value->type() != DRW_Variant::STRING
                    || !value->content.s || !value->isLayerRef()
                    || value->rawDwgLayerReference()
                        != reference.handleRef
                    || !tableProof(reference.handleRef, true, layer,
                                   output)
                    || *value->content.s != layer->name)
                    return false;
            }
            for (std::size_t index = 0u; index < source.extData.size(); ++index) {
                const DRW_Variant* value = source.extData[index];
                if (value == nullptr)
                    return false;
                if (value->code() == 1001
                    && appIndexes.count(index) != 1u)
                    return false;
                if ((value->isLayerRef()
                        || value->rawDwgLayerReference() != 0u)
                    && layerIndexes.count(index) != 1u)
                    return false;
            }
            return true;
        };

        const auto verifyOutputEedDependencies = [this](
                const DRW_PlotSettings& source,
                const DRW_PlotSettings& actual,
                std::uint64_t generation) {
            for (const auto& reference : source.dwgEedAppIdReferences) {
                const DRW_Variant* expected =
                    source.extData[reference.indexInExtData];
                if (reference.indexInExtData >= actual.extData.size())
                    return false;
                const DRW_Variant* observed =
                    actual.extData[reference.indexInExtData];
                const auto output = m_standardDwgOutputNameProofs.find(
                    {generation, reference.handleRef});
                if (expected == nullptr || observed == nullptr
                    || output == m_standardDwgOutputNameProofs.end()
                    || !output->second.matched || !output->second.eligible
                    || expected->code() != 1001
                    || observed->code() != 1001
                    || expected->type() != DRW_Variant::STRING
                    || observed->type() != DRW_Variant::STRING
                    || !expected->content.s || !observed->content.s
                    || *expected->content.s != *observed->content.s)
                    return false;
            }
            for (const auto& reference : source.dwgEedLayerReferences) {
                const DRW_Variant* expected =
                    source.extData[reference.indexInExtData];
                if (reference.indexInExtData >= actual.extData.size())
                    return false;
                const DRW_Variant* observed =
                    actual.extData[reference.indexInExtData];
                const auto output = m_standardDwgOutputNameProofs.find(
                    {generation, reference.handleRef});
                if (expected == nullptr || observed == nullptr
                    || output == m_standardDwgOutputNameProofs.end()
                    || !output->second.layer || !output->second.matched
                    || !output->second.eligible
                    || expected->code() != 1003
                    || observed->code() != 1003
                    || expected->type() != DRW_Variant::STRING
                    || observed->type() != DRW_Variant::STRING
                    || !expected->content.s || !observed->content.s
                    || *expected->content.s != *observed->content.s
                    || expected->rawDwgLayerReference()
                        != reference.handleRef
                    || observed->rawDwgLayerReference() != 0u)
                    return false;
            }
            return source.extData.size() == actual.extData.size();
        };

        dx_standard_output::Decoder decoder(view);
        if (!decoder.good()) {
            return false;
        }
        std::set<std::uint32_t> seen;
        std::size_t referenceCount = 0u;
        auto inspected = dx_standard_output::inspectSelected(
            view,
            [&expected](std::string_view name, std::uint32_t handle) {
                const bool selected = name == "PLOTSETTINGS"
                    && expected.find(handle) != expected.end();
                return selected;
            },
            [&](const dx_standard_output::Shape& shape,
                std::string_view body) {
                const auto found = expected.find(shape.handle);
                if (found == expected.end())
                    return false;
                if (!seen.insert(shape.handle).second)
                    return false;
                const SourceFrame& frame = *found->second;
                const DRW_PlotSettings& source = frame.typedBaseline;
                const std::uint32_t sourceHandle = source.handle;
                const std::uint32_t emittedHandle = shape.handle;
                const std::uint32_t emittedOwner =
                    dxfW->remapHandle(source.parentHandle);
                if (!validatePlotSettingsOutputFieldSpan(
                        body, view, emittedHandle, emittedOwner))
                    return false;

                DwgPlotSettingsOutputProof proof;
                proof.generation = cData->importGeneration;
                proof.source = sourceHandle;
                proof.emitted = emittedHandle;
                proof.owner = emittedOwner;
                if (!validateEedDependencies(
                        source, proof.generation, proof.references))
                    return false;

                const auto map = [this, context, &source, emittedHandle,
                                  emittedOwner](std::uint32_t sourceReference,
                                                std::uint32_t& outputReference) {
                    outputReference = 0u;
                    if (sourceReference == 0u)
                        return true;
                    if (context->ambiguousSourceHandles.count(
                            sourceReference) != 0u)
                        return false;
                    if (sourceReference == source.handle) {
                        outputReference = emittedHandle;
                        return true;
                    }
                    if (sourceReference == source.parentHandle) {
                        outputReference = emittedOwner;
                        return true;
                    }
                    outputReference =
                        dxfW->dxfWriteEmittedSourceTableHandle(
                            sourceReference);
                    if (outputReference != 0u)
                        return true;
                    unsigned bindings = 0u;
                    const auto table =
                        context->sourceHandleToWrittenTableMap.find(
                            sourceReference);
                    if (table != context->sourceHandleToWrittenTableMap.end()) {
                        outputReference = table->second;
                        ++bindings;
                    }
                    const auto object =
                        context->sourceHandleToWrittenObjectMap.find(
                            sourceReference);
                    if (object != context->sourceHandleToWrittenObjectMap.end()) {
                        outputReference = object->second;
                        ++bindings;
                    }
                    if (context->writtenSourceEntityHandles.count(
                            sourceReference) != 0u) {
                        const auto entity =
                            context->sourceHandleToMintedMap.find(
                                sourceReference);
                        if (entity != context->sourceHandleToMintedMap.end()) {
                            outputReference = entity->second;
                            ++bindings;
                        }
                    }
                    if (bindings != 1u) {
                        outputReference = dxfW->remapHandle(sourceReference);
                        return outputReference != 0u
                            && outputReference != DRW::NoHandle
                            && dxfW->dxfWriteRecordHandleCount(
                                outputReference) == 1u;
                    }
                    return outputReference != 0u
                        && outputReference != DRW::NoHandle;
                };
                const auto verifyLayer = [this, &frame](
                        const DRW_Variant& sourceValue,
                        const DRW_Variant& actualValue,
                        std::vector<std::uint32_t>& references) {
                    const std::uint64_t raw =
                        sourceValue.rawDwgLayerReference();
                    const auto role = std::find_if(
                        frame.typedBaseline.dwgEedLayerReferences.begin(),
                        frame.typedBaseline.dwgEedLayerReferences.end(),
                        [&frame, &sourceValue](
                                const DRW_TableEntry::PendingHandleRef& ref) {
                            return ref.indexInExtData
                                < frame.typedBaseline.extData.size()
                                && frame.typedBaseline.extData[ref.indexInExtData]
                                    == &sourceValue;
                        });
                    if (sourceValue.code() != 1003
                        || actualValue.code() != 1003
                        || !sourceValue.isLayerRef()
                        || sourceValue.type() != DRW_Variant::STRING
                        || actualValue.type() != DRW_Variant::STRING
                        || !sourceValue.content.s || !actualValue.content.s
                        || sourceValue.dwgCmColorValue()
                        || actualValue.dwgCmColorValue()
                        || actualValue.rawDwgLayerReference() != 0u
                        || raw == 0u
                        || raw > (std::numeric_limits<std::uint32_t>::max)()
                        || role == frame.typedBaseline.dwgEedLayerReferences.end()
                        || role->handleRef != raw)
                        return false;
                    const std::uint32_t handle =
                        static_cast<std::uint32_t>(raw);
                    const auto sourceLayer =
                        cData->m_standardDwgLayerSources.find(
                            {cData->importGeneration, handle});
                    const auto output = m_standardDwgOutputNameProofs.find(
                        {cData->importGeneration, handle});
                    if (sourceLayer == cData->m_standardDwgLayerSources.end()
                        || !sourceLayer->second || output == m_standardDwgOutputNameProofs.end()
                        || !output->second.layer || !output->second.matched
                        || !output->second.eligible
                        || *sourceValue.content.s != sourceLayer->second->name
                        || *actualValue.content.s != sourceLayer->second->name
                        || references.size()
                            >= StandardDwgObjectCaptureMaxEntries)
                        return false;
                    references.push_back(output->second.emitted);
                    return true;
                };

                return decoder.decodeRecord<DRW_PlotSettings>(
                    body, [&](const DRW_PlotSettings& actual) {
                        if (!samePlotSettingsFields(source, actual)
                            || actual.handle != emittedHandle
                            || actual.parentHandle != emittedOwner
                            || source.extData.size() != actual.extData.size()
                            || !verifyOutputEedDependencies(
                                source, actual, proof.generation))
                            return false;
                        bool commonMatched = false;
                        if (drwDwgCommonLinkEvidenceValidated(
                                frame.publication.m_commonLinkEvidence)) {
                            commonMatched = dx_standard_output::commonEqual(
                                source, actual, dx_standard_output::Family::Other,
                                map, proof.references, verifyLayer);
                        } else {
                            std::uint32_t mappedSelf = 0u;
                            std::uint32_t mappedOwner = 0u;
                            commonMatched = source.flags == 0
                                && actual.flags == 0
                                && source.name.empty() && actual.name.empty()
                                && source.reactorHandles.empty()
                                && actual.reactorHandles.empty()
                                && source.xDictHandle == 0u
                                && actual.xDictHandle == 0u
                                && source.appData.empty()
                                && actual.appData.empty()
                                && map(source.handle, mappedSelf)
                                && map(source.parentHandle, mappedOwner)
                                && mappedSelf == actual.handle
                                && mappedOwner == actual.parentHandle
                                && dx_standard_output::extendedDataTransportEqual(
                                    source, actual, map, proof.references,
                                    verifyLayer);
                        }
                        if (!commonMatched
                            || proof.references.size()
                                > StandardDwgObjectCaptureMaxEntries
                                    - referenceCount)
                            return false;
                        referenceCount += proof.references.size();
                        const auto cost = sizeof(std::pair<
                                const std::uint32_t,
                                DwgPlotSettingsOutputProof>)
                            + 4u * sizeof(void*)
                            + proof.references.size()
                                * sizeof(std::uint32_t);
                        if (!standardDwgCaptureFits(
                                m_dwgPlotSettingsOutputBytes, cost)
                            || m_dwgPlotSettingsOutputProofs.size()
                                >= PlotSettingsCaptureMaxRecords)
                            return false;
                        m_dwgPlotSettingsOutputBytes += cost;
                        return m_dwgPlotSettingsOutputProofs.emplace(
                            sourceHandle, std::move(proof)).second;
                    });
            });
        return inspected && seen.size() == expected.size();
    } catch (...) {
        return false;
    }
}

bool dx_iface::verifyStandardDwgOutputLayer(
        const dx_data::StandardDwgObjectFrame& frame,
        const DRW_Variant& source, const DRW_Variant& actual,
        std::vector<std::uint32_t>& references) const {
    if (!cData || !dxfW) return false;
    const auto handle = dwgEed::layerHandle(source.rawDwgLayerReference(),
                                            m_activeDwgEedLayerByteOrder);
    if (source.code() != 1003 || actual.code() != 1003 || !source.isLayerRef()
        || source.type() != DRW_Variant::STRING || actual.type() != DRW_Variant::STRING
        || !source.content.s || !actual.content.s || source.dwgCmColorValue()
        || actual.dwgCmColorValue() || actual.rawDwgLayerReference() != 0u
        || handle == 0u || handle > (std::numeric_limits<std::uint32_t>::max)()
        || !std::binary_search(frame.layerDependencies.begin(), frame.layerDependencies.end(), handle)) return false;
    const auto original = cData->m_standardDwgLayerSources.find(
        {frame.generation, static_cast<std::uint32_t>(handle)});
    const auto observed = m_standardDwgOutputNameProofs.find(
        {frame.generation, static_cast<std::uint32_t>(handle)});
    if (original == cData->m_standardDwgLayerSources.end() || !original->second
        || observed == m_standardDwgOutputNameProofs.end() || !observed->second.layer
        || *source.content.s != original->second->name || *actual.content.s != original->second->name
        || references.size() >= StandardDwgObjectCaptureMaxEntries) return false;
    references.push_back(observed->second.emitted);
    return true;
}

bool dx_iface::hasQualifiedStandardDwgOutputNames(std::uint64_t generation,
        std::uint32_t handle, bool finalizing) const {
    if (!cData || !dxfW) return false;
    const auto frame = cData->m_standardDwgObjectFrames.find({generation, handle});
    if (frame == cData->m_standardDwgObjectFrames.end()) return false;
    if (frame->second.appIdDependencies.empty() && frame->second.layerDependencies.empty()) return true;
    if (!m_standardDwgOutputNamesInspected) return false;
    const auto matches = [&](std::uint64_t source, bool layer) {
        if (source == 0u || source > (std::numeric_limits<std::uint32_t>::max)()) return false;
        const auto candidate = m_standardDwgOutputNameProofs.find({generation, static_cast<std::uint32_t>(source)});
        if (candidate == m_standardDwgOutputNameProofs.end() || candidate->second.layer != layer) return false;
        const auto& proof = candidate->second;
        return dxfW->dxfWriteEmittedSourceTableHandle(static_cast<std::uint32_t>(source)) == proof.emitted
            && (!finalizing || (dxfW->dxfWriteSourceTableHasIdentity(static_cast<std::uint32_t>(source),
                proof.emitted, layer ? "LAYER" : "APPID",
                !layer && dxfW->getVersion() <= DRW::AC1014
                    ? static_cast<std::uint32_t>(DRW::NoHandle)
                    : proof.table)
                && dxfW->dxfWriteRecordHasIdentity(proof.table, "TABLE", "TABLES")
                && (dxfW->getVersion() <= DRW::AC1014 || dxfW->dxfWriteRecordHasOwner(proof.table, 0u))));
    };
    for (const auto source : frame->second.appIdDependencies) if (!matches(source, false)) return false;
    for (const auto source : frame->second.layerDependencies) if (!matches(source, true)) return false;
    return true;
}

namespace {
// Visit the selected raster source graph in model-then-block order. The
// section filter runs before visiting a block's entities. Source and writer
// objects must outlive any borrowed pointers retained by the caller.
template <typename IncludeBlock, typename Visitor>
bool visitRasterSourceImages(const dx_data& data, const dxfRW& writer,
                             IncludeBlock includeBlock, Visitor visit) {
    const auto visitBlock = [&](const dx_ifaceBlock* block) {
        if (!block) return true;
        const auto key = block == data.mBlock ? std::string("*MODEL_SPACE")
                                               : layoutSymbolKey(block->name);
        const bool inBlocks = key != "*MODEL_SPACE" && key != "*PAPER_SPACE";
        if (!includeBlock(inBlocks)) return true;
        for (const auto* entity : block->ent) {
            const auto* image = dynamic_cast<const dx_ifaceImg*>(entity);
            if (!image || !image->handle || image->handle == DRW::NoHandle) continue;
            const auto* generated = writer.dxfWriteGeneratedImageDefinition(
                {image->sourceImportGeneration, image->ref});
            if (generated && !visit(*block, key, inBlocks, *image, *generated))
                return false;
        }
        return true;
    };
    if (!visitBlock(data.mBlock)) return false;
    for (const auto* block : data.blocks)
        if (block != data.mBlock && !visitBlock(block)) return false;
    return true;
}

std::uint32_t rasterSourceOwner(const dxfRW& writer, const dx_ifaceBlock& block,
                                const std::string& key, const dx_ifaceImg& image) {
    return key == "*MODEL_SPACE" ? (image.space == 1 ? DRW::DxfPaperSpaceBlockRecordHandle
                                                     : DRW::DxfModelSpaceBlockRecordHandle)
        : key == "*PAPER_SPACE" ? DRW::DxfPaperSpaceBlockRecordHandle
        : writer.getBlockRecordHandleToWrite(block.name);
}
} // namespace

bool dx_iface::inspectRasterImageEdges(const dxfRW::DxfObjectsWriteView& view, std::string_view section) noexcept {
    const auto profile = rasterOutputProfile(view.compatibilityProfile);
    if (!cData || !dxfW || !dx_raster_output::valid(profile) || (section != "BLOCKS" && section != "ENTITIES")) return false;
    const bool blocks = section == "BLOCKS";
    const unsigned bit = blocks ? 1u : 2u;
    if (m_rasterEntitySectionsInspected & bit) return false;
    m_rasterEntitySectionsInspected |= bit;
    try {
        const auto* context = dxfW->getWritingContext();
        if (!context) return false;
        std::map<std::uint32_t, RasterImageEdges> expected;
        std::map<const DRW_ImageDef*, std::map<std::uint32_t, std::uint32_t>> reactorOwners;
        if (!visitRasterSourceImages(*cData, *dxfW,
            [blocks](bool inBlocks) { return blocks == inBlocks; },
            [&](const dx_ifaceBlock& block, const std::string& key, bool,
                const dx_ifaceImg& image, const DRW_ImageDef& generated) {
                const auto binding = context->sourceHandleToMintedMap.find(image.handle);
                if (binding == context->sourceHandleToMintedMap.end()
                    || !context->writtenSourceEntityHandles.count(image.handle)) return false;
                RasterImageEdges proof;
                proof.source = image.handle; proof.emitted = binding->second; proof.blocks = blocks;
                proof.sourceDefinition = {image.sourceImportGeneration, image.ref};
                proof.sourceReactor = image.m_imageDefReactorHandle;
                proof.owner = rasterSourceOwner(*dxfW, block, key, image);
                proof.definition = generated.handle;
                auto owners = reactorOwners.find(&generated);
                if (owners == reactorOwners.end()) {
                    if (generated.reactors.size() > ImageDefinitionCaptureMaxRecords) return false;
                    auto& index = reactorOwners[&generated];
                    for (const auto& reactor : generated.reactors) {
                        std::uint32_t owner = 0, handle = 0;
                        if (!dx_raster_output::integer(reactor.second, owner, 16)
                            || !dx_raster_output::integer(reactor.first, handle, 16)
                            || !index.emplace(owner, handle).second) return false;
                    }
                    owners = reactorOwners.find(&generated);
                }
                const auto reactor = owners->second.find(proof.emitted);
                if (reactor != owners->second.end()) proof.reactor = reactor->second;
                if (!proof.reactor || expected.size() >= ImageDefinitionCaptureMaxRecords
                    || !expected.emplace(proof.emitted, proof).second) return false;
            return true;
        })) return false;
        // Conservative lexical scratch + persistent tree-node allowance. No
        // section-sized copy/model is retained by the observer.
        const auto scratch = expected.size() * (2u * sizeof(RasterImageEdges) + 20u * sizeof(void*));
        if (m_rasterOutputBytes > m_rasterOutputByteLimit || scratch > m_rasterOutputByteLimit - m_rasterOutputBytes) return false;
        std::set<std::uint32_t> seen;
        return dx_raster_output::inspect(view.bytes, view.binary,
            [&](std::string_view name, std::uint32_t handle, std::string_view body) {
            const auto found = expected.find(handle);
            if (found == expected.end()) return true;
            if (name != "IMAGE" || !seen.insert(handle).second) return false;
            dx_raster_output::Cursor input(body,view.binary,profile);
            dx_raster_output::Token t;
            input.setRecordContext(name);
            unsigned depth = 0, definitions = 0, reactors = 0, subclasses = 0;
            bool raster = false;
            while (!input.done()) {
                if (!input.next(t)) return false;
                if (t.code == 102) {
                    if (!t.text.empty() && t.text.front() == '{') ++depth;
                    else if (t.text == "}" && depth) --depth;
                    else return false;
                } else if (!depth && t.code == 100) {
                    raster = t.text == "AcDbRasterImage";
                    if (raster && ++subclasses != 1u) return false;
                } else if (!depth && raster && (t.code == 340 || t.code == 360)) {
                    std::uint32_t target = 0;
                    if (!dx_raster_output::integer(t.text, target, 16)) return false;
                    if (t.code == 340) { if (++definitions != 1u || target != found->second.definition) return false; }
                    else if (++reactors != 1u || target != found->second.reactor) return false;
                }
            }
            if (depth || subclasses != 1u || definitions != 1u || reactors != 1u
                || !m_rasterImageEdges.emplace(handle, found->second).second) return false;
            m_rasterOutputBytes += sizeof(RasterImageEdges) + 5u * sizeof(void*);
            return true;
        },profile) && seen.size() == expected.size();
    } catch (...) { return false; }
}

bool dx_iface::inspectDwgOle2FrameOutput(
        const dxfRW::DxfObjectsWriteView& view,
        std::string_view section) noexcept {
    if (cData == nullptr || dxfW == nullptr
        || cData->sourceFormat != dx_source_format::DWG
        || !cData->dwgReadOutcome.attempted
        || cData->m_dwgOle2FrameSourceCaptureFailed
        || cData->importGeneration == 0u
        || (section != "BLOCKS" && section != "ENTITIES"))
        return false;
    try {
        const dx_data::StandardDwgFrameKey key{
            cData->importGeneration, 0x2B80u};
        const auto source = cData->m_dwgOle2FrameSources.find(key);
        if (cData->sourceVersion != DRW::AC1021
            || cData->dwgReadOutcome.opaqueViewCallbacks != 51u
            || cData->m_dwgOle2FrameSources.size() != 1u
            || source == cData->m_dwgOle2FrameSources.end()
            || source->second.handle != 0x2B80u
            || source->second.eType != DRW::OLE2FRAME
            || source->second.m_objectSize != source->second.m_rawBytes.size()
            || source->second.m_payloadTruncated
            || source->second.m_payloadTooLarge
            || source->second.m_declaredPayloadLength
                != source->second.m_payloadBytes.size())
            return false;

        // This exact AC1021 source profile was independently inventoried by
        // LibreDWG: 0x2B80 occurs in the *Model_Space BLOCK_HEADER (0x1F)
        // entity list. In this adapter, the typed callback is delivered to
        // mBlock, whose writer role maps to the fixed model-space record.
        if (cData->layouts.size() != 3u
            || std::count_if(cData->blockRecords.begin(),
                cData->blockRecords.end(), [](const DRW_Block_Record& record) {
                    return record.handle
                            == DRW::DxfModelSpaceBlockRecordHandle
                        && record.name == "*Model_Space";
                }) != 1
            || std::count_if(cData->layouts.begin(), cData->layouts.end(),
                [](const DRW_Layout& layout) {
                    return layout.handle == 0x22u && layout.name == "Model";
                }) != 1
            || std::count_if(cData->layouts.begin(), cData->layouts.end(),
                [](const DRW_Layout& layout) {
                    return layout.handle == 0x1B18u
                        && layout.name == "ISO A2 Plot";
                }) != 1
            || std::count_if(cData->layouts.begin(), cData->layouts.end(),
                [](const DRW_Layout& layout) {
                    return layout.handle == 0x2B16u
                        && layout.name == "ANSI C Plot";
                }) != 1)
            return false;

        if (section == "BLOCKS") {
            bool misplaced = false;
            const auto inspectBlocks = [&](const dx_ifaceBlock* block) {
                if (block == nullptr)
                    return true;
                for (const DRW_Entity* entity : block->ent) {
                    if (entity != nullptr
                        && (entity->handle == source->second.handle
                            || entity->eType == DRW::OLE2FRAME))
                        misplaced = true;
                }
                return true;
            };
            for (const dx_ifaceBlock* block : cData->blocks)
                if (!inspectBlocks(block))
                    return false;
            if (misplaced)
                return false;
            return dx_raster_output::inspect(
                view.bytes, view.binary,
                [](std::string_view name, std::uint32_t handle,
                   std::string_view) {
                    return name != "OLE2FRAME" && handle != 0x2B80u;
                },
                rasterOutputProfile(view.compatibilityProfile));
        }
        if (m_dwgOle2FrameOutputInspected || cData->mBlock == nullptr)
            return false;

        const DRW_Ole2Frame* located = nullptr;
        std::size_t typedMatches = 0u;
        for (const DRW_Entity* entity : cData->mBlock->ent) {
            if (entity == nullptr || entity->handle != source->second.handle)
                continue;
            const auto* frame = exactEntityForDxfWrite<DRW_Ole2Frame>(
                const_cast<DRW_Entity*>(entity), DRW::OLE2FRAME);
            if (frame == nullptr)
                return false;
            located = frame;
            ++typedMatches;
        }
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (block == nullptr)
                return false;
            for (const DRW_Entity* entity : block->ent)
                if (entity != nullptr
                    && (entity->handle == source->second.handle
                        || entity->eType == DRW::OLE2FRAME))
                    return false;
        }
        if (typedMatches != 1u || located == nullptr
            || located->m_rawBytes != source->second.m_rawBytes
            || located->m_payloadBytes != source->second.m_payloadBytes
            || located->m_objectSize != source->second.m_objectSize
            || located->m_bodyBitSize != source->second.m_bodyBitSize)
            return false;

        const auto rawPeer = cData->m_opaqueDwgSourceFrames.find(key);
        if (rawPeer == cData->m_opaqueDwgSourceFrames.end()
            || rawPeer->second.m_objectType != 74
            || !rawPeer->second.m_isEntity
            || rawPeer->second.m_version != cData->sourceVersion
            || rawPeer->second.m_handle != source->second.handle
            || rawPeer->second.m_objectSize != source->second.m_objectSize
            || rawPeer->second.m_bodyBitSize != source->second.m_bodyBitSize
            || rawPeer->second.m_rawBytes != source->second.m_rawBytes
            || cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u
            || !cData->hasCompleteOpaqueDwgSourceCapture())
            return false;

        const auto* context = dxfW->getWritingContext();
        if (context == nullptr
            || context->writtenSourceEntityHandles.count(
                   source->second.handle) != 1u)
            return false;
        const auto emitted = context->sourceHandleToMintedMap.find(
            source->second.handle);
        if (emitted == context->sourceHandleToMintedMap.end()
            || emitted->second == 0u || emitted->second == DRW::NoHandle)
            return false;

        dx_standard_output::Decoder decoder(view);
        unsigned matches = 0u;
        bool fieldsMatched = true;
        const bool scanned = dx_raster_output::inspect(
            view.bytes, view.binary,
            [&](std::string_view name, std::uint32_t handle,
                std::string_view body) {
                if (name != "OLE2FRAME" || handle != emitted->second)
                    return true;
                if (++matches != 1u)
                    return false;
                return decoder.decodeRecord<DRW_Ole2Frame>(
                    body, [&](const DRW_Ole2Frame& actual) {
                        const DRW_Ole2Frame& expected = source->second;
                        const auto sameDouble = [](double left,
                                                   double right) {
                            return std::memcmp(&left, &right,
                                               sizeof(double)) == 0;
                        };
                        const auto sameCoord = [&sameDouble](
                                const DRW_Coord& left,
                                const DRW_Coord& right) {
                            return sameDouble(left.x, right.x)
                                && sameDouble(left.y, right.y)
                                && sameDouble(left.z, right.z);
                        };
                        fieldsMatched = actual.eType == DRW::OLE2FRAME
                            && actual.handle == emitted->second
                            && actual.parentHandle
                                == DRW::DxfModelSpaceBlockRecordHandle
                            && actual.m_oleVersion == expected.m_oleVersion
                            && actual.m_oleClient == expected.m_oleClient
                            && sameCoord(actual.m_pt1, expected.m_pt1)
                            && sameCoord(actual.m_pt2, expected.m_pt2)
                            && actual.m_flags == expected.m_flags
                            && actual.m_mode == expected.m_mode
                            && actual.m_lockAspect == expected.m_lockAspect
                            && actual.m_declaredPayloadLength
                                == expected.m_payloadBytes.size()
                            && actual.m_payloadBytes == expected.m_payloadBytes;
                        return fieldsMatched;
                    });
            }, rasterOutputProfile(view.compatibilityProfile));
        if (!scanned || matches != 1u || !fieldsMatched
            || !recordOpaqueDwgOutputQualification(
                source->second.handle))
            return false;
        m_dwgOle2FrameOutputInspected = true;
        return true;
    } catch (...) {
        return false;
    }
}

namespace {
bool generatedDictionaryXdataProjectionBytes(const DRW_Dictionary& source, std::size_t& extra) {
    extra = 0u;
    std::size_t fields = source.extData.size();
    if (fields > DRW_TableEntry::kMaxExtendedDataItems) return false;
    for (const auto* value : source.extData) {
        if (!value) return false;
        if (value->code() != 1004) continue;
        const bool binary = value->type() == DRW_Variant::BINARY;
        std::size_t bytes = 0u;
        if (binary) {
            if (!value->binary()) return false;
            bytes = value->binary()->size();
        } else {
            if (value->type() != DRW_Variant::STRING || !value->content.s || (value->content.s->size() & 1u)) return false;
            bytes = value->content.s->size() / 2u;
        }
        if (bytes > DRW::kMaxDxfBinaryPayloadBytes) return false;
        const auto chunks = bytes ? (bytes + 126u) / 127u : 1u;
        if (chunks - 1u > DRW_TableEntry::kMaxExtendedDataItems - fields) return false;
        fields += chunks - 1u;
        // Decoded transport and its common comparison copy contain HEX text
        // and additional variant/string nodes. Precharge both before decoding.
        if ((binary && !addAssociativeSlotBytes(bytes,2u,extra))
            || !addAssociativeSlotBytes(2u * (chunks - 1u),sizeof(DRW_Variant) + sizeof(DRW_Variant*) + sizeof(std::string),extra)) return false;
    }
    return true;
}

bool legacyEedHasNonAscii(const DRW_Dictionary& source) noexcept {
    return std::any_of(source.extData.begin(), source.extData.end(), [](const DRW_Variant* value) {
        return value && value->code() == 1000 && value->type() == DRW_Variant::STRING
            && value->content.s && std::any_of(value->content.s->begin(), value->content.s->end(),
                [](unsigned char c) { return c > 0x7fu; });
    });
}

bool legacyEedOutputTokenSafe(const dx_raster_output::Token& token, bool nonAscii) noexcept {
    return !nonAscii || token.code != 1000 || token.text.find('\\') == std::string_view::npos;
}

bool legacyEedOutputTextSafe(const dxfRW::DxfObjectsWriteView& view,
                             std::string_view body, const DRW_Dictionary& source) {
    if (!legacyEedHasNonAscii(source)) return true;
    dx_raster_output::Cursor cursor(body, view.binary, rasterOutputProfile(view.compatibilityProfile));
    dx_raster_output::Token token;
    cursor.setRecordContext("DICTIONARY");
    while (!cursor.done())
        if (!cursor.next(token) || !legacyEedOutputTokenSafe(token, true)) return false;
    return true;
}

// DXF retains explicit reserved groups in addition to typed common links.
// Validate their exact correspondence before removing this duplicate syntax
// from the modeled comparison. Unknown application schemas stay lexical.
template<class Mapper> bool generatedDictionaryCommonEqual(const DRW_Dictionary& source,
        const DRW_Dictionary& actual, Mapper map, std::vector<std::uint32_t>& references, bool binary = false) {
    DRW_Dictionary projected, decoded;
    static_cast<DRW_TableEntry&>(projected) = static_cast<const DRW_TableEntry&>(source);
    static_cast<DRW_TableEntry&>(decoded) = static_cast<const DRW_TableEntry&>(actual);
    unsigned reactors = 0u, extension = 0u;
    for (const auto& group : source.appData) {
        const auto name = dx_standard_output::appName(group);
        if (name == "ACAD_REACTORS" && (++reactors != 1u || !dx_standard_output::reservedGroupExact(group, source, true))) return false;
        if (name == "ACAD_XDICTIONARY" && (++extension != 1u || !dx_standard_output::reservedGroupExact(group, source, false))) return false;
    }
    const auto reserved = [](const auto& group) {
        const auto name = dx_standard_output::appName(group);
        return name == "ACAD_REACTORS" || name == "ACAD_XDICTIONARY";
    };
    auto expected = source.appData.begin();
    for (auto group = decoded.appData.begin(); group != decoded.appData.end();) {
        if (reserved(*group)) { ++group; continue; }
        while (expected != source.appData.end() && reserved(*expected)) ++expected;
        if (expected == source.appData.end() || group->empty() || expected->size() != group->size()
            || dx_standard_output::appName(*expected) != dx_standard_output::appName(*group)) return false;
        auto a = std::next(expected->begin());
        auto b = std::next(group->cbegin());
        for (; a != expected->end(); ++a, ++b) {
            if (retainedVariantEqual(*a, *b)) continue;
            const int code = a->code();
            const bool shortValue = (code >= 60 && code <= 79) || (code >= 170 && code <= 179)
                || (code >= 270 && code <= 289) || (code >= 370 && code <= 389) || (code >= 400 && code <= 409);
            if (!binary || !shortValue || code != b->code() || a->type() != DRW_Variant::INTEGER
                || b->type() != DRW_Variant::INTEGER || static_cast<std::int16_t>(a->i_val()) != b->i_val()) return false;
        }
        ++expected; group = decoded.appData.erase(group);
    }
    while (expected != source.appData.end() && reserved(*expected)) ++expected;
    if (expected != source.appData.end()) return false;
    projected.appData.clear();
    if (binary) for (auto* value : projected.extData)
        if (value && value->code() == 1070 && value->type() == DRW_Variant::INTEGER)
            value->addInt(1070, static_cast<std::int16_t>(value->i_val()));
    const auto layer = [](const DRW_Variant& a, const DRW_Variant& b, std::vector<std::uint32_t>&) {
        return a.code() == 1003 && b.code() == 1003 && a.c_str() && b.c_str() && std::string_view(a.c_str()) == b.c_str();
    };
    auto verifyLayer = layer;
    return dx_standard_output::commonEqual(projected, decoded, dx_standard_output::Family::Dictionary,
        map, references, verifyLayer);
}
}

bool dx_iface::captureXrecordWriteSources() noexcept {
    if (!cData || cData->xRecords.size() > kMaxAdapterXRecordRecords
        || m_extensionXRecordHandles.size() > kMaxAdapterXRecordRecords) return false;
    try {
        const auto count = m_extensionXRecordHandles.size();
        const auto& rendering = cData->m_tableDxfSource.renderingSourceAudit;
        const bool presetDictionaries = rendering && std::any_of(rendering->records.begin(), rendering->records.end(),
            [](const auto& row) { return row.second && row.second->preset.complete() && row.second->namedTarget; });
        // Preset dictionaries also need a pre-callback snapshot when no XRECORD
        // happens to be present. Reuse the existing bounded dictionary capture.
        if (count == 0u && !presetDictionaries && m_dxfDictionaryVars.empty()
            && m_extensionDictionaryHandles.empty()) return true;
        const auto dictionaries = m_extensionDictionaryHandles.size();
        if (dictionaries > kMaxAdapterDictionaryTypedRecords) return false;
        if (count > m_xrecordWriteSourceByteLimit / (sizeof(DRW_XRecord) + sizeof(std::uint32_t))) return false;
        std::size_t bytes = count * (sizeof(DRW_XRecord) + sizeof(std::uint32_t)), items = 0u;
        if (dictionaries > (m_xrecordWriteSourceByteLimit - bytes) / (sizeof(DRW_Dictionary) + sizeof(std::uint32_t))) return false;
        bytes += dictionaries * (sizeof(DRW_Dictionary) + sizeof(std::uint32_t));
        m_xrecordWriteSourceHandles = m_extensionXRecordHandles;
        std::sort(m_xrecordWriteSourceHandles.begin(),m_xrecordWriteSourceHandles.end());
        if (std::adjacent_find(m_xrecordWriteSourceHandles.begin(),m_xrecordWriteSourceHandles.end()) != m_xrecordWriteSourceHandles.end()) return false;
        m_xrecordWriteDictionaryHandles = m_extensionDictionaryHandles;
        std::sort(m_xrecordWriteDictionaryHandles.begin(),m_xrecordWriteDictionaryHandles.end());
        if (std::adjacent_find(m_xrecordWriteDictionaryHandles.begin(),m_xrecordWriteDictionaryHandles.end()) != m_xrecordWriteDictionaryHandles.end()) return false;
        m_xrecordWriteSources.reserve(count);
        m_xrecordWriteDictionaries.reserve(dictionaries);
        for (const auto& record : cData->xRecords) {
            if (!std::binary_search(m_xrecordWriteSourceHandles.begin(),m_xrecordWriteSourceHandles.end(),record.handle)) continue;
            std::size_t retained = 0u, slots = 0u;
            if (m_xrecordWriteSources.size() >= count || !estimateXRecordTypedBytes(record,retained,slots)
                || retained < sizeof(DRW_XRecord) || retained - sizeof(DRW_XRecord) > m_xrecordWriteSourceByteLimit - bytes
                || slots > kMaxAdapterXRecordItems - items) return false;
            bytes += retained - sizeof(DRW_XRecord); items += slots;
            // Precharge both vector storage and every selected payload before
            // copying. Do not bind or refresh native source/semantic receipts.
            m_xrecordWriteSources.push_back(record);
        }
        if (m_xrecordWriteSources.size() != count) return false;
        for (const auto& dictionary : cData->dictionaries) {
            if (!std::binary_search(m_xrecordWriteDictionaryHandles.begin(),m_xrecordWriteDictionaryHandles.end(),dictionary.handle)) continue;
            std::size_t retained = 0u, slots = 0u;
            if (m_xrecordWriteDictionaries.size() >= dictionaries || !estimateDictionaryTypedBytes(dictionary,retained,slots)
                || retained < sizeof(DRW_Dictionary) || retained - sizeof(DRW_Dictionary) > m_xrecordWriteSourceByteLimit - bytes
                || slots > kMaxAdapterXRecordItems - items) return false;
            bytes += retained - sizeof(DRW_Dictionary); items += slots;
            m_xrecordWriteDictionaries.push_back(dictionary);
        }
        if (m_xrecordWriteDictionaries.size() != dictionaries) return false;
        m_xrecordWriteSourceBytes = bytes;
        m_xrecordWriteSourceFormat = cData->sourceFormat;
        m_xrecordWriteSourceVersion = cData->sourceVersion;
        m_xrecordWriteSourceGeneration = cData->importGeneration;
        m_xrecordWriteSourceOwner = cData;
        return hasUnchangedXrecordWriteSources();
    } catch (...) { return false; }
}

bool dx_iface::hasUnchangedXrecordWriteSources() const noexcept {
    if (!m_xrecordWriteSourceOwner) return true; // Direct codec probes have no facade capture.
    if (cData != m_xrecordWriteSourceOwner || cData->sourceFormat != m_xrecordWriteSourceFormat
        || cData->sourceVersion != m_xrecordWriteSourceVersion
        || cData->importGeneration != m_xrecordWriteSourceGeneration || cData->xRecords.size() > kMaxAdapterXRecordRecords
        || cData->dictionaries.size() > kMaxAdapterDictionaryTypedRecords) return false;
    std::size_t next = 0u;
    for (const auto& record : cData->xRecords) {
        if (std::binary_search(m_xrecordWriteDictionaryHandles.begin(),m_xrecordWriteDictionaryHandles.end(),record.handle)) return false;
        if (!std::binary_search(m_xrecordWriteSourceHandles.begin(),m_xrecordWriteSourceHandles.end(),record.handle)) continue;
        if (next >= m_xrecordWriteSources.size()
            || !standardDwgModelsEqual(m_xrecordWriteSources[next++],record,m_xrecordWriteSourceVersion,dwgObjType::XRECORD)) return false;
    }
    if (next != m_xrecordWriteSources.size()) return false;
    next = 0u;
    for (const auto& dictionary : cData->dictionaries) {
        if (std::binary_search(m_xrecordWriteSourceHandles.begin(),m_xrecordWriteSourceHandles.end(),dictionary.handle)) return false;
        if (!std::binary_search(m_xrecordWriteDictionaryHandles.begin(),m_xrecordWriteDictionaryHandles.end(),dictionary.handle)) continue;
        if (next >= m_xrecordWriteDictionaries.size()
            || m_xrecordWriteDictionaries[next].hasCompleteDxfEntries() != dictionary.hasCompleteDxfEntries()
            || !standardDwgModelsEqual(m_xrecordWriteDictionaries[next++],dictionary,m_xrecordWriteSourceVersion,dwgObjType::DICTIONARY)) return false;
    }
    return next == m_xrecordWriteDictionaries.size();
}

bool dx_iface::isDxfXRecordCompatibilityReplaySource(
        const DRW_XRecord& record) const noexcept {
    const auto reject = [&record](const char* reason) {
        std::cerr << "DXF XRECORD compatibility replay refused: handle="
                  << record.handle << " reason=" << reason << '\n';
        return false;
    };
    if (cData == nullptr || dxfW == nullptr
        || cData->sourceFormat != dx_source_format::DXF
        || cData->sourceVersion < DRW::AC1021
        || cData->sourceVersion != dxfW->getVersion()
        || !cData->dxfReadOutcome.attempted
        || !cData->dxfReadOutcome.operationSucceeded
        || cData->dxfReadOutcome.sourceVersion != cData->sourceVersion
        || cData->dxfXRecordCompatibilitySourceCaptureFailed)
        return reject("source version or parse-time capture");
    const auto& values = record.m_dataEntries.empty()
        ? record.m_values : record.m_dataEntries;
    bool hasCompatibilityCode = false;
    for (const DRW_Variant& value : values) {
        if (!isDxfXRecordDwgCompatibilityCode(value.code()))
            continue;
        if (value.type() != DRW_Variant::INTEGER)
            return reject("compatibility value is not an integer");
        if (value.code() == 1070
            && (value.i_val() < std::numeric_limits<std::int16_t>::min()
                || value.i_val()
                    > std::numeric_limits<std::int16_t>::max()))
            return reject("1070 value is outside Int16 range");
        hasCompatibilityCode = true;
    }
    for (const auto& value : record.m_handleValues)
        if (isDxfXRecordDwgCompatibilityCode(value.first))
            return reject("compatibility group is stored as a handle");
    if (!hasCompatibilityCode)
        return reject("record has no compatibility values");

    const dx_dxfXRecordCompatibilitySource* selected = nullptr;
    std::size_t matches = 0u;
    for (const dx_dxfXRecordCompatibilitySource& source :
         cData->dxfXRecordCompatibilitySources) {
        if (source.generation != cData->importGeneration
            || source.model.handle != record.handle)
            continue;
        selected = &source;
        ++matches;
    }
    if (matches != 1u || selected == nullptr)
        return reject("no unique parse-time source snapshot");
    if (!standardDwgModelsEqual(selected->model, record,
            cData->sourceVersion, dwgObjType::XRECORD))
        return reject("current model differs from parse-time source");
    return true;
}

bool dx_iface::isDxfLayerStateCompatibilityReplaySource(
        const DRW_XRecord& record) const noexcept {
    if (cData == nullptr || dxfW == nullptr
        || cData->sourceFormat != dx_source_format::DXF
        || cData->sourceVersion != DRW::AC1021
        || cData->sourceVersion != dxfW->getVersion()
        || !cData->dxfReadOutcome.attempted
        || !cData->dxfReadOutcome.operationSucceeded
        || cData->dxfReadOutcome.sourceVersion != cData->sourceVersion
        || cData->dxfXRecordCompatibilitySourceCaptureFailed)
        return false;

    const dx_dxfXRecordCompatibilitySource* selected = nullptr;
    std::size_t sourceMatches = 0u;
    for (const dx_dxfXRecordCompatibilitySource& source :
         cData->dxfXRecordCompatibilitySources) {
        if (source.generation != cData->importGeneration
            || source.model.handle != record.handle)
            continue;
        selected = &source;
        ++sourceMatches;
    }
    if (sourceMatches != 1u || selected == nullptr
        || !standardDwgModelsEqual(selected->model, record,
            cData->sourceVersion, dwgObjType::XRECORD))
        return false;

    const auto& values = record.m_dataEntries.empty()
        ? record.m_values : record.m_dataEntries;
    if (values.size() != 27u)
        return false;
    for (const auto& handleValue : record.m_handleValues)
        if (isDxfXRecordDwgCompatibilityCode(handleValue.first)
            || isDxfXRecordLayerStateCompatibilityCode(handleValue.first))
            return false;
    std::size_t group330Count = 0u, group331Count = 0u, group370Count = 0u;
    const auto parseHandle = [](const DRW_Variant& value,
                                std::uint32_t& handle) noexcept {
        std::uint64_t parsedHandle = 0u;
        if (value.type() == DRW_Variant::STRING) {
            const char* text = value.c_str();
            if (text == nullptr || *text == '\0')
                return false;
            const char* end = text + std::char_traits<char>::length(text);
            const auto parsed = std::from_chars(text, end, parsedHandle, 16);
            if (parsed.ec != std::errc{} || parsed.ptr != end)
                return false;
        } else if (value.type() == DRW_Variant::INTEGER64) {
            const std::int64_t number = value.i64_val();
            if (number < 0)
                return false;
            parsedHandle = static_cast<std::uint64_t>(number);
        } else if (value.type() == DRW_Variant::INTEGER) {
            const int number = value.i_val();
            if (number < 0)
                return false;
            parsedHandle = static_cast<std::uint64_t>(number);
        } else {
            return false;
        }
        if (parsedHandle == 0u || parsedHandle == DRW::NoHandle
            || parsedHandle > std::numeric_limits<std::uint32_t>::max())
            return false;
        handle = static_cast<std::uint32_t>(parsedHandle);
        return true;
    };
    for (const DRW_Variant& value : values) {
        if (isDxfXRecordDwgCompatibilityCode(value.code()))
            return false;
        if (value.code() == 330 || value.code() == 331) {
            std::uint32_t target = 0u;
            if (!parseHandle(value, target))
                return false;
            if (value.code() == 330) {
                std::size_t matches = 0u;
                for (const DRW_Layer& layer : cData->layers)
                    if (layer.handle == target)
                        ++matches;
                if (matches != 1u)
                    return false;
                ++group330Count;
            } else {
                std::size_t matches = 0u;
                for (const DRW_LType& lineType : cData->lineTypes)
                    if (lineType.handle == target)
                        ++matches;
                if (matches != 1u)
                    return false;
                ++group331Count;
            }
        } else if (value.code() == 370) {
            if (value.type() != DRW_Variant::INTEGER || value.i_val() != -3)
                return false;
            ++group370Count;
        }
    }
    if (group330Count != 4u || group331Count != 4u || group370Count != 4u)
        return false;

    std::uint32_t controlHandle = 0u, extensionHandle = 0u;
    if (!cData->getLayerTableControlExtensionDictionary(
            controlHandle, extensionHandle)
        || controlHandle == 0u || extensionHandle == 0u)
        return false;
    const auto uniqueDictionary = [this](std::uint32_t handle)
            -> const DRW_Dictionary* {
        const DRW_Dictionary* result = nullptr;
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            if (dictionary.handle != handle)
                continue;
            if (result != nullptr)
                return nullptr;
            result = &dictionary;
        }
        return result;
    };
    const DRW_Dictionary* extension = uniqueDictionary(extensionHandle);
    if (extension == nullptr || extension->parentHandle != controlHandle
        || extension->m_entries.size() != 2u)
        return false;
    const DRW_Dictionary::Entry* statesEntry = nullptr;
    const DRW_Dictionary::Entry* filtersEntry = nullptr;
    for (const DRW_Dictionary::Entry& entry : extension->m_entries) {
        if (entry.m_name == "ACAD_LAYERSTATES")
            statesEntry = &entry;
        else if (entry.m_name == "ACAD_LAYERFILTERS")
            filtersEntry = &entry;
        else
            return false;
    }
    if (statesEntry == nullptr || filtersEntry == nullptr)
        return false;
    const DRW_Dictionary* states = uniqueDictionary(statesEntry->m_handle);
    const DRW_Dictionary* filters = uniqueDictionary(filtersEntry->m_handle);
    return states != nullptr && filters != nullptr
        && states->parentHandle == extensionHandle
        && states->reactorHandles.size() == 1u
        && states->reactorHandles.front() == extensionHandle
        && states->hardOwner == 0 && states->m_entries.size() == 1u
        && states->m_entries.front().m_name == "ACAD_VIEWS_default"
        && states->m_entries.front().m_handle == record.handle
        && record.parentHandle == states->handle
        && filters->parentHandle == extensionHandle
        && filters->reactorHandles.size() == 1u
        && filters->reactorHandles.front() == extensionHandle
        && filters->hardOwner == 0 && filters->m_entries.empty();
}

bool dx_iface::prepareDxfMaterialSources(DRW::Version version,bool binary) {
    if (!cData || cData->sourceFormat != dx_source_format::DXF) return true;
    // Sparse bodies require exact immutable source and graph reconciliation;
    // unsupported sparse profiles remain refused by the body reconciler.
    m_dxfMaterialWriteRequired = true;
    if (cData->materials.empty() && cData->rawMaterialObjects.empty()) return true;
    if (cData->m_materialBodyBaselines.size()!=cData->rawMaterialObjects.size()) return false;
    if (cData->materials.size() > kMaxAdapterMaterialRecords
        || cData->rawMaterialObjects.size() > kMaxAdapterMaterialRecords) return false;
    std::size_t bytes = 0u, groups = 0u;
    // Reserve a conservative logical allowance before copying either the live
    // or immutable body: decoded models, escaped text, canonical fields, slot
    // maps and the output overlay coexist. This is not an RSS measurement.
    for (const auto& raw : cData->rawMaterialObjects) {
        std::size_t retained = 0u, baselineBytes=0u;
        const auto baseline=cData->m_materialBodyBaselines.find(raw.handle);
        if (raw.groups.size() > kMaxAdapterMaterialRawGroups - groups
            || !estimateRawDxfObjectBytes(raw, retained)
            || baseline==cData->m_materialBodyBaselines.end()||!baseline->second
            || !estimateRawDxfObjectBytes(*baseline->second,baselineBytes)
            || !addAssociativeRetainedBytes(baselineBytes,retained)
            || retained > (kMaxAdapterMaterialRetainedBytes - bytes)/64u) return false;
        groups += raw.groups.size(); bytes += 64u*retained;
        for (const auto& value : raw.groups)
            if (value.type() != DRW_Variant::STRING && value.type() != DRW_Variant::INTEGER
                && value.type() != DRW_Variant::INTEGER64 && value.type() != DRW_Variant::DOUBLE) return false;
    }
    for (const auto& material : cData->materials) {
        std::size_t retained = 0u;
        if (!estimateMaterialTypedBytes(material, retained)
            || retained > (kMaxAdapterMaterialRetainedBytes - bytes)/64u) return false;
        bytes += 64u*retained;
    }
    if (cData->dictionaries.size() > kMaxAdapterDictionaryTypedRecords
        || cData->namedObjectDictionary.m_entries.size() > DRW_Dictionary::kMaxEntries) return false;
    // Bound the candidate dictionary/name copies before configure normalizes
    // keys or copies its selected dictionary. No admission relies on stale
    // caller-editable capture byte counters.
    std::size_t dictionaryBytes = 0u, slots = 0u;
    if (!estimateDictionaryTypedBytes(cData->namedObjectDictionary, dictionaryBytes, slots)
        || dictionaryBytes > kMaxAdapterMaterialRetainedBytes - bytes) return false;
    for (const auto& dictionary : cData->dictionaries) {
        std::size_t retained = 0u;
        if (dictionary.m_entries.size() > DRW_Dictionary::kMaxEntries
            || !estimateDictionaryTypedBytes(dictionary, retained, slots)
            || retained > kMaxAdapterMaterialRetainedBytes - bytes - dictionaryBytes) return false;
        dictionaryBytes += retained;
    }
    try {
        std::unordered_map<std::uint32_t, const DRW_Material*> typed;
        for (const auto& material : cData->materials) typed.emplace(material.handle, &material);
        std::map<std::uint32_t,UTF8STRING> names;
        m_dxfMaterialWriteSources.reserve(cData->rawMaterialObjects.size());
        for (const auto& raw : cData->rawMaterialObjects) {
            const auto found = typed.find(raw.handle);
            if (found == typed.end()) return false;
            const auto& material = *found->second;
            unsigned depth = 0u, reactors = 0u, extensions = 0u;
            std::size_t links = 0u;
            std::string_view application;
            for (const auto& group : raw.groups) {
                if (group.code() == 100 && depth == 0u) break;
                if (group.code() == 102) {
                    if (group.type() != DRW_Variant::STRING || !group.c_str()) return false;
                    const std::string_view marker(group.c_str());
                    if (!marker.empty() && marker.front() == '{') {
                        if (depth++ == 0u) {
                            application = marker.substr(1); links = 0u;
                            if (application == "ACAD_REACTORS" && ++reactors != 1u) return false;
                            if (application == "ACAD_XDICTIONARY" && ++extensions != 1u) return false;
                        } else if (application == "ACAD_REACTORS" || application == "ACAD_XDICTIONARY") return false;
                    } else if (marker == "}" && depth) {
                        if (--depth == 0u && ((application == "ACAD_REACTORS" && links != material.reactorHandles.size())
                            || (application == "ACAD_XDICTIONARY" && links != 1u))) return false;
                    } else return false;
                } else if (depth && (application == "ACAD_REACTORS" || application == "ACAD_XDICTIONARY")) {
                    std::uint64_t handle = 0u;
                    if (depth != 1u || !dx_standard_output::handleValue(group, handle)) return false;
                    if (application == "ACAD_REACTORS") {
                        if (group.code() != 330 || links >= material.reactorHandles.size()
                            || handle != material.reactorHandles[links++]) return false;
                    } else if (group.code() != 360 || links++ || !material.xDictHandle || handle != material.xDictHandle) return false;
                }
            }
            if (depth || (!reactors && !material.reactorHandles.empty()) || (!extensions && material.xDictHandle)) return false;
            const auto baseline=cData->m_materialBodyBaselines.find(raw.handle);
            if(baseline==cData->m_materialBodyBaselines.end()||!baseline->second
                ||baseline->second->m_version!=version||material.hasDwgRawData())return false;
            DxfMaterialWriteSource plan;plan.baseline=baseline->second;plan.raw=raw;plan.common=material;
            if(!dx_material_body::reconcile(*plan.baseline,raw,material,plan.output,plan.outputName,binary,
                [](const DRW_Material& original,const DRW_Material& current,DRW::Version sourceVersion) {
                    return standardDwgCommonEqual(original,current,sourceVersion);
                }))return false;
            if(!names.emplace(raw.handle,plan.outputName).second)return false;
            m_dxfMaterialWriteSources.push_back(std::move(plan));
        }
        std::vector<std::pair<std::string, std::string>> roots;
        std::vector<std::uint32_t> handles;
        std::string failure;
        if (!configureDxfMaterialDictionary(*cData, version, m_dxfMaterialWriteDictionaries,
                roots, handles, failure, &names)) return false;
        for (const auto& dictionary : m_dxfMaterialWriteDictionaries) {
            std::size_t retained = 0u, slots = 0u;
            if (!estimateDictionaryTypedBytes(dictionary, retained, slots)
                || retained > kMaxAdapterMaterialRetainedBytes - bytes) return false;
            bytes += retained;
        }
        m_dxfMaterialWriteReceipt = cData->materialImport;
        return true;
    } catch (...) { return false; }
}

bool dx_iface::writeDxfMaterialSource(std::uint32_t handle) {
    if(!dxfW||!hasUnchangedDxfMaterialSources())return false;
    for(auto& source:m_dxfMaterialWriteSources)if(source.raw.handle==handle)
        return dxfW->writeRawDxfObject(&source.output);
    return false;
}

namespace {
constexpr std::array<int,5> scaleBodyCodes{{70,300,140,141,290}};
constexpr std::size_t noScaleSlot = (std::numeric_limits<std::size_t>::max)();

bool chargeNamedResourceBytes(std::size_t& bytes,std::size_t amount) noexcept {
    if (bytes>kMaxAdapterRawNamedResourceRetainedBytes
        || amount>(kMaxAdapterRawNamedResourceRetainedBytes-bytes)/64u) return false;
    bytes+=64u*amount; return true;
}

// Common output proof for named resource bodies. Each family owns its grammar
// and semantic projection; dictionary/key/handle admission is shared once.
template<class State,class Sources,class Visitor>
bool inspectNamedResourceOutput(dxfRW& writer,const dxfRW::DxfObjectsWriteView& view,
        const State& state,const Sources& sources,std::string_view family,Visitor&& visit) {
    if (view.version!=state.version || view.binary!=state.binary
        || (view.version>=DRW::AC1021 ? std::string_view("UTF-8") : view.codePage)!=state.codePage) return false;
    std::map<std::uint32_t,const typename Sources::mapped_type*> expected;
    for (const auto& row:sources)
        if (!expected.emplace(writer.remapHandle(row.first),&row.second).second) return false;
    std::map<std::uint32_t,const DRW_Dictionary*> owners;
    for (const auto& row:sources) {
        const auto owner=state.dictionaries.find(row.second.raw.parentHandle);
        if (owner==state.dictionaries.end()) return false;
        owners.emplace(writer.remapHandle(owner->first),&owner->second);
    }
    const auto map=[&writer,&state,family](std::uint32_t key,std::uint32_t& actual) {
        actual=writer.remapHandle(key);
        const auto* context=writer.getWritingContext();
        if (!context || context->ambiguousSourceHandles.count(key)) return false;
        // A dictionary's parent can be a successfully emitted table row.
        // remapHandle alone only knows structural/block replacements.
        bool bound=actual!=key;
        if (family=="MLEADERSTYLE" && state.owner!=nullptr) {
            const DRW_Block_Record* sourceBlockRecord=nullptr;
            for (const DRW_Block_Record& record:state.owner->blockRecords) {
                if (record.handle!=key) continue;
                if (sourceBlockRecord!=nullptr) return false;
                sourceBlockRecord=&record;
            }
            if (sourceBlockRecord!=nullptr) {
                const std::string blockNameKey =
                    layoutSymbolKey(sourceBlockRecord->name);
                if (blockNameKey == "*MODEL_SPACE")
                    actual=DRW::DxfModelSpaceBlockRecordHandle;
                else if (blockNameKey == "*PAPER_SPACE")
                    actual=DRW::DxfPaperSpaceBlockRecordHandle;
                else
                    actual=writer.getBlockRecordHandleToWrite(
                        sourceBlockRecord->name);
                if (actual==0u || actual==DRW::NoHandle) return false;
                bound=true;
            }
        }
        for (const auto* aliases:{&context->sourceHandleToWrittenTableMap,
                &context->sourceHandleToWrittenObjectMap,&context->sourceHandleToMintedMap}) {
            const auto found=aliases->find(key);
            if (found==aliases->end()) continue;
            if (bound && actual!=found->second) return false;
            actual=found->second; bound=true;
        }
        return key==0u || (actual!=0u && actual!=DRW::NoHandle);
    };
    std::unordered_set<std::uint32_t> seen,seenOwners; bool namesMatch=true;
    const bool good=dx_standard_output::inspectSelected(view,[&](std::string_view name,std::uint32_t handle) {
        if ((expected.count(handle) && !asciiIdentifierEquals(name,family))
            || (owners.count(handle) && !asciiIdentifierEquals(name,"DICTIONARY"))) namesMatch=false;
        return expected.count(handle)!=0u || owners.count(handle)!=0u;
    },[&](const auto& shape,std::string_view body) {
        if (owners.count(shape.handle)) {
            if (!seenOwners.insert(shape.handle).second) return false;
            const auto& source=*owners.at(shape.handle);
            dx_standard_output::Decoder decoder(view);
            return decoder.decodeRecord<DRW_Dictionary>(body,[&](const auto& actual) {
                std::uint32_t parent=0u;
                if (!map(source.parentHandle,parent) || actual.parentHandle!=parent
                    || actual.hardOwner!=source.hardOwner || actual.cloning!=source.cloning) return false;
                std::unordered_map<UTF8STRING,const DRW_Dictionary::Entry*> entries;
                for (const auto& entry:actual.m_entries)
                    if (!entries.emplace(entry.m_name,&entry).second) return false;
                std::size_t bindings=0u;
                for (const auto& entry:source.m_entries) if (sources.count(entry.m_handle)) {
                    const auto found=entries.find(entry.m_name);
                    using Role=DRW_Dictionary::Entry::DxfHandleCode;
                    const auto role=entry.m_dxfHandleCode==Role::Unspecified
                        ? (source.hardOwner ? Role::HardOwner : Role::SoftOwner) : entry.m_dxfHandleCode;
                    if (found==entries.end() || found->second->m_handle!=writer.remapHandle(entry.m_handle)
                        || found->second->m_dxfHandleCode!=role) return false;
                    ++bindings;
                }
                return bindings!=0u;
            });
        }
        if (!seen.insert(shape.handle).second) return false;
        const auto& source=*expected.at(shape.handle);
        return dx_standard_output::rawScalarTransportEqual(
                   source.output.groups,body,view,map,false,
                   DRW::kMaxDxfBinaryPayloadBytes,false,
                   dx_standard_output::RawHandleTransport::ObjectScopes)
            && visit(source,body);
    });
    return good && namesMatch && seen.size()==expected.size() && seenOwners.size()==owners.size();
}

bool scaleFieldsEqual(const DRW_Scale& a, const DRW_Scale& b) noexcept {
    return a.flag == b.flag && a.name == b.name
        && retainedDoubleEqual(a.paperUnits,b.paperUnits)
        && retainedDoubleEqual(a.drawingUnits,b.drawingUnits)
        && a.isUnitScale == b.isUnitScale;
}

// Exact staged SCALE field and handle-role transport, shared by the existing
// output inspector and source-bound dependency-view controls.
template <class Mapper>
bool scaleRawTransportEqual(const DRW_Scale& model, std::string_view body,
        const dxfRW::DxfObjectsWriteView& view, Mapper& map) {
    if (model.reactorHandles.size() != 1u) return false;
    DRW_RawDxfObject expected;
    expected.groups.emplace_back(5, proxyHandleString(model.handle));
    expected.groups.emplace_back(102, "{ACAD_REACTORS");
    expected.groups.emplace_back(330, proxyHandleString(model.reactorHandles.front()));
    expected.groups.emplace_back(102, "}");
    expected.groups.emplace_back(330, proxyHandleString(model.parentHandle));
    expected.groups.emplace_back(100, "AcDbScale");
    expected.groups.emplace_back(70, static_cast<std::int32_t>(model.flag));
    expected.groups.emplace_back(300, model.name);
    expected.groups.emplace_back(140, model.paperUnits);
    expected.groups.emplace_back(141, model.drawingUnits);
    expected.groups.emplace_back(290, model.isUnitScale ? 1 : 0);
    return dx_standard_output::rawScalarTransportEqual(expected.groups, body,
        view, map, false, DRW::kMaxDxfBinaryPayloadBytes, false,
        dx_standard_output::RawHandleTransport::ObjectScopes);
}

// Known roles belong only to AcDbScale, not application payloads, another
// subclass or XDATA. Validate physical widths before the owning parser can
// narrow a short or collapse a Boolean. Unknown fields retain their order.
bool scaleBodySlots(const DRW_RawDxfObject& raw,
        std::array<std::size_t,5>& slots, std::size_t& bodyEnd) {
    slots.fill(noScaleSlot);
    bodyEnd=raw.groups.size();
    unsigned depth=0u, markers=0u;
    bool body=false, xdata=false;
    for (std::size_t i=0u;i<raw.groups.size();++i) {
        const auto& field=raw.groups[i]; const int code=field.code();
        if (code==102) {
            if (field.type()!=DRW_Variant::STRING || !field.content.s) return false;
            if (*field.content.s=="}") { if (!depth) return false; --depth; }
            else if (!field.content.s->empty() && field.content.s->front()=='{') {
                if (++depth>DRW::kMaxDxfApplicationGroupNesting) return false;
            } else return false;
            continue;
        }
        if (depth) continue;
        if (code>=1000) { if (!xdata) bodyEnd=(std::min)(bodyEnd,i); xdata=true; body=false; continue; }
        if (xdata) return false;
        if (code==100) {
            if (field.type()!=DRW_Variant::STRING || !field.content.s) return false;
            if (body) bodyEnd=(std::min)(bodyEnd,i);
            body=*field.content.s=="AcDbScale";
            if (body && ++markers!=1u) return false;
            continue;
        }
        const auto found=std::find(scaleBodyCodes.begin(),scaleBodyCodes.end(),code);
        if (found==scaleBodyCodes.end()) continue;
        const auto role=static_cast<std::size_t>(found-scaleBodyCodes.begin());
        if (!body || slots[role]!=noScaleSlot) return false;
        slots[role]=i;
        if (code==300) {
            if (field.type()!=DRW_Variant::STRING || !field.content.s) return false;
        } else if (code==140 || code==141) {
            if (field.type()!=DRW_Variant::DOUBLE || !std::isfinite(field.d_val())
                || field.d_val()<=0.0) return false;
        } else {
            if (field.type()!=DRW_Variant::INTEGER) return false;
            const auto n=field.i_val();
            if (code==290 ? n<0 || n>1 : n<INT16_MIN || n>UINT16_MAX) return false;
        }
    }
    return depth==0u && markers==1u;
}

template<class Context> bool decodeScaleBody(const DRW_RawDxfObject& raw,
        const Context& context, DRW_Scale& result,
        std::array<std::size_t,5>& slots, std::size_t& bodyEnd) {
    if (!scaleBodySlots(raw,slots,bodyEnd)
        || !dx_material_body::decodeRecord(raw,result,!raw.hasRawValues,
            context.codePage,context.encoding,context.policy,context.compatibility)) return false;
    // A base-parser field in an extension must not masquerade as a body edit.
    // Compare its interpretation with only the physically admitted body roles.
    DRW_RawDxfObject selected; selected.m_version=raw.m_version;
    selected.hasRawValues=raw.hasRawValues;
    for (const auto slot:slots) if (slot!=noScaleSlot) selected.groups.push_back(raw.groups[slot]);
    DRW_Scale payload;
    return dx_material_body::decodeRecord(selected,payload,!raw.hasRawValues,
            context.codePage,context.encoding,context.policy,context.compatibility)
        && scaleFieldsEqual(result,payload);
}
} // namespace

bool dx_iface::prepareDwgDictionaryVars(DRW::Version version, bool binary,
                                       bool debug) noexcept {
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "DICTIONARYVAR DWG source snapshot rejected: "
                      << reason << '\n';
        return false;
    };
    m_dwgDictionaryVarOutputSources.clear();
    m_dwgDictionaryVarOutputDictionaries.clear();
    m_dwgDictionaryVarOutputOwner = nullptr;
    m_dwgDictionaryVarOutputGeneration = 0u;
    m_dwgDictionaryVarOutputVersion = DRW::UNKNOWNV;
    m_dwgDictionaryVarTargetVersion = DRW::UNKNOWNV;
    m_dwgDictionaryVarOutputBinary = false;
    m_dwgDictionaryVarsInspected = false;
    m_dwgDictionaryVarOutputBytes = 0u;
    if (cData == nullptr)
        return reject("no source container");
    if (cData->sourceFormat != dx_source_format::DWG
        || (cData->sourceVersion != DRW::AC1014
            && cData->sourceVersion != DRW::AC1018
            && cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024))
        return true;
    if (cData->dictionaryVars.empty()
        && m_extensionDictionaryVarHandles.empty())
        return true;
    const DRW::Version expectedTargetVersion =
        cData->sourceVersion == DRW::AC1014 ? DRW::AC1014
            : cData->sourceVersion == DRW::AC1021 ? DRW::AC1021 : DRW::AC1024;
    if (debug)
        std::cerr << "DICTIONARYVAR source gate details: source-version="
                  << static_cast<int>(cData->sourceVersion)
                  << " requested-version=" << static_cast<int>(version)
                  << " expected-version="
                  << static_cast<int>(expectedTargetVersion)
                  << " one-import="
                  << cData->hasSingleSuccessfulNamedResourceImport()
                  << " has-nod=" << cData->hasNamedObjectDictionary
                  << " records=" << cData->dictionaryVars.size()
                  << " selected=" << m_extensionDictionaryVarHandles.size()
                  << '\n';
    if (version != expectedTargetVersion
        || !cData->hasSingleSuccessfulNamedResourceImport()
        || !cData->hasNamedObjectDictionary
        || cData->dictionaryVars.empty()
        || m_extensionDictionaryVarHandles.size()
            != cData->dictionaryVars.size())
        return reject("version, import receipt, root, or selected-count gate");

    try {
        const DRW_Dictionary& nod = cData->namedObjectDictionary;
        if (nod.handle == 0u || nod.handle == DRW::NoHandle
            || !nod.hasCompleteDwgEntries())
            return reject("NOD handle or complete membership is invalid");
        const DRW_Dictionary::Entry* rootEntry = nullptr;
        const char* variableRootName = cData->sourceVersion == DRW::AC1014
            ? "ACDBVARIABLEDICTIONARY" : "AcDbVariableDictionary";
        for (const DRW_Dictionary::Entry& entry : nod.m_entries) {
            if (entry.m_name != variableRootName)
                continue;
            if (rootEntry != nullptr)
                return reject("AcDbVariableDictionary NOD key is duplicated");
            rootEntry = &entry;
        }
        if (rootEntry == nullptr || rootEntry->m_handle == 0u
            || rootEntry->m_handle == DRW::NoHandle)
            return reject("AcDbVariableDictionary NOD target is invalid");

        const DRW_Dictionary* owner = nullptr;
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            if (dictionary.handle != rootEntry->m_handle)
                continue;
            if (owner != nullptr)
                return reject("AcDbVariableDictionary owner handle is ambiguous");
            owner = &dictionary;
        }
        if (owner == nullptr || owner->parentHandle != nod.handle
            || owner->flags != 0 || !owner->hasCompleteDwgEntries()
            || owner->hasDataStorageBinaryData()
            || !owner->pendingAppIdResolutions.empty()
            || !owner->pendingLayerRefResolutions.empty())
            return reject("AcDbVariableDictionary owner or entry profile is incomplete");

        const DRW_Dictionary::Entry* customRoot = nullptr;
        if (cData->sourceVersion == DRW::AC1024) {
            for (const DRW_Dictionary::Entry& entry : nod.m_entries) {
                if (entry.m_name != "EZDXF_META")
                    continue;
                if (customRoot != nullptr)
                    return reject("EZDXF_META NOD key is duplicated");
                customRoot = &entry;
            }
        }
        const DRW_Dictionary* customOwner = nullptr;
        if (customRoot != nullptr) {
            for (const DRW_Dictionary& dictionary : cData->dictionaries) {
                if (dictionary.handle != customRoot->m_handle)
                    continue;
                if (customOwner != nullptr)
                    return reject("EZDXF_META owner handle is ambiguous");
                customOwner = &dictionary;
            }
            if (customOwner == nullptr || customOwner->handle == 0u
                || customOwner->handle == DRW::NoHandle
                || customOwner->handle == owner->handle
                || customOwner->parentHandle != nod.handle
                || customOwner->flags != 0 || customOwner->hardOwner != 1
                || customOwner->cloning != 1
                || !customOwner->hasCompleteDwgEntries()
                || customOwner->m_entries.size() != 2u
                || customOwner->reactorCount() != 0u
                || !customOwner->reactorHandles.empty()
                || customOwner->xDictHandle != 0u
                || customOwner->hasDataStorageBinaryData()
                || !customOwner->extData.empty() || !customOwner->appData.empty()
                || !customOwner->pendingAppIdResolutions.empty()
                || !customOwner->pendingLayerRefResolutions.empty())
                return reject("EZDXF_META owner is outside the witnessed profile");
            std::set<UTF8STRING> keys;
            for (const DRW_Dictionary::Entry& entry : customOwner->m_entries)
                keys.insert(entry.m_name);
            if (keys != std::set<UTF8STRING>{"CREATED_BY_EZDXF", "WRITTEN_BY_EZDXF"})
                return reject("EZDXF_META keys are outside the witnessed profile");
        }
        if (owner->m_entries.size()
                + (customOwner == nullptr ? 0u : customOwner->m_entries.size())
            != cData->dictionaryVars.size())
            return reject("rooted variable dictionary entry count is incomplete");
        for (const DRW_Dictionary::Entry& entry : nod.m_entries)
            if ((entry.m_handle == owner->handle
                    && entry.m_name != variableRootName)
                || (customOwner != nullptr && entry.m_handle == customOwner->handle
                    && entry.m_name != "EZDXF_META"))
                return reject("variable dictionary target is aliased from the NOD");

        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionDictionaryVarHandles.size());
        for (const std::uint32_t handle : m_extensionDictionaryVarHandles)
            if (handle == 0u || handle == DRW::NoHandle
                || !selected.insert(handle).second)
                return reject("selected DICTIONARYVAR handles are invalid or duplicated");

        std::unordered_set<std::uint32_t> ownerTargets;
        std::unordered_set<UTF8STRING> ownerKeys;
        std::unordered_map<std::uint32_t, std::uint32_t> targetOwners;
        ownerTargets.reserve(owner->m_entries.size());
        ownerKeys.reserve(owner->m_entries.size());
        for (const DRW_Dictionary::Entry& entry : owner->m_entries) {
            if (entry.m_handle == 0u || entry.m_handle == DRW::NoHandle
                || entry.m_name.empty()
                || !ownerTargets.insert(entry.m_handle).second
                || !ownerKeys.insert(entry.m_name).second)
                return reject("owner keys or target identities are invalid");
            targetOwners.emplace(entry.m_handle, owner->handle);
        }
        if (customOwner != nullptr)
            for (const DRW_Dictionary::Entry& entry : customOwner->m_entries) {
                if (entry.m_handle == 0u || entry.m_handle == DRW::NoHandle
                    || !ownerTargets.insert(entry.m_handle).second)
                    return reject("custom owner target identities are invalid or duplicated");
                targetOwners.emplace(entry.m_handle, customOwner->handle);
            }

        std::size_t retainedBytes = 0u;
        for (const DRW_DictionaryVar& value : cData->dictionaryVars) {
            if (selected.erase(value.handle) != 1u
                || !ownerTargets.count(value.handle)
                || targetOwners.at(value.handle) != value.parentHandle)
                return reject("source identity is not selected by the rooted owner graph");
            const bool custom = customOwner != nullptr
                && value.parentHandle == customOwner->handle;
            if (value.tType != DRW::DICTIONARYVAR
                || (!custom && value.parentHandle != owner->handle)
                || !value.hasDwgCommonLinkTail()
                || (custom && (value.reactorCount() != 0
                    || !value.reactorHandles.empty() || value.m_schema != 0))
                || (!custom && (value.reactorCount() != 1
                    || value.reactorHandles.size() != 1u
                    || value.reactorHandles.front() != owner->handle))
                || value.xDictHandle != 0u
                || value.hasDataStorageBinaryData()
                || !value.appData.empty() || !value.extData.empty()
                || !value.pendingAppIdResolutions.empty()
                || !value.pendingLayerRefResolutions.empty()
                || value.m_schema < 0 || value.m_schema > 255)
                return reject("source record common links or typed fields are outside the admitted profile");
            std::size_t estimated = 0u;
            if (!estimateNamedResourceTypedBytes(value, estimated)
                || estimated > kMaxAdapterNamedResourceTypedRetainedBytes
                    - retainedBytes
                || !m_dwgDictionaryVarOutputSources.emplace(
                    value.handle,
                    DwgDictionaryVarOutputSource{value}).second)
                return reject("typed source snapshot exceeds bounds or aliases");
            retainedBytes += estimated;
        }
        for (const auto& source : m_dwgDictionaryVarOutputSources)
            ownerTargets.erase(source.first);
        if (!selected.empty() || !ownerTargets.empty())
            return reject("rooted owner set is not exactly the selected source set");
        std::size_t dictionaryItems = 0u;
        std::vector<const DRW_Dictionary*> sourceDictionaries{&nod, owner};
        if (customOwner != nullptr)
            sourceDictionaries.push_back(customOwner);
        for (const DRW_Dictionary* dictionary : sourceDictionaries) {
            std::size_t estimated = 0u, items = 0u;
            if (!estimateDictionaryTypedBytes(*dictionary, estimated, items)
                || estimated > kMaxAdapterNamedResourceTypedRetainedBytes
                    - retainedBytes
                || items > kMaxAdapterNamedResourceTypedRecords
                    - dictionaryItems
                || !m_dwgDictionaryVarOutputDictionaries.emplace(
                    dictionary->handle, *dictionary).second)
                return reject("NOD/owner dictionary snapshot exceeds bounds or aliases");
            retainedBytes += estimated;
            dictionaryItems += items;
        }
        if (m_dwgDictionaryVarOutputSources.size()
                != cData->dictionaryVars.size()
            || m_dwgDictionaryVarOutputDictionaries.size() != sourceDictionaries.size()
            || dictionaryItems > kMaxAdapterNamedResourceTypedRecords)
            return reject("source or dictionary snapshot set is incomplete");
        m_dwgDictionaryVarOutputOwner = cData;
        m_dwgDictionaryVarOutputGeneration = cData->importGeneration;
        m_dwgDictionaryVarOutputVersion = cData->sourceVersion;
        m_dwgDictionaryVarTargetVersion = version;
        m_dwgDictionaryVarOutputBinary = binary;
        m_dwgDictionaryVarOutputBytes = retainedBytes;
        return hasUnchangedDwgDictionaryVars()
            || reject("source changed while DICTIONARYVAR snapshot was prepared");
    } catch (...) {
        m_dwgDictionaryVarOutputSources.clear();
        m_dwgDictionaryVarOutputDictionaries.clear();
        m_dwgDictionaryVarOutputOwner = nullptr;
        m_dwgDictionaryVarOutputBytes = 0u;
        return reject("allocation or source validation exception");
    }
}

bool dx_iface::hasUnchangedDwgDictionaryVars() const noexcept {
    const DRW::Version sourceVersion = cData != nullptr
        ? cData->sourceVersion : DRW::UNKNOWNV;
    if (m_dwgDictionaryVarOutputSources.empty())
        return m_dwgDictionaryVarOutputOwner == nullptr
            && m_dwgDictionaryVarOutputDictionaries.empty()
            && m_dwgDictionaryVarOutputBytes == 0u;
    if (cData == nullptr || m_dwgDictionaryVarOutputOwner != cData
        || m_dwgDictionaryVarOutputGeneration != cData->importGeneration
        || (sourceVersion != DRW::AC1014
            && sourceVersion != DRW::AC1018
            && sourceVersion != DRW::AC1021
            && sourceVersion != DRW::AC1024)
        || m_dwgDictionaryVarOutputVersion != sourceVersion
        || m_dwgDictionaryVarTargetVersion
            != (sourceVersion == DRW::AC1014 ? DRW::AC1014
                : sourceVersion == DRW::AC1021 ? DRW::AC1021 : DRW::AC1024)
        || m_dwgDictionaryVarOutputBytes
            > kMaxAdapterNamedResourceTypedRetainedBytes
        || cData->sourceFormat != dx_source_format::DWG
        || !cData->hasSingleSuccessfulNamedResourceImport()
        || !cData->hasNamedObjectDictionary
        || cData->dictionaryVars.size()
            != m_dwgDictionaryVarOutputSources.size()
        || m_extensionDictionaryVarHandles.size()
            != m_dwgDictionaryVarOutputSources.size()
        || (m_dwgDictionaryVarOutputDictionaries.size() != 2u
            && (sourceVersion != DRW::AC1024
                || m_dwgDictionaryVarOutputDictionaries.size() != 3u)))
        return false;
    try {
        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionDictionaryVarHandles.size());
        for (const std::uint32_t handle : m_extensionDictionaryVarHandles)
            if (!selected.insert(handle).second
                || m_dwgDictionaryVarOutputSources.count(handle) != 1u)
                return false;
        std::unordered_set<std::uint32_t> observed;
        observed.reserve(cData->dictionaryVars.size());
        for (const DRW_DictionaryVar& current : cData->dictionaryVars) {
            const auto source = m_dwgDictionaryVarOutputSources.find(
                current.handle);
            if (source == m_dwgDictionaryVarOutputSources.end()
                || !observed.insert(current.handle).second
                || !standardDwgCommonEqual(source->second.model, current,
                                            sourceVersion)
                || source->second.model.m_schema != current.m_schema
                || source->second.model.m_value != current.m_value)
                return false;
        }
        const auto dictionaryUnchanged = [this, sourceVersion](
                const DRW_Dictionary& current) {
            const auto source = m_dwgDictionaryVarOutputDictionaries.find(
                current.handle);
            return source != m_dwgDictionaryVarOutputDictionaries.end()
                && standardDwgModelsEqual(source->second, current,
                    sourceVersion, dwgObjType::DICTIONARY);
        };
        if (observed.size() != m_dwgDictionaryVarOutputSources.size()
            || selected.size() != m_dwgDictionaryVarOutputSources.size()
            || !dictionaryUnchanged(cData->namedObjectDictionary))
            return false;
        std::size_t foundDictionaries = 1u;
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            if (m_dwgDictionaryVarOutputDictionaries.count(
                    dictionary.handle) == 0u)
                continue;
            if (!dictionaryUnchanged(dictionary))
                return false;
            ++foundDictionaries;
        }
        if (foundDictionaries != m_dwgDictionaryVarOutputDictionaries.size())
            return false;

        if (sourceVersion == DRW::AC1014) {
            if (m_dwgDictionaryVarOutputDictionaries.size() != 2u
                || m_dwgDictionaryVarOutputSources.size() != 1u
                || cData->dwgReadOutcome.opaqueSourceCaptureFailed
                || !cData->hasCompleteDwgDictionaryEntry(
                    0xcu, "ACDBVARIABLEDICTIONARY", 0x22u)
                || !cData->hasCompleteDwgDictionaryEntry(0x22u, "DIMADEC", 0x23u))
                return false;
            const auto nod = m_dwgDictionaryVarOutputDictionaries.find(0xcu);
            const auto owner = m_dwgDictionaryVarOutputDictionaries.find(0x22u);
            const auto variable = m_dwgDictionaryVarOutputSources.find(0x23u);
            if (nod == m_dwgDictionaryVarOutputDictionaries.end()
                || owner == m_dwgDictionaryVarOutputDictionaries.end()
                || variable == m_dwgDictionaryVarOutputSources.end())
                return false;
            const auto generation = cData->importGeneration;
            const dx_data::StandardDwgFrameKey nodKey{generation, 0xcu};
            const dx_data::StandardDwgFrameKey ownerKey{generation, 0x22u};
            const dx_data::StandardDwgFrameKey variableKey{generation, 0x23u};
            const auto nodFrame = cData->m_standardDwgObjectFrames.find(nodKey);
            const auto ownerFrame = cData->m_standardDwgObjectFrames.find(ownerKey);
            const auto variableFrame = cData->m_opaqueDwgSourceFrames.find(variableKey);
            if (nodFrame == cData->m_standardDwgObjectFrames.end()
                || ownerFrame == cData->m_standardDwgObjectFrames.end()
                || variableFrame == cData->m_opaqueDwgSourceFrames.end()
                || cData->m_opaqueDwgSourceFrameIdentities.count(nodKey) != 1u
                || cData->m_opaqueDwgSourceFrameIdentities.count(ownerKey) != 1u
                || cData->m_opaqueDwgSourceFrameIdentities.count(variableKey) != 1u
                || !nodFrame->second.typedBaseline || !ownerFrame->second.typedBaseline
                || !nodFrame->second.payloadMatched || !ownerFrame->second.payloadMatched
                || !standardDwgModelsEqual(*nodFrame->second.typedBaseline, nod->second,
                                           sourceVersion, dwgObjType::DICTIONARY)
                || !standardDwgModelsEqual(*ownerFrame->second.typedBaseline, owner->second,
                                           sourceVersion, dwgObjType::DICTIONARY))
                return false;
            return dx_ac1014_dictionaryvar_wire::dictionary(nodFrame->second.raw,
                                                            nod->second, true)
                && dx_ac1014_dictionaryvar_wire::dictionary(ownerFrame->second.raw,
                                                            owner->second, false)
                && dx_ac1014_dictionaryvar_wire::variable(variableFrame->second,
                                                          variable->second.model);
        }

        // Only the exact witnessed AC1024 variable dictionary uses this wire
        // proof. Select it from the frozen typed graph so changing or removing
        // retained bytes during the transaction cannot bypass the recheck.
        const auto owner = m_dwgDictionaryVarOutputDictionaries.find(0x66u);
        if (sourceVersion != DRW::AC1024 || cData->namedObjectDictionary.handle != 0xCu
            || m_dwgDictionaryVarOutputDictionaries.size() != 2u
            || m_dwgDictionaryVarOutputSources.size() != 7u
            || owner == m_dwgDictionaryVarOutputDictionaries.end()
            || !dx_ac1024_dictionaryvar_wire::matchesProfile(owner->second)
            || !std::all_of(m_dwgDictionaryVarOutputSources.begin(),
                m_dwgDictionaryVarOutputSources.end(), [](const auto& item) {
                    return dx_ac1024_dictionaryvar_wire::matchesProfile(item.second.model);
                }))
            return true;

        const auto generation = cData->importGeneration;
        const dx_data::StandardDwgFrameKey ownerKey{generation, owner->first};
        dx_dwgDictionaryCloningSource cloning;
        if (cData->dwgReadOutcome.opaqueSourceCaptureFailed
            || !cData->hasCompleteDwgDictionaryEntry(0xCu, "AcDbVariableDictionary", owner->first)
            || !cData->getDwgDictionaryCloningSource(owner->first, cloning)
            || !cloning.currentValueMatchesBaseline
            || cData->m_opaqueDwgSourceFrameIdentities.count(ownerKey) != 1u)
            return false;

        const auto& frame = cData->m_standardDwgObjectFrames.at(ownerKey);
        if (!standardDwgModelsEqual(*frame.typedBaseline, owner->second,
                                   sourceVersion, dwgObjType::DICTIONARY)
            || !dx_ac1024_dictionaryvar_wire::observeRoot(frame.raw, owner->second))
            return false;
        for (const auto& entry : owner->second.m_entries) {
            const dx_data::StandardDwgFrameKey key{generation, entry.m_handle};
            const auto raw = cData->m_opaqueDwgSourceFrames.find(key);
            const auto value = m_dwgDictionaryVarOutputSources.find(entry.m_handle);
            if (!cData->hasCompleteDwgDictionaryEntry(owner->first, entry.m_name.c_str(), entry.m_handle)
                || cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u
                || raw == cData->m_opaqueDwgSourceFrames.end()
                || value == m_dwgDictionaryVarOutputSources.end()
                || !dx_ac1024_dictionaryvar_wire::observeVariable(raw->second, value->second.model))
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

// CTABLESTYLE stores a name, not a handle. In complete DWG exports, bind
// that name to one selected, staged TABLESTYLE and its rooted dictionary.
// The existing dictionary-variable and TABLESTYLE output inspectors prove
// their actual serialized fields and identities independently.
bool dx_iface::hasClosedDwgCurrentTableStyle() const noexcept {
    if (m_dwgDictionaryVarOutputSources.empty()) return true;
    if (!cData || !hasUnchangedDwgDictionaryVars()) return false;
    try {
        const auto nod = m_dwgDictionaryVarOutputDictionaries.find(
            cData->namedObjectDictionary.handle);
        if (nod == m_dwgDictionaryVarOutputDictionaries.end()) return false;
        const DRW_Dictionary::Entry* variableRoot = nullptr;
        for (const auto& entry : nod->second.m_entries) {
            if (layoutSymbolKey(entry.m_name) != "ACDBVARIABLEDICTIONARY") continue;
            if (variableRoot) return false;
            variableRoot = &entry;
        }
        if (!variableRoot) return false;
        const auto owner = m_dwgDictionaryVarOutputDictionaries.find(variableRoot->m_handle);
        if (owner == m_dwgDictionaryVarOutputDictionaries.end()) return false;
        const DRW_Dictionary::Entry* currentEntry = nullptr;
        for (const auto& entry : owner->second.m_entries) {
            if (layoutSymbolKey(entry.m_name) != "CTABLESTYLE") continue;
            if (currentEntry) return false;
            currentEntry = &entry;
        }
        if (!currentEntry) return true;
        const auto variable = m_dwgDictionaryVarOutputSources.find(currentEntry->m_handle);
        if (variable == m_dwgDictionaryVarOutputSources.end()
            || variable->second.model.parentHandle != owner->first
            || variable->second.model.m_value.empty()
            || m_dwgTableStyleDictionarySources.size() != 1u
            || m_dwgTableStyleOutputSources.empty()
            || !hasUnchangedDwgTableStyleOutputSources()) return false;
        const auto& dictionary = m_dwgTableStyleDictionarySources.begin()->second;
        return dx_current_tablestyle_reference::resolves(
            variable->second.model.m_value, dictionary, m_dwgTableStyleOutputSources);
    } catch (...) { return false; }
}

bool dx_iface::prepareDwgScales(DRW::Version version,
                                bool binary, bool debug) noexcept {
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "SCALE DWG source snapshot rejected: " << reason
                      << '\n';
        return false;
    };
    const auto rejectScale = [debug](std::uint32_t handle,
                                     const char* reason) {
        if (debug)
            std::cerr << "SCALE DWG source snapshot rejected at handle "
                      << proxyHandleString(handle) << ": " << reason
                      << '\n';
        return false;
    };
    m_dwgScaleOutputSources.clear();
    m_dwgScaleOutputDictionaries.clear();
    m_dwgScaleOutputOwner = nullptr;
    m_dwgScaleOutputGeneration = 0u;
    m_dwgScaleOutputVersion = DRW::UNKNOWNV;
    m_dwgScaleTargetVersion = DRW::UNKNOWNV;
    m_dwgScaleOutputBinary = false;
    m_dwgScalesInspected = false;
    m_dwgScaleOutputBytes = 0u;
    if (cData == nullptr)
        return reject("no source container");
    if (cData->sourceFormat != dx_source_format::DWG
        || (cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024))
        return true;
    if (cData->scales.empty() && m_extensionScaleHandles.empty())
        return true;
    if (version != cData->sourceVersion
        || !cData->hasSingleSuccessfulNamedResourceImport()
        || !cData->hasNamedObjectDictionary
        || !validateNamedObjectRootForExport(
            *cData, "ACAD_SCALELIST", true)
        || cData->scales.empty()
        || m_extensionScaleHandles.size() != cData->scales.size()) {
        if (debug)
            std::cerr << "SCALE DWG source snapshot gate: target="
                      << static_cast<int>(version) << " source="
                      << static_cast<int>(cData->sourceVersion)
                      << " receipt="
                      << cData->hasSingleSuccessfulNamedResourceImport()
                      << " NOD=" << cData->hasNamedObjectDictionary
                      << " root=" << validateNamedObjectRootForExport(
                             *cData, "ACAD_SCALELIST", true)
                      << " scales=" << cData->scales.size()
                      << " selected=" << m_extensionScaleHandles.size()
                      << '\n';
        return reject("version, import receipt, root, or selected-count gate");
    }

    try {
        const std::uint32_t nodHandle =
            cData->namedObjectDictionary.handle;
        if (nodHandle == 0u || nodHandle == DRW::NoHandle
            || !cData->namedObjectDictionary.hasCompleteDwgEntries())
            return reject("NOD handle or complete membership is invalid");
        const DRW_Dictionary::Entry* rootEntry = nullptr;
        for (const DRW_Dictionary::Entry& entry :
             cData->namedObjectDictionary.m_entries) {
            if (!asciiIdentifierEquals(entry.m_name, "ACAD_SCALELIST"))
                continue;
            if (rootEntry != nullptr)
                return reject("ACAD_SCALELIST NOD root is duplicated");
            rootEntry = &entry;
        }
        if (rootEntry == nullptr || rootEntry->m_handle == 0u
            || rootEntry->m_handle == DRW::NoHandle)
            return reject("ACAD_SCALELIST NOD root target is invalid");
        const DRW_Dictionary* scaleDictionary = nullptr;
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            if (dictionary.handle != rootEntry->m_handle)
                continue;
            if (scaleDictionary != nullptr)
                return reject("ACAD_SCALELIST dictionary handle is ambiguous");
            scaleDictionary = &dictionary;
        }
        if (scaleDictionary == nullptr)
            return reject("ACAD_SCALELIST dictionary is missing");
        if (scaleDictionary->parentHandle != nodHandle)
            return reject("ACAD_SCALELIST dictionary parent is not the NOD");
        if (scaleDictionary->flags != 0)
            return reject("ACAD_SCALELIST dictionary flags are unsupported");
        if (scaleDictionary->countCap)
            return reject("ACAD_SCALELIST dictionary has a capped entry count");
        if (!scaleDictionary->hasCompleteDwgEntries())
            return reject("ACAD_SCALELIST dictionary membership is incomplete");
        if (scaleDictionary->hasDataStorageBinaryData())
            return reject("ACAD_SCALELIST dictionary has DataStorage payload");
        if (!scaleDictionary->hasDwgCommonLinkTail())
            return reject("ACAD_SCALELIST dictionary common links were not validated");
        if (scaleDictionary->xDictHandle != 0u)
            return reject("ACAD_SCALELIST dictionary has an extension dictionary");
        if (!scaleDictionary->appData.empty())
            return reject("ACAD_SCALELIST dictionary has application data");
        if (!scaleDictionary->extData.empty())
            return reject("ACAD_SCALELIST dictionary has extended data");
        if (!scaleDictionary->pendingAppIdResolutions.empty())
            return reject("ACAD_SCALELIST dictionary has unresolved APPID references");
        if (!scaleDictionary->pendingLayerRefResolutions.empty())
            return reject("ACAD_SCALELIST dictionary has unresolved LAYER references");
        if (scaleDictionary->m_entries.size() != cData->scales.size())
            return reject("ACAD_SCALELIST entry count differs from typed SCALE count");

        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionScaleHandles.size());
        for (std::uint32_t handle : m_extensionScaleHandles)
            if (handle == 0u || handle == DRW::NoHandle
                || !selected.insert(handle).second)
                return reject("selected SCALE handles are invalid or duplicated");

        std::unordered_map<std::uint32_t, const DRW_Dictionary::Entry*>
            entriesByHandle;
        std::unordered_set<UTF8STRING> entryNames;
        entriesByHandle.reserve(scaleDictionary->m_entries.size());
        entryNames.reserve(scaleDictionary->m_entries.size());
        for (const DRW_Dictionary::Entry& entry :
             scaleDictionary->m_entries) {
            if (entry.m_handle == 0u || entry.m_handle == DRW::NoHandle
                || entry.m_name.empty()
                || !entriesByHandle.emplace(entry.m_handle, &entry).second
                || !entryNames.insert(entry.m_name).second)
                return reject("ACAD_SCALELIST entries are invalid or aliased");
        }

        std::size_t retainedBytes = 0u;
        for (const DRW_Scale& scale : cData->scales) {
            const auto entry = entriesByHandle.find(scale.handle);
            if (selected.erase(scale.handle) != 1u)
                return rejectScale(scale.handle,
                    "identity is not selected by the rooted output graph");
            if (entry == entriesByHandle.end())
                return rejectScale(scale.handle,
                    "source identity is absent from ACAD_SCALELIST membership");
            if (scale.tType != DRW::SCALE
                || scale.parentHandle != scaleDictionary->handle)
                return rejectScale(scale.handle,
                    "record type or owner dictionary does not match");
            if (scale.reactorCount() != 1u
                || scale.reactorHandles.size() != 1u
                || scale.reactorHandles.front() != scaleDictionary->handle)
                return rejectScale(scale.handle,
                    "reactor is not the unique ACAD_SCALELIST owner");
            if (scale.xDictHandle != 0u || scale.flags != 0
                || scale.extensionDictionaryFlag() != 1u
                || scale.hasDataStorageBinaryData()
                || scale.hasDwgCommonLinkTail()
                || !scale.appData.empty() || !scale.extData.empty()
                || !scale.pendingAppIdResolutions.empty()
                || !scale.pendingLayerRefResolutions.empty())
                return rejectScale(scale.handle,
                    "common metadata is outside the admitted writer profile");
            if (scale.flag > static_cast<std::uint16_t>(INT16_MAX))
                return rejectScale(scale.handle,
                    "flag is outside the signed DXF short profile");
            if (scale.name.empty() || !std::isfinite(scale.paperUnits)
                || !std::isfinite(scale.drawingUnits)
                || scale.paperUnits <= 0.0 || scale.drawingUnits <= 0.0)
                return rejectScale(scale.handle,
                    "name or unit fields are outside the admitted profile");
            std::size_t estimated = 0u;
            if (!estimateNamedResourceTypedBytes(scale, estimated)
                || !addAssociativeRetainedBytes(
                    sizeof(std::pair<const std::uint32_t,
                                     DwgScaleOutputSource>)
                        + 4u * sizeof(void*), estimated)
                || estimated > kMaxAdapterNamedResourceTypedRetainedBytes
                    - retainedBytes
                || !m_dwgScaleOutputSources.emplace(
                    scale.handle, DwgScaleOutputSource{scale}).second)
                return reject("SCALE source snapshot exceeds bounds or aliases");
            retainedBytes += estimated;
        }
        if (!selected.empty()
            || m_dwgScaleOutputSources.size() != cData->scales.size())
            return reject("SCALE source set is not completely rooted");

        std::size_t dictionaryItems = 0u;
        for (const DRW_Dictionary* dictionary :
             {static_cast<const DRW_Dictionary*>(
                  &cData->namedObjectDictionary),
              scaleDictionary}) {
            std::size_t estimated = 0u, items = 0u;
            if (!estimateDictionaryTypedBytes(
                    *dictionary, estimated, items)
                || !addAssociativeRetainedBytes(
                    sizeof(std::pair<const std::uint32_t,
                                     DRW_Dictionary>)
                        + 4u * sizeof(void*), estimated)
                || estimated > kMaxAdapterNamedResourceTypedRetainedBytes
                    - retainedBytes
                || items > kMaxAdapterNamedResourceTypedRecords
                    - dictionaryItems
                || !m_dwgScaleOutputDictionaries.emplace(
                    dictionary->handle, *dictionary).second)
                return reject("SCALE dictionary snapshot exceeds bounds or aliases");
            retainedBytes += estimated;
            dictionaryItems += items;
        }
        if (m_dwgScaleOutputDictionaries.size() != 2u
            || dictionaryItems > kMaxAdapterNamedResourceTypedRecords)
            return reject("NOD and SCALE dictionary snapshot set is incomplete");
        m_dwgScaleOutputOwner = cData;
        m_dwgScaleOutputGeneration = cData->importGeneration;
        m_dwgScaleOutputVersion = cData->sourceVersion;
        m_dwgScaleTargetVersion = version;
        m_dwgScaleOutputBinary = binary;
        m_dwgScaleOutputBytes = retainedBytes;
        return hasUnchangedDwgScales()
            || reject("source changed while SCALE output snapshot was prepared");
    } catch (...) {
        m_dwgScaleOutputSources.clear();
        m_dwgScaleOutputDictionaries.clear();
        m_dwgScaleOutputOwner = nullptr;
        m_dwgScaleOutputBytes = 0u;
        return reject("allocation or source validation exception");
    }
}

bool dx_iface::hasUnchangedDwgScales() const noexcept {
    if (m_dwgScaleOutputSources.empty())
        return m_dwgScaleOutputOwner == nullptr
            && m_dwgScaleOutputDictionaries.empty()
            && m_dwgScaleOutputBytes == 0u;
    if (cData == nullptr || m_dwgScaleOutputOwner != cData
        || m_dwgScaleOutputGeneration != cData->importGeneration
        || m_dwgScaleOutputVersion != cData->sourceVersion
        || m_dwgScaleTargetVersion != cData->sourceVersion
        || m_dwgScaleOutputBytes
            > kMaxAdapterNamedResourceTypedRetainedBytes
        || cData->sourceFormat != dx_source_format::DWG
        || !cData->hasSingleSuccessfulNamedResourceImport()
        || !cData->hasNamedObjectDictionary
        || cData->scales.size() != m_dwgScaleOutputSources.size()
        || m_extensionScaleHandles.size()
            != m_dwgScaleOutputSources.size()
        || m_dwgScaleOutputDictionaries.size() != 2u)
        return false;
    try {
        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionScaleHandles.size());
        for (std::uint32_t handle : m_extensionScaleHandles)
            if (!selected.insert(handle).second
                || m_dwgScaleOutputSources.count(handle) != 1u)
                return false;

        std::unordered_set<std::uint32_t> currentScaleHandles;
        currentScaleHandles.reserve(cData->scales.size());
        for (const DRW_Scale& current : cData->scales) {
            const auto source = m_dwgScaleOutputSources.find(current.handle);
            if (source == m_dwgScaleOutputSources.end()
                || !currentScaleHandles.insert(current.handle).second
                || !standardDwgCommonEqual(
                    source->second.model, current, cData->sourceVersion)
                || !scaleFieldsEqual(source->second.model, current))
                return false;
        }
        if (currentScaleHandles.size() != m_dwgScaleOutputSources.size())
            return false;

        const auto dictionaryUnchanged =
            [this](const DRW_Dictionary& current) {
                const auto source = m_dwgScaleOutputDictionaries.find(
                    current.handle);
                return source != m_dwgScaleOutputDictionaries.end()
                    && standardDwgModelsEqual(
                        source->second, current, cData->sourceVersion,
                        dwgObjType::DICTIONARY);
            };
        if (!dictionaryUnchanged(cData->namedObjectDictionary))
            return false;
        std::size_t foundDictionaries = 1u;
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            if (m_dwgScaleOutputDictionaries.count(dictionary.handle) == 0u)
                continue;
            if (!dictionaryUnchanged(dictionary))
                return false;
            ++foundDictionaries;
        }
        return foundDictionaries == m_dwgScaleOutputDictionaries.size();
    } catch (...) {
        return false;
    }
}
