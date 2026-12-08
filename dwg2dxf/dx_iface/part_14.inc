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
bool dx_iface::hasConsistentAc1024LayerStateSourceGraph() const noexcept {
    using K = dx_layerstates_dwg_wire::LinkKind;
    if (!cData || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024 || !cData->importGeneration
        || !hasCurrentDwgLayerControlSourceProof(*cData)
        || !hasQualifiedAerialMaterialAppIdSource()) return false;
    try {
        const auto& data = *cData;
        std::uint32_t control = 0u, extension = 0u;
        if (!data.getLayerTableControlExtensionDictionary(control, extension)
            || control == 0u || extension == 0u
            || !data.hasNamedObjectDictionary || data.namedObjectDictionary.handle == 0u)
            return false;
        const auto dictionary = [&](std::uint32_t handle) -> const DRW_Dictionary* {
            const DRW_Dictionary* found = handle == data.namedObjectDictionary.handle
                ? &data.namedObjectDictionary : nullptr;
            for (const auto& row : data.dictionaries) {
                if (row.handle != handle) continue;
                if (found) return nullptr;
                found = &row;
            }
            return found;
        };
        const auto xrecord = [&](std::uint32_t handle) -> const DRW_XRecord* {
            const DRW_XRecord* found = nullptr;
            for (const auto& row : data.xRecords) {
                if (row.handle != handle) continue;
                if (found) return nullptr;
                found = &row;
            }
            return found;
        };
        const auto* root = dictionary(extension);
        const auto& nod = data.namedObjectDictionary;
        if (!root || root->m_entries.size() != 3u
            || root->m_entries[0].m_name != "ACAD_LAYERFILTERS"
            || root->m_entries[1].m_name != "ACAD_LAYERSTATES"
            || root->m_entries[2].m_name != "ACLYDICTIONARY") return false;
        const auto filterHandle = root->m_entries[0].m_handle;
        const auto stateHandle = root->m_entries[1].m_handle;
        const auto companionHandle = root->m_entries[2].m_handle;
        const auto* states = dictionary(stateHandle);
        if (!states || states->m_entries.size() != 1u
            || states->m_entries[0].m_name != "ACAD_VIEWS_RenderView") return false;
        const auto primaryHandle = states->m_entries[0].m_handle;
        const auto* primary = xrecord(primaryHandle);
        if (!primary || primary->xDictHandle == 0u) return false;
        const auto nestedDictionaryHandle = primary->xDictHandle;
        const auto* nestedDictionary = dictionary(nestedDictionaryHandle);
        if (!nestedDictionary || nestedDictionary->m_entries.size() != 1u
            || nestedDictionary->m_entries[0].m_name != "AcadLayerStateAnnoScale") return false;
        const auto nestedHandle = nestedDictionary->m_entries[0].m_handle;
        const auto* nested = xrecord(nestedHandle);
        if (!nested || nested->m_handleValues.size() != 1u
            || nested->m_handleValues[0].first != 330) return false;
        if (nod.m_entries.size() > 256u) return false;
        std::uint32_t scaleListHandle = 0u;
        for (const auto& item : nod.m_entries) {
            if (asciiIdentifierEquals(item.m_name, "ACAD_SCALELIST")) {
                if (scaleListHandle != 0u || item.m_name != "ACAD_SCALELIST") return false;
                scaleListHandle = item.m_handle;
            }
        }
        const auto* scaleList = dictionary(scaleListHandle);
        if (!scaleList || scaleList->m_entries.size() != 32u
            || nested->m_handleValues[0].second != scaleList->m_entries[0].m_handle)
            return false;
        std::set<std::uint32_t> selected{nod.handle, control, extension, filterHandle,
            stateHandle, companionHandle, primaryHandle, nestedDictionaryHandle,
            nestedHandle, scaleListHandle};
        if (selected.size() != 10u || selected.count(0u) || selected.count(DRW::NoHandle))
            return false;
        const auto encodedLength = [](std::uint32_t value) noexcept {
            unsigned length = 0u;
            while (value) { ++length; value >>= 8u; }
            return length;
        };
        const auto frame = [&](const DRW_TableEntry& model, int type)
                -> const dx_data::StandardDwgObjectFrame* {
            const auto key = dx_data::StandardDwgFrameKey{data.importGeneration, model.handle};
            const auto at = data.m_standardDwgObjectFrames.find(key);
            if (at == data.m_standardDwgObjectFrames.end()
                || data.m_opaqueDwgSourceFrameIdentities.count(key) != 1u) return nullptr;
            const auto& value = at->second;
            const auto& pub = value.publication;
            const auto ordinal = data.m_standardDwgObjectOrdinals.find(
                {data.importGeneration, pub.m_sourceMapOrdinal});
            const auto location = data.m_standardDwgObjectLocations.find(
                {data.importGeneration, {pub.m_sourceOffsetSpace, pub.m_sourceOffset}});
            if (ordinal == data.m_standardDwgObjectOrdinals.end()
                || ordinal->second != model.handle
                || location == data.m_standardDwgObjectLocations.end()
                || location->second != model.handle) return nullptr;
            if (value.generation != data.importGeneration || !value.payloadMatched
                || !value.sourceProfileBound || !value.publicationSeen
                || (type == dwgObjType::DICTIONARY && !value.membershipSeen)
                || !value.hasNoObservedTextDecodeIssues()
                || value.opaquePayload || !value.typedBaseline
                || value.raw.m_handle != model.handle || value.raw.m_version != DRW::AC1024
                || value.raw.m_objectType != type || value.raw.m_isEntity
                || !pub.m_hasSourceLocation || pub.m_version != DRW::AC1024
                || pub.m_handle != model.handle || pub.m_encodedType != type
                || pub.m_resolvedType != type || pub.m_isEntity || pub.m_isCustomClass
                || pub.m_classStreamOrdinal || pub.m_recordName != value.raw.m_recordName
                || pub.m_className != value.raw.m_className || !pub.m_controlHandles.empty()
                || pub.m_commonLinkEvidence != value.raw.m_commonLinkEvidence
                || pub.m_commonHandleDataValidated != value.raw.m_commonHandleDataValidated
                || pub.m_parentHandle != value.raw.m_parentHandle
                || pub.m_reactorHandles != value.raw.m_reactorHandles
                || pub.m_numReactors != value.raw.m_numReactors
                || pub.m_xDictHandle != value.raw.m_xDictHandle
                || pub.m_xDictFlag != value.raw.m_xDictFlag
                || pub.m_sourceOffset != value.raw.m_objectOffset
                || (pub.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile
                    && pub.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer)
                || pub.m_carrier != DRW_DwgFramePublication::Carrier::TypedAndRaw
                || !standardDwgModelsEqual(*value.typedBaseline, model, DRW::AC1024, type))
                return nullptr;
            return &value;
        };
        const auto checkDictionary = [&](std::uint32_t handle, std::uint32_t parent,
                int hardOwner, const std::vector<std::pair<std::string, std::uint32_t>>& entries,
                const std::vector<std::uint32_t>& reactors) {
            const auto* model = dictionary(handle);
            if (!model || model->parentHandle != parent || model->hardOwner != hardOwner
                || model->cloning != 1 || model->reactorHandles != reactors
                || model->m_entries.size() != entries.size()) return false;
            for (std::size_t i = 0; i < entries.size(); ++i)
                if (model->m_entries[i].m_name != entries[i].first
                    || model->m_entries[i].m_handle != entries[i].second) return false;
            if (handle != companionHandle && !model->extData.empty()) return false;
            if (handle == companionHandle && (model->extData.size() != 2u
                || !model->extData[0] || !model->extData[1]
                || model->extData[0]->code() != 1001 || model->extData[1]->code() != 1000
                || model->extData[0]->type() != DRW_Variant::STRING
                || model->extData[1]->type() != DRW_Variant::STRING
                || !model->extData[0]->content.s || !model->extData[1]->content.s
                || *model->extData[0]->content.s != "ACAD"
                || *model->extData[1]->content.s != "<All")) return false;
            const auto* captured = frame(*model, dwgObjType::DICTIONARY);
            if (!captured) return false;
            const auto& membership = captured->dictionaryMembership;
            const auto& pub = captured->publication;
            if (!membership.m_complete || !membership.m_hasSourceLocation
                || membership.m_version != DRW::AC1024
                || membership.m_dictionaryHandle != handle
                || membership.m_sourceOffset != pub.m_sourceOffset
                || membership.m_sourceMapOrdinal != pub.m_sourceMapOrdinal
                || membership.m_sourceOffsetSpace != pub.m_sourceOffsetSpace
                || membership.m_entries.size() != entries.size()) return false;
            for (std::size_t i = 0; i < entries.size(); ++i)
                if (membership.m_entries[i].m_name != entries[i].first
                    || membership.m_entries[i].m_handle != entries[i].second) return false;
            return dx_layerstates_dwg_wire::observeDictionary(captured->raw, *model,
                [this](std::uint32_t app, const std::string& name) noexcept {
                    return hasQualifiedDwgLayerStateAppId(app, name);
                }, [&](K kind, std::size_t index, std::uint8_t role, std::uint8_t length) noexcept {
                    if (kind == K::Owner) {
                        const unsigned expectedRole = handle == nestedDictionaryHandle ? 8u
                            : (handle == filterHandle || handle == companionHandle) ? 12u : 4u;
                        const unsigned expectedLength = handle == nestedDictionaryHandle ? 0u
                            : (handle == filterHandle || handle == companionHandle) ? 1u
                            : encodedLength(parent);
                        return index == 0u && role == expectedRole && length == expectedLength;
                    }
                    if (kind == K::Reactor) return index == 0u && role == 4u
                        && length == encodedLength(parent);
                    return kind == K::Item && index < entries.size() && role == 2u
                        && length == encodedLength(entries[index].second);
                });
        };
        using Entry = std::pair<std::string, std::uint32_t>;
        std::size_t nodNameBytes = 0u;
        std::vector<Entry> nodEntries;
        for (const auto& item : nod.m_entries) {
            if (item.m_name.size() > 4096u - nodNameBytes) return false;
            nodNameBytes += item.m_name.size();
            nodEntries.emplace_back(item.m_name, item.m_handle);
        }
        std::vector<Entry> scales;
        for (unsigned i = 0; i < 32u; ++i) {
            std::string key;
            key.push_back(static_cast<char>('A' + i / 10u));
            key.push_back(static_cast<char>('0' + i % 10u));
            const auto handle = scaleList->m_entries[i].m_handle;
            if (!selected.insert(handle).second || handle == 0u || handle == DRW::NoHandle)
                return false;
            scales.emplace_back(key, handle);
        }
        if (!checkDictionary(nod.handle, 0u, 0, nodEntries, {})
            || !checkDictionary(extension, control, 1, {{"ACAD_LAYERFILTERS",filterHandle},
                {"ACAD_LAYERSTATES",stateHandle},{"ACLYDICTIONARY",companionHandle}}, {})
            || !checkDictionary(stateHandle, extension, 0, {{"ACAD_VIEWS_RenderView",primaryHandle}}, {extension})
            || !checkDictionary(filterHandle, extension, 0, {}, {extension})
            || !checkDictionary(companionHandle, extension, 0, {}, {extension})
            || !checkDictionary(nestedDictionaryHandle, primaryHandle, 1,
                {{"AcadLayerStateAnnoScale",nestedHandle}}, {})
            || !checkDictionary(scaleListHandle, nod.handle, 0, scales, {nod.handle})) return false;
        const auto checkXrecord = [&](std::uint32_t handle, std::uint32_t parent,
                                      std::uint32_t xdict) {
            const auto* model = xrecord(handle);
            if (!model || model->parentHandle != parent || model->xDictHandle != xdict
                || model->reactorHandles != std::vector<std::uint32_t>{parent}
                || !model->extData.empty() || !model->appData.empty()
                || model->m_rawDataValid || model->m_cloning != 1) return false;
            const auto* captured = frame(*model, dwgObjType::XRECORD);
            if (!captured) return false;
            return dx_layerstates_dwg_wire::observeXrecord(captured->raw, *model,
                [&, handle, parent](K kind, std::size_t index, std::uint8_t role, std::uint8_t length) noexcept {
                    if (index != 0u) return false;
                    if (kind == K::Owner) return handle == nestedHandle
                        ? role == 8u && length == 0u : role == 12u && length == 1u;
                    if (kind == K::Reactor) return role == 4u && length == encodedLength(parent);
                    return kind == K::XDictionary && handle == primaryHandle && role == 3u && length == encodedLength(xdict);
                });
        };
        if (!primary || !nested || primary->m_dataEntries.size() != 11u
            || primary->m_handleValues.size() != 2u
            || primary->m_handleValues[0].first != 330 || primary->m_handleValues[1].first != 331
            || nested->m_dataEntries.size() != 1u
            || nested->m_handleValues[0].second != scales[0].second
            || !checkXrecord(primaryHandle,stateHandle,nestedDictionaryHandle)
            || !checkXrecord(nestedHandle,nestedDictionaryHandle,0u)) return false;
        const int codes[] = {91,301,290,302,330,90,62,370,331,1,92};
        for (std::size_t i = 0; i < 11u; ++i)
            if (primary->m_dataEntries[i].code() != codes[i]) return false;
        if (nested->m_dataEntries[0].code() != 330) return false;
        const auto matchesHandle = [](const DRW_Variant& value, std::uint32_t handle) {
            return value.type() == DRW_Variant::INTEGER64
                && value.i64_val() >= 0 && static_cast<std::uint64_t>(value.i64_val()) == handle;
        };
        if (!matchesHandle(primary->m_dataEntries[4], primary->m_handleValues[0].second)
            || !matchesHandle(primary->m_dataEntries[8], primary->m_handleValues[1].second)
            || !matchesHandle(nested->m_dataEntries[0], nested->m_handleValues[0].second))
            return false;
        const auto layerHandle = primary->m_handleValues[0].second;
        const auto ltypeHandle = primary->m_handleValues[1].second;
        if (!layerHandle || !ltypeHandle || layerHandle == DRW::NoHandle
            || ltypeHandle == DRW::NoHandle || !selected.insert(layerHandle).second
            || !selected.insert(ltypeHandle).second) return false;
        const DRW_Layer* layer = nullptr;
        for (const auto& row : data.layers) if (row.handle == layerHandle) {
            if (layer) return false;
            layer = &row;
        }
        const DRW_LType* ltype = nullptr;
        for (const auto& row : data.lineTypes) if (row.handle == ltypeHandle) {
            if (ltype) return false;
            ltype = &row;
        }
        if (!layer || layer->name != "0" || layer->parentHandle != control
            || !ltype || ltype->name != "Continuous") return false;
        if (data.scales.size() != scales.size()) return false;
        for (unsigned i = 0; i < 32u; ++i) {
            const auto handle = scales[i].second;
            const DRW_Scale* model = nullptr;
            for (const auto& row : data.scales) {
                if (row.handle != handle) continue;
                if (model) return false;
                model = &row;
            }
            const auto at = data.m_opaqueDwgSourceFrames.find({data.importGeneration, handle});
            if (!model || model->parentHandle != scaleListHandle
                || model->reactorHandles != std::vector<std::uint32_t>{scaleListHandle}
                || at == data.m_opaqueDwgSourceFrames.end()
                || !dx_layerstates_dwg_wire::observeScale(at->second, *model,
                    [this](const DRW_UnsupportedObject& raw) noexcept {
                        return hasQualifiedDwgLayerStateScaleClass(raw);
                    }, [&, i](K kind, std::size_t index, std::uint8_t role, std::uint8_t length) noexcept {
                        if (index != 0u) return false;
                        if (kind == K::Owner) return i == 0u ? role == 8u && length == 0u
                                                               : role == 12u && length == 1u;
                        return kind == K::Reactor && role == 4u && length == encodedLength(scaleListHandle);
                    })) return false;
        }
        return true;
    } catch (...) { return false; }
}

