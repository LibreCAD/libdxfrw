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
