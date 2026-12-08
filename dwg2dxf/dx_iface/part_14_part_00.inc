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