// Check only these source-bound dependency records in supplied section views.
// Identity mappings are required; this does not inspect a writer ledger,
// publish output, qualify the full NOD or admit a LayerStates export.
bool dx_iface::inspectAc1024LayerStateDependencyViews(
        const dxfRW::DxfTablesWriteView& tables,
        const dxfRW::DxfObjectsWriteView& objects) const noexcept {
    if (!cData || tables.version != DRW::AC1024 || objects.version != tables.version
        || tables.binary != objects.binary
        || tables.compatibilityProfile != objects.compatibilityProfile
        || tables.codePage != objects.codePage
        || !hasConsistentAc1024LayerStateSourceGraph()) return false;
    try {
        std::uint32_t control = 0u, extension = 0u;
        if (!cData->getLayerTableControlExtensionDictionary(control, extension)) return false;
        const auto dictionary = [&](std::uint32_t handle) -> const DRW_Dictionary* {
            const DRW_Dictionary* found = nullptr;
            for (const auto& row : cData->dictionaries) if (row.handle == handle) {
                if (found) return nullptr;
                found = &row;
            }
            return found;
        };
        const auto record = [&](std::uint32_t handle) -> const DRW_XRecord* {
            const DRW_XRecord* found = nullptr;
            for (const auto& row : cData->xRecords) if (row.handle == handle) {
                if (found) return nullptr;
                found = &row;
            }
            return found;
        };
        const auto* root = dictionary(extension);
        if (!root || root->m_entries.size() != 3u) return false;
        const auto* states = dictionary(root->m_entries[1].m_handle);
        const auto* companion = dictionary(root->m_entries[2].m_handle);
        if (!states || states->m_entries.size() != 1u || !companion) return false;
        const auto* primary = record(states->m_entries[0].m_handle);
        if (!primary) return false;
        const auto* nestedDictionary = dictionary(primary->xDictHandle);
        if (!nestedDictionary || nestedDictionary->m_entries.size() != 1u) return false;
        const auto* nested = record(nestedDictionary->m_entries[0].m_handle);
        if (!nested || nested->m_handleValues.size() != 1u
            || nested->m_handleValues[0].first != 330) return false;
        const auto scaleHandle = nested->m_handleValues[0].second;
        const DRW_Scale* scale = nullptr;
        for (const auto& row : cData->scales) if (row.handle == scaleHandle) {
            if (scale) return false;
            scale = &row;
        }
        const auto frame = cData->m_standardDwgObjectFrames.find(
            {cData->importGeneration, companion->handle});
        if (!scale || frame == cData->m_standardDwgObjectFrames.end()
            || frame->second.appIdDependencies.size() != 1u) return false;
        const auto app = frame->second.appIdDependencies.front();
        if (!hasQualifiedDwgLayerStateAppId(app, "ACAD")) return false;
        unsigned names = 0u, handles = 0u, matched = 0u;
        if (!dx_symbol_output::inspect(tables, [&](const dx_symbol_output::NameRecord& row) {
            if (row.handle == app) ++handles;
            if (row.type == dx_symbol_output::Kind::AppId
                && asciiIdentifierEquals(row.name, "ACAD")) {
                ++names;
                if (row.qualified && row.name == "ACAD" && row.handle == app
                    && row.tableHandle != 0u && row.tableHandle != DRW::NoHandle
                    && row.owner == row.tableHandle) ++matched;
            }
            return true;
        }) || names != 1u || handles != 1u || matched != 1u) return false;
        const auto identity = [](std::uint32_t source, std::uint32_t& output) {
            output = source;
            return true; // Zero denotes an absent optional reference.
        };
        auto map = identity;
        std::string_view selectedName;
        unsigned companions = 0u, dictionaries = 0u, records = 0u, scales = 0u;
        const bool inspected = dx_standard_output::inspectSelected(objects,
            [&](std::string_view name, std::uint32_t handle) {
                selectedName = name;
                return handle == companion->handle || handle == nestedDictionary->handle
                    || handle == nested->handle || handle == scale->handle;
            }, [&](const dx_standard_output::Shape& shape, std::string_view body) {
                dx_standard_output::Decoder decoder(objects);
                if (shape.handle == companion->handle) {
                    if (++companions != 1u || selectedName != "DICTIONARY"
                        || shape.kind != dx_standard_output::Family::Dictionary) return false;
                    return decoder.decodeRecord<DRW_Dictionary>(body, [&](const DRW_Dictionary& actual) {
                        std::vector<std::uint32_t> refs;
                        return dx_standard_output::equal(*companion, actual, map, refs);
                    });
                }
                if (shape.handle == nestedDictionary->handle) {
                    if (++dictionaries != 1u || selectedName != "DICTIONARY"
                        || shape.kind != dx_standard_output::Family::Dictionary) return false;
                    return decoder.decodeRecord<DRW_Dictionary>(body, [&](const DRW_Dictionary& actual) {
                        std::vector<std::uint32_t> refs;
                        return dx_standard_output::equal(*nestedDictionary, actual, map, refs)
                            && std::count(refs.begin(), refs.end(), nested->handle) == 1;
                    });
                }
                if (shape.handle == nested->handle) {
                    if (++records != 1u || selectedName != "XRECORD"
                        || shape.kind != dx_standard_output::Family::Xrecord) return false;
                    return decoder.decodeRecord<DRW_XRecord>(body, [&](const DRW_XRecord& actual) {
                        std::vector<std::uint32_t> refs;
                        return dx_standard_output::equal(*nested, actual, map, refs)
                            && std::count(refs.begin(), refs.end(), scale->handle) == 1;
                    });
                }
                if (shape.handle != scale->handle || ++scales != 1u
                    || selectedName != "SCALE"
                    || shape.kind != dx_standard_output::Family::Other
                    || !scaleRawTransportEqual(*scale, body, objects, map)) return false;
                DRW_Scale expected = *scale;
                expected.setDwgCommonObjectState(0, 0u, false);
                expected.setDwgCommonLinkTailValidated(false);
                std::list<DRW_Variant> reactors;
                reactors.emplace_back(102, UTF8STRING("ACAD_REACTORS"));
                for (const auto handle : expected.reactorHandles)
                    reactors.emplace_back(330, proxyHandleString(handle));
                reactors.emplace_back(102, UTF8STRING("}"));
                expected.appData.push_front(std::move(reactors));
                return decoder.decodeRecord<DRW_Scale>(body, [&](const DRW_Scale& actual) {
                    return standardDwgCommonEqual(expected, actual, objects.version)
                        && scaleFieldsEqual(*scale, actual);
                });
            });
        return inspected && companions == 1u && dictionaries == 1u
            && records == 1u && scales == 1u;
    } catch (...) { return false; }
}

// Revalidate the retained fixed-object publication and membership against
// the same import generation before trusting the independent wire observer.
bool dx_iface::hasAc1021LayerStateFrameProvenance(
        const DRW_TableEntry& model, int objectType) const noexcept {
    if (!cData || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1021 || !cData->importGeneration)
        return false;
    try {
        const auto key = dx_data::StandardDwgFrameKey{cData->importGeneration, model.handle};
        const auto at = cData->m_standardDwgObjectFrames.find(key);
        if (at == cData->m_standardDwgObjectFrames.end()
            || cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u) return false;
        const auto& frame = at->second;
        const auto& raw = frame.raw;
        const auto& pub = frame.publication;
        const auto ordinal = cData->m_standardDwgObjectOrdinals.find(
            {cData->importGeneration, pub.m_sourceMapOrdinal});
        const auto location = cData->m_standardDwgObjectLocations.find(
            {cData->importGeneration, {pub.m_sourceOffsetSpace, pub.m_sourceOffset}});
        if (frame.generation != cData->importGeneration || !frame.sourceProfileBound
            || !frame.publicationSeen || !frame.payloadMatched || frame.opaquePayload
            || !frame.hasNoObservedTextDecodeIssues() || !frame.typedBaseline
            || !standardDwgModelsEqual(*frame.typedBaseline, model, DRW::AC1021, objectType)
            || raw.m_version != DRW::AC1021 || raw.m_handle != model.handle
            || raw.m_objectType != objectType || raw.m_isEntity
            || !pub.m_hasSourceLocation || pub.m_version != DRW::AC1021
            || pub.m_handle != model.handle || pub.m_encodedType != objectType
            || pub.m_resolvedType != objectType || pub.m_isEntity || pub.m_isCustomClass
            || pub.m_classStreamOrdinal || pub.m_recordName != raw.m_recordName
            || pub.m_className != raw.m_className || !pub.m_controlHandles.empty()
            || pub.m_sourceOffset != raw.m_objectOffset
            || (pub.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile
                && pub.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer)
            || pub.m_carrier != DRW_DwgFramePublication::Carrier::TypedAndRaw
            || pub.m_commonLinkEvidence != raw.m_commonLinkEvidence
            || pub.m_commonHandleDataValidated != raw.m_commonHandleDataValidated
            || pub.m_parentHandle != raw.m_parentHandle || pub.m_reactorHandles != raw.m_reactorHandles
            || pub.m_numReactors != raw.m_numReactors || pub.m_xDictFlag != raw.m_xDictFlag
            || pub.m_xDictHandle != raw.m_xDictHandle
            || ordinal == cData->m_standardDwgObjectOrdinals.end() || ordinal->second != model.handle
            || location == cData->m_standardDwgObjectLocations.end() || location->second != model.handle)
            return false;
        if (objectType != dwgObjType::DICTIONARY) return objectType == dwgObjType::XRECORD;
        const auto* dictionary = dynamic_cast<const DRW_Dictionary*>(&model);
        const auto& membership = frame.dictionaryMembership;
        if (!dictionary || !frame.membershipSeen || !membership.m_complete
            || !membership.m_hasSourceLocation || membership.m_version != DRW::AC1021
            || membership.m_dictionaryHandle != model.handle
            || membership.m_sourceOffset != pub.m_sourceOffset
            || membership.m_sourceMapOrdinal != pub.m_sourceMapOrdinal
            || membership.m_sourceOffsetSpace != pub.m_sourceOffsetSpace
            || membership.m_entries.size() != dictionary->m_entries.size()) return false;
        for (std::size_t i = 0u; i < membership.m_entries.size(); ++i)
            if (membership.m_entries[i].m_name != dictionary->m_entries[i].m_name
                || membership.m_entries[i].m_handle != dictionary->m_entries[i].m_handle)
                return false;
        return true;
    } catch (...) { return false; }
}

bool dx_iface::prepareDwgLayerStateOutput(
        DRW::Version targetVersion, bool debug) noexcept {
    m_dwgLayerStateOutputSource = {};
    m_dwgLayerStateOutputOwner = nullptr;
    m_dwgLayerStateOutputGeneration = 0u;
    m_dwgLayerStateOutputSourceVersion = DRW::UNKNOWNV;
    m_dwgLayerStateOutputPrepared = false;
    m_dwgLayerStateOutputInspected = false;
    m_dwgLayerStateAppIdTableInspected = false;
    m_dwgLayerStateNestedInspected = false;
    bool ac1024LayerStatesCandidate = false;
    bool ac1021TwoRootCandidate = false;
    const auto skip = [debug, &ac1024LayerStatesCandidate, &ac1021TwoRootCandidate](const char* reason) {
        if (debug)
            std::cerr << "LayerStates DWG output profile skipped: " << reason
                      << '\n';
        return !ac1024LayerStatesCandidate && !ac1021TwoRootCandidate;
    };
    if (cData == nullptr)
        return false;
    if (cData->sourceFormat != dx_source_format::DWG
        || (cData->sourceVersion != DRW::AC1018
            && cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024)
        || (targetVersion != DRW::AC1024
            && !(cData->sourceVersion == DRW::AC1021
                && targetVersion == DRW::AC1021)))
        return true;
    const DRW::Version sourceVersion = cData->sourceVersion;

    std::uint32_t controlHandle = 0u;
    std::uint32_t extensionHandle = 0u;
    if (!cData->getLayerTableControlExtensionDictionary(
            controlHandle, extensionHandle))
        return false;
    if (controlHandle == 0u || extensionHandle == 0u
        || controlHandle == DRW::NoHandle
        || extensionHandle == DRW::NoHandle)
        return skip("source LAYER_CONTROL extension edge is absent");

    const auto uniqueDictionary = [this](std::uint32_t handle)
            -> const DRW_Dictionary* {
        const DRW_Dictionary* found = nullptr;
        for (const DRW_Dictionary& row : cData->dictionaries) {
            if (row.handle != handle)
                continue;
            if (found != nullptr)
                return nullptr;
            found = &row;
        }
        return found;
    };
    const auto uniqueXRecord = [this](std::uint32_t handle)
            -> const DRW_XRecord* {
        const DRW_XRecord* found = nullptr;
        for (const DRW_XRecord& row : cData->xRecords) {
            if (row.handle != handle)
                continue;
            if (found != nullptr)
                return nullptr;
            found = &row;
        }
        return found;
    };
    const DRW_Dictionary* extension = uniqueDictionary(extensionHandle);
    // Recognize an imported LayerStates candidate from its captured baseline
    // even if the editable root was removed, renamed or given extra entries.
    if ((sourceVersion == DRW::AC1021 || sourceVersion == DRW::AC1024)
        && cData->importGeneration != 0u) {
        const auto frame = cData->m_standardDwgObjectFrames.find(
            {cData->importGeneration, extensionHandle});
        const auto* baseline = frame == cData->m_standardDwgObjectFrames.end()
            ? nullptr : dynamic_cast<const DRW_Dictionary*>(frame->second.typedBaseline.get());
        const bool baselineHasLayerStates = baseline
            && std::any_of(baseline->m_entries.begin(), baseline->m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return asciiIdentifierEquals(entry.m_name, "ACAD_LAYERSTATES");
                });
        ac1021TwoRootCandidate = sourceVersion == DRW::AC1021
            && baselineHasLayerStates && baseline->m_entries.size() == 2u;
        ac1024LayerStatesCandidate = sourceVersion == DRW::AC1024
            && baselineHasLayerStates;
    }
    if ((sourceVersion == DRW::AC1024 || sourceVersion == DRW::AC1021)
        && extension == nullptr
        && std::count_if(cData->dictionaries.begin(), cData->dictionaries.end(),
            [extensionHandle](const DRW_Dictionary& dictionary) {
                return dictionary.handle == extensionHandle;
            }) > 1)
        return false;
    // Named dictionaries are case-insensitive. An unqualified LayerStates
    // source must not fall through to generic DICTIONARY output just because
    // its case or graph shape lies outside a proven profile.
    ac1024LayerStatesCandidate = ac1024LayerStatesCandidate || (sourceVersion == DRW::AC1024
        && extension != nullptr
        && std::any_of(extension->m_entries.begin(), extension->m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return asciiIdentifierEquals(entry.m_name, "ACAD_LAYERSTATES");
            }));
    const bool singleEmptyLayerStatesRoot = extension != nullptr
        && extension->m_entries.size() == 1u
        && (sourceVersion == DRW::AC1021 || sourceVersion == DRW::AC1024);
    // The source-bound AC1024 one-root profile uses the independently
    // reconciled R2007+ common handle stream.  The marker is a validation
    // receipt, not an additional opaque payload.  Preserve the existing
    // boundaries for every other source/profile.
    const bool expectsAc1024EmptyRootCommonLinks =
        sourceVersion == DRW::AC1024 && singleEmptyLayerStatesRoot;
    const bool ac1021TwoRootProfile = sourceVersion == DRW::AC1021
        && extension != nullptr && extension->m_entries.size() == 2u;
    // The three-root AC1024 profile is admitted only for the original import
    // after its complete source graph, wire frames and APPID proof agree.
    const bool ac1024ThreeRootProfile = sourceVersion == DRW::AC1024
        && extension != nullptr && extension->m_entries.size() == 3u
        && hasConsistentAc1024LayerStateSourceGraph();
    ac1021TwoRootCandidate = ac1021TwoRootCandidate || (ac1021TwoRootProfile
        && std::any_of(extension->m_entries.begin(), extension->m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return asciiIdentifierEquals(entry.m_name, "ACAD_LAYERSTATES");
            }));
    const bool expectsCommonLinks = expectsAc1024EmptyRootCommonLinks
        || ac1021TwoRootProfile || ac1024ThreeRootProfile;
    if (extension == nullptr || extension->handle != extensionHandle
        || extension->parentHandle != controlHandle
        || extension->hardOwner != 1 || extension->cloning != 1
        || extension->countCap || !extension->hasCompleteDwgEntries()
        || extension->m_entries.size()
            != (sourceVersion == DRW::AC1018
                    || singleEmptyLayerStatesRoot ? 1u
                : ac1021TwoRootProfile ? 2u : 3u)
        || !extension->appData.empty() || !extension->extData.empty()
        || !extension->reactorHandles.empty()
        || extension->xDictHandle != 0u
        || extension->hasDataStorageBinaryData()
        || extension->hasDwgCommonLinkTail()
            != expectsCommonLinks
        || !extension->pendingAppIdResolutions.empty()
        || !extension->pendingLayerRefResolutions.empty())
        return skip("LAYER_CONTROL extension dictionary is outside its versioned LayerStates root profile");
    const auto root = std::find_if(
        extension->m_entries.begin(), extension->m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_LAYERSTATES";
        });
    if (root == extension->m_entries.end()
        || std::count_if(extension->m_entries.begin(),
                         extension->m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_LAYERSTATES";
            }) != 1u)
        return skip("unique ACAD_LAYERSTATES extension entry is absent");
    const DRW_Dictionary* states = uniqueDictionary(root->m_handle);
    if (states == nullptr || states->handle == 0u
        || states->handle == DRW::NoHandle
        || states->handle == extensionHandle
        || states->parentHandle != extensionHandle
        || states->hardOwner != 0 || states->cloning != 1
        || states->countCap
        || !states->hasCompleteDwgEntries()
        || !states->appData.empty() || !states->extData.empty()
        || states->xDictHandle != 0u
        || states->hasDataStorageBinaryData()
        || states->hasDwgCommonLinkTail()
            != expectsCommonLinks
        || !states->pendingAppIdResolutions.empty()
        || !states->pendingLayerRefResolutions.empty()
        || states->reactorHandles
            != std::vector<std::uint32_t>{extensionHandle})
        return skip("ACAD_LAYERSTATES child dictionary common fields are outside the admitted profile");

    const DRW_XRecord* layerStateRecord = nullptr;
    const bool ac1021EmptyLayerStatesRoot =
        sourceVersion == DRW::AC1021 && !ac1021TwoRootProfile
        && states->m_entries.empty();
    if (sourceVersion == DRW::AC1018 || singleEmptyLayerStatesRoot
        || ac1021EmptyLayerStatesRoot) {
        if (!states->m_entries.empty())
            return skip("empty ACAD_LAYERSTATES child dictionary profile contains entries");
    } else {
        if (states->m_entries.size() != 1u)
            return skip("AC1024 ACAD_LAYERSTATES child dictionary is outside its single-XRECORD profile");
        const DRW_Dictionary::Entry& entry = states->m_entries.front();
        if (entry.m_handle == 0u || entry.m_handle == DRW::NoHandle
            || entry.m_handle == states->handle
            || entry.m_handle == extensionHandle)
            return skip("AC1024 ACAD_LAYERSTATES XRECORD identity is invalid");
        layerStateRecord = uniqueXRecord(entry.m_handle);
        if (layerStateRecord == nullptr
            || layerStateRecord->tType != DRW::XRECORD
            || layerStateRecord->parentHandle != states->handle
            || layerStateRecord->m_rawDataValid
            || layerStateRecord->hasDwgRawDataSourceRecord()
            || !layerStateRecord->hasDwgCommonLinkTail()
            || std::any_of(layerStateRecord->m_handleValues.begin(),
                layerStateRecord->m_handleValues.end(),
                [](const auto& value) {
                    return value.first == 0 || value.second == 0u
                        || value.second == DRW::NoHandle;
                }))
            return skip("AC1024 ACAD_LAYERSTATES entry is not one completely typed, owned XRECORD");
        const std::vector<DRW_Variant>& payload =
            layerStateRecord->m_dataEntries.empty()
            ? layerStateRecord->m_values
            : layerStateRecord->m_dataEntries;
        const auto layerStatePayloadValueSupported = [](
                const DRW_Variant& value) {
            if (isDxfXRecordApplicationCode(value.code()))
                return true;
            return isDxfXRecordLayerStateCompatibilityCode(value.code())
                && value.type() == DRW_Variant::INTEGER
                && value.i_val()
                    >= std::numeric_limits<std::int16_t>::min()
                && value.i_val()
                    <= std::numeric_limits<std::int16_t>::max();
        };
        const bool ac1021ViewRecord = sourceVersion == DRW::AC1021
            && entry.m_name == "ACAD_VIEWS_default"
            && ac1021TwoRootProfile;
        if ((sourceVersion != DRW::AC1024 && !ac1021ViewRecord)
            || std::any_of(payload.begin(), payload.end(),
                [&layerStatePayloadValueSupported](
                        const DRW_Variant& value) {
                    return !layerStatePayloadValueSupported(value);
                })
            || (layerStateRecord->m_dataEntries.empty()
                && std::any_of(layerStateRecord->m_handleValues.begin(),
                    layerStateRecord->m_handleValues.end(),
                    [](const auto& value) {
                        return value.first != 0
                            && (!isDxfXRecordApplicationCode(value.first)
                                || isDxfXRecordLayerStateCompatibilityCode(
                                    value.first));
                    })))
            return skip("AC1024 LayerStates XRECORD contains an unqualified application group value");
    }

    const auto hasDictionaryFrame = [this, sourceVersion, ac1021TwoRootProfile,
                                     extensionHandle, states,
                                     expectsAc1024EmptyRootCommonLinks](
            std::uint32_t handle, const DRW_Dictionary& source) {
        const dx_data::StandardDwgFrameKey key{
            cData->importGeneration, handle};
        if (cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u)
            return false;
        const auto standard = cData->m_standardDwgObjectFrames.find(key);
        if (standard == cData->m_standardDwgObjectFrames.end()
            || standard->second.raw.m_objectType != 42
            || standard->second.raw.m_handle != handle
            || standard->second.raw.m_version != sourceVersion
            || standard->second.raw.m_isEntity
            || standard->second.raw.m_hasDataStorage
            || !standard->second.payloadMatched
            || !standard->second.typedBaseline
            || standard->second.opaquePayload)
            return false;
        const auto* baseline = dynamic_cast<const DRW_Dictionary*>(
            standard->second.typedBaseline.get());
        if (baseline == nullptr
            || !standardDwgCommonEqual(source, *baseline, sourceVersion)
            || source.hardOwner != baseline->hardOwner
            || source.cloning != baseline->cloning
            || source.countCap || baseline->countCap
            || !source.hasCompleteDwgEntries()
            || !baseline->hasCompleteDwgEntries()
            || source.m_entries.size() != baseline->m_entries.size())
            return false;
        for (std::size_t index = 0u; index < source.m_entries.size(); ++index) {
            const auto& expected = source.m_entries[index];
            const auto& actual = baseline->m_entries[index];
            if (expected.m_name != actual.m_name
                || expected.m_handle != actual.m_handle
                || expected.m_dxfHandleCode != actual.m_dxfHandleCode)
                return false;
        }
        if (expectsAc1024EmptyRootCommonLinks
            && !ac1024EmptyLayerStateDictionaryWireComplete(
                standard->second.raw, source)) return false;
        if (ac1021TwoRootProfile
            && (!hasAc1021LayerStateFrameProvenance(source, dwgObjType::DICTIONARY)
                || !ac1021LayerStateDictionaryWireComplete(
                    standard->second.raw, source, extensionHandle, states->handle)))
            return false;
        return true;
    };
    const auto hasXRecordFrame = [this, sourceVersion, ac1021TwoRootProfile](
            const DRW_XRecord& source) {
        const dx_data::StandardDwgFrameKey key{
            cData->importGeneration, source.handle};
        const auto standard = cData->m_standardDwgObjectFrames.find(key);
        if (cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u
            || standard == cData->m_standardDwgObjectFrames.end()
            || standard->second.raw.m_objectType != dwgObjType::XRECORD
            || standard->second.raw.m_handle != source.handle
            || standard->second.raw.m_version != sourceVersion
            || standard->second.raw.m_isEntity
            || standard->second.raw.m_hasDataStorage
            || !standard->second.payloadMatched
            || !standard->second.typedBaseline
            || standard->second.opaquePayload)
            return false;
        return standardDwgModelsEqual(
            source, *standard->second.typedBaseline, sourceVersion,
            dwgObjType::XRECORD)
            && (!ac1021TwoRootProfile
                || (hasAc1021LayerStateFrameProvenance(source, dwgObjType::XRECORD)
                    && ac1021LayerStateXrecordWireComplete(standard->second.raw, source)));
    };
    std::vector<DRW_Dictionary> layerStateCompanions;
    if (sourceVersion == DRW::AC1021 || sourceVersion == DRW::AC1024) {
        std::set<std::string> companionNames;
        for (const DRW_Dictionary::Entry& entry : extension->m_entries) {
            if (entry.m_name == "ACAD_LAYERSTATES")
                continue;
            if (ac1021TwoRootProfile
                && entry.m_name != "ACAD_LAYERFILTERS")
                return skip("AC1021 two-root LayerStates profile requires the ACAD_LAYERFILTERS companion");
            if ((entry.m_name != "ACAD_LAYERFILTERS"
                    && entry.m_name != "ACLYDICTIONARY")
                || !companionNames.insert(entry.m_name).second)
                return skip("AC1024 LAYER_CONTROL extension has an unadmitted root key");
            const DRW_Dictionary* companion = uniqueDictionary(entry.m_handle);
            if (companion == nullptr || companion->handle == states->handle
                || companion->parentHandle != extensionHandle
                || companion->hardOwner != 0 || companion->cloning != 1
                || companion->countCap
                || !companion->hasCompleteDwgEntries()
                || !companion->m_entries.empty()
                || companion->xDictHandle != 0u
                || companion->hasDataStorageBinaryData()
                || companion->hasDwgCommonLinkTail()
                    != (ac1021TwoRootProfile || ac1024ThreeRootProfile)
                || !companion->pendingAppIdResolutions.empty()
                || !companion->pendingLayerRefResolutions.empty()
                || companion->reactorHandles
                    != std::vector<std::uint32_t>{extensionHandle}
                || !hasDictionaryFrame(companion->handle, *companion))
                return skip("AC1024 LayerStates companion root is not one source-bound empty dictionary");
            layerStateCompanions.push_back(*companion);
        }
        const std::size_t expectedCompanionCount =
            singleEmptyLayerStatesRoot ? 0u
            : ac1021TwoRootProfile ? 1u : 2u;
        if (companionNames.size() != expectedCompanionCount)
            return skip("LAYER_CONTROL extension companion roots are incomplete");
    }
    if (cData->importGeneration == 0u
        || !hasDictionaryFrame(extensionHandle, *extension)
        || !hasDictionaryFrame(states->handle, *states)
        || (layerStateRecord != nullptr
            && !hasXRecordFrame(*layerStateRecord))) {
        // A recognized AC1024 empty-root profile with incomplete source
        // frames must not fall back to generic dictionary emission.
        if (expectsAc1024EmptyRootCommonLinks)
            return false;
        return skip("both dictionary callback identities must be source-bound");
    }

    m_dwgLayerStateOutputSource.layerControlHandle = controlHandle;
    m_dwgLayerStateOutputSource.extensionDictionary = *extension;
    m_dwgLayerStateOutputSource.layerStatesDictionary = *states;
    m_dwgLayerStateOutputSource.layerStateCompanionDictionaries =
        std::move(layerStateCompanions);
    if (layerStateRecord != nullptr) {
        m_dwgLayerStateOutputSource.layerStateRecord = *layerStateRecord;
        m_dwgLayerStateOutputSource.hasLayerStateRecord = true;
    }
    if (ac1024ThreeRootProfile) {
        const auto* nestedDictionary = layerStateRecord == nullptr ? nullptr
            : uniqueDictionary(layerStateRecord->xDictHandle);
        const auto* nestedRecord = !nestedDictionary || nestedDictionary->m_entries.size() != 1u
            ? nullptr : uniqueXRecord(nestedDictionary->m_entries.front().m_handle);
        if (!nestedDictionary || !nestedRecord || nestedRecord->m_handleValues.size() != 1u
            || nestedRecord->m_handleValues.front().first != 330) {
            m_dwgLayerStateOutputSource = {};
            return skip("three-root nested LayerStates selection changed during capture");
        }
        m_dwgLayerStateOutputSource.nestedDictionary = *nestedDictionary;
        m_dwgLayerStateOutputSource.nestedRecord = *nestedRecord;
        m_dwgLayerStateOutputSource.nestedScaleHandle = nestedRecord->m_handleValues.front().second;
    }
    m_dwgLayerStateOutputOwner = cData;
    m_dwgLayerStateOutputGeneration = cData->importGeneration;
    m_dwgLayerStateOutputSourceVersion = cData->sourceVersion;
    m_dwgLayerStateOutputPrepared = true;
    if (hasUnchangedDwgLayerStateOutputSource()) {
        const auto appendUnique = [](std::vector<std::uint32_t>& handles,
                                    std::uint32_t handle) {
            if (std::find(handles.begin(), handles.end(), handle)
                == handles.end())
                handles.push_back(handle);
        };
        appendUnique(m_extensionDictionaryHandles, extensionHandle);
        appendUnique(m_extensionDictionaryHandles, states->handle);
        for (const DRW_Dictionary& companion :
             m_dwgLayerStateOutputSource.layerStateCompanionDictionaries)
            appendUnique(m_extensionDictionaryHandles, companion.handle);
        if (layerStateRecord != nullptr)
            appendUnique(m_extensionXRecordHandles,
                         layerStateRecord->handle);
        if (m_dwgLayerStateOutputSource.nestedDictionary)
            appendUnique(m_extensionDictionaryHandles,
                         m_dwgLayerStateOutputSource.nestedDictionary->handle);
        if (m_dwgLayerStateOutputSource.nestedRecord)
            appendUnique(m_extensionXRecordHandles,
                         m_dwgLayerStateOutputSource.nestedRecord->handle);
        return true;
    }
    m_dwgLayerStateOutputSource = {};
    m_dwgLayerStateOutputOwner = nullptr;
    m_dwgLayerStateOutputGeneration = 0u;
    m_dwgLayerStateOutputSourceVersion = DRW::UNKNOWNV;
    m_dwgLayerStateOutputPrepared = false;
    return skip("snapshot changed during capture");
}

bool dx_iface::isDwgLayerStateCompatibilityRecord(
        const DRW_XRecord& record) const noexcept {
    const DRW::Version targetVersion = dxfW == nullptr
        ? DRW::UNKNOWNV : dxfW->getVersion();
    const bool compatibleTarget = cData != nullptr
        && (cData->sourceVersion == DRW::AC1024
            ? targetVersion == DRW::AC1024
            : cData->sourceVersion == DRW::AC1021
                && (targetVersion == DRW::AC1021
                    || targetVersion == DRW::AC1024));
    if (cData == nullptr || dxfW == nullptr
        || cData->sourceFormat != dx_source_format::DWG
        || !compatibleTarget
        || !m_dwgLayerStateOutputPrepared
        || !m_dwgLayerStateOutputSource.hasLayerStateRecord
        || record.handle
            != m_dwgLayerStateOutputSource.layerStateRecord.handle
        || !hasUnchangedDwgLayerStateOutputSource())
        return false;
    const std::vector<DRW_Variant>& values = record.m_dataEntries.empty()
        ? record.m_values : record.m_dataEntries;
    return std::any_of(values.begin(), values.end(), [](const DRW_Variant& value) {
        return isDxfXRecordLayerStateCompatibilityCode(value.code());
    });
}

bool dx_iface::hasUnchangedDwgLayerStateOutputSource() const noexcept {
    if (!m_dwgLayerStateOutputPrepared)
        return m_dwgLayerStateOutputOwner == nullptr
            && m_dwgLayerStateOutputGeneration == 0u
            && m_dwgLayerStateOutputSourceVersion == DRW::UNKNOWNV;
    if (cData == nullptr || m_dwgLayerStateOutputOwner != cData
        || m_dwgLayerStateOutputGeneration != cData->importGeneration
        || (m_dwgLayerStateOutputSourceVersion != DRW::AC1018
            && m_dwgLayerStateOutputSourceVersion != DRW::AC1021
            && m_dwgLayerStateOutputSourceVersion != DRW::AC1024)
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != m_dwgLayerStateOutputSourceVersion)
        return false;
    const DRW::Version sourceVersion =
        m_dwgLayerStateOutputSourceVersion;
    if (sourceVersion == DRW::AC1024
        && m_dwgLayerStateOutputSource.extensionDictionary.m_entries.size() == 3u
        && m_dwgLayerStateOutputSource.extensionDictionary.hasDwgCommonLinkTail()
        && !hasConsistentAc1024LayerStateSourceGraph())
        return false;
    std::uint32_t controlHandle = 0u;
    std::uint32_t extensionHandle = 0u;
    if (!cData->getLayerTableControlExtensionDictionary(
            controlHandle, extensionHandle)
        || controlHandle != m_dwgLayerStateOutputSource.layerControlHandle
        || extensionHandle
            != m_dwgLayerStateOutputSource.extensionDictionary.handle)
        return false;
    const auto uniqueDictionary = [this](std::uint32_t handle)
            -> const DRW_Dictionary* {
        const DRW_Dictionary* found = nullptr;
        for (const DRW_Dictionary& row : cData->dictionaries) {
            if (row.handle != handle)
                continue;
            if (found != nullptr)
                return nullptr;
            found = &row;
        }
        return found;
    };
    const auto uniqueXRecord = [this](std::uint32_t handle)
            -> const DRW_XRecord* {
        const DRW_XRecord* found = nullptr;
        for (const DRW_XRecord& row : cData->xRecords) {
            if (row.handle != handle)
                continue;
            if (found != nullptr)
                return nullptr;
            found = &row;
        }
        return found;
    };
    const auto sameDictionary = [sourceVersion](
                                  const DRW_Dictionary& expected,
                                  const DRW_Dictionary& actual) {
        if (!standardDwgCommonEqual(expected, actual, sourceVersion)
            || expected.hardOwner != actual.hardOwner
            || expected.cloning != actual.cloning || expected.countCap
            || actual.countCap
            || !expected.hasCompleteDwgEntries()
            || !actual.hasCompleteDwgEntries()
            || expected.m_entries.size() != actual.m_entries.size())
            return false;
        for (std::size_t index = 0u; index < expected.m_entries.size(); ++index) {
            const auto& a = expected.m_entries[index];
            const auto& b = actual.m_entries[index];
            if (a.m_name != b.m_name || a.m_handle != b.m_handle
                || a.m_dxfHandleCode != b.m_dxfHandleCode)
                return false;
        }
        return true;
    };
    const bool recheckAc1024EmptyRootWire = sourceVersion == DRW::AC1024
        && m_dwgLayerStateOutputSource.extensionDictionary.m_entries.size() == 1u
        && !m_dwgLayerStateOutputSource.hasLayerStateRecord;
    const bool recheckAc1021TwoRootWire = sourceVersion == DRW::AC1021
        && m_dwgLayerStateOutputSource.extensionDictionary.m_entries.size() == 2u
        && m_dwgLayerStateOutputSource.hasLayerStateRecord;
    const auto frameMatches = [this, sourceVersion, recheckAc1024EmptyRootWire,
                               recheckAc1021TwoRootWire, extensionHandle, &sameDictionary](
                                  const DRW_Dictionary& source) {
        const dx_data::StandardDwgFrameKey key{
            cData->importGeneration, source.handle};
        const auto frame = cData->m_standardDwgObjectFrames.find(key);
        if (cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u
            || frame == cData->m_standardDwgObjectFrames.end()
            || frame->second.raw.m_objectType != 42
            || frame->second.raw.m_handle != source.handle
            || frame->second.raw.m_version != sourceVersion
            || frame->second.raw.m_isEntity
            || frame->second.raw.m_hasDataStorage
            || !frame->second.payloadMatched
            || !frame->second.typedBaseline
            || frame->second.opaquePayload)
            return false;
        const auto* baseline = dynamic_cast<const DRW_Dictionary*>(
            frame->second.typedBaseline.get());
        return baseline != nullptr && sameDictionary(source, *baseline)
            && (!recheckAc1024EmptyRootWire
                || ac1024EmptyLayerStateDictionaryWireComplete(frame->second.raw, source))
            && (!recheckAc1021TwoRootWire
                || (hasAc1021LayerStateFrameProvenance(source, dwgObjType::DICTIONARY)
                    && ac1021LayerStateDictionaryWireComplete(frame->second.raw, source,
                        extensionHandle, m_dwgLayerStateOutputSource.layerStatesDictionary.handle)));
    };
    const auto xrecordFrameMatches = [this, sourceVersion, recheckAc1021TwoRootWire](
            const DRW_XRecord& source) {
        const dx_data::StandardDwgFrameKey key{
            cData->importGeneration, source.handle};
        const auto frame = cData->m_standardDwgObjectFrames.find(key);
        return cData->m_opaqueDwgSourceFrameIdentities.count(key) == 1u
            && frame != cData->m_standardDwgObjectFrames.end()
            && frame->second.raw.m_objectType == dwgObjType::XRECORD
            && frame->second.raw.m_handle == source.handle
            && frame->second.raw.m_version == sourceVersion
            && !frame->second.raw.m_isEntity
            && !frame->second.raw.m_hasDataStorage
            && frame->second.payloadMatched
            && frame->second.typedBaseline
            && !frame->second.opaquePayload
            && standardDwgModelsEqual(
                source, *frame->second.typedBaseline, sourceVersion, dwgObjType::XRECORD)
            && (!recheckAc1021TwoRootWire
                || (hasAc1021LayerStateFrameProvenance(source, dwgObjType::XRECORD)
                    && ac1021LayerStateXrecordWireComplete(frame->second.raw, source)));
    };
    const DRW_Dictionary* extension = uniqueDictionary(extensionHandle);
    const DRW_Dictionary* states = uniqueDictionary(
        m_dwgLayerStateOutputSource.layerStatesDictionary.handle);
    const DRW_XRecord* layerStateRecord =
        m_dwgLayerStateOutputSource.hasLayerStateRecord
        ? uniqueXRecord(m_dwgLayerStateOutputSource.layerStateRecord.handle)
        : nullptr;
    if (extension == nullptr || states == nullptr
        || !sameDictionary(m_dwgLayerStateOutputSource.extensionDictionary,
                           *extension)
        || !sameDictionary(m_dwgLayerStateOutputSource.layerStatesDictionary,
                           *states)
        || !frameMatches(*extension) || !frameMatches(*states)
        || (m_dwgLayerStateOutputSource.hasLayerStateRecord
            && (layerStateRecord == nullptr
                || !standardDwgModelsEqual(
                    m_dwgLayerStateOutputSource.layerStateRecord,
                    *layerStateRecord, sourceVersion, dwgObjType::XRECORD)
                || !xrecordFrameMatches(*layerStateRecord))))
        return false;
    for (const DRW_Dictionary& expected :
         m_dwgLayerStateOutputSource.layerStateCompanionDictionaries) {
        const DRW_Dictionary* actual = uniqueDictionary(expected.handle);
        if (actual == nullptr || !sameDictionary(expected, *actual)
            || actual->parentHandle != extension->handle
            || !actual->m_entries.empty() || !frameMatches(*actual))
            return false;
    }
    const bool threeRoot = sourceVersion == DRW::AC1024
        && m_dwgLayerStateOutputSource.extensionDictionary.m_entries.size() == 3u
        && m_dwgLayerStateOutputSource.extensionDictionary.hasDwgCommonLinkTail();
    if (threeRoot && (!m_dwgLayerStateOutputSource.nestedDictionary
        || !m_dwgLayerStateOutputSource.nestedRecord
        || !m_dwgLayerStateOutputSource.nestedScaleHandle)) return false;
    if (m_dwgLayerStateOutputSource.nestedDictionary
        || m_dwgLayerStateOutputSource.nestedRecord
        || m_dwgLayerStateOutputSource.nestedScaleHandle) {
        const auto& snapshot = m_dwgLayerStateOutputSource;
        if (!snapshot.nestedDictionary || !snapshot.nestedRecord || !snapshot.nestedScaleHandle
            || !snapshot.hasLayerStateRecord || layerStateRecord == nullptr
            || layerStateRecord->xDictHandle != snapshot.nestedDictionary->handle)
            return false;
        const auto* nestedDictionary = uniqueDictionary(snapshot.nestedDictionary->handle);
        const auto* nestedRecord = uniqueXRecord(snapshot.nestedRecord->handle);
        if (!nestedDictionary || !nestedRecord || !sameDictionary(*snapshot.nestedDictionary, *nestedDictionary)
            || !frameMatches(*nestedDictionary)
            || !standardDwgModelsEqual(*snapshot.nestedRecord, *nestedRecord, sourceVersion, dwgObjType::XRECORD)
            || !xrecordFrameMatches(*nestedRecord) || nestedDictionary->m_entries.size() != 1u
            || nestedDictionary->m_entries.front().m_handle != nestedRecord->handle
            || nestedRecord->parentHandle != nestedDictionary->handle
            || nestedRecord->m_handleValues.size() != 1u
            || nestedRecord->m_handleValues.front().first != 330
            || nestedRecord->m_handleValues.front().second != snapshot.nestedScaleHandle)
            return false;
    }
    const auto root = std::find_if(
        extension->m_entries.begin(), extension->m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_LAYERSTATES";
        });
    if (root == extension->m_entries.end()
        || std::count_if(extension->m_entries.begin(), extension->m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_LAYERSTATES";
            }) != 1u)
        return false;
    if (root->m_handle != states->handle)
        return false;
    if (!m_dwgLayerStateOutputSource.hasLayerStateRecord)
        return states->m_entries.empty();
    return states->m_entries.size() == 1u
        && states->m_entries.front().m_handle == layerStateRecord->handle
        && layerStateRecord->parentHandle == states->handle
        && layerStateRecord->tType == DRW::XRECORD
        && !layerStateRecord->m_rawDataValid
        && !layerStateRecord->hasDwgRawDataSourceRecord()
        && layerStateRecord->hasDwgCommonLinkTail();
}

bool dx_iface::inspectDwgLayerStateAppIdTables(
        const dxfRW::DxfTablesWriteView& view) noexcept {
    if (!m_dwgLayerStateOutputPrepared || m_dwgLayerStateOutputSourceVersion != DRW::AC1024
        || m_dwgLayerStateOutputSource.extensionDictionary.m_entries.size() != 3u
        || !m_dwgLayerStateOutputSource.extensionDictionary.hasDwgCommonLinkTail())
        return true;
    if (!cData || !dxfW || m_dwgLayerStateAppIdTableInspected
        || view.version != DRW::AC1024 || view.version != dxfW->getVersion()
        || !hasUnchangedDwgLayerStateOutputSource()
        || !hasQualifiedDwgLayerStateAppId(0x12u, "ACAD")) return false;
    try {
        const auto emitted = dxfW->dxfWriteEmittedSourceTableHandle(0x12u);
        if (!emitted || emitted == DRW::NoHandle
            || dxfW->dxfWriteRecordHandleCount(emitted) != 1u
            || !dxfW->dxfWriteRecordHasIdentity(emitted, "APPID", "TABLES")) return false;
        unsigned names = 0u, handles = 0u, matched = 0u;
        const bool inspected = dx_symbol_output::inspect(view, [&](const dx_symbol_output::NameRecord& row) {
            if (row.handle == emitted) ++handles;
            if (row.type == dx_symbol_output::Kind::AppId && asciiIdentifierEquals(row.name, "ACAD")) {
                ++names;
                if (row.qualified && row.name == "ACAD" && row.handle == emitted
                    && row.tableHandle != 0u && row.tableHandle != DRW::NoHandle
                    && row.owner == row.tableHandle) ++matched;
            }
            return true;
        });
        m_dwgLayerStateAppIdTableInspected = inspected && names == 1u && handles == 1u && matched == 1u;
        return m_dwgLayerStateAppIdTableInspected;
    } catch (...) { return false; }
}

bool dx_iface::inspectDwgLayerStateNestedObjects(
        const dxfRW::DxfObjectsWriteView& view) noexcept {
    const auto& snapshot = m_dwgLayerStateOutputSource;
    if (!m_dwgLayerStateOutputPrepared || m_dwgLayerStateOutputSourceVersion != DRW::AC1024
        || snapshot.extensionDictionary.m_entries.size() != 3u
        || !snapshot.extensionDictionary.hasDwgCommonLinkTail()) return true;
    if (!cData || !dxfW || !snapshot.nestedDictionary || !snapshot.nestedRecord || !snapshot.nestedScaleHandle
        || !m_dwgLayerStateAppIdTableInspected || m_dwgLayerStateNestedInspected
        || view.version != DRW::AC1024 || view.version != dxfW->getVersion()
        || !hasUnchangedDwgLayerStateOutputSource()) return false;
    try {
        const auto companion = std::find_if(snapshot.layerStateCompanionDictionaries.begin(),
            snapshot.layerStateCompanionDictionaries.end(), [](const DRW_Dictionary& value) {
                return !value.extData.empty();
            });
        const auto scale = std::find_if(cData->scales.begin(), cData->scales.end(),
            [&snapshot](const DRW_Scale& value) { return value.handle == snapshot.nestedScaleHandle; });
        if (companion == snapshot.layerStateCompanionDictionaries.end() || scale == cData->scales.end()
            || std::count_if(snapshot.layerStateCompanionDictionaries.begin(),
                             snapshot.layerStateCompanionDictionaries.end(),
                             [](const DRW_Dictionary& value) { return !value.extData.empty(); }) != 1
            || std::count_if(cData->scales.begin(), cData->scales.end(),
                [&snapshot](const DRW_Scale& value) { return value.handle == snapshot.nestedScaleHandle; }) != 1)
            return false;
        const auto* context = dxfW->getWritingContext();
        if (!context) return false;
        const auto map = [this, context, &snapshot](std::uint32_t source, std::uint32_t& output) {
            if (!source) { output = 0u; return true; }
            if (source == snapshot.layerControlHandle) { output = 2u; return true; }
            if (source == DRW::NoHandle || context->ambiguousSourceHandles.count(source)) return false;
            output = dxfW->remapHandle(source);
            return output && output != DRW::NoHandle;
        };
        std::uint32_t companionHandle = 0u, dictionaryHandle = 0u, recordHandle = 0u, scaleHandle = 0u;
        std::uint32_t rootHandle = 0u, parentRecord = 0u, scaleOwner = 0u, nodHandle = 0u;
        if (!map(companion->handle, companionHandle) || !map(snapshot.nestedDictionary->handle, dictionaryHandle)
            || !map(snapshot.nestedRecord->handle, recordHandle) || !map(scale->handle, scaleHandle)
            || !map(snapshot.extensionDictionary.handle, rootHandle) || !map(snapshot.layerStateRecord.handle, parentRecord)
            || !map(scale->parentHandle, scaleOwner) || !map(cData->namedObjectDictionary.handle, nodHandle)) return false;
        for (const auto& item : {std::make_pair(companionHandle, "DICTIONARY"),
                                std::make_pair(dictionaryHandle, "DICTIONARY"),
                                std::make_pair(recordHandle, "XRECORD"),
                                std::make_pair(scaleHandle, "SCALE")})
            if (dxfW->dxfWriteRecordHandleCount(item.first) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(item.first, item.second, "OBJECTS")) return false;
        if (!dxfW->dxfWriteRecordHasOwner(companionHandle, rootHandle)
            || !dxfW->dxfWriteRecordHasOwner(dictionaryHandle, parentRecord)
            || !dxfW->dxfWriteRecordHasOwner(recordHandle, dictionaryHandle)
            || !dxfW->dxfWriteRecordHasOwner(scaleHandle, scaleOwner)
            || !dxfW->dxfWriteRecordHasOwner(scaleOwner, nodHandle)
            || !dxfW->dxfWriteRecordHasIdentity(nodHandle, "DICTIONARY", "OBJECTS")) return false;
        unsigned companions = 0u, dictionaries = 0u, records = 0u, scales = 0u, roots = 0u;
        const bool inspected = dx_standard_output::inspectSelected(view,
            [&](std::string_view, std::uint32_t handle) {
                return handle == companionHandle || handle == dictionaryHandle
                    || handle == recordHandle || handle == scaleHandle || handle == nodHandle;
            }, [&](const dx_standard_output::Shape& shape, std::string_view body) {
                dx_standard_output::Decoder decoder(view);
                if (shape.handle == nodHandle) {
                    if (++roots != 1u || shape.kind != dx_standard_output::Family::Dictionary) return false;
                    return decoder.decodeRecord<DRW_Dictionary>(body, [&](const DRW_Dictionary& actual) {
                        using Role = DRW_Dictionary::Entry::DxfHandleCode;
                        return actual.hasCompleteDxfEntries() && actual.parentHandle == 0u
                            && std::count_if(actual.m_entries.begin(), actual.m_entries.end(), [&](const auto& entry) {
                                return entry.m_name == "ACAD_SCALELIST" && entry.m_handle == scaleOwner
                                    && entry.m_dxfHandleCode == Role::SoftOwner;
                            }) == 1
                            && std::count_if(actual.m_entries.begin(), actual.m_entries.end(), [&](const auto& entry) {
                                return entry.m_handle == scaleOwner || asciiIdentifierEquals(entry.m_name, "ACAD_SCALELIST");
                            }) == 1;
                    });
                }
                if (shape.handle == companionHandle || shape.handle == dictionaryHandle) {
                    const auto& expected = shape.handle == companionHandle ? *companion : *snapshot.nestedDictionary;
                    auto& count = shape.handle == companionHandle ? companions : dictionaries;
                    if (++count != 1u || shape.kind != dx_standard_output::Family::Dictionary) return false;
                    return decoder.decodeRecord<DRW_Dictionary>(body, [&](const DRW_Dictionary& actual) {
                        std::vector<std::uint32_t> refs;
                        return dx_standard_output::equal(expected, actual, map, refs)
                            && (shape.handle != dictionaryHandle || std::count(refs.begin(), refs.end(), recordHandle) == 1);
                    });
                }
                if (shape.handle == recordHandle) {
                    if (++records != 1u || shape.kind != dx_standard_output::Family::Xrecord) return false;
                    return decoder.decodeRecord<DRW_XRecord>(body, [&](const DRW_XRecord& actual) {
                        std::vector<std::uint32_t> refs;
                        return dx_standard_output::equal(*snapshot.nestedRecord, actual, map, refs)
                            && std::count(refs.begin(), refs.end(), scaleHandle) == 1;
                    });
                }
                if (shape.handle != scaleHandle || ++scales != 1u || shape.kind != dx_standard_output::Family::Other
                    || !scaleRawTransportEqual(*scale, body, view, map)) return false;
                return decoder.decodeRecord<DRW_Scale>(body, [&](const DRW_Scale& actual) {
                    return actual.handle == scaleHandle && actual.parentHandle == scaleOwner
                        && actual.reactorHandles == std::vector<std::uint32_t>{scaleOwner}
                        && scaleFieldsEqual(*scale, actual);
                });
            });
        m_dwgLayerStateNestedInspected = inspected && companions == 1u && dictionaries == 1u
            && records == 1u && scales == 1u && roots == 1u;
        return m_dwgLayerStateNestedInspected;
    } catch (...) { return false; }
}

bool dx_iface::finalizeDwgLayerStateOutputDependencies() const noexcept {
    if (!hasUnchangedDwgLayerStateOutputSource()) return false;
    if (!m_dwgLayerStateOutputPrepared) return true;
    if (!m_dwgLayerStateOutputInspected) return false;
    const auto& source = m_dwgLayerStateOutputSource;
    if (!source.nestedDictionary) return true;
    if (!dxfW || !cData || !source.nestedRecord || !m_dwgLayerStateAppIdTableInspected
        || !m_dwgLayerStateNestedInspected || !m_dwgScalesInspected || !hasUnchangedDwgScales()) return false;
    try {
    const auto app = dxfW->dxfWriteEmittedSourceTableHandle(0x12u);
    const auto root = dxfW->remapHandle(source.extensionDictionary.handle);
    const auto states = dxfW->remapHandle(source.layerStatesDictionary.handle);
    const auto dictionary = dxfW->remapHandle(source.nestedDictionary->handle);
    const auto record = dxfW->remapHandle(source.nestedRecord->handle);
    const auto parent = dxfW->remapHandle(source.layerStateRecord.handle);
    const auto scale = std::find_if(cData->scales.begin(), cData->scales.end(),
        [&source](const DRW_Scale& value) { return value.handle == source.nestedScaleHandle; });
    if (!app || app == DRW::NoHandle
        || !dxfW->dxfWriteSourceObjectHasIdentity(source.extensionDictionary.handle, root,
                                                   "DICTIONARY", "OBJECTS", 2u)
        || !dxfW->dxfWriteSourceObjectHasIdentity(source.layerStatesDictionary.handle, states,
                                                   "DICTIONARY", "OBJECTS", root)
        || !dxfW->dxfWriteSourceObjectHasIdentity(source.layerStateRecord.handle, parent,
                                                   "XRECORD", "OBJECTS", states)) return false;
    for (const auto& companion : source.layerStateCompanionDictionaries)
        if (!dxfW->dxfWriteSourceObjectHasIdentity(companion.handle, dxfW->remapHandle(companion.handle),
                                                   "DICTIONARY", "OBJECTS", root)) return false;
    return app && app != DRW::NoHandle
        && dxfW->dxfWriteSourceTableHasIdentity(0x12u, app, "APPID", 9u)
        && dxfW->dxfWriteSourceObjectHasIdentity(source.nestedDictionary->handle, dictionary,
                                                 "DICTIONARY", "OBJECTS", parent)
        && dxfW->dxfWriteSourceObjectHasIdentity(source.nestedRecord->handle, record,
                                                 "XRECORD", "OBJECTS", dictionary)
        && scale != cData->scales.end()
        && dxfW->dxfWriteSourceObjectHasIdentity(scale->parentHandle, dxfW->remapHandle(scale->parentHandle),
                                                 "DICTIONARY", "OBJECTS", dxfW->remapHandle(cData->namedObjectDictionary.handle))
        && dxfW->dxfWriteSourceObjectHasIdentity(scale->handle, dxfW->remapHandle(scale->handle),
                                                 "SCALE", "OBJECTS", dxfW->remapHandle(scale->parentHandle));
    } catch (...) { return false; }
}

bool dx_iface::inspectDwgLayerStateOutput(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    m_dwgLayerStateOutputInspected = false;
    if (!m_dwgLayerStateOutputPrepared)
        return true;
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "LayerStates DWG staged output rejected: " << reason
                      << '\n';
        return false;
    };
    const bool compatibleTarget =
        m_dwgLayerStateOutputSourceVersion == DRW::AC1024
            ? view.version == DRW::AC1024
        : m_dwgLayerStateOutputSourceVersion == DRW::AC1021
            && (view.version == DRW::AC1021
                || view.version == DRW::AC1024);
    if (cData == nullptr || dxfW == nullptr
        || view.version != dxfW->getVersion() || !compatibleTarget
        || !hasUnchangedDwgLayerStateOutputSource())
        return reject("source snapshot or output version");
    const bool threeRoot = m_dwgLayerStateOutputSource.nestedDictionary.has_value();
    if (threeRoot && (!m_dwgLayerStateAppIdTableInspected || !m_dwgScalesInspected
        || !hasUnchangedDwgScales() || !inspectDwgLayerStateNestedObjects(view)))
        return reject("AC1024 three-root staged dependencies are not yet qualified");
    const auto& tableProof = m_standardDwgLayerControlOutputProof;
    const auto& source = m_dwgLayerStateOutputSource;
    if (!tableProof.inspected || !tableProof.matched
        || tableProof.generation != m_dwgLayerStateOutputGeneration
        || tableProof.sourceControl != source.layerControlHandle
        || tableProof.sourceDictionary != source.extensionDictionary.handle
        || tableProof.emittedTable != 2u)
        return reject("LAYER_CONTROL to emitted LAYER TABLE proof");
    try {
        const auto mapHandle = [this, &source](std::uint32_t input,
                                               std::uint32_t& output) {
            output = 0u;
            if (input == 0u)
                return true;
            if (input == source.layerControlHandle) {
                output = 2u;
                return true;
            }
            if (source.nestedScaleHandle && input == source.nestedScaleHandle) {
                const auto scale = std::find_if(cData->scales.begin(), cData->scales.end(),
                    [input](const DRW_Scale& value) { return value.handle == input; });
                const auto* context = dxfW->getWritingContext();
                if (scale == cData->scales.end() || context == nullptr
                    || context->ambiguousSourceHandles.count(input) != 0u
                    || context->ambiguousSourceHandles.count(scale->parentHandle) != 0u) return false;
                output = dxfW->remapHandle(input);
                const auto owner = dxfW->remapHandle(scale->parentHandle);
                return output && output != DRW::NoHandle && owner && owner != DRW::NoHandle
                    && dxfW->dxfWriteRecordHandleCount(output) == 1u
                    && dxfW->dxfWriteRecordHasIdentity(output, "SCALE", "OBJECTS")
                    && dxfW->dxfWriteRecordHasOwner(output, owner);
            }
            const auto* context = dxfW->getWritingContext();
            if (input == DRW::NoHandle || context == nullptr)
                return false;
            const DRW_XRecord& record = source.layerStateRecord;
            const bool isSelectedPayloadReference = std::any_of(
                record.m_handleValues.begin(), record.m_handleValues.end(),
                [input](const auto& reference) {
                    return reference.second == input
                        && (reference.first == 330 || reference.first == 331);
                });
            if (isSelectedPayloadReference) {
                // A payload group 330/331 supplies a typed table-reference
                // role. Resolve this selected LayerStates XRECORD through its
                // witnessed LAYER/LTYPE table binding, including when the
                // source table identity needs remapping.
                if (input == record.handle || input == record.parentHandle
                    || input == source.layerControlHandle
                    || input == source.extensionDictionary.handle
                    || input == source.layerStatesDictionary.handle
                    || input == record.xDictHandle
                    || std::find(record.reactorHandles.begin(),
                        record.reactorHandles.end(), input)
                        != record.reactorHandles.end()
                    || std::any_of(
                        source.layerStateCompanionDictionaries.begin(),
                        source.layerStateCompanionDictionaries.end(),
                        [input](const DRW_Dictionary& dictionary) {
                            return dictionary.handle == input;
                        }))
                    return false;
                bool roleFound = false;
                std::uint32_t roleOutput = 0u;
                for (const auto& reference : record.m_handleValues) {
                    if (reference.second != input)
                        continue;
                    std::uint32_t emitted = 0u;
                    if (reference.first == 330) {
                        const auto layer = std::find_if(
                            cData->layers.begin(), cData->layers.end(),
                            [input](const DRW_Layer& candidate) {
                                return candidate.handle == input;
                            });
                        if (layer == cData->layers.end()
                            || layer->parentHandle
                                != source.layerControlHandle
                            || std::count_if(cData->layers.begin(),
                                cData->layers.end(), [input](
                                    const DRW_Layer& candidate) {
                                    return candidate.handle == input;
                                }) != 1u)
                            return false;
                        emitted = dxfW->dxfWriteEmittedSourceTableHandle(input);
                        if (dxfW->dxfWriteRecordHandleCount(emitted) != 1u
                            || !dxfW->dxfWriteRecordHasIdentity(
                                emitted, "LAYER", "TABLES"))
                            return false;
                    } else if (reference.first == 331) {
                        const auto lineType = std::find_if(
                            cData->lineTypes.begin(), cData->lineTypes.end(),
                            [input](const DRW_LType& candidate) {
                                return candidate.handle == input;
                            });
                        if (lineType == cData->lineTypes.end()
                            || std::count_if(cData->lineTypes.begin(),
                                cData->lineTypes.end(), [input](
                                    const DRW_LType& candidate) {
                                    return candidate.handle == input;
                                }) != 1u)
                            return false;
                        emitted = dxfW->dxfWriteSourceLinetypeTargetHandle(
                            input);
                        if (emitted == 0u || emitted == DRW::NoHandle
                            || dxfW->dxfWriteRecordHandleCount(emitted) != 1u
                            || !dxfW->dxfWriteRecordHasIdentity(
                                emitted, "LTYPE", "TABLES"))
                            return false;
                    } else {
                        return false;
                    }
                    if (roleFound && roleOutput != emitted)
                        return false;
                    roleFound = true;
                    roleOutput = emitted;
                }
                if (!roleFound || roleOutput == 0u
                    || roleOutput == DRW::NoHandle)
                    return false;
                output = roleOutput;
                return true;
            }
            if (context->ambiguousSourceHandles.count(input) != 0u)
                return false;
            output = dxfW->remapHandle(input);
            return output != 0u && output != DRW::NoHandle;
        };
        std::uint32_t emittedExtension = 0u;
        std::uint32_t emittedStates = 0u;
        std::uint32_t emittedLayerStateRecord = 0u;
        if (!mapHandle(source.extensionDictionary.handle, emittedExtension)
            || !mapHandle(source.layerStatesDictionary.handle, emittedStates)
            || (source.hasLayerStateRecord
                && !mapHandle(source.layerStateRecord.handle,
                              emittedLayerStateRecord))
            || emittedExtension == emittedStates
            || dxfW->dxfWriteRecordHandleCount(2u) != 1u
            || !dxfW->dxfWriteRecordHasIdentity(2u, "TABLE", "TABLES")
            || !dxfW->dxfWriteRecordHasOwner(2u, 0u)
            || dxfW->dxfWriteRecordHandleCount(emittedExtension) != 1u
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedExtension, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(emittedExtension, 2u)
            || dxfW->dxfWriteRecordHandleCount(emittedStates) != 1u
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedStates, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(
                emittedStates, emittedExtension)
            || (source.hasLayerStateRecord
                && (emittedLayerStateRecord == 0u
                    || emittedLayerStateRecord == emittedStates
                    || emittedLayerStateRecord == emittedExtension
                    || dxfW->dxfWriteRecordHandleCount(
                        emittedLayerStateRecord) != 1u
                    || !dxfW->dxfWriteRecordHasIdentity(
                        emittedLayerStateRecord, "XRECORD", "OBJECTS")
                    || !dxfW->dxfWriteRecordHasOwner(
                        emittedLayerStateRecord, emittedStates))))
            return reject("dictionary identities or owner roles");

        std::map<std::uint32_t, const DRW_Dictionary*>
            expectedDictionaries;
        expectedDictionaries.emplace(
            emittedExtension, &source.extensionDictionary);
        expectedDictionaries.emplace(emittedStates,
                                     &source.layerStatesDictionary);
        std::map<std::uint32_t, const DRW_XRecord*> expectedXrecords;
        if (source.hasLayerStateRecord
            && !expectedXrecords.emplace(
                emittedLayerStateRecord, &source.layerStateRecord).second)
            return reject("LayerStates XRECORD identity is duplicated");
        if (threeRoot) {
            std::uint32_t emittedNestedDictionary = 0u, emittedNestedRecord = 0u;
            if (!source.nestedRecord
                || !mapHandle(source.nestedDictionary->handle, emittedNestedDictionary)
                || !mapHandle(source.nestedRecord->handle, emittedNestedRecord)
                || dxfW->dxfWriteRecordHandleCount(emittedNestedDictionary) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(emittedNestedDictionary, "DICTIONARY", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emittedNestedDictionary, emittedLayerStateRecord)
                || dxfW->dxfWriteRecordHandleCount(emittedNestedRecord) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(emittedNestedRecord, "XRECORD", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emittedNestedRecord, emittedNestedDictionary)
                || !expectedDictionaries.emplace(emittedNestedDictionary, &*source.nestedDictionary).second
                || !expectedXrecords.emplace(emittedNestedRecord, &*source.nestedRecord).second)
                return reject("nested LayerStates identities or owner roles");
        }
        for (const DRW_Dictionary& companion :
             source.layerStateCompanionDictionaries) {
            std::uint32_t emittedCompanion = 0u;
            if (!mapHandle(companion.handle, emittedCompanion)
                || emittedCompanion == emittedExtension
                || emittedCompanion == emittedStates
                || dxfW->dxfWriteRecordHandleCount(emittedCompanion) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(
                    emittedCompanion, "DICTIONARY", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(
                    emittedCompanion, emittedExtension)
                || !expectedDictionaries.emplace(
                    emittedCompanion, &companion).second)
                return reject("LayerStates companion dictionary identity or owner role");
        }

        std::set<std::uint32_t> seen;
        std::set<std::uint32_t> seenXrecords;
        std::string_view selectedName;
        bool bodyMismatch = false;
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&selectedName, &expectedDictionaries, &expectedXrecords](
                    std::string_view name, std::uint32_t handle) {
                selectedName = name;
                return (name == "DICTIONARY"
                        && expectedDictionaries.count(handle) == 1u)
                    || (name == "XRECORD"
                        && expectedXrecords.count(handle) == 1u);
            },
            [&](const auto& shape, std::string_view body) {
                dx_standard_output::Decoder decoder(view);
                if (selectedName == "XRECORD") {
                    const auto expected = expectedXrecords.find(shape.handle);
                    if (expected == expectedXrecords.end()
                        || !seenXrecords.insert(shape.handle).second)
                        return false;
                    std::vector<std::uint32_t> references;
                    const bool decoded = decoder.decodeRecord<DRW_XRecord>(
                        body, [&](const DRW_XRecord& actual) {
                            const bool equal = actual.handle == shape.handle
                                && dx_standard_output::equal(
                                    *expected->second, actual, mapHandle,
                                    references,
                                    dx_standard_output::NoLayerReferences{},
                                    true);
                            if (!equal && debug)
                                std::cerr << "LayerStates XRECORD staged body mismatch: source="
                                          << expected->second->handle
                                          << " emitted=" << shape.handle
                                          << " values="
                                          << expected->second->m_dataEntries.size()
                                          << '/' << actual.m_dataEntries.size()
                                          << " handles="
                                          << expected->second->m_handleValues.size()
                                          << '/' << actual.m_handleValues.size()
                                          << '\n';
                            return equal;
                        });
                    if (!decoded)
                        bodyMismatch = true;
                    if (decoded && source.hasLayerStateRecord
                        && expected->second->handle == source.layerStateRecord.handle) {
                        for (const auto& reference :
                             source.layerStateRecord.m_handleValues) {
                            const std::uint32_t sourceTarget = reference.second;
                            std::uint32_t emittedTarget = 0u;
                            if (reference.first == 330) {
                                const auto layer = std::find_if(
                                    cData->layers.begin(), cData->layers.end(),
                                    [sourceTarget](const DRW_Layer& candidate) {
                                        return candidate.handle == sourceTarget;
                                    });
                                const std::size_t layerCount =
                                    std::count_if(cData->layers.begin(),
                                        cData->layers.end(),
                                        [sourceTarget](const DRW_Layer& candidate) {
                                            return candidate.handle == sourceTarget;
                                        });
                                if (layer == cData->layers.end())
                                    continue;
                                if (layerCount != 1u
                                    || layer->parentHandle
                                        != source.layerControlHandle
                                    || !mapHandle(sourceTarget, emittedTarget)
                                    || dxfW->dxfWriteEmittedSourceTableHandle(
                                        sourceTarget) != emittedTarget
                                    || dxfW->dxfWriteRecordHandleCount(
                                        emittedTarget) != 1u
                                    || !dxfW->dxfWriteRecordHasIdentity(
                                        emittedTarget, "LAYER", "TABLES"))
                                    return false;
                            } else if (reference.first == 331) {
                                const auto lineType = std::find_if(
                                    cData->lineTypes.begin(),
                                    cData->lineTypes.end(),
                                    [sourceTarget](const DRW_LType& candidate) {
                                        return candidate.handle == sourceTarget;
                                    });
                                const std::size_t lineTypeCount =
                                    std::count_if(cData->lineTypes.begin(),
                                        cData->lineTypes.end(),
                                        [sourceTarget](const DRW_LType& candidate) {
                                            return candidate.handle == sourceTarget;
                                        });
                                if (lineType == cData->lineTypes.end())
                                    continue;
                                const std::uint32_t registeredTarget =
                                    dxfW->dxfWriteSourceLinetypeTargetHandle(
                                        sourceTarget);
                                if (lineTypeCount != 1u
                                    || !mapHandle(sourceTarget, emittedTarget)
                                    || registeredTarget != emittedTarget
                                    || dxfW->dxfWriteRecordHandleCount(
                                        emittedTarget) != 1u
                                    || !dxfW->dxfWriteRecordHasIdentity(
                                        emittedTarget, "LTYPE", "TABLES"))
                                    return false;
                            }
                        }
                    }
                    for (const std::uint32_t reference : references)
                        if (reference == 0u || reference == DRW::NoHandle
                            || dxfW->dxfWriteRecordHandleCount(reference) != 1u)
                            return false;
                    return decoded;
                }
                if (selectedName != "DICTIONARY"
                    || !seen.insert(shape.handle).second)
                    return false;
                const auto expectedEntry = expectedDictionaries.find(
                    shape.handle);
                if (expectedEntry == expectedDictionaries.end())
                    return false;
                const DRW_Dictionary* expected = expectedEntry->second;
                const bool decoded = decoder.decodeRecord<DRW_Dictionary>(
                    body, [&](const DRW_Dictionary& actual) {
                        std::vector<std::uint32_t> references;
                        const bool equal = dx_standard_output::equal(
                            *expected, actual, mapHandle, references);
                        if (!equal) {
                            bodyMismatch = true;
                            if (debug)
                                std::cerr << "LayerStates DICTIONARY body mismatch: source="
                                          << expected->handle << " actual="
                                          << actual.handle << " owner="
                                          << actual.parentHandle << " entries="
                                          << actual.m_entries.size() << " expectedEntries="
                                          << expected->m_entries.size() << " reactors="
                                          << actual.reactorHandles.size()
                                          << " expected-owner=" << expected->parentHandle
                                          << " expected-hard/cloning="
                                          << expected->hardOwner << '/'
                                          << expected->cloning << " actual-hard/cloning="
                                          << actual.hardOwner << '/'
                                          << actual.cloning << " flags="
                                          << expected->flags << '/' << actual.flags
                                          << " names=" << expected->name.size() << '/'
                                          << actual.name.size() << " xdict="
                                          << expected->xDictHandle << '/'
                                          << actual.xDictHandle << " app/eed="
                                          << expected->appData.size() << '/'
                                          << actual.appData.size() << '/'
                                          << expected->extData.size() << '/'
                                          << actual.extData.size() << " entries="
                                          << (expected->m_entries.empty() ? "-"
                                              : expected->m_entries.front().m_name)
                                          << ':'
                                          << (expected->m_entries.empty() ? 0u
                                              : expected->m_entries.front().m_handle)
                                          << ':'
                                          << (expected->m_entries.empty() ? 0
                                              : static_cast<int>(expected->m_entries.front().m_dxfHandleCode))
                                          << "/"
                                          << (actual.m_entries.empty() ? "-"
                                              : actual.m_entries.front().m_name)
                                          << ':'
                                          << (actual.m_entries.empty() ? 0u
                                              : actual.m_entries.front().m_handle)
                                          << ':'
                                          << (actual.m_entries.empty() ? 0
                                              : static_cast<int>(actual.m_entries.front().m_dxfHandleCode))
                                          << '\n';
                        }
                        return equal;
                    });
                if (!decoded && debug)
                    std::cerr << "LayerStates DICTIONARY decode mismatch: selected="
                              << selectedName << " shape=" << shape.handle
                              << " expected=" << expected->handle
                              << " body-bytes=" << body.size() << '\n';
                return decoded;
            });
        if (!inspected || seen.size() != expectedDictionaries.size()
            || seenXrecords.size() != expectedXrecords.size()) {
            if (debug)
                std::cerr << "LayerStates staged scan detail: inspected="
                          << inspected << " seen=" << seen.size()
                          << " expected=" << expectedDictionaries.size()
                          << " xrecords=" << seenXrecords.size() << '/'
                          << expectedXrecords.size()
                          << " bodyMismatch=" << bodyMismatch
                          << " emitted=" << emittedExtension << '/'
                          << emittedStates << '/' << emittedLayerStateRecord
                          << '\n';
            return reject("complete staged dictionary bodies or entry roles");
        }
        if (!recordOpaqueDwgOutputQualification(
                source.extensionDictionary.handle)
            || !recordOpaqueDwgOutputQualification(
                source.layerStatesDictionary.handle))
            return reject("callback identity qualification staging");
        for (const DRW_Dictionary& companion :
             source.layerStateCompanionDictionaries)
            if (!recordOpaqueDwgOutputQualification(companion.handle))
                return reject("companion dictionary identity qualification staging");
        if (source.hasLayerStateRecord
            && !recordOpaqueDwgOutputQualification(
                source.layerStateRecord.handle))
            return reject("LayerStates XRECORD identity qualification staging");
        if (threeRoot && (!recordOpaqueDwgOutputQualification(source.nestedDictionary->handle)
            || !recordOpaqueDwgOutputQualification(source.nestedRecord->handle)))
            return reject("nested LayerStates identity qualification staging");
        m_dwgLayerStateOutputInspected = true;
        return true;
    } catch (...) {
        return reject("exception during staged dictionary decoding");
    }
}

bool dx_iface::prepareDwgLayouts(DRW::Version version, bool debug) noexcept {
    m_dwgLayoutOutputSources.clear();
    m_dwgNodDictionaryOutputSources.clear();
    m_dwgLayoutOutputDictionary = DRW_Dictionary{};
    m_dwgLayoutOutputNod = DRW_Dictionary{};
    m_dwgLayoutOutputNodComplete = false;
    m_dwgLayoutOutputNodHandle = 0u;
    m_dwgLayoutOutputNodHardOwner = 0;
    m_dwgLayoutOutputNodEntry = {};
    m_dwgLayoutOutputOwner = nullptr;
    m_dwgLayoutOutputGeneration = 0u;
    m_dwgLayoutOutputSourceVersion = DRW::UNKNOWNV;
    m_dwgLayoutsObjectsInspected = false;
    m_dwgLayoutBlocksInspected = false;
    const auto skip = [debug](const char* stage) {
        if (debug)
            std::cerr << "LAYOUT DWG source profile skipped: " << stage
                      << '\n';
        return true;
    };
    if (cData == nullptr)
        return false;
    if (cData->sourceFormat != dx_source_format::DWG
        || (cData->sourceVersion != DRW::AC1015
            && cData->sourceVersion != DRW::AC1018
            && cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024))
        return true;
    const bool ac1021Profile = cData->sourceVersion == DRW::AC1021;
    const auto hasLayoutIdentity = [this](std::uint32_t handle,
                                           const char* name) {
        return std::count_if(cData->layouts.begin(), cData->layouts.end(),
            [handle, name](const DRW_Layout& layout) {
                return layout.handle == handle && layout.name == name;
            }) == 1u;
    };
    const bool ac1021LineweightsProfile = ac1021Profile
        && cData->layouts.size() == 3u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x102u, "ISO A4 Size")
        && hasLayoutIdentity(0x108u, "Letter Size");
    const bool ac1021ColorwhProfile = ac1021Profile
        && cData->layouts.size() == 3u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x6E6u, "AutoCAD Color Index")
        && hasLayoutIdentity(0x1DBDu, "True Color");
    const bool ac1021TrueTypeProfile = ac1021Profile
        && cData->layouts.size() == 3u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x18Eu, "ANSI A Plot")
        && hasLayoutIdentity(0x194u, "ISO A4 Plot");
    const bool ac1021PlotScreeningProfile = ac1021Profile
        && cData->layouts.size() == 7u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x2BDu, "Fill Patterns")
        && hasLayoutIdentity(0x2C5u, "Grayscales")
        && hasLayoutIdentity(0x2CDu, "Screening 100%")
        && hasLayoutIdentity(0x2D4u, "Screening 25%")
        && hasLayoutIdentity(0x2DBu, "Screening 50%")
        && hasLayoutIdentity(0x2E2u, "Screening 75%");
    const bool ac1021TabletProfile = ac1021Profile
        && cData->layouts.size() == 3u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x1B18u, "ISO A2 Plot")
        && hasLayoutIdentity(0x2B16u, "ANSI C Plot");
    const bool ac1024AerialProfile = cData->sourceVersion == DRW::AC1024
        && cData->layouts.size() == 3u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x59u, "Layout1")
        && hasLayoutIdentity(0x5Eu, "Layout2");
    if (version != (ac1021Profile ? DRW::AC1021 : DRW::AC1024)
        && !(cData->sourceVersion == DRW::AC1015 && version == DRW::AC1015))
        return skip("target is outside the exact source-version DXF profile");

    // Admit the witnessed AC1015/AC1021/AC1024 two-layout or AC1018
    // three-layout profiles. Each route requires a rooted ACAD_LAYOUT
    // dictionary, reciprocal BLOCK_RECORD edges, and bounded dependencies.
    const bool ac1015Profile = cData->sourceVersion == DRW::AC1015;
    const bool ac1018Profile = cData->sourceVersion == DRW::AC1018;
    const std::size_t expectedLayoutCount = ac1021PlotScreeningProfile ? 7u
        :
        (ac1018Profile || ac1024AerialProfile || ac1021LineweightsProfile
            || ac1021TabletProfile || ac1021ColorwhProfile
            || ac1021TrueTypeProfile) ? 3u : 2u;
    if (cData->layouts.size() != expectedLayoutCount
        || !cData->hasNamedObjectDictionary
        || cData->namedObjectDictionary.handle == 0u
        || cData->namedObjectDictionary.handle == DRW::NoHandle
        || cData->namedObjectDictionary.countCap
        || !cData->namedObjectDictionary.hasCompleteDwgEntries())
        return skip("NOD and source-version LAYOUT profile preconditions");
    const auto findDictionary = [this](std::uint32_t handle)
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
    const auto findDictionaryWithDefault = [this](std::uint32_t handle)
            -> const DRW_DictionaryWithDefault* {
        const DRW_DictionaryWithDefault* result = nullptr;
        for (const DRW_DictionaryWithDefault& dictionary :
             cData->dictionaryWithDefaults) {
            if (dictionary.handle != handle)
                continue;
            if (result != nullptr)
                return nullptr;
            result = &dictionary;
        }
        return result;
    };
    const auto findBlockRecord = [this](std::uint32_t handle)
            -> const DRW_Block_Record* {
        const DRW_Block_Record* result = nullptr;
        for (const DRW_Block_Record& record : cData->blockRecords) {
            if (record.handle != handle)
                continue;
            if (result != nullptr)
                return nullptr;
            result = &record;
        }
        return result;
    };
    const auto findXRecord = [this](std::uint32_t handle)
            -> const DRW_XRecord* {
        const DRW_XRecord* result = nullptr;
        for (const DRW_XRecord& record : cData->xRecords) {
            if (record.handle != handle)
                continue;
            if (result != nullptr)
                return nullptr;
            result = &record;
        }
        return result;
    };
    const DRW_Dictionary& nod = cData->namedObjectDictionary;
    const auto rootEntry = std::find_if(nod.m_entries.begin(), nod.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_LAYOUT";
        });
    if (rootEntry == nod.m_entries.end()
        || std::count_if(nod.m_entries.begin(), nod.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_LAYOUT";
            }) != 1u)
        return skip("unique ACAD_LAYOUT NOD entry");
    const DRW_Dictionary* layoutDictionary =
        findDictionary(rootEntry->m_handle);
    const bool expectedLayoutDictionaryCommonTail =
        cData->sourceVersion > DRW::AC1018;
    if (layoutDictionary == nullptr || layoutDictionary->handle == 0u
        || layoutDictionary->handle == DRW::NoHandle
        || layoutDictionary->parentHandle != nod.handle
        || layoutDictionary->hardOwner != 0 || layoutDictionary->cloning != 1
        || layoutDictionary->countCap
        || !layoutDictionary->hasCompleteDwgEntries()
        || layoutDictionary->m_entries.size() != expectedLayoutCount
        || !layoutDictionary->appData.empty()
        || !layoutDictionary->extData.empty()
        || layoutDictionary->hasDataStorageBinaryData()
        || !layoutDictionary->pendingAppIdResolutions.empty()
        || !layoutDictionary->pendingLayerRefResolutions.empty()
        || layoutDictionary->reactorHandles
            != std::vector<std::uint32_t>{nod.handle})
        return skip("ACAD_LAYOUT dictionary source role/shape");
    // DICTIONARY parsing marks this tail validated only after the versioned
    // common links and counted entry handles have been bounded and role
    // checked. AC1015/AC1018 use the legacy unmarked path; AC1021/AC1024
    // require the validated R2007+ marker.
    if (layoutDictionary->hasDwgCommonLinkTail()
            != expectedLayoutDictionaryCommonTail)
        return skip("ACAD_LAYOUT dictionary common-link validation state");

    const std::vector<const char*> expected = ac1021LineweightsProfile
        ? std::vector<const char*>{
            "Model", "ISO A4 Size", "Letter Size"}
        : ac1021ColorwhProfile
        ? std::vector<const char*>{
            "Model", "AutoCAD Color Index", "True Color"}
        : ac1021TrueTypeProfile
        ? std::vector<const char*>{
            "Model", "ANSI A Plot", "ISO A4 Plot"}
        : ac1021PlotScreeningProfile
        ? std::vector<const char*>{
            "Model", "Fill Patterns", "Grayscales", "Screening 100%",
            "Screening 25%", "Screening 50%", "Screening 75%"}
        : ac1021TabletProfile
        ? std::vector<const char*>{
            "Model", "ISO A2 Plot", "ANSI C Plot"}
        : ac1024AerialProfile
        ? std::vector<const char*>{"Model", "Layout1", "Layout2"}
        : std::vector<const char*>{
            "Model", "Layout1",
            ac1018Profile ? "Layout2"
                          : ac1015Profile ? "Layout1"
                          : ac1021Profile ? "dwgmodels.com"
                                          : "Architectural Title Block"};
    std::map<std::uint32_t, DwgLayoutOutputSource> selected;
    std::map<std::uint32_t, DwgNodDictionaryOutputSource>
        selectedNodDictionaries;
    std::set<std::string> selectedNames;
    std::vector<std::uint32_t> stagedLayoutExtensionDictionaries;
    std::vector<std::uint32_t> stagedLayoutExtensionXRecords;
    bool completeNodProfile = false;
    try {
        if (ac1018Profile || ac1015Profile || ac1021Profile) {
            const std::vector<const char*> emptyRootNames =
                (ac1021LineweightsProfile || ac1021ColorwhProfile
                    || ac1021TrueTypeProfile
                    || ac1021PlotScreeningProfile)
                ? std::vector<const char*>{
                    "ACAD_GROUP", "ACAD_PLOTSETTINGS", "ACAD_COLOR"}
                : ac1021Profile
                ? std::vector<const char*>{"ACAD_PLOTSETTINGS"}
                : ac1018Profile
                ? std::vector<const char*>{
                    "ACAD_GROUP", "ACAD_PLOTSETTINGS",
                    "ACAD_MATERIAL", "ACAD_COLOR"}
                : std::vector<const char*>{
                    "ACAD_GROUP", "ACAD_PLOTSETTINGS"};
            bool emptyRootProfile = true;
            for (const char* name : emptyRootNames) {
                const auto entry = std::find_if(
                    nod.m_entries.begin(), nod.m_entries.end(),
                    [name](const DRW_Dictionary::Entry& candidate) {
                        return candidate.m_name == name;
                    });
                if (entry == nod.m_entries.end()
                    || std::count_if(nod.m_entries.begin(), nod.m_entries.end(),
                        [name](const DRW_Dictionary::Entry& candidate) {
                            return candidate.m_name == name;
                        }) != 1u) {
                    emptyRootProfile = false;
                    break;
                }
                const DRW_Dictionary* dictionary = findDictionary(
                    entry->m_handle);
                const auto key = std::make_pair(
                    cData->importGeneration, entry->m_handle);
                if (cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u) {
                    emptyRootProfile = false;
                    break;
                }
                const DRW_UnsupportedObject* frame = nullptr;
                const auto opaqueFrame = cData->m_opaqueDwgSourceFrames.find(key);
                if (opaqueFrame != cData->m_opaqueDwgSourceFrames.end()) {
                    frame = &opaqueFrame->second;
                } else {
                    const auto standardFrame =
                        cData->m_standardDwgObjectFrames.find(key);
                    if (standardFrame != cData->m_standardDwgObjectFrames.end())
                        frame = &standardFrame->second.raw;
                }
                if (dictionary == nullptr
                    || dictionary->handle != entry->m_handle
                    || dictionary->parentHandle != nod.handle
                    || dictionary->hardOwner != 0
                    || dictionary->cloning != 1 || dictionary->countCap
                    || !dictionary->hasCompleteDwgEntries()
                    || !dictionary->m_entries.empty()
                    || !dictionary->appData.empty()
                    || !dictionary->extData.empty()
                    || dictionary->hasDataStorageBinaryData()
                    || dictionary->hasDwgCommonLinkTail()
                    || !dictionary->pendingAppIdResolutions.empty()
                    || !dictionary->pendingLayerRefResolutions.empty()
                    || dictionary->reactorHandles
                        != std::vector<std::uint32_t>{nod.handle}
                    || frame == nullptr || frame->m_objectType != 42
                    || frame->m_handle != entry->m_handle
                    || frame->m_isEntity
                    || frame->m_version != cData->sourceVersion
                    || frame->m_hasDataStorage) {
                    emptyRootProfile = false;
                    break;
                }
                DwgNodDictionaryOutputSource snapshot;
                snapshot.model = *dictionary;
                snapshot.nodEntry = *entry;
                if (!selectedNodDictionaries.emplace(
                        dictionary->handle, std::move(snapshot)).second) {
                    emptyRootProfile = false;
                    break;
                }
            }
            if (!emptyRootProfile)
                selectedNodDictionaries.clear();

            // Admit complete physical NODs only for the observed AC1015
            // five-key and AC1018 nine-key graphs. Empty-root child proofs
            // cover the bounded empty dictionaries; every other NOD edge
            // must resolve to one typed DICTIONARY/DICTIONARYWDFLT owned by
            // this NOD. Staged inspection checks the emitted graph against
            // this frozen source model.
            const std::vector<const char*> expectedNodNames =
                (ac1021LineweightsProfile || ac1021ColorwhProfile
                    || ac1021TrueTypeProfile
                    || ac1021PlotScreeningProfile)
                ? std::vector<const char*>{
                    "ACAD_COLOR", "ACAD_GROUP", "ACAD_LAYOUT",
                    "ACAD_MATERIAL", "ACAD_MLINESTYLE",
                    "ACAD_PLOTSETTINGS", "ACAD_PLOTSTYLENAME",
                    "ACAD_TABLESTYLE", "ACAD_VISUALSTYLE",
                    "AcDbVariableDictionary", "ASE_INDEX_DICTIONARY"}
                : ac1018Profile
                ? std::vector<const char*>{
                    "ACAD_COLOR", "ACAD_GROUP", "ACAD_LAYOUT",
                    "ACAD_MATERIAL", "ACAD_MLINESTYLE",
                    "ACAD_PLOTSETTINGS", "ACAD_PLOTSTYLENAME",
                    "ACAD_TABLESTYLE", "AcDbVariableDictionary"}
                : std::vector<const char*>{
                    "ACAD_GROUP", "ACAD_LAYOUT", "ACAD_MLINESTYLE",
                    "ACAD_PLOTSETTINGS", "ACAD_PLOTSTYLENAME"};
            if (selectedNodDictionaries.size() == emptyRootNames.size()
                && nod.m_entries.size() == expectedNodNames.size()
                && nod.parentHandle == 0u && nod.hardOwner == 0
                && nod.cloning == 1 && !nod.countCap
                && nod.flags == 0 && nod.xDictHandle == 0u
                && nod.reactorHandles.empty() && nod.appData.empty()
                && nod.extData.empty() && !nod.hasDataStorageBinaryData()
                && !nod.hasDwgCommonLinkTail()
                && nod.pendingAppIdResolutions.empty()
                && nod.pendingLayerRefResolutions.empty()
                && cData->m_opaqueDwgSourceFrameIdentities.count(
                       {cData->importGeneration, nod.handle}) == 1u) {
                std::set<std::string> names;
                std::set<std::uint32_t> targets;
                completeNodProfile = true;
                for (const char* expectedName : expectedNodNames) {
                    if (std::count_if(nod.m_entries.begin(), nod.m_entries.end(),
                            [expectedName](const DRW_Dictionary::Entry& entry) {
                                return entry.m_name == expectedName;
                            }) != 1u) {
                        completeNodProfile = false;
                        break;
                    }
                }
                for (const DRW_Dictionary::Entry& entry : nod.m_entries) {
                    if (!completeNodProfile)
                        break;
                    const auto dictionary = findDictionary(entry.m_handle);
                    const auto dictionaryWithDefault =
                        findDictionaryWithDefault(entry.m_handle);
                    if (!names.insert(entry.m_name).second
                        || entry.m_handle == 0u
                        || entry.m_handle == DRW::NoHandle
                        || !targets.insert(entry.m_handle).second
                        || ((dictionary != nullptr)
                            == (dictionaryWithDefault != nullptr))) {
                        completeNodProfile = false;
                        break;
                    }
                    if (dictionary != nullptr) {
                        if (dictionary->parentHandle != nod.handle
                            || dictionary->countCap
                            || !dictionary->hasCompleteDwgEntries()) {
                            completeNodProfile = false;
                            break;
                        }
                    } else if (dictionaryWithDefault->parentHandle != nod.handle
                        || dictionaryWithDefault->countCap
                        || !dictionaryWithDefault->hasCompleteDwgEntries()
                        || dictionaryWithDefault->m_defaultEntryHandle == 0u
                        || dictionaryWithDefault->m_defaultEntryHandle
                            == DRW::NoHandle) {
                        completeNodProfile = false;
                        break;
                    }
                }
                std::size_t nodBytes = 0u, nodItems = 0u;
                if (completeNodProfile
                    && (!estimateDictionaryTypedBytes(nod, nodBytes, nodItems)
                        || nodBytes > kMaxAdapterDictionaryTypedRetainedBytes
                        || nodItems > kMaxAdapterDictionaryTypedEntries))
                    completeNodProfile = false;
            }
            if (!completeNodProfile && debug) {
                std::cerr << "LAYOUT complete source-version NOD profile skipped: entries="
                          << nod.m_entries.size() << " selected-empty-roots="
                          << selectedNodDictionaries.size() << " owner="
                          << nod.parentHandle << " hard/cloning="
                          << nod.hardOwner << '/' << nod.cloning
                          << " flags=" << nod.flags << " xdict="
                          << nod.xDictHandle << " reactors/app/eed="
                          << nod.reactorHandles.size() << '/'
                          << nod.appData.size() << '/' << nod.extData.size()
                          << " storage/tail="
                          << nod.hasDataStorageBinaryData() << '/'
                          << nod.hasDwgCommonLinkTail() << " frame="
                          << cData->m_opaqueDwgSourceFrameIdentities.count(
                                 {cData->importGeneration, nod.handle})
                          << '\n';
                for (const DRW_Dictionary::Entry& entry : nod.m_entries) {
                    const auto* dictionary = findDictionary(entry.m_handle);
                    const auto* dictionaryWithDefault =
                        findDictionaryWithDefault(entry.m_handle);
                    std::cerr << "  NOD entry '" << entry.m_name << "' -> 0x"
                              << std::hex << entry.m_handle << std::dec
                              << " typed-dictionary=" << (dictionary != nullptr)
                              << " typed-default="
                              << (dictionaryWithDefault != nullptr)
                              << " owner="
                              << (dictionary != nullptr
                                      ? dictionary->parentHandle
                                      : dictionaryWithDefault != nullptr
                                          ? dictionaryWithDefault->parentHandle
                                          : 0u)
                              << '\n';
                }
            }
        }
        for (const DRW_Layout& layout : cData->layouts) {
            const auto expectedLayout = std::find_if(expected.begin(), expected.end(),
                [&layout](const auto& item) {
                    return layout.name == item;
                });
            if (expectedLayout == expected.end()
                || selected.count(layout.handle) != 0u
                || !selectedNames.insert(layout.name).second)
                return skip("unique source-version LAYOUT identities");
            if (layout.parentHandle != layoutDictionary->handle)
                return skip("LAYOUT owner dictionary role");
            if (layout.plotViewHandle.ref != 0u
                || layout.shadePlotHandle.ref != 0u
                || layout.baseUcsHandle.ref != 0u
                || layout.namedUcsHandle.ref != 0u)
                return skip("unqualified LAYOUT plot/UCS references");
            if (layout.hasDataStorageBinaryData()
                || layout.hasDwgCommonLinkTail()
                || !layout.appData.empty()
                || (ac1018Profile && !layout.extData.empty())
                || (!ac1018Profile && !layout.extData.empty()
                    && layout.extData.size() != 6u)) {
                if (debug)
                    std::cerr << "LAYOUT common/EED shape: handle="
                              << std::hex << layout.handle << std::dec
                              << " name=" << layout.name
                              << " data-storage="
                              << layout.hasDataStorageBinaryData()
                              << " common-tail="
                              << layout.hasDwgCommonLinkTail()
                              << " app-data=" << layout.appData.size()
                              << " ext-data=" << layout.extData.size()
                              << '\n';
                return skip("unqualified LAYOUT common data or EED shape");
            }
            if (layout.viewportCount < 0
                || layout.viewportCount > DRW_Layout::kMaxViewportCount
                || layout.viewportCount
                    != static_cast<std::int32_t>(layout.viewportHandles.size())) {
                if (debug)
                    std::cerr << "LAYOUT viewport shape: handle="
                              << std::hex << layout.handle << std::dec
                              << " name=" << layout.name
                              << " count=" << layout.viewportCount
                              << " handles=" << layout.viewportHandles.size()
                              << '\n';
                return skip("LAYOUT viewport-list shape");
            }
            const auto frame = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, layout.handle});
            const bool frameIdentityMatches =
                frame != cData->m_opaqueDwgSourceFrames.end()
                && frame->second.m_objectType == 82
                && frame->second.m_handle == layout.handle
                && !frame->second.m_isEntity
                && frame->second.m_version == cData->sourceVersion
                && !frame->second.m_hasDataStorage;
            // LAYOUT stores its common parent/reactor handles in the object
            // handle stream after the typed body (ODA §20.4.84). The AC1015
            // and AC1018 raw callback frames have no validated common-link
            // fields; bind those roles from the independently checked typed
            // parser result and rooted dictionary instead. Keep the AC1024
            // frame common-link evidence requirement unchanged.
            const bool frameCommonMatches = frameIdentityMatches
                && ((ac1015Profile || ac1018Profile)
                    ? frame->second.m_parentHandle == 0u
                        && !frame->second.m_commonHandleDataValidated
                        && frame->second.m_commonLinkEvidence
                            == DRW_DwgCommonLinkEvidence::Unknown
                        && layout.parentHandle == layoutDictionary->handle
                        && layout.reactorCount() == 1
                        && layout.reactorHandles
                            == std::vector<std::uint32_t>{
                                layoutDictionary->handle}
                    : frame->second.m_parentHandle == layout.parentHandle
                        && drwDwgCommonLinkEvidenceValidated(
                            frame->second.m_commonLinkEvidence));
            if (!frameIdentityMatches || !frameCommonMatches) {
                if (debug)
                    std::cerr << "LAYOUT source callback detail: handle="
                              << std::hex << layout.handle << std::dec
                              << " found="
                              << (frame != cData->m_opaqueDwgSourceFrames.end())
                              << " identity=" << frameIdentityMatches
                              << " frame-type="
                              << (frame == cData->m_opaqueDwgSourceFrames.end()
                                      ? -1 : frame->second.m_objectType)
                              << " frame-handle="
                              << (frame == cData->m_opaqueDwgSourceFrames.end()
                                      ? 0u : frame->second.m_handle)
                              << " frame-version="
                              << (frame == cData->m_opaqueDwgSourceFrames.end()
                                      ? DRW::UNKNOWNV : frame->second.m_version)
                              << " frame-parent="
                              << (frame == cData->m_opaqueDwgSourceFrames.end()
                                      ? 0u : frame->second.m_parentHandle)
                              << " common-validated="
                              << (frame != cData->m_opaqueDwgSourceFrames.end()
                                  && frame->second.m_commonHandleDataValidated)
                              << " common-evidence="
                              << (frame == cData->m_opaqueDwgSourceFrames.end()
                                      ? -1 : static_cast<int>(
                                          frame->second.m_commonLinkEvidence))
                              << " typed-parent=" << layout.parentHandle
                              << " reactors=" << layout.reactorCount()
                              << '\n';
                return skip("physical type-82 source callback frame");
            }
            const auto dictionaryEntry = std::find_if(
                layoutDictionary->m_entries.begin(),
                layoutDictionary->m_entries.end(),
                [&layout](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == layout.name
                        && entry.m_handle == layout.handle;
                });
            if (dictionaryEntry == layoutDictionary->m_entries.end()
                || std::count_if(layoutDictionary->m_entries.begin(),
                    layoutDictionary->m_entries.end(),
                    [&layout](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == layout.name
                            && entry.m_handle == layout.handle;
                    }) != 1u)
                return skip("unique layout dictionary membership");
            const DRW_Block_Record* blockRecord = findBlockRecord(
                layout.paperSpaceBlockRecordHandle.ref);
            const DRW_Dictionary* extension =
                findDictionary(layout.xDictHandle);
            if (blockRecord == nullptr
                || blockRecord->layoutHandle != layout.handle
                || ((layout.xDictHandle == 0u) != (extension == nullptr))
                || (extension != nullptr
                    && (extension->parentHandle != layout.handle
                        || extension->hardOwner != 1
                        || extension->cloning != 1
                        || extension->countCap
                        || !extension->hasCompleteDwgEntries()
                        || extension->m_entries.empty()
                        || extension->m_entries.size() > 2u
                        || !extension->appData.empty()
                        || !extension->extData.empty()
                        || extension->hasDataStorageBinaryData()
                        || extension->hasDwgCommonLinkTail()
                            != expectedLayoutDictionaryCommonTail
                        || !extension->pendingAppIdResolutions.empty()
                        || !extension->pendingLayerRefResolutions.empty()))) {
                if (debug) {
                    std::cerr << "LAYOUT owner/dependency shape: layout="
                              << std::hex << layout.handle << std::dec
                              << " name=" << layout.name
                              << " block-ref="
                              << layout.paperSpaceBlockRecordHandle.ref
                              << " block-found=" << (blockRecord != nullptr)
                              << " block-layout="
                              << (blockRecord == nullptr
                                      ? 0u : blockRecord->layoutHandle)
                              << " extension=" << std::hex
                              << layout.xDictHandle << std::dec
                              << " extension-found=" << (extension != nullptr);
                    if (extension != nullptr)
                        std::cerr << " parent=" << std::hex
                                  << extension->parentHandle << std::dec
                                  << " hard-owner=" << extension->hardOwner
                                  << " cloning=" << extension->cloning
                                  << " capped="
                                  << extension->countCap.has_value()
                                  << " entries=" << extension->m_entries.size()
                                  << " app-data=" << extension->appData.size()
                                  << " ext-data=" << extension->extData.size()
                                  << " data-storage="
                                  << extension->hasDataStorageBinaryData()
                                  << " common-tail="
                                  << extension->hasDwgCommonLinkTail()
                                  << " pending-app/layer="
                                  << extension->pendingAppIdResolutions.size()
                                  << '/' << extension->pendingLayerRefResolutions.size();
                    std::cerr << '\n';
                }
                return skip("BLOCK_RECORD backlink or extension dictionary shape");
            }
            std::vector<std::uint32_t> extensionXRecordHandles;
            std::vector<DRW_XRecord> extensionXRecordModels;
            if (extension != nullptr) {
                bool sourceBoundAerialExtension = false;
                if (ac1024AerialProfile && layout.handle == 0x22u
                    && extension->handle == 0x301u) {
                    const auto sourceFrameMatches = [this](
                            std::uint32_t handle, int objectType,
                            const DRW_TableEntry& model) {
                        const auto frame =
                            cData->m_standardDwgObjectFrames.find(
                                {cData->importGeneration, handle});
                        return frame
                                != cData->m_standardDwgObjectFrames.end()
                            && frame->second.generation
                                == cData->importGeneration
                            && frame->second.publicationSeen
                            && frame->second.payloadMatched
                            && !frame->second.opaquePayload
                            && frame->second.typedBaseline != nullptr
                            && frame->second.raw.m_handle == handle
                            && frame->second.raw.m_objectType == objectType
                            && !frame->second.raw.m_isEntity
                            && frame->second.raw.m_version
                                == cData->sourceVersion
                            && drwDwgCommonLinkEvidenceValidated(
                                frame->second.raw.m_commonLinkEvidence)
                            && standardDwgModelsEqual(
                                *frame->second.typedBaseline, model,
                                cData->sourceVersion, objectType);
                    };
                    const DRW_Dictionary::Entry* thumbnailEdge =
                        extension->m_entries.size() == 1u
                        ? &extension->m_entries.front() : nullptr;
                    const DRW_XRecord* thumbnail = thumbnailEdge == nullptr
                        || thumbnailEdge->m_name
                            != "ADSK_XREC_LAYOUTTHUMBNAIL"
                        || thumbnailEdge->m_handle != 0x302u
                        || thumbnailEdge->m_dxfHandleCode
                            != DRW_Dictionary::Entry::DxfHandleCode::Unspecified
                        ? nullptr : findXRecord(thumbnailEdge->m_handle);
                    sourceBoundAerialExtension =
                        extension->parentHandle == layout.handle
                        && extension->hardOwner == 1
                        && extension->cloning == 1
                        && !extension->countCap
                        && extension->hasCompleteDwgEntries()
                        && extension->reactorHandles.empty()
                        && extension->appData.empty()
                        && extension->extData.empty()
                        && !extension->hasDataStorageBinaryData()
                        && extension->hasDwgCommonLinkTail()
                        && extension->pendingAppIdResolutions.empty()
                        && extension->pendingLayerRefResolutions.empty()
                        && thumbnail != nullptr
                        && thumbnail->tType == DRW::XRECORD
                        && thumbnail->parentHandle == extension->handle
                        && thumbnail->reactorHandles
                            == std::vector<std::uint32_t>{extension->handle}
                        && !thumbnail->m_rawDataValid
                        && thumbnail->m_handleValues.empty()
                        && thumbnail->m_dataEntries.size() == 1073u
                        && thumbnail->m_values.size() == 1073u
                        && sourceFrameMatches(
                            extension->handle, dwgObjType::DICTIONARY,
                            *extension)
                        && sourceFrameMatches(
                            thumbnail->handle, dwgObjType::XRECORD,
                            *thumbnail);
                    if (sourceBoundAerialExtension) {
                        stagedLayoutExtensionDictionaries.push_back(
                            extension->handle);
                        stagedLayoutExtensionXRecords.push_back(
                            thumbnail->handle);
                    }
                }
                if (!sourceBoundAerialExtension
                    && std::find(m_extensionDictionaryHandles.begin(),
                                 m_extensionDictionaryHandles.end(),
                                 extension->handle)
                        == m_extensionDictionaryHandles.end())
                    return skip("LAYOUT extension dictionary closure");
                std::set<std::string> childNames;
                std::set<std::uint32_t> childHandles;
                extensionXRecordHandles.reserve(extension->m_entries.size());
                extensionXRecordModels.reserve(extension->m_entries.size());
                for (const DRW_Dictionary::Entry& childEntry :
                     extension->m_entries) {
                    if ((childEntry.m_name != "ADSK_XREC_LAYOUTTHUMBNAIL"
                            && childEntry.m_name
                                != "ImpressionDefaultExportArea")
                        || !childNames.insert(childEntry.m_name).second
                        || !childHandles.insert(childEntry.m_handle).second)
                        return skip("LAYOUT extension key/target profile");
                    const DRW_XRecord* child =
                        findXRecord(childEntry.m_handle);
                    if (child == nullptr
                        || child->parentHandle != extension->handle
                        || (!sourceBoundAerialExtension
                            && std::find(m_extensionXRecordHandles.begin(),
                                         m_extensionXRecordHandles.end(),
                                         child->handle)
                                == m_extensionXRecordHandles.end()))
                        return skip("LAYOUT extension XRECORD dependency");
                    extensionXRecordHandles.push_back(child->handle);
                    extensionXRecordModels.push_back(*child);
                }
            }
            for (const std::uint32_t viewport : layout.viewportHandles) {
                if (viewport == 0u || viewport == DRW::NoHandle)
                    return skip("invalid layout viewport-list handle");
            }
            DwgLayoutOutputSource snapshot;
            snapshot.model = layout;
            snapshot.blockRecord = *blockRecord;
            if (extension != nullptr)
                snapshot.extensionDictionary = *extension;
            snapshot.extensionXRecordHandles =
                std::move(extensionXRecordHandles);
            snapshot.extensionXRecordModels =
                std::move(extensionXRecordModels);
            if (!selected.emplace(layout.handle, std::move(snapshot)).second)
                return skip("two unique physical layout identities");
        }
        const bool expectedPaperLayouts = ac1021PlotScreeningProfile
            ? selectedNames.count("Fill Patterns") == 1u
                && selectedNames.count("Grayscales") == 1u
                && selectedNames.count("Screening 100%") == 1u
                && selectedNames.count("Screening 25%") == 1u
                && selectedNames.count("Screening 50%") == 1u
                && selectedNames.count("Screening 75%") == 1u
            : ac1021TrueTypeProfile
            ? selectedNames.count("ANSI A Plot") == 1u
                && selectedNames.count("ISO A4 Plot") == 1u
            : ac1021LineweightsProfile
            ? selectedNames.count("ISO A4 Size") == 1u
                && selectedNames.count("Letter Size") == 1u
            : ac1021ColorwhProfile
            ? selectedNames.count("AutoCAD Color Index") == 1u
                && selectedNames.count("True Color") == 1u
            : ac1021TabletProfile
            ? selectedNames.count("ISO A2 Plot") == 1u
                && selectedNames.count("ANSI C Plot") == 1u
            : ac1024AerialProfile
            ? selectedNames.count("Layout1") == 1u
                && selectedNames.count("Layout2") == 1u
            : ac1018Profile
            ? selectedNames.count("Layout1") == 1u
                && selectedNames.count("Layout2") == 1u
            : ac1021Profile
                ? selectedNames.count("dwgmodels.com") == 1u
            : selectedNames.count("Layout1") == 1u
                || selectedNames.count("Architectural Title Block") == 1u;
        if (selected.size() != expectedLayoutCount
            || selectedNames.size() != expectedLayoutCount
            || selectedNames.count("Model") != 1u
            || !expectedPaperLayouts)
            return skip("not every witnessed layout identity was selected");
        std::vector<std::uint32_t> extensionDictionaryHandles =
            m_extensionDictionaryHandles;
        std::vector<std::uint32_t> extensionXRecordHandles =
            m_extensionXRecordHandles;
        const auto appendUnique = [](std::vector<std::uint32_t>& handles,
                                     std::uint32_t handle) {
            if (std::find(handles.begin(), handles.end(), handle)
                == handles.end())
                handles.push_back(handle);
        };
        for (const std::uint32_t handle :
                stagedLayoutExtensionDictionaries)
            appendUnique(extensionDictionaryHandles, handle);
        for (const std::uint32_t handle : stagedLayoutExtensionXRecords)
            appendUnique(extensionXRecordHandles, handle);
        m_dwgLayoutOutputSources = std::move(selected);
        m_dwgNodDictionaryOutputSources =
            std::move(selectedNodDictionaries);
        m_dwgLayoutOutputDictionary = *layoutDictionary;
        if (completeNodProfile) {
            m_dwgLayoutOutputNod = nod;
            m_dwgLayoutOutputNodComplete = true;
        }
        m_dwgLayoutOutputNodHandle = nod.handle;
        m_dwgLayoutOutputNodHardOwner = nod.hardOwner;
        m_dwgLayoutOutputNodEntry = *rootEntry;
        m_dwgLayoutOutputOwner = cData;
        m_dwgLayoutOutputGeneration = cData->importGeneration;
        m_dwgLayoutOutputSourceVersion = cData->sourceVersion;
        if (hasUnchangedDwgLayoutOutputSources(debug)) {
            m_extensionDictionaryHandles = std::move(extensionDictionaryHandles);
            m_extensionXRecordHandles = std::move(extensionXRecordHandles);
            return true;
        }
        if (debug)
            std::cerr << "LAYOUT DWG source profile skipped: snapshot changed during capture\n";
    } catch (...) {
        // The candidate remains unqualified if a bounded source copy cannot
        // be completed; callers continue through their existing route.
    }
    m_dwgLayoutOutputSources.clear();
    m_dwgNodDictionaryOutputSources.clear();
    m_dwgLayoutOutputDictionary = DRW_Dictionary{};
    m_dwgLayoutOutputNod = DRW_Dictionary{};
    m_dwgLayoutOutputNodComplete = false;
    m_dwgLayoutOutputNodHandle = 0u;
    m_dwgLayoutOutputNodHardOwner = 0;
    m_dwgLayoutOutputNodEntry = {};
    m_dwgLayoutOutputOwner = nullptr;
    m_dwgLayoutOutputGeneration = 0u;
    m_dwgLayoutOutputSourceVersion = DRW::UNKNOWNV;
    return true;
}
