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
bool dx_iface::finalizeDxfCommonReferences(int code,const DxfCommonReferenceState& state) const noexcept {
  if (!state.owner)
    return true;
  if (!hasUnchangedDxfCommonReferences(code, state) || !dxfW)
    return false;
  if (state.sources.empty())
    return true;
  if (state.sections != 3u)
    return false;
  try {
    for (const auto &source : state.providers)
      if (source.second.observed) {
        const auto target = dxfW->remapHandle(source.first);
        if (!dxfW->dxfWriteRecordHasIdentity(
                target, code == 347 ? "MATERIAL" : "VISUALSTYLE", "OBJECTS") ||
            !dxfW->dxfWriteRecordHasOwner(
                target, dxfW->remapHandle(source.second.owner)))
          return false;
      }
    for (const auto &row : state.sources) {
      const auto section = row.blocks ? "BLOCKS" : "ENTITIES";
      if (!row.inspected ||
          !dxfW->dxfWriteRecordHasIdentity(row.emitted, row.name, section) ||
          !dxfW->dxfWriteRecordHasOwner(row.emitted, row.emittedOwner))
        return false;
      if (!row.parent && !dxfW->dxfWriteRecordHasIdentity(
                             row.emittedOwner, "BLOCK_RECORD", "TABLES"))
        return false;
      if (row.kind != DxfCommonReferenceSource::BlockBegin &&
          row.kind != DxfCommonReferenceSource::BlockEnd && row.handle &&
          row.handle != DRW::NoHandle &&
          !dxfW->dxfWriteSourceEntityHasIdentity(
              row.handle, row.emitted, row.name, section, row.emittedOwner))
        return false;
    }
    return true;
  } catch (...) {
    return false;
  }
}

bool dx_iface::visitDxfShadeConsumers(
        const std::function<bool(DxfShadeConsumerSource&&)>& visit) const {
    if (!cData) return false;
    std::unordered_map<std::uint32_t, std::pair<unsigned, std::uint32_t>> providers;
    bool indexed = false;
    const auto indexProviders = [&]() {
        if (indexed) return true;
        constexpr std::size_t maxProviders = 200000u;
        if (cData->visualStyles.size() > maxProviders
            || cData->renderSettings.size() > maxProviders - cData->visualStyles.size()) return false;
        providers.reserve(cData->visualStyles.size() + cData->renderSettings.size());
        for (const auto& style : cData->visualStyles)
            if (!providers.emplace(style.handle, std::make_pair(1u, style.parentHandle)).second) return false;
        for (const auto& preset : cData->renderSettings) {
            const unsigned kind = preset.m_kind == DRW_RenderSettings::Settings ? 2u
                : preset.m_kind == DRW_RenderSettings::RapidRT ? 3u : 4u;
            if (!providers.emplace(preset.handle, std::make_pair(kind, preset.parentHandle)).second) return false;
        }
        indexed = true; return true;
    };
    const auto deliver = [&](DxfShadeConsumerSource source) {
        const auto styleOwner = [&](std::uint32_t target, std::uint32_t& owner) {
            if (!indexProviders()) return false;
            const auto found = providers.find(target);
            if (found == providers.end() || found->second.first != 1u) return false;
            owner = found->second.second; return true;
        };
        if (source.target) {
            if (source.mode == 4) {
                source.targetKind = 1u;
                if (!styleOwner(source.target, source.targetOwner)) return false;
            } else if (source.mode == 5) {
                if (!indexProviders()) return false;
                const auto found = providers.find(source.target);
                if (found == providers.end() || found->second.first < 2u) return false;
                source.targetKind = found->second.first; source.targetOwner = found->second.second;
            } else return false;
        }
        if (source.visualStyle && !styleOwner(source.visualStyle, source.visualStyleOwner)) return false;
        return visit(std::move(source));
    };
    for (const auto& value : cData->plotSettings) {
        DxfShadeConsumerSource source;
        source.handle = value.handle; source.owner = value.parentHandle;
        source.mode = value.shadePlotMode; source.target = value.shadePlotHandle.ref;
        if (!deliver(std::move(source))) return false;
    }
    for (const auto& value : cData->layouts) {
        DxfShadeConsumerSource source; source.kind = DxfShadeConsumerSource::Layout;
        source.handle = value.handle; source.owner = value.parentHandle;
        source.mode = value.shadePlotMode; source.target = value.shadePlotHandle.ref;
        if (!deliver(std::move(source))) return false;
    }
    const auto block = [&](const dx_ifaceBlock* container) {
        if (!container) return true;
        for (const auto* entity : container->ent) {
            const auto* value = dynamic_cast<const DRW_Viewport*>(entity);
            if (!value) continue;
            DxfShadeConsumerSource source; source.kind = DxfShadeConsumerSource::Viewport;
            source.handle = value->handle; source.owner = value->parentHandle;
            source.mode = value->shadePlotMode; source.target = value->shadePlotHandle;
            source.visualStyle = value->visualStyleHandle; source.space = value->space;
            source.block = container;
            source.blocks = container != cData->mBlock && !isFixedSpaceBlock(container);
            source.ownerName = container == cData->mBlock
                ? (value->space == DRW::PaperSpace ? "*PAPER_SPACE" : "*MODEL_SPACE") : container->name;
            if (!deliver(std::move(source))) return false;
        }
        return true;
    };
    if (!block(cData->mBlock)) return false;
    for (const auto* container : cData->blocks) if (!block(container)) return false;
    return true;
}

bool dx_iface::prepareDxfShadeConsumers(DRW::Version version) noexcept {
    try {
        m_dxfShadeConsumerActive = version > DRW::AC1015;
        if (m_dxfShadeConsumerActive && !visitDxfShadeConsumers([&](DxfShadeConsumerSource&& source) {
                constexpr auto fixed = sizeof(source) + 16u * sizeof(void*) + 1u;
                if (source.ownerName.size() > m_dxfShadeConsumerByteLimit
                    || fixed > m_dxfShadeConsumerByteLimit - source.ownerName.size()) return false;
                const auto charge = fixed + source.ownerName.size();
                if (m_dxfShadeConsumers.size() >= m_dxfShadeConsumerRecordLimit
                    || m_dxfShadeConsumerBytes > m_dxfShadeConsumerByteLimit
                    || charge > m_dxfShadeConsumerByteLimit - m_dxfShadeConsumerBytes) return false;
                m_dxfShadeConsumerEntities |= source.kind == DxfShadeConsumerSource::Viewport
                    && (source.target != 0u || source.visualStyle != 0u);
                m_dxfShadeConsumers.push_back(std::move(source)); m_dxfShadeConsumerBytes += charge; return true;
            })) return false;
        m_dxfShadeConsumerOwner = cData;
        m_dxfShadeConsumerGeneration = cData->importGeneration;
        return true;
    } catch (...) { return false; }
}

bool dx_iface::hasUnchangedDxfShadeConsumers() const noexcept {
    if (!cData || m_dxfShadeConsumerOwner != cData
        || m_dxfShadeConsumerGeneration != cData->importGeneration) return false;
    if (!m_dxfShadeConsumerActive) return true;
    try {
        std::size_t index = 0u;
        const bool same = visitDxfShadeConsumers([&](DxfShadeConsumerSource&& source) {
            if (index == m_dxfShadeConsumers.size()) return false;
            const auto& frozen = m_dxfShadeConsumers[index++];
            return source.kind == frozen.kind && source.handle == frozen.handle && source.owner == frozen.owner
                && source.mode == frozen.mode && source.target == frozen.target && source.visualStyle == frozen.visualStyle
                && source.targetKind == frozen.targetKind && source.targetOwner == frozen.targetOwner
                && source.visualStyleOwner == frozen.visualStyleOwner && source.space == frozen.space
                && source.block == frozen.block && source.blocks == frozen.blocks && source.ownerName == frozen.ownerName;
        });
        return same && index == m_dxfShadeConsumers.size();
    } catch (...) { return false; }
}

bool dx_iface::inspectDxfShadeConsumers(const dxfRW::DxfObjectsWriteView& view, std::string_view section) noexcept {
    if (!hasUnchangedDxfShadeConsumers() || !dxfW) return false;
    if (!m_dxfShadeConsumerActive) return true;
    const unsigned bit = section == "OBJECTS" ? 4u : section == "BLOCKS" ? 1u : section == "ENTITIES" ? 2u : 0u;
    if (!bit || (m_dxfShadeConsumerSections & bit)) return false;
    m_dxfShadeConsumerSections |= bit;
    try {
        std::map<std::uint32_t, std::size_t> objects;
        std::vector<std::size_t> viewports;
        for (std::size_t i = 0u; i < m_dxfShadeConsumers.size(); ++i) {
            const auto& source = m_dxfShadeConsumers[i];
            if (source.kind == DxfShadeConsumerSource::Viewport) {
                if (bit != 4u && source.blocks == (bit == 1u)) viewports.push_back(i);
            } else if (bit == 4u) {
                const auto handle = dxfW->remapHandle(source.handle);
                if (!handle || handle == DRW::NoHandle || !objects.emplace(handle, i).second) return false;
            }
        }
        std::size_t nextViewport = 0u;
        std::string_view selectedName;
        const auto integer = [&](std::string_view text, std::uint32_t& value, bool handle) {
            if (!handle && view.binary) {
                if (text.size() != 2u) return false;
                value = static_cast<unsigned char>(text[0]) | (static_cast<unsigned char>(text[1]) << 8u); return true;
            }
            while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
            while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) text.remove_suffix(1);
            if (!handle && !text.empty() && text.front() == '+') text.remove_prefix(1);
            if (text.empty()) return false;
            const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value, handle ? 16 : 10);
            return parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size();
        };
        const bool inspected = view.bytes.empty() ? objects.empty() && viewports.empty()
            : dx_standard_output::inspectSelected(view,
                [&](std::string_view name, std::uint32_t handle) {
                    selectedName = name;
                    return bit == 4u ? objects.count(handle) || name == "PLOTSETTINGS" || name == "LAYOUT" : name == "VIEWPORT";
                },
                [&](const auto& shape, std::string_view body) {
                    std::size_t index = 0u;
                    if (bit == 4u) {
                        const auto found = objects.find(shape.handle);
                        if (found == objects.end()) return false;
                        index = found->second;
                    } else {
                        if (nextViewport == viewports.size()) return false;
                        index = viewports[nextViewport++];
                    }
                    auto& source = m_dxfShadeConsumers[index];
                    const bool viewport = source.kind == DxfShadeConsumerSource::Viewport;
                    const bool layout = source.kind == DxfShadeConsumerSource::Layout;
                    const char* name = viewport ? "VIEWPORT" : layout ? "LAYOUT" : "PLOTSETTINGS";
                    if (source.inspected || selectedName != name || !shape.handle || shape.handle == DRW::NoHandle) return false;
                    if (source.handle && source.handle != DRW::NoHandle
                        && shape.handle != (viewport ? dxfW->remapEntityHandle(source.handle) : dxfW->remapHandle(source.handle))) return false;
                    const auto ownerKey = viewport ? layoutSymbolKey(source.ownerName) : std::string();
                    const auto owner = !viewport ? dxfW->remapHandle(source.owner)
                        : ownerKey == "*MODEL_SPACE" ? DRW::DxfModelSpaceBlockRecordHandle
                        : ownerKey == "*PAPER_SPACE" ? DRW::DxfPaperSpaceBlockRecordHandle
                        : dxfW->getBlockRecordHandleToWrite(source.ownerName);
                    if (owner == DRW::NoHandle) return false;
                    dx_standard_output::RecordCursor cursor(body, view);
                    cursor.setRecordContext(shape.name);
                    dx_standard_output::RecordCursor::Token token;
                    enum Scope { Common, Other, Plot, Layout, Viewport } scope = Common;
                    unsigned depth = 0u, selves = 0u, owners = 0u, modes = 0u, targets = 0u, styles = 0u;
                    unsigned plots = 0u, layouts = 0u, viewportBodies = 0u;
                    bool xdata = false;
                    while (!cursor.done()) {
                        if (!cursor.next(token)) return false;
                        if (xdata) { if (token.code < 1000) return false; continue; }
                        if (token.code == 102) {
                            if (token.text == "}") { if (!depth) return false; --depth; }
                            else if (!token.text.empty() && token.text.front() == '{') {
                                if (++depth > static_cast<unsigned>(DRW::kMaxDxfApplicationGroupNesting)) return false;
                            } else return false;
                            continue;
                        }
                        if (depth) continue;
                        if (token.code >= 1000) { xdata = true; continue; }
                        if (token.code == 100) {
                            scope = token.text == "AcDbPlotSettings" ? (++plots, Plot)
                                : token.text == "AcDbLayout" ? (++layouts, Layout)
                                : token.text == "AcDbViewport" ? (++viewportBodies, Viewport) : Other;
                            continue;
                        }
                        std::uint32_t actual = 0u;
                        if (token.code == 5) {
                            if (scope != Common || ++selves != 1u || !integer(token.text, actual, true) || actual != shape.handle) return false;
                        } else if (token.code == 330 && scope == Common) {
                            if (++owners != 1u || !integer(token.text, actual, true) || actual != owner) return false;
                        } else if (token.code == (viewport ? 170 : 76) && scope == (viewport ? Viewport : Plot)) {
                            if (++modes != 1u || !integer(token.text, actual, false) || actual != static_cast<std::uint32_t>(source.mode)) return false;
                        } else if (token.code == 333) {
                            if (scope != (viewport ? Viewport : layout ? Layout : Plot) || ++targets != 1u
                                || !integer(token.text, actual, true) || actual != dxfW->remapHandle(source.target)) return false;
                        } else if (token.code == 348 && viewport && scope == Viewport) {
                            // AcDbEntity's separate full-VisualStyle carrier is
                            // outside this consumer's AcDbViewport field.
                            if (++styles != 1u || !integer(token.text, actual, true)
                                || actual != dxfW->remapHandle(source.visualStyle)) return false;
                        }
                    }
                    if (depth || selves != 1u || owners != 1u || modes != 1u
                        || targets != static_cast<unsigned>(source.target != 0u)
                        || styles != static_cast<unsigned>(source.visualStyle != 0u)
                        || plots != static_cast<unsigned>(!viewport) || layouts != static_cast<unsigned>(layout)
                        || viewportBodies != static_cast<unsigned>(viewport)) return false;
                    source.inspected = true; source.emitted = shape.handle; source.emittedOwner = owner; return true;
                });
        if (!inspected || nextViewport != viewports.size()) return false;
        for (const auto& item : objects) if (!m_dxfShadeConsumers[item.second].inspected) return false;
        return true;
    } catch (...) { return false; }
}

bool dx_iface::finalizeDxfShadeConsumers() const noexcept {
    // Direct dxfRW callers can use this interface without fileExport's plan.
    if (!m_dxfShadeConsumerOwner) return true;
    if (!hasUnchangedDxfShadeConsumers() || !dxfW) return false;
    if (!m_dxfShadeConsumerActive
        || (!m_dxfShadeConsumerEntities && std::none_of(m_dxfShadeConsumers.begin(), m_dxfShadeConsumers.end(),
                [](const auto& source) { return source.kind != DxfShadeConsumerSource::Viewport; }))) return true;
    if (m_dxfShadeConsumerSections != (m_dxfShadeConsumerEntities ? 7u : 4u)) return false;
    try {
        const auto provider = [&](std::uint32_t target, std::uint32_t owner, unsigned kind) {
            if (!target) return kind == 0u;
            const auto emitted = dxfW->remapHandle(target);
            const char* name = kind == 1u ? "VISUALSTYLE" : kind == 2u ? "RENDERSETTINGS"
                : kind == 3u ? "RAPIDRTRENDERSETTINGS" : kind == 4u ? "MENTALRAYRENDERSETTINGS" : "";
            return dxfW->dxfWriteRecordHasIdentity(emitted, name, "OBJECTS")
                && dxfW->dxfWriteRecordHasOwner(emitted, dxfW->remapHandle(owner));
        };
        for (const auto& source : m_dxfShadeConsumers) {
            const bool viewport = source.kind == DxfShadeConsumerSource::Viewport;
            // Inactive 2D viewports retain the ordinary streaming path. Their
            // live binding fields are still frozen; they earn no byte proof.
            if (viewport && !m_dxfShadeConsumerEntities) continue;
            const char* name = viewport ? "VIEWPORT" : source.kind == DxfShadeConsumerSource::Layout ? "LAYOUT" : "PLOTSETTINGS";
            const char* section = viewport ? (source.blocks ? "BLOCKS" : "ENTITIES") : "OBJECTS";
            if (!source.inspected || !dxfW->dxfWriteRecordHasIdentity(source.emitted, name, section)
                || !dxfW->dxfWriteRecordHasOwner(source.emitted, source.emittedOwner)
                || !provider(source.target, source.targetOwner, source.targetKind)
                || !provider(source.visualStyle, source.visualStyleOwner, source.visualStyle ? 1u : 0u)) return false;
            if (viewport && source.handle && source.handle != DRW::NoHandle
                && !dxfW->dxfWriteSourceEntityHasIdentity(source.handle, source.emitted, name, section, source.emittedOwner)) return false;
        }
        return true;
    } catch (...) { return false; }
}

namespace {
// Reconcile the public aliases against immutable input, never against an edited
// carrier. Conflicting dual edits and changes outside this body's fixed schema
// cannot be serialized by the retained carrier route.
bool normalizeRenderPresetEdit(const DRW_RenderSettings& original,
                              const DRW_RenderSettings& live, DRW::Version version,
                              DRW_RenderSettings& value) {
    const auto profile = dxfRenderSettings::presetProfile(original);
    if (profile == dxfRenderSettings::PresetProfile::Unavailable
        || live.m_kind != original.m_kind || live.m_longs.size() != original.m_longs.size()
        || live.m_strings.size() != original.m_strings.size()
        || live.m_shorts.size() != original.m_shorts.size() || live.m_doubles.size() != original.m_doubles.size()
        || !standardDwgCommonEqual(original, live, version)) return false;
    value = live;
    const auto reconcile = [](auto& alias, auto& scalar, const auto& beforeAlias, const auto& beforeScalar) {
        if (alias == scalar) return true;
        if (alias == beforeAlias) { alias = scalar; return true; }
        if (scalar == beforeScalar) { scalar = alias; return true; }
        return false;
    };
    if (!reconcile(value.m_classVersion, value.m_longs[0], original.m_classVersion, original.m_longs[0])
        || !reconcile(value.m_name, value.m_strings[0], original.m_name, original.m_strings[0])
        || !reconcile(value.m_environmentImageFilename, value.m_strings[1], original.m_environmentImageFilename, original.m_strings[1])) return false;
    const bool legacy = profile == dxfRenderSettings::PresetProfile::LegacyMentalRay;
    const bool beforePresent=original.m_hasPredefinedPresent;
    if(legacy){
        if(value.m_bools.size()!=original.m_bools.size()||value.m_hasPredefinedPresent)return false;
    }else if(value.m_bools.size()==original.m_bools.size()){
        if(value.m_hasPredefinedPresent!=beforePresent){
            if(value.m_hasPredefinedPresent)value.m_bools.insert(value.m_bools.begin()+4,value.m_hasPredefined);
            else value.m_bools.erase(value.m_bools.begin()+4);
        }
    }else{
        const auto before=original.m_bools.size(),after=value.m_bools.size();
        if(!beforePresent&&after==before+1u)value.m_hasPredefinedPresent=true;
        else if(beforePresent&&after+1u==before)value.m_hasPredefinedPresent=false;
        else return false;
    }
    if(!value.m_hasPredefinedPresent){
        if(value.m_hasPredefined&&!original.m_hasPredefined)return false;
        value.m_hasPredefined=false;
    }
    if (!legacy && (!reconcile(value.m_description, value.m_strings[2], original.m_description, original.m_strings[2])
        || !reconcile(value.m_displayIndex, value.m_longs[1], original.m_displayIndex, original.m_longs[1]))) return false;
    const auto boolean = [&](bool& alias, const bool beforeAlias, std::size_t index) {
        bool scalar = value.m_bools[index];
        if (!reconcile(alias, scalar, beforeAlias, static_cast<bool>(original.m_bools[index]))) return false;
        value.m_bools[index] = scalar; return true;
    };
    if (!boolean(value.m_fogEnabled, original.m_fogEnabled, 0u)
        || (!legacy && !boolean(value.m_fogBackgroundEnabled, original.m_fogBackgroundEnabled, 1u))
        || !boolean(value.m_backfacesEnabled, original.m_backfacesEnabled, legacy ? 1u : 2u)
        || !boolean(value.m_environmentImageEnabled, original.m_environmentImageEnabled, legacy ? 2u : 3u)) return false;
    if(value.m_hasPredefinedPresent){
        bool scalar=value.m_bools[4];
        if(!reconcile(value.m_hasPredefined,scalar,original.m_hasPredefined,original.m_hasPredefined))return false;
        value.m_bools[4]=scalar;
    }
    // Renaming is admitted only with the matching dictionary transaction. Keep
    // class revisions and engine/subclass changes outside this projection.
    if (value.m_classVersion != original.m_classVersion
        || dxfRenderSettings::presetProfile(value) != profile
        || !dxfRenderSettings::presetProjectionMatches(value, profile)) return false;
    if(value.m_name!=original.m_name){
        if(value.m_name.empty()||!DRW_TextCodec::isUtf8ScalarText(value.m_name)
            ||value.m_name.find_first_of("|*\\:;<>?\"")!=UTF8STRING::npos)return false;
        for(unsigned char byte:value.m_name)if(byte<0x20u||byte==0x7fu)return false;
    }
    auto guard = value;
    guard.m_name=original.m_name;guard.m_hasPredefinedPresent=original.m_hasPredefinedPresent;
    guard.m_longs = original.m_longs; guard.m_strings = original.m_strings;
    guard.m_bools = original.m_bools; guard.m_shorts = original.m_shorts; guard.m_doubles = original.m_doubles;
    guard.m_environmentImageFilename = original.m_environmentImageFilename; guard.m_description = original.m_description;
    guard.m_displayIndex = original.m_displayIndex; guard.m_fogEnabled = original.m_fogEnabled;
    guard.m_fogBackgroundEnabled = original.m_fogBackgroundEnabled; guard.m_backfacesEnabled = original.m_backfacesEnabled;
    guard.m_environmentImageEnabled = original.m_environmentImageEnabled; guard.m_hasPredefined = original.m_hasPredefined;
    return dxfRendering::Observation::render(guard, original);
}

class RenderPresetBodyWriter final : public dxfWriter {
public:
    std::vector<DRW_Variant> groups;
    explicit RenderPresetBodyWriter(bool binary) : dxfWriter(nullptr, binary) {}
    bool writeString(int code, std::string_view text) override { groups.emplace_back(code, UTF8STRING(text)); return true; }
    bool writeInt16(int code, int value) override { groups.emplace_back(code, static_cast<std::int32_t>(value)); return true; }
    bool writeInt32(int code, int value) override { groups.emplace_back(code, static_cast<std::int32_t>(value)); return true; }
    bool writeInt64(int, std::int64_t) override { markWriteError(); return false; }
    bool writeDouble(int code, double value) override { groups.emplace_back(code, value); return true; }
    bool writeBool(int code, bool value) override { groups.emplace_back(code, static_cast<std::int32_t>(value)); return true; }
};
}

bool dx_iface::prepareDxfRenderPresetSources(DRW::Version version, bool binary) noexcept {
    if (!cData) return false;
    m_dxfRenderPresetOwner = cData; m_dxfRenderPresetGeneration = cData->importGeneration;
    m_dxfRenderPresetCount = cData->renderSettings.size();
    if (m_dxfRenderPresetCount > m_dxfRenderPresetRecordLimit) return false;
    const auto& sources = cData->m_tableDxfSource.renderingSourceAudit;
    if (!sources || !m_dxfRenderPresetCount) return true;
    try {
        std::map<std::uint32_t, const DRW_RenderSettings*> models;
        for (const auto& model : cData->renderSettings) if (!models.emplace(model.handle, &model).second) return false;
        for (const auto& raw : cData->rawRenderSettingsObjects) {
            const auto found = sources->records.find(raw.handle);
            if (found == sources->records.end()) continue;
            const auto& row = found->second;
            if (!row || !row->preset.complete() || !row->bodyMatched || !row->namedTarget) continue;
            const auto model = models.find(raw.handle);
            const auto* original = row->input ? dynamic_cast<const DRW_RenderSettings*>(row->input->typedModel.get()) : nullptr;
            if (!original || model == models.end() || !row->input->typedRaw || !row->input->context
                || raw.m_version != version || !retainedRawDxfObjectsEqual(raw, *row->input->typedRaw)) return false;
            // Bound copies and worst-case text quoting before materializing them.
            std::size_t charge = 0u, typedBytes = 0u, values = 0u;
            if (!estimateRawDxfObjectBytes(raw, charge)
                || !estimateRenderSettingsTypedBytes(*model->second, typedBytes, values)
                || !addAssociativeRetainedBytes(typedBytes, charge)
                || !addAssociativeRetainedBytes(sizeof(DxfRenderPresetWriteSource) + 12u * sizeof(void*) + 2u * (sizeof(DRW_Variant) + sizeof(UTF8STRING)), charge)) return false;
            for (const auto& text : model->second->m_strings)
                if (text.size() > m_dxfRenderPresetByteLimit / 12u
                    || !addAssociativeRetainedBytes(12u * text.size(), charge)) return false;
            // A named-only edit may dwarf its unchanged positional value.
            // Bound that representation before normalization copies it into the
            // vector and before the canonical writer quotes its text.
            for (const auto* text : {&model->second->m_name,
                                    &model->second->m_environmentImageFilename,
                                    &model->second->m_description})
                if (text->size() > m_dxfRenderPresetByteLimit / 12u
                    || !addAssociativeRetainedBytes(12u * text->size(), charge)) return false;
            if(model->second->m_hasPredefinedPresent!=original->m_hasPredefinedPresent
                ||model->second->m_bools.size()!=original->m_bools.size()){
                // Both independent output audits coexist during slot rewriting.
                // Reserve their logical group/span allowance before allocation.
                constexpr auto slot=2u*sizeof(dx_rendersettings_source::Span)+6u*sizeof(std::size_t);
                if(!addAssociativeSlotBytes(raw.groups.size()+1u,slot,charge))return false;
            }
            if (m_dxfRenderPresetBytes > m_dxfRenderPresetByteLimit
                || charge > m_dxfRenderPresetByteLimit - m_dxfRenderPresetBytes) return false;
            DRW_RenderSettings normalized;
            if (!normalizeRenderPresetEdit(*original, *model->second, version, normalized)) return false;
            DxfRenderPresetWriteSource plan;
            plan.live = *model->second; plan.original = row->input->typedRaw; plan.output = raw;
            plan.name=normalized.m_name;plan.renamed=normalized.m_name!=original->m_name;
            if (!dxfRendering::Observation::render(normalized, *original)) {
                RenderPresetBodyWriter writer(binary);
                writer.setVersion(version == DRW::AC1021 ? "AC1021" : version == DRW::AC1024 ? "AC1024" : version == DRW::AC1032 ? "AC1032" : "AC1027", true);
                // Newly synthesized body text must round-trip exactly even when
                // unrelated legacy carriers use the compatible export policy.
                writer.setTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
                dxfRenderSettings::writePresetBody(writer, normalized, dxfRenderSettings::presetProfile(normalized));
                if (writer.hasWriteError()) return false;
                // Change only the admitted optional-field slot. Other common
                // carriers remain in source order; unchanged RapidRT derived
                // predefined placement remains intact.
                dx_rendersettings_source::Audit changedProfile;
                const auto* slots=&row->preset;
                const bool changedPresence=normalized.m_hasPredefinedPresent!=row->preset.predefined;
                if(changedPresence){
                    if(row->preset.predefined){
                        const auto index=row->preset.derivedPredefined ? row->preset.derived.back() : row->preset.base.back();
                        if(plan.output.groups.at(index).code()!=290)return false;
                        plan.output.groups.erase(plan.output.groups.begin()+static_cast<std::ptrdiff_t>(index));
                    }else{
                        const auto index=row->preset.base.back()+1u;
                        plan.output.groups.insert(plan.output.groups.begin()+static_cast<std::ptrdiff_t>(index),DRW_Variant(290,0));
                    }
                    changedProfile=dx_rendersettings_source::audit(plan.output);
                    if(!changedProfile.complete()||changedProfile.shape!=row->preset.shape
                        ||changedProfile.predefined!=normalized.m_hasPredefinedPresent)return false;
                    slots=&changedProfile;
                }
                // Pool the canonical writer's fields by code, then put them
                // into independently admitted source/output slots. This does
                // not turn a projected output into original source evidence.
                std::map<int, std::vector<const DRW_Variant*>> fields;
                std::map<int, std::size_t> next;
                for (const auto& value : writer.groups) if (value.code() != 100) fields[value.code()].push_back(&value);
                for (auto index : slots->body) {
                    auto& value = plan.output.groups.at(index);
                    const int code = value.code();
                    auto& offset = next[code];
                    if (offset >= fields[code].size()) return false;
                    value = *fields[code][offset++];
                }
                for (const auto& field : fields) if (next[field.first] != field.second.size()) return false;
                if(changedPresence){
                    const auto actual=dx_rendersettings_source::audit(plan.output);
                    if(!actual.complete()||actual.shape!=row->preset.shape
                        ||actual.predefined!=normalized.m_hasPredefinedPresent)return false;
                }
                // Source lexical numeric spellings are no longer authoritative
                // for edited fields; groups retain all opaque string bytes.
                plan.output.hasRawValues = false; plan.output.rawValues.clear();
            }
            if (!m_dxfRenderPresetSources.emplace(raw.handle, std::move(plan)).second) return false;
            m_dxfRenderPresetBytes += charge;
        }
        return hasUnchangedDxfRenderPresetSources();
    } catch (...) { return false; }
}

bool dx_iface::hasUnchangedDxfRenderPresetSources() const noexcept {
    if (!m_dxfRenderPresetOwner) return true; // Direct codec consumers have no facade plan.
    if (cData != m_dxfRenderPresetOwner || cData->importGeneration != m_dxfRenderPresetGeneration
        || cData->renderSettings.size() != m_dxfRenderPresetCount
        || cData->rawRenderSettingsObjects.size() != m_dxfRenderPresetCount) return false;
    try {
        std::size_t typed = 0u, raw = 0u;
        std::set<std::uint32_t> seenTyped, seenRaw;
        for (const auto& value : cData->renderSettings) {
            const auto found = m_dxfRenderPresetSources.find(value.handle);
            if (found == m_dxfRenderPresetSources.end()) continue;
            if (!seenTyped.insert(value.handle).second || !dxfRendering::Observation::render(value, found->second.live)
                || !standardDwgCommonEqual(value, found->second.live, cData->sourceVersion)) return false;
            ++typed;
        }
        for (const auto& value : cData->rawRenderSettingsObjects) {
            const auto found = m_dxfRenderPresetSources.find(value.handle);
            if (found == m_dxfRenderPresetSources.end()) continue;
            if (!seenRaw.insert(value.handle).second || !retainedRawDxfObjectsEqual(value, *found->second.original)) return false;
            ++raw;
        }
        return typed == m_dxfRenderPresetSources.size() && raw == typed;
    } catch (...) { return false; }
}

bool dx_iface::writeDxfRenderPreset(DRW_RawDxfObject& raw) {
    const auto found = m_dxfRenderPresetSources.find(raw.handle);
    return dxfW->writeRawDxfObject(found == m_dxfRenderPresetSources.end() ? &raw : &found->second.output);
}

bool dx_iface::inspectDwgRenderSettingsOutput(const dxfRW::DxfObjectsWriteView& view) noexcept {
    if (m_dwgRenderSettingsInspected || view.version != DRW::AC1024 || !cData || !dxfW)
        return false;
    try {
        const bool includePresets = m_extensionRenderSettingsHandles.size() == 3u;
        DRW_Class globalClass, mentalRayClass;
        if (!hasQualifiedAc1024DwgRenderSelection(*cData, &globalClass, &mentalRayClass)
            || !dxfW->dxfWriteClassMatches(globalClass)
            || (includePresets && !dxfW->dxfWriteClassMatches(mentalRayClass)))
            return false;
        const auto* context = dxfW->getWritingContext();
        if (context == nullptr) return false;
        const auto map = [this, context](std::uint32_t source, std::uint32_t& emitted) {
            if (context->ambiguousSourceHandles.count(source)) return false;
            emitted = dxfW->remapHandle(source);
            return emitted != 0u && emitted != DRW::NoHandle;
        };
        // Ordered bodies from the independently exported R2010 profile. Map
        // object identities, owners and pointers, including references in
        // application groups, before comparing staged bytes in either encoding.
        struct Expected {
            std::uint32_t source, emitted{0u};
            const char* name;
            std::vector<DRW_Variant> fields;
        };
        std::vector<Expected> expected{
            {0x237u, 0u, "RENDERGLOBAL",
                {{5, "237"}, {102, "{ACAD_REACTORS"}, {330, "C"}, {102, "}"},
                 {102, "{ACAD_XDICTIONARY"}, {360, "251"}, {102, "}"}, {330, "C"},
                 {100, "AcDbRenderGlobal"}, {90, 2}, {90, 0}, {90, 0}, {290, 0},
                 {1, ""}, {90, 640}, {90, 480}, {290, 1}, {290, 1}}},
            {0x251u, 0u, "DICTIONARY",
                {{5, "251"}, {330, "237"}, {100, "AcDbDictionary"}, {280, 1}, {281, 1},
                 {3, "ADSK_XREC_RENDERGLOBALINFO"}, {360, "252"}}},
            {0x252u, 0u, "XRECORD",
                {{5, "252"}, {102, "{ACAD_REACTORS"}, {330, "251"}, {102, "}"},
                 {330, "251"}, {100, "AcDbXrecord"}, {280, 1}, {70, 0}}}
        };
        std::vector<std::pair<const char*, std::uint32_t>> rootLinks{
            {"ACAD_RENDER_GLOBAL", 0x237u}
        };
        if (includePresets) {
            rootLinks.emplace_back("ACAD_RENDER_ACTIVE_SETTINGS", 0x1CCu);
            rootLinks.emplace_back("ACAD_RENDER_SETTINGS", 0x255u);
            expected.push_back({0x1CDu, 0u, "DICTIONARY",
                {{5, "1CD"}, {330, "1CC"}, {100, "AcDbDictionary"}, {280, 1}, {281, 1},
                 {3, "ADSK_XREC_MENTALRAYSETTINGSINFO"}, {360, "1CE"}}});
            expected.push_back({0x1CEu, 0u, "XRECORD",
                {{5, "1CE"}, {102, "{ACAD_REACTORS"}, {330, "1CD"}, {102, "}"}, {330, "1CD"},
                 {100, "AcDbXrecord"}, {280, 1}, {70, 2}, {71, 4}, {72, 0}}});
            const auto* presets = uniqueDwgSourceRecord(cData->dictionaries, 0x255u);
            expected.push_back({0x255u, 0u, "DICTIONARY",
                {{5, "255"}, {102, "{ACAD_REACTORS"}, {330, "C"}, {102, "}"}, {330, "C"},
                 {100, "AcDbDictionary"}, {280, 0}, {281, 1}, {3, presets->m_entries.front().m_name},
                 {350, "256"}}});
            expected.push_back({0x1CCu, 0u, "MENTALRAYRENDERSETTINGS",
                {{5, "1CC"}, {102, "{ACAD_REACTORS"}, {330, "C"}, {102, "}"},
                 {102, "{ACAD_XDICTIONARY"}, {360, "1CD"}, {102, "}"}, {330, "C"}}});
            expected.push_back({0x256u, 0u, "MENTALRAYRENDERSETTINGS",
                {{5, "256"}, {102, "{ACAD_REACTORS"}, {330, "255"}, {102, "}"}, {330, "255"}}});
            // Ordered codes independently observed in the two R2010 DXF
            // carriers. Group values must match the original decoded source.
            static constexpr int presetCodes[] = {
                100,90,1,290,290,290,290,1,1,90,
                100,90,90,90,70,40,40,40,40,40,40,70,290,290,90,90,90,
                290,90,290,40,90,90,90,90,290,90,290,290,290,40,40,40,
                70,70,40,70,70,290,1,90,70,90,290,40
            };
            for (auto& record : expected) {
                if (record.source != 0x1CCu && record.source != 0x256u) continue;
                const auto* model = uniqueDwgSourceRecord(cData->renderSettings, record.source);
                RenderPresetBodyWriter writer(view.binary);
                writer.setVersion("AC1024", true);
                writer.setTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
                dxfRenderSettings::writePresetBody(writer, *model,
                    dxfRenderSettings::PresetProfile::ExtendedMentalRay);
                if (writer.hasWriteError() || !std::equal(writer.groups.begin(), writer.groups.end(),
                    std::begin(presetCodes), std::end(presetCodes),
                    [](const auto& group, int code) { return group.code() == code; }))
                    return false;
                record.fields.insert(record.fields.end(),
                    std::make_move_iterator(writer.groups.begin()), std::make_move_iterator(writer.groups.end()));
            }
        }
        std::uint32_t root = 0u;
        if (!map(0xCu, root)) return false;
        std::set<std::uint32_t> candidates{root}, seen;
        for (auto& record : expected)
            if (!map(record.source, record.emitted) || !candidates.insert(record.emitted).second)
                return false;
        for (auto& link : rootLinks) {
            if (!map(link.second, link.second)) return false;
        }
        std::string_view name;
        const bool inspected = dx_standard_output::inspectSelected(view,
            [&](std::string_view recordName, std::uint32_t handle) {
                name = recordName;
                return candidates.count(handle) != 0u
                    || asciiIdentifierEquals(recordName, "RENDERGLOBAL")
                    || asciiIdentifierEquals(recordName, "ACDBRENDERGLOBAL")
                    || asciiIdentifierEquals(recordName, "MENTALRAYRENDERSETTINGS")
                    || asciiIdentifierEquals(recordName, "ACDBMENTALRAYRENDERSETTINGS");
            },
            [&](const auto& shape, std::string_view body) {
                if (!seen.insert(shape.handle).second) return false;
                if (shape.handle == root) {
                    dx_standard_output::Decoder decoder(view);
                    return name == "DICTIONARY" && shape.complete()
                        && decoder.decodeRecord<DRW_Dictionary>(body, [&](const auto& dictionary) {
                            return dictionary.parentHandle == 0u && dictionary.hardOwner == 0
                                && std::all_of(rootLinks.begin(), rootLinks.end(), [&](const auto& link) {
                                        return std::count_if(dictionary.m_entries.begin(), dictionary.m_entries.end(),
                                            [&](const auto& entry) {
                                                return asciiIdentifierEquals(entry.m_name, link.first)
                                                    || entry.m_handle == link.second;
                                            }) == 1
                                            && std::any_of(dictionary.m_entries.begin(), dictionary.m_entries.end(),
                                                [&](const auto& entry) {
                                                    return entry.m_name == link.first && entry.m_handle == link.second
                                                        && entry.m_dxfHandleCode
                                                            == DRW_Dictionary::Entry::DxfHandleCode::SoftOwner;
                                                });
                                    });
                        });
                }
                const auto record = std::find_if(expected.begin(), expected.end(),
                    [&](const Expected& candidate) { return candidate.emitted == shape.handle; });
                return record != expected.end() && name == record->name
                    && dx_standard_output::rawScalarTransportEqual(record->fields, body, view, map);
            });
        m_dwgRenderSettingsInspected = inspected && seen.size() == candidates.size();
        return m_dwgRenderSettingsInspected;
    } catch (...) { return false; }
}

bool dx_iface::finalizeDwgRenderSettingsOutput() noexcept {
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DWG
        || m_extensionRenderSettingsHandles.empty())
        return true;
    if (!dxfW || !m_dwgRenderSettingsInspected)
        return false;
    try {
        const bool includePresets = m_extensionRenderSettingsHandles.size() == 3u;
        DRW_Class globalClass, mentalRayClass;
        if (!hasQualifiedAc1024DwgRenderSelection(*cData, &globalClass, &mentalRayClass)
            || !dxfW->dxfWriteClassMatches(globalClass)
            || (includePresets && !dxfW->dxfWriteClassMatches(mentalRayClass)))
            return false;
        const auto hasIdentity = [this](std::uint32_t source, const char* type, std::uint32_t owner) {
            return dxfW->dxfWriteSourceObjectHasIdentity(source, dxfW->remapHandle(source),
                type, "OBJECTS", owner != 0u ? dxfW->remapHandle(owner) : 0u);
        };
        if (!hasIdentity(0xCu, "DICTIONARY", 0u)
            || !hasIdentity(0x237u, "RENDERGLOBAL", 0xCu)
            || !hasIdentity(0x251u, "DICTIONARY", 0x237u)
            || !hasIdentity(0x252u, "XRECORD", 0x251u))
            return false;
        if (includePresets && (!hasIdentity(0x1CCu, "MENTALRAYRENDERSETTINGS", 0xCu)
            || !hasIdentity(0x1CDu, "DICTIONARY", 0x1CCu)
            || !hasIdentity(0x1CEu, "XRECORD", 0x1CDu)
            || !hasIdentity(0x255u, "DICTIONARY", 0xCu)
            || !hasIdentity(0x256u, "MENTALRAYRENDERSETTINGS", 0x255u)))
            return false;
        return std::all_of(m_extensionRenderSettingsHandles.begin(), m_extensionRenderSettingsHandles.end(),
            [this](std::uint32_t handle) { return recordOpaqueDwgOutputQualification(handle); });
    } catch (...) { return false; }
}

bool dx_iface::inspectDxfRenderSettingsOutput(const dxfRW::DxfObjectsWriteView& view) noexcept {
    if (!cData || !dxfW) return false;
    const auto planned = m_extensionRenderSettingsHandles.size();
    if (cData->sourceFormat == dx_source_format::DWG)
        return planned == 0u ? cData->renderSettings.empty() && cData->rawRenderSettingsObjects.empty()
                             : inspectDwgRenderSettingsOutput(view);
    if (cData->renderSettings.size() != planned || cData->rawRenderSettingsObjects.size() != planned) return false;
    if (!hasUnchangedDxfRenderPresetSources()) return false;
    if (!planned) return true;
    try {
        // Callbacks run after preflight. Recheck live/captured correspondence
        // even when the emitted body happens to retain the old scalar values.
        if (!validateRenderSettingsGraph(*cData, view.version, nullptr)) return false;
        const auto& sources = cData->m_tableDxfSource.renderingSourceAudit;
        if (!sources) return true; // Existing uncaptured replay earns no new proof.
        const auto map = [this](std::uint32_t source, std::uint32_t& output) {
            const auto* context = dxfW->getWritingContext();
            if (!context || context->ambiguousSourceHandles.count(source)) return false;
            output = dxfW->remapHandle(source);
            return source == 0u || (output != 0u && output != DRW::NoHandle);
        };
        const auto count = sources->records.size() + m_xrecordWriteDictionaries.size();
        constexpr auto slot = sizeof(std::pair<const std::uint32_t, const void*>) + 12u * sizeof(void*);
        if (count > m_xrecordWriteSourceByteLimit / slot) return false;
        std::map<std::uint32_t, const DRW_RawDxfObject*> expected;
        for (const auto& item : sources->records) {
            const auto& row = item.second;
            if (!row || !row->preset.complete() || !row->bodyMatched || !row->namedTarget) continue;
            std::uint32_t handle = 0u;
            if (!row->input || !row->input->typedRaw || !map(item.first, handle)
                || !expected.emplace(handle, m_dxfRenderPresetSources.count(item.first)
                    ? &m_dxfRenderPresetSources.at(item.first).output : row->input->typedRaw.get()).second) return false;
        }
        if (expected.empty()) return true;
        if (m_xrecordWriteSourceOwner != cData || !hasUnchangedXrecordWriteSources()) return false;
        std::map<std::uint32_t, const DRW_Dictionary*> dictionaries;
        for (const auto& source : m_xrecordWriteDictionaries) {
            std::uint32_t handle = 0u;
            if (!map(source.handle, handle) || expected.count(handle)
                || !dictionaries.emplace(handle, &source).second) return false;
        }
        std::set<std::uint32_t> seen;
        std::string_view selectedName;
        const bool inspected = dx_standard_output::inspectSelected(view,
            [&](std::string_view name, std::uint32_t handle) {
                selectedName = name;
                return expected.count(handle) || dictionaries.count(handle);
            },
            [&](const auto& shape, std::string_view body) {
                if (!seen.insert(shape.handle).second) return false;
                const auto dictionary = dictionaries.find(shape.handle);
                if (dictionary == dictionaries.end()) {
                    const auto& source = *expected.at(shape.handle);
                    return selectedName == source.name
                        && dx_standard_output::rawScalarTransportEqual(source.groups, body, view, map,
                            false, DRW::kMaxDxfBinaryPayloadBytes, false, dx_standard_output::RawHandleTransport::ObjectScopes);
                }
                if (selectedName != "DICTIONARY") return false;
                const auto& source = *dictionary->second;
                dx_standard_output::Decoder decoder(view);
                return decoder.decodeRecord<DRW_Dictionary>(body, [&](const auto& actual) {
                    std::vector<std::uint32_t> references;
                    if (!actual.hasCompleteDxfEntries() || source.hardOwner != actual.hardOwner
                        || source.cloning != actual.cloning || source.m_entries.size() != actual.m_entries.size()
                        || !generatedDictionaryCommonEqual(source, actual, map, references, view.binary)) return false;
                    for (std::size_t i = 0u; i < source.m_entries.size(); ++i) {
                        const auto& a = source.m_entries[i]; const auto& b = actual.m_entries[i];
                        using Role = DRW_Dictionary::Entry::DxfHandleCode;
                        const auto role = a.m_dxfHandleCode == Role::Unspecified
                            ? (source.hardOwner ? Role::HardOwner : Role::SoftOwner) : a.m_dxfHandleCode;
                        std::uint32_t target = 0u;
                        if (!map(a.m_handle, target) || a.m_name != b.m_name || target != b.m_handle || role != b.m_dxfHandleCode) return false;
                    }
                    return true;
                });
            });
        const bool complete = inspected && seen.size() == expected.size() + dictionaries.size();
        if (complete && m_dxfRenderPresetOwner) m_dxfRenderPresetInspected = true;
        return complete;
    } catch (...) { return false; }
}

bool dx_iface::prepareDxfAssociativeGeometrySources() noexcept {
    m_dxfAssociativeGeometrySources.clear();
    m_dxfAssociativeGeometryOutputProofs.clear();
    m_dxfAssociativeGeometrySourceOwner = nullptr;
    m_dxfAssociativeGeometrySourceGeneration = 0u;
    m_dxfAssociativeGeometrySourceBytes = 0u;
    m_dxfAssociativeGeometryOutputInspected = false;
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024
        || m_extensionAssociativeHandles.empty())
        return true;

    constexpr std::size_t maxRecords = 100000u;
    std::unordered_map<std::uint32_t, const DRW_AssociativeObject*> sources;
    std::vector<DxfAssociativeGeometrySource> snapshots;
    std::size_t retainedBytes = 0u;
    const auto diagnostic = [this](const std::string& detail) {
        if (m_debugDwgOutputQualification)
            std::cerr << "Associative geometry planner: " << detail << '\n';
    };
    try {
        if (cData->dwgAssociativeObjects.size() > maxRecords
            || m_extensionAssociativeHandles.size() > maxRecords) {
            diagnostic("record limit exceeded");
            return false;
        }
        sources.reserve(cData->dwgAssociativeObjects.size());
        for (const DRW_AssociativeObject& source :
             cData->dwgAssociativeObjects) {
            if (!sources.emplace(source.handle, &source).second) {
                diagnostic("duplicate source handle "
                    + std::to_string(source.handle));
                return false;
            }
        }
        snapshots.reserve(m_extensionAssociativeHandles.size());
        for (const std::uint32_t handle : m_extensionAssociativeHandles) {
            const auto found = sources.find(handle);
            if (found == sources.end()) {
                diagnostic("staged handle missing "
                    + std::to_string(handle));
                return false;
            }
            const DRW_AssociativeObject& source = *found->second;
            if (!asciiIdentifierEquals(source.m_recordName,
                                       "ACDBASSOCGEOMDEPENDENCY"))
                continue;
            if (source.handle == 0u || source.handle == DRW::NoHandle
                || source.parentHandle == 0u
                || source.parentHandle == DRW::NoHandle
                || source.m_classVersion != 1u
                || !source.m_dependencyFieldsParsed
                || !source.m_dependencyWireComplete
                || source.m_dependencyHandle == 0u
                || source.m_dependencyHandle == DRW::NoHandle
                || (source.m_dependencyOrder != 0
                    && source.m_dependencyOrder != -10000)
                || source.m_dependencyNamePresent
                || !source.m_dependencyName.empty()
                || (source.m_dependencyNodeHandle != 0u
                    && source.m_writeDependencyHandle != 0u
                    && source.m_dependencyNodeHandle
                        != source.m_writeDependencyHandle)
                || source.m_dependencyBodyHandle != 0u
                || !source.m_geomDependencyFieldsParsed
                || source.m_geomClassVersion != 0
                || !source.m_geomEnabled
                || !(
                    (source.m_geomPersistentSubentityClassName
                        == "AcDbAssocSingleEdgePersSubentId"
                        && !source.m_geomPersistentSubentityFieldsParsed
                        && source.m_geomPersistentSubentityClassVersion == 0
                        && source.m_geomPersistentSubentityIndex1 == 0
                        && source.m_geomPersistentSubentityIndex2 == 0)
                    || (source.m_geomPersistentSubentityClassName
                        == "AcDbAssocEdgePersSubentId"
                        && source.m_geomPersistentSubentityFieldsParsed
                        && source.m_geomPersistentSubentityClassVersion == 0
                        && source.m_geomPersistentSubentityIndex1 >= 0
                        && source.m_geomPersistentSubentityIndex2 >= 0))
                || source.m_geomDependentOnCompoundObject
                || !associativeGeometryUnusedPayloadEmpty(source)
                || source.hasDataStorageBinaryData()) {
                diagnostic("source profile rejected: handle="
                        + std::to_string(handle) + " read="
                        + std::to_string(source.m_readDependencyHandle)
                        + " node="
                        + std::to_string(source.m_dependencyNodeHandle)
                        + " write="
                        + std::to_string(source.m_writeDependencyHandle)
                        + " subentity="
                        + source.m_geomPersistentSubentityClassName);
                return false;
            }

            std::string targetRecordName;
            std::string targetSection;
            if (!associativeGeometryTargetOutputShape(
                    *cData, source.m_dependencyHandle, targetRecordName,
                    targetSection)) {
                diagnostic("target output shape rejected: dependency="
                        + std::to_string(source.handle) + " target="
                        + std::to_string(source.m_dependencyHandle));
                return false;
            }

            std::size_t estimatedBytes = 0u;
            if (!estimateAssociativeTypedBytes(source, estimatedBytes)
                || !addAssociativeRetainedBytes(
                    source.m_geomPersistentSubentityClassName.size() + 1u,
                    estimatedBytes)
                || !addAssociativeRetainedBytes(
                    sizeof(DxfAssociativeGeometrySource)
                        + targetRecordName.size() + targetSection.size() + 2u,
                    estimatedBytes)
                || !addAssociativeRetainedBytes(
                    estimatedBytes, retainedBytes)) {
                diagnostic("retained-byte bound rejected: "
                        + std::to_string(handle));
                return false;
            }

            DxfAssociativeGeometrySource snapshot;
            snapshot.source = source;
            snapshot.targetHandle = source.m_dependencyHandle;
            snapshot.targetRecordName = std::move(targetRecordName);
            snapshot.targetSection = std::move(targetSection);
            snapshots.push_back(std::move(snapshot));
        }

        const std::size_t sourceGeometryCount = static_cast<std::size_t>(
            std::count_if(m_extensionAssociativeHandles.begin(),
                m_extensionAssociativeHandles.end(),
                [&sources](std::uint32_t handle) {
                    const auto source = sources.find(handle);
                    return source != sources.end()
                        && asciiIdentifierEquals(
                            source->second->m_recordName,
                            "ACDBASSOCGEOMDEPENDENCY");
                }));
        if (sourceGeometryCount != snapshots.size()) {
            diagnostic("selected source census mismatch: selected="
                    + std::to_string(sourceGeometryCount) + " snapshots="
                    + std::to_string(snapshots.size()));
            return false;
        }
        if (snapshots.empty())
            return true;
        m_dxfAssociativeGeometrySources = std::move(snapshots);
        m_dxfAssociativeGeometrySourceOwner = cData;
        m_dxfAssociativeGeometrySourceGeneration = cData->importGeneration;
        m_dxfAssociativeGeometrySourceBytes = retainedBytes;
        return true;
    } catch (...) {
        diagnostic("allocation or unexpected exception failure");
        m_dxfAssociativeGeometrySources.clear();
        m_dxfAssociativeGeometryOutputProofs.clear();
        m_dxfAssociativeGeometrySourceOwner = nullptr;
        m_dxfAssociativeGeometrySourceGeneration = 0u;
        m_dxfAssociativeGeometrySourceBytes = 0u;
        return false;
    }
}

bool dx_iface::hasUnchangedDxfAssociativeGeometrySources() const noexcept {
    if (m_dxfAssociativeGeometrySourceOwner == nullptr)
        return m_dxfAssociativeGeometrySources.empty()
            && m_dxfAssociativeGeometryOutputProofs.empty();
    if (cData == nullptr || cData != m_dxfAssociativeGeometrySourceOwner
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024
        || cData->importGeneration
            != m_dxfAssociativeGeometrySourceGeneration
        || m_dxfAssociativeGeometrySources.empty()
        || m_dxfAssociativeGeometrySourceBytes
            > kMaxAssociativeDxfRetainedBytes)
        return false;
    try {
        std::unordered_map<std::uint32_t, const DRW_AssociativeObject*> current;
        current.reserve(m_dxfAssociativeGeometrySources.size());
        std::size_t geometryCount = 0u;
        for (const DRW_AssociativeObject& source :
             cData->dwgAssociativeObjects) {
            if (!asciiIdentifierEquals(source.m_recordName,
                                        "ACDBASSOCGEOMDEPENDENCY"))
                continue;
            ++geometryCount;
            if (!current.emplace(source.handle, &source).second)
                return false;
        }
        std::size_t expectedGeometryCount = geometryCount;
        if (m_selectedDwgAssociativeSource == cData) {
            expectedGeometryCount = 0u;
            for (const std::uint32_t handle :
                 m_extensionAssociativeHandles) {
                const auto selected = current.find(handle);
                if (selected != current.end())
                    ++expectedGeometryCount;
            }
        }
        if (expectedGeometryCount
            != m_dxfAssociativeGeometrySources.size())
            return false;
        for (const DxfAssociativeGeometrySource& snapshot :
             m_dxfAssociativeGeometrySources) {
            const auto found = current.find(snapshot.source.handle);
            if (found == current.end()
                || (m_selectedDwgAssociativeSource == cData
                    && std::find(m_extensionAssociativeHandles.begin(),
                                 m_extensionAssociativeHandles.end(),
                                 snapshot.source.handle)
                        == m_extensionAssociativeHandles.end())
                || !retainedAssociativeGeometrySourceEqual(
                    snapshot.source, *found->second)
                || snapshot.targetHandle
                    != snapshot.source.m_dependencyHandle)
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectDxfAssociativeGeometryOutput(
        const dxfRW::DxfObjectsWriteView& view) noexcept {
    if (m_dxfAssociativeGeometrySourceOwner == nullptr)
        return m_dxfAssociativeGeometrySources.empty();
    m_dxfAssociativeGeometryOutputInspected = false;
    m_dxfAssociativeGeometryOutputProofs.clear();
    if (view.version != DRW::AC1024
        || !hasUnchangedDxfAssociativeGeometrySources()
        || dxfW == nullptr)
        return false;
    const DRW_WritingContext* context = dxfW->getWritingContext();
    if (context == nullptr)
        return false;

    const auto mapHandle = [this, context](std::uint32_t source,
                                            std::uint32_t& emitted) {
        emitted = 0u;
        if (source == 0u) {
            emitted = 0u;
            return true;
        }
        if (source == DRW::NoHandle
            || context->ambiguousSourceHandles.count(source) != 0u)
            return false;
        bool mapped = false;
        const auto merge = [&emitted, &mapped, source](
                const std::map<std::uint32_t, std::uint32_t>& bindings) {
            const auto found = bindings.find(source);
            if (found == bindings.end())
                return true;
            if (found->second == 0u || found->second == DRW::NoHandle
                || (mapped && emitted != found->second))
                return false;
            emitted = found->second;
            mapped = true;
            return true;
        };
        if (!merge(context->sourceHandleToWrittenTableMap)
            || !merge(context->sourceHandleToWrittenObjectMap)
            || !merge(context->sourceHandleToMintedMap))
            return false;
        const std::uint32_t explicitRemap = dxfW->remapHandle(source);
        if (explicitRemap != source) {
            if (mapped && emitted != explicitRemap)
                return false;
            emitted = explicitRemap;
            mapped = true;
        }
        if (!mapped)
            emitted = source;
        return emitted != 0u && emitted != DRW::NoHandle;
    };

    try {
        std::map<std::uint32_t, const DxfAssociativeGeometrySource*> expected;
        m_dxfAssociativeGeometryOutputProofs.reserve(
            m_dxfAssociativeGeometrySources.size());
        for (const DxfAssociativeGeometrySource& source :
             m_dxfAssociativeGeometrySources) {
            const auto identity = context->sourceHandleToWrittenObjectMap.find(
                source.source.handle);
            std::uint32_t expectedOwner = 0u;
            std::uint32_t expectedTarget = 0u;
            if (identity == context->sourceHandleToWrittenObjectMap.end()
                || identity->second == 0u || identity->second == DRW::NoHandle
                || !mapHandle(static_cast<std::uint32_t>(
                        source.source.parentHandle), expectedOwner)
                || !mapHandle(source.targetHandle, expectedTarget)
                || expectedTarget == 0u
                || !expected.emplace(identity->second, &source).second)
                return false;
            m_dxfAssociativeGeometryOutputProofs.push_back({
                source.source.handle, identity->second, expectedOwner,
                source.targetHandle, expectedTarget,
                source.targetRecordName, source.targetSection});
        }

        std::unordered_set<std::uint32_t> seen;
        seen.reserve(expected.size());
        bool namesMatch = true;
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&expected, &namesMatch](std::string_view name,
                                     std::uint32_t handle) {
                const bool geometryRecord = asciiIdentifierEquals(
                    name, "ACDBASSOCGEOMDEPENDENCY");
                const bool expectedIdentity = expected.count(handle) != 0u;
                if (expectedIdentity && !geometryRecord)
                    namesMatch = false;
                return geometryRecord || expectedIdentity;
            },
            [&](const auto& shape, std::string_view body) {
                const auto sourceIt = expected.find(shape.handle);
                if (sourceIt == expected.end()
                    || !seen.insert(shape.handle).second)
                    return false;
                const DxfAssociativeGeometrySource& source =
                    *sourceIt->second;
                dx_standard_output::Decoder decoder(view);
                return decoder.decodeAssociativeRecord(
                    "ACDBASSOCGEOMDEPENDENCY", body,
                    [&](const DRW_AssociativeObject& actual) {
                        std::vector<std::uint32_t> references;
                        dx_standard_output::NoLayerReferences noLayerRefs;
                        const bool commonEqual =
                            dx_standard_output::commonEqual(
                                source.source, actual,
                                dx_standard_output::Family::Other,
                                mapHandle, references, noLayerRefs);
                        std::uint32_t expectedTarget = 0u;
                        std::uint32_t expectedReadDependency = 0u;
                        const std::uint32_t sourceNodeHandle =
                            source.source.m_dependencyNodeHandle != 0u
                                ? source.source.m_dependencyNodeHandle
                                : source.source.m_writeDependencyHandle;
                        std::uint32_t expectedNode = 0u;
                        std::uint32_t expectedBody = 0u;
                        if (!mapHandle(source.targetHandle, expectedTarget)
                            || !mapHandle(
                                source.source.m_readDependencyHandle,
                                expectedReadDependency)
                            || !mapHandle(sourceNodeHandle, expectedNode)
                            || !mapHandle(
                                source.source.m_dependencyBodyHandle,
                                expectedBody))
                            return false;
                        return commonEqual
                            && actual.m_recordName
                                == source.source.m_recordName
                            && actual.m_classVersion
                                == source.source.m_classVersion
                            && actual.m_status == source.source.m_status
                            && actual.m_dependencyFieldsParsed
                            && actual.m_dependencyWireComplete
                            && actual.m_dependencyIsRead
                                == source.source.m_dependencyIsRead
                            && actual.m_dependencyIsWrite
                                == source.source.m_dependencyIsWrite
                            && actual.m_dependencyIsAttachedToObject
                                == source.source.m_dependencyIsAttachedToObject
                            && actual.m_dependencyIsDelegatingToOwningAction
                                == source.source.m_dependencyIsDelegatingToOwningAction
                            && actual.m_dependencyOrder
                                == source.source.m_dependencyOrder
                            && actual.m_dependencyNamePresent
                                == source.source.m_dependencyNamePresent
                            && actual.m_dependencyName
                                == source.source.m_dependencyName
                            && actual.m_dependencyHandle == expectedTarget
                            && actual.m_readDependencyHandle
                                == expectedReadDependency
                            && actual.m_dependencyNodeHandle == expectedNode
                            && actual.m_writeDependencyHandle == expectedNode
                            && actual.m_dependencyBodyHandle == expectedBody
                            && actual.m_dependencyBodyId
                                == source.source.m_dependencyBodyId
                            && actual.m_geomDependencyFieldsParsed
                            && actual.m_geomClassVersion
                                == source.source.m_geomClassVersion
                            && actual.m_geomEnabled
                                == source.source.m_geomEnabled
                            && actual.m_geomPersistentSubentityClassName
                                == source.source.m_geomPersistentSubentityClassName
                            && actual.m_geomPersistentSubentityFieldsParsed
                                == source.source.m_geomPersistentSubentityFieldsParsed
                            && actual.m_geomPersistentSubentityClassVersion
                                == source.source.m_geomPersistentSubentityClassVersion
                            && actual.m_geomPersistentSubentityIndex1
                                == source.source.m_geomPersistentSubentityIndex1
                            && actual.m_geomPersistentSubentityIndex2
                                == source.source.m_geomPersistentSubentityIndex2
                            && actual.m_geomDependentOnCompoundObject
                                == source.source.m_geomDependentOnCompoundObject;
                    });
            });
        if (!inspected || !namesMatch || seen.size() != expected.size()
            || m_dxfAssociativeGeometryOutputProofs.size()
                != expected.size())
            return false;
        m_dxfAssociativeGeometryOutputInspected = true;
        return true;
    } catch (...) {
        m_dxfAssociativeGeometryOutputProofs.clear();
        return false;
    }
}

bool dx_iface::finalizeDxfAssociativeGeometryOutput() const noexcept {
    if (m_dxfAssociativeGeometrySourceOwner == nullptr)
        return m_dxfAssociativeGeometrySources.empty()
            && m_dxfAssociativeGeometryOutputProofs.empty();
    if (dxfW == nullptr || !m_dxfAssociativeGeometryOutputInspected
        || !hasUnchangedDxfAssociativeGeometrySources()
        || m_dxfAssociativeGeometryOutputProofs.size()
            != m_dxfAssociativeGeometrySources.size())
        return false;
    for (const DxfAssociativeGeometryOutputProof& proof :
         m_dxfAssociativeGeometryOutputProofs) {
        if (!dxfW->dxfWriteSourceObjectHasIdentity(
                proof.sourceHandle, proof.emittedHandle,
                "ACDBASSOCGEOMDEPENDENCY", "OBJECTS", proof.emittedOwner)
            || !dxfW->dxfWriteSourceEntityHasIdentity(
                proof.targetHandle, proof.emittedTarget,
                proof.targetRecordName, proof.targetSection))
            return false;
    }
    return true;
}

bool dx_iface::prepareDxfAssociativeValueSources() noexcept {
    m_dxfAssociativeValueSources.clear();
    m_dxfAssociativeValueOutputProofs.clear();
    m_dxfAssociativeValueSourceOwner = nullptr;
    m_dxfAssociativeValueSourceGeneration = 0u;
    m_dxfAssociativeValueSourceBytes = 0u;
    m_dxfAssociativeValueOutputInspected = false;
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024
        || m_extensionAssociativeHandles.empty())
        return true;

    constexpr std::size_t maxRecords = 100000u;
    const auto isRecord = [](const DRW_AssociativeObject* object,
                             std::string_view name) {
        return object != nullptr
            && asciiIdentifierEquals(object->m_recordName, name);
    };
    const auto completePrefix = [](const DRW_AssociativeObject& object,
            DRW_AssociativePrefixStatus::Kind kind,
            std::uint16_t classVersion, std::size_t handles,
            std::size_t values, std::int32_t count) {
        return std::count_if(object.m_prefixStatuses.begin(),
            object.m_prefixStatuses.end(),
            [kind, classVersion, handles, values, count](
                    const DRW_AssociativePrefixStatus& status) {
                return status.m_kind == kind
                    && status.m_status
                        == DRW_AssociativePrefixStatus::ParseStatus::Complete
                    && status.m_classVersion == classVersion
                    && status.m_decodedHandleCount == handles
                    && status.m_decodedValueCount == values
                    && status.m_decodedCountValue == count;
            }) == 1;
    };

    std::unordered_map<std::uint32_t, const DRW_AssociativeObject*> sources;
    std::vector<DxfAssociativeValueSource> snapshots;
    std::size_t retainedBytes = 0u;
    try {
        if (cData->dwgAssociativeObjects.size() > maxRecords
            || m_extensionAssociativeHandles.size() > maxRecords)
            return false;
        sources.reserve(cData->dwgAssociativeObjects.size());
        for (const DRW_AssociativeObject& source :
             cData->dwgAssociativeObjects) {
            if (!sources.emplace(source.handle, &source).second)
                return false;
        }
        snapshots.reserve(m_extensionAssociativeHandles.size());
        for (const std::uint32_t handle : m_extensionAssociativeHandles) {
            const auto found = sources.find(handle);
            if (found == sources.end())
                return false;
            const DRW_AssociativeObject& source = *found->second;
            if (!asciiIdentifierEquals(source.m_recordName,
                                       "ACDBASSOCVALUEDEPENDENCY"))
                continue;
            if (source.handle == 0u || source.handle == DRW::NoHandle
                || source.parentHandle == 0u
                || source.parentHandle == DRW::NoHandle
                || source.parentHandle
                    > (std::numeric_limits<std::uint32_t>::max)()
                || source.m_classVersion != 1u
                || !source.m_dependencyFieldsParsed
                || !source.m_dependencyWireComplete
                || source.m_dependencyOrder != 0
                || !source.m_dependencyIsRead
                || source.m_dependencyIsWrite
                || !source.m_dependencyIsAttachedToObject
                || !source.m_dependencyIsDelegatingToOwningAction
                || source.m_dependencyHandle == 0u
                || source.m_dependencyHandle == DRW::NoHandle
                || source.m_dependencyBodyHandle != 0u
                || source.m_dependencyNamePresent
                || !source.m_dependencyName.empty()
                || source.m_writeDependencyHandle
                    != source.m_dependencyNodeHandle
                || !source.m_valueDependencyFieldsParsed
                || source.m_valueDependencyClassVersion != 0
                || !source.m_valueDependencyName.empty()
                || source.m_geomDependencyFieldsParsed
                || source.m_geomEnabled
                || !source.m_geomPersistentSubentityClassName.empty()
                || source.m_geomDependentOnCompoundObject
                || source.hasDwgCommonLinkTail()
                || source.name.size() != 0u || source.flags != 0u
                || !source.reactorHandles.empty() || source.xDictHandle != 0u
                || source.reactorCount() != 0u
                || source.hasDataStorageBinaryData()
                || !source.pendingAppIdResolutions.empty()
                || !source.pendingLayerRefResolutions.empty()
                || !source.appData.empty() || !source.extData.empty()
                || !associativeGeometryUnusedPayloadEmpty(source)
                || source.m_prefixStatuses.size() != 2u
                || !completePrefix(source,
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency,
                    1u, 4u, 0u, 0)
                || !completePrefix(source,
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocValueDependency,
                    0u, 0u, 3u,
                    source.m_valueDependencyValueCode))
                return false;

            const bool valueProfile =
                source.m_valueDependencyValueCode == 40
                    ? source.m_valueDependencyValueKind
                            == DRW_AssociativeObject::EvalVariantKind::Real
                        && std::isfinite(
                            source.m_valueDependencyValueReal)
                    : source.m_valueDependencyValueCode == 90
                        && source.m_valueDependencyValueKind
                            == DRW_AssociativeObject::EvalVariantKind::Int32;
            if (!valueProfile)
                return false;

            const auto owner = sources.find(static_cast<std::uint32_t>(
                source.parentHandle));
            const auto target = sources.find(source.m_dependencyHandle);
            if (owner == sources.end() || target == sources.end()
                || owner->second->parentHandle == 0u
                || owner->second->parentHandle == DRW::NoHandle
                || owner->second->parentHandle
                    > (std::numeric_limits<std::uint32_t>::max)()
                || target->second->parentHandle == 0u
                || target->second->parentHandle == DRW::NoHandle
                || target->second->parentHandle
                    > (std::numeric_limits<std::uint32_t>::max)()
                || (!isRecord(owner->second, "ACDBASSOCVARIABLE")
                    && !isRecord(owner->second,
                                 "ACDBASSOC2DCONSTRAINTGROUP"))
                || !isRecord(target->second, "ACDBASSOCVARIABLE")
                || owner->second->m_owningNetworkHandle == 0u
                || owner->second->m_owningNetworkHandle == DRW::NoHandle
                || owner->second->m_owningNetworkHandle
                    != target->second->m_owningNetworkHandle
                || owner->second->m_owningNetworkHandle
                    != owner->second->parentHandle
                || target->second->m_owningNetworkHandle
                    != target->second->parentHandle)
                return false;
            const auto network = sources.find(
                owner->second->m_owningNetworkHandle);
            if (network == sources.end()
                || !isRecord(network->second, "ACDBASSOCNETWORK"))
                return false;
            const auto validatePeer = [&sources, &isRecord](
                    std::uint32_t peerHandle) {
                if (peerHandle == 0u)
                    return true;
                const auto peer = sources.find(peerHandle);
                return peer != sources.end()
                    && isRecord(peer->second,
                                "ACDBASSOCVALUEDEPENDENCY");
            };
            if (!validatePeer(source.m_readDependencyHandle)
                || !validatePeer(source.m_dependencyNodeHandle))
                return false;

            std::size_t estimatedBytes = 0u;
            if (!estimateAssociativeTypedBytes(source, estimatedBytes)
                || !addAssociativeRetainedBytes(
                    sizeof(DxfAssociativeValueSource)
                        + owner->second->m_recordName.size()
                        + target->second->m_recordName.size() + 2u,
                    estimatedBytes)
                || !addAssociativeRetainedBytes(
                    estimatedBytes, retainedBytes))
                return false;

            DxfAssociativeValueSource snapshot;
            snapshot.source = source;
            snapshot.ownerRecordName = owner->second->m_recordName;
            snapshot.ownerParentHandle = static_cast<std::uint32_t>(
                owner->second->parentHandle);
            snapshot.ownerNetworkHandle =
                owner->second->m_owningNetworkHandle;
            snapshot.targetRecordName = target->second->m_recordName;
            snapshot.targetParentHandle = static_cast<std::uint32_t>(
                target->second->parentHandle);
            snapshot.targetNetworkHandle =
                target->second->m_owningNetworkHandle;
            snapshots.push_back(std::move(snapshot));
        }

        const std::size_t sourceValueCount = static_cast<std::size_t>(
            std::count_if(m_extensionAssociativeHandles.begin(),
                m_extensionAssociativeHandles.end(),
                [&sources](std::uint32_t handle) {
                    const auto source = sources.find(handle);
                    return source != sources.end()
                        && asciiIdentifierEquals(
                            source->second->m_recordName,
                            "ACDBASSOCVALUEDEPENDENCY");
                }));
        if (sourceValueCount != snapshots.size())
            return false;
        if (snapshots.empty())
            return true;
        m_dxfAssociativeValueSources = std::move(snapshots);
        m_dxfAssociativeValueSourceOwner = cData;
        m_dxfAssociativeValueSourceGeneration = cData->importGeneration;
        m_dxfAssociativeValueSourceBytes = retainedBytes;
        return true;
    } catch (...) {
        m_dxfAssociativeValueSources.clear();
        m_dxfAssociativeValueOutputProofs.clear();
        m_dxfAssociativeValueSourceOwner = nullptr;
        m_dxfAssociativeValueSourceGeneration = 0u;
        m_dxfAssociativeValueSourceBytes = 0u;
        return false;
    }
}

bool dx_iface::hasUnchangedDxfAssociativeValueSources() const noexcept {
    if (m_dxfAssociativeValueSourceOwner == nullptr)
        return m_dxfAssociativeValueSources.empty()
            && m_dxfAssociativeValueOutputProofs.empty();
    if (cData == nullptr || cData != m_dxfAssociativeValueSourceOwner
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024
        || cData->importGeneration
            != m_dxfAssociativeValueSourceGeneration
        || cData->dwgAssociativeObjects.size() > 100000u
        || m_dxfAssociativeValueSources.empty()
        || m_dxfAssociativeValueSourceBytes
            > kMaxAssociativeDxfRetainedBytes)
        return false;
    try {
        std::unordered_map<std::uint32_t, const DRW_AssociativeObject*> current;
        std::unordered_map<std::uint32_t, const DRW_AssociativeObject*> all;
        current.reserve(m_dxfAssociativeValueSources.size());
        all.reserve(cData->dwgAssociativeObjects.size());
        for (const DRW_AssociativeObject& source :
             cData->dwgAssociativeObjects) {
            if (!all.emplace(source.handle, &source).second)
                return false;
            if (!asciiIdentifierEquals(source.m_recordName,
                                        "ACDBASSOCVALUEDEPENDENCY"))
                continue;
            if (m_selectedDwgAssociativeSource == cData
                && std::find(m_extensionAssociativeHandles.begin(),
                             m_extensionAssociativeHandles.end(),
                             source.handle)
                    == m_extensionAssociativeHandles.end())
                continue;
            if (!current.emplace(source.handle, &source).second)
                return false;
        }
        if (current.size() != m_dxfAssociativeValueSources.size())
            return false;
        for (const DxfAssociativeValueSource& snapshot :
             m_dxfAssociativeValueSources) {
            const auto found = current.find(snapshot.source.handle);
            const auto owner = all.find(static_cast<std::uint32_t>(
                snapshot.source.parentHandle));
            const auto target = all.find(
                snapshot.source.m_dependencyHandle);
            if (found == current.end()
                || !retainedAssociativeValueSourceEqual(
                    snapshot.source, *found->second))
                return false;
            if (owner == all.end() || target == all.end()
                || owner->second->m_recordName
                    != snapshot.ownerRecordName
                || owner->second->parentHandle
                    != snapshot.ownerParentHandle
                || owner->second->m_owningNetworkHandle
                    != snapshot.ownerNetworkHandle
                || target->second->m_recordName
                    != snapshot.targetRecordName
                || target->second->parentHandle
                    != snapshot.targetParentHandle
                || target->second->m_owningNetworkHandle
                    != snapshot.targetNetworkHandle)
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::inspectDxfAssociativeValueOutput(
        const dxfRW::DxfObjectsWriteView& view) noexcept {
    if (m_dxfAssociativeValueSourceOwner == nullptr)
        return m_dxfAssociativeValueSources.empty();
    m_dxfAssociativeValueOutputInspected = false;
    m_dxfAssociativeValueOutputProofs.clear();
    if (view.version != DRW::AC1024
        || !hasUnchangedDxfAssociativeValueSources()
        || dxfW == nullptr)
        return false;
    const DRW_WritingContext* context = dxfW->getWritingContext();
    if (context == nullptr)
        return false;

    const auto mapHandle = [this, context](std::uint32_t source,
                                            std::uint32_t& emitted) {
        emitted = 0u;
        if (source == 0u)
            return true;
        if (source == DRW::NoHandle
            || context->ambiguousSourceHandles.count(source) != 0u)
            return false;
        bool mapped = false;
        const auto merge = [&emitted, &mapped, source](
                const std::map<std::uint32_t, std::uint32_t>& bindings) {
            const auto found = bindings.find(source);
            if (found == bindings.end())
                return true;
            if (found->second == 0u || found->second == DRW::NoHandle
                || (mapped && emitted != found->second))
                return false;
            emitted = found->second;
            mapped = true;
            return true;
        };
        if (!merge(context->sourceHandleToWrittenTableMap)
            || !merge(context->sourceHandleToWrittenObjectMap)
            || !merge(context->sourceHandleToMintedMap))
            return false;
        const std::uint32_t explicitRemap = dxfW->remapHandle(source);
        if (explicitRemap != source) {
            if (mapped && emitted != explicitRemap)
                return false;
            emitted = explicitRemap;
            mapped = true;
        }
        if (!mapped)
            emitted = source;
        return emitted != 0u && emitted != DRW::NoHandle;
    };

    try {
        std::unordered_map<std::uint32_t, const DRW_AssociativeObject*>
            sourceByHandle;
        sourceByHandle.reserve(cData->dwgAssociativeObjects.size());
        for (const DRW_AssociativeObject& object :
             cData->dwgAssociativeObjects) {
            if (!sourceByHandle.emplace(object.handle, &object).second)
                return false;
        }

        std::map<std::uint32_t, const DxfAssociativeValueSource*> expected;
        m_dxfAssociativeValueOutputProofs.reserve(
            m_dxfAssociativeValueSources.size());
        for (const DxfAssociativeValueSource& source :
             m_dxfAssociativeValueSources) {
            const auto identity = context->sourceHandleToWrittenObjectMap.find(
                source.source.handle);
            std::uint32_t expectedOwner = 0u;
            std::uint32_t expectedOwnerParent = 0u;
            std::uint32_t expectedTarget = 0u;
            std::uint32_t expectedTargetParent = 0u;
            std::uint32_t expectedRead = 0u;
            std::uint32_t expectedReadOwner = 0u;
            std::uint32_t expectedNode = 0u;
            std::uint32_t expectedNodeOwner = 0u;
            if (identity == context->sourceHandleToWrittenObjectMap.end()
                || identity->second == 0u || identity->second == DRW::NoHandle
                || !mapHandle(static_cast<std::uint32_t>(
                        source.source.parentHandle), expectedOwner)
                || !mapHandle(source.ownerParentHandle,
                              expectedOwnerParent)
                || !mapHandle(source.source.m_dependencyHandle,
                              expectedTarget)
                || !mapHandle(source.targetParentHandle,
                              expectedTargetParent)
                || !mapHandle(source.source.m_readDependencyHandle,
                              expectedRead)
                || !mapHandle(source.source.m_dependencyNodeHandle,
                              expectedNode)
                || expectedOwner == 0u || expectedTarget == 0u
                || expectedOwnerParent == 0u
                || expectedTargetParent == 0u
                || !expected.emplace(identity->second, &source).second)
                return false;

            DxfAssociativeValueOutputProof proof;
            proof.sourceHandle = source.source.handle;
            proof.emittedHandle = identity->second;
            proof.ownerHandle = static_cast<std::uint32_t>(
                source.source.parentHandle);
            proof.emittedOwner = expectedOwner;
            proof.ownerParent = source.ownerParentHandle;
            proof.emittedOwnerParent = expectedOwnerParent;
            proof.ownerRecordName = source.ownerRecordName;
            proof.targetHandle = source.source.m_dependencyHandle;
            proof.emittedTarget = expectedTarget;
            proof.targetParent = source.targetParentHandle;
            proof.emittedTargetParent = expectedTargetParent;
            proof.readDependencyHandle =
                source.source.m_readDependencyHandle;
            proof.emittedReadDependency = expectedRead;
            proof.nodeDependencyHandle =
                source.source.m_dependencyNodeHandle;
            proof.emittedNodeDependency = expectedNode;
            if (proof.readDependencyHandle != 0u) {
                const auto peer = sourceByHandle.find(
                    proof.readDependencyHandle);
                if (peer == sourceByHandle.end()
                    || !asciiIdentifierEquals(peer->second->m_recordName,
                        "ACDBASSOCVALUEDEPENDENCY")
                    || peer->second->parentHandle == 0u
                    || peer->second->parentHandle
                        > (std::numeric_limits<std::uint32_t>::max)())
                    return false;
                proof.readDependencyOwner = static_cast<std::uint32_t>(
                    peer->second->parentHandle);
                if (!mapHandle(proof.readDependencyOwner,
                               expectedReadOwner)
                    || expectedReadOwner == 0u)
                    return false;
                proof.emittedReadDependencyOwner = expectedReadOwner;
            }
            if (proof.nodeDependencyHandle != 0u) {
                const auto peer = sourceByHandle.find(
                    proof.nodeDependencyHandle);
                if (peer == sourceByHandle.end()
                    || !asciiIdentifierEquals(peer->second->m_recordName,
                        "ACDBASSOCVALUEDEPENDENCY")
                    || peer->second->parentHandle == 0u
                    || peer->second->parentHandle
                        > (std::numeric_limits<std::uint32_t>::max)())
                    return false;
                proof.nodeDependencyOwner = static_cast<std::uint32_t>(
                    peer->second->parentHandle);
                if (!mapHandle(proof.nodeDependencyOwner,
                               expectedNodeOwner)
                    || expectedNodeOwner == 0u)
                    return false;
                proof.emittedNodeDependencyOwner = expectedNodeOwner;
            }
            m_dxfAssociativeValueOutputProofs.push_back(std::move(proof));
        }

        std::unordered_set<std::uint32_t> seen;
        seen.reserve(expected.size());
        bool namesMatch = true;
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&expected, &namesMatch](std::string_view name,
                                     std::uint32_t handle) {
                const bool valueRecord = asciiIdentifierEquals(
                    name, "ACDBASSOCVALUEDEPENDENCY");
                const bool expectedIdentity = expected.count(handle) != 0u;
                if (expectedIdentity && !valueRecord)
                    namesMatch = false;
                return valueRecord || expectedIdentity;
            },
            [&](const auto& shape, std::string_view body) {
                const auto sourceIt = expected.find(shape.handle);
                if (sourceIt == expected.end()
                    || !seen.insert(shape.handle).second)
                    return false;
                const DxfAssociativeValueSource& source =
                    *sourceIt->second;
                dx_standard_output::Decoder decoder(view);
                return decoder.decodeAssociativeRecord(
                    "ACDBASSOCVALUEDEPENDENCY", body,
                    [&](const DRW_AssociativeObject& actual) {
                        std::vector<std::uint32_t> references;
                        dx_standard_output::NoLayerReferences noLayerRefs;
                        const bool commonEqual =
                            dx_standard_output::commonEqual(
                                source.source, actual,
                                dx_standard_output::Family::Other,
                                mapHandle, references, noLayerRefs);
                        std::uint32_t expectedTarget = 0u;
                        std::uint32_t expectedRead = 0u;
                        std::uint32_t expectedNode = 0u;
                        std::uint32_t expectedWrite = 0u;
                        if (!mapHandle(source.source.m_dependencyHandle,
                                       expectedTarget)
                            || !mapHandle(
                                source.source.m_readDependencyHandle,
                                expectedRead)
                            || !mapHandle(
                                source.source.m_dependencyNodeHandle,
                                expectedNode)
                            || !mapHandle(
                                source.source.m_writeDependencyHandle,
                                expectedWrite))
                            return false;
                        return commonEqual
                            && actual.m_recordName
                                == source.source.m_recordName
                            && actual.m_classVersion
                                == source.source.m_classVersion
                            && actual.m_status == source.source.m_status
                            && actual.m_dependencyFieldsParsed
                            && actual.m_dependencyWireComplete
                            && actual.m_dependencyIsRead
                                == source.source.m_dependencyIsRead
                            && actual.m_dependencyIsWrite
                                == source.source.m_dependencyIsWrite
                            && actual.m_dependencyIsAttachedToObject
                                == source.source.m_dependencyIsAttachedToObject
                            && actual.m_dependencyIsDelegatingToOwningAction
                                == source.source.m_dependencyIsDelegatingToOwningAction
                            && actual.m_dependencyOrder
                                == source.source.m_dependencyOrder
                            && actual.m_dependencyNamePresent
                                == source.source.m_dependencyNamePresent
                            && actual.m_dependencyName
                                == source.source.m_dependencyName
                            && actual.m_dependencyHandle == expectedTarget
                            && actual.m_readDependencyHandle == expectedRead
                            && actual.m_dependencyNodeHandle == expectedNode
                            && actual.m_writeDependencyHandle == expectedWrite
                            && actual.m_dependencyBodyHandle
                                == source.source.m_dependencyBodyHandle
                            && actual.m_dependencyBodyId
                                == source.source.m_dependencyBodyId
                            && actual.m_valueDependencyFieldsParsed
                            && actual.m_valueDependencyClassVersion
                                == source.source.m_valueDependencyClassVersion
                            && actual.m_valueDependencyName
                                == source.source.m_valueDependencyName
                            && actual.m_valueDependencyValueCode
                                == source.source.m_valueDependencyValueCode
                            && actual.m_valueDependencyValueKind
                                == source.source.m_valueDependencyValueKind
                            && actual.m_valueDependencyValueReal
                                == source.source.m_valueDependencyValueReal
                            && std::signbit(
                                actual.m_valueDependencyValueReal)
                                == std::signbit(
                                    source.source.m_valueDependencyValueReal)
                            && actual.m_valueDependencyValueInt32
                                == source.source.m_valueDependencyValueInt32;
                    });
            });
        if (!inspected || !namesMatch || seen.size() != expected.size()
            || m_dxfAssociativeValueOutputProofs.size()
                != expected.size())
            return false;
        m_dxfAssociativeValueOutputInspected = true;
        return true;
    } catch (...) {
        m_dxfAssociativeValueOutputProofs.clear();
        return false;
    }
}

bool dx_iface::finalizeDxfAssociativeValueOutput() const noexcept {
    if (m_dxfAssociativeValueSourceOwner == nullptr)
        return m_dxfAssociativeValueSources.empty()
            && m_dxfAssociativeValueOutputProofs.empty();
    if (dxfW == nullptr || !m_dxfAssociativeValueOutputInspected
        || !hasUnchangedDxfAssociativeValueSources()
        || m_dxfAssociativeValueOutputProofs.size()
            != m_dxfAssociativeValueSources.size())
        return false;
    for (const DxfAssociativeValueOutputProof& proof :
         m_dxfAssociativeValueOutputProofs) {
        if (!dxfW->dxfWriteSourceObjectHasIdentity(
                proof.sourceHandle, proof.emittedHandle,
                "ACDBASSOCVALUEDEPENDENCY", "OBJECTS", proof.emittedOwner)
            || !dxfW->dxfWriteSourceObjectHasIdentity(
                proof.ownerHandle, proof.emittedOwner,
                proof.ownerRecordName, "OBJECTS",
                proof.emittedOwnerParent)
            || !dxfW->dxfWriteSourceObjectHasIdentity(
                proof.targetHandle, proof.emittedTarget,
                "ACDBASSOCVARIABLE", "OBJECTS",
                proof.emittedTargetParent))
            return false;
        if ((proof.readDependencyHandle == 0u
                ? proof.emittedReadDependency == 0u
                    && proof.readDependencyOwner == 0u
                : dxfW->dxfWriteSourceObjectHasIdentity(
                    proof.readDependencyHandle,
                    proof.emittedReadDependency,
                    "ACDBASSOCVALUEDEPENDENCY", "OBJECTS",
                    proof.emittedReadDependencyOwner)) == false
            || (proof.nodeDependencyHandle == 0u
                ? proof.emittedNodeDependency == 0u
                    && proof.nodeDependencyOwner == 0u
                : dxfW->dxfWriteSourceObjectHasIdentity(
                    proof.nodeDependencyHandle,
                    proof.emittedNodeDependency,
                    "ACDBASSOCVALUEDEPENDENCY", "OBJECTS",
                    proof.emittedNodeDependencyOwner)) == false)
            return false;
    }
    return true;
}

bool dx_iface::prepareDwgAssociativeVariables(DRW::Version version,
                                               bool binary,
                                               bool debug) noexcept {
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "ACDBASSOCVARIABLE source snapshot rejected: "
                      << reason << '\n';
        return false;
    };
    m_dwgAssociativeVariableSources.clear();
    m_dwgAssociativeVariableNetworks.clear();
    m_dwgAssociativeVariableDictionaries.clear();
    m_dwgAssociativeVariableOutputProofs.clear();
    m_dwgAssociativeVariableGraphOutputProofs.clear();
    m_dwgAssociativeVariableSourceOwner = nullptr;
    m_dwgAssociativeVariableSourceGeneration = 0u;
    m_dwgAssociativeVariableSourceBytes = 0u;
    m_dwgAssociativeVariableOutputVersion = DRW::UNKNOWNV;
    m_dwgAssociativeVariableOutputBinary = false;
    m_dwgAssociativeVariablesInspected = false;
    if (cData == nullptr)
        return reject("no source container");
    if (cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024)
        return true;

    constexpr std::size_t maxRecords = 100000u;
    try {
        std::unordered_map<std::uint32_t,
                           const DRW_AssociativeObject*> associativeByHandle;
        associativeByHandle.reserve(cData->dwgAssociativeObjects.size());
        std::size_t sourceVariableCount = 0u;
        for (const DRW_AssociativeObject& object :
             cData->dwgAssociativeObjects) {
            if (object.handle == 0u || object.handle == DRW::NoHandle
                || !associativeByHandle.emplace(object.handle, &object).second)
                return reject("associative source handles are ambiguous");
            if (asciiIdentifierEquals(object.m_recordName,
                                      "ACDBASSOCVARIABLE"))
                ++sourceVariableCount;
        }
        if (sourceVariableCount == 0u)
            return true;
        const bool selectedGraph = m_selectedDwgAssociativeSource == cData;
        if (version != DRW::AC1024
            || cData->dwgAssociativeObjects.size() > maxRecords
            || m_extensionAssociativeHandles.size() > maxRecords
            || (!selectedGraph
                && m_extensionAssociativeHandles.size()
                    != cData->dwgAssociativeObjects.size()))
            return reject("target version or complete graph selection differs");

        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionAssociativeHandles.size());
        for (const std::uint32_t handle : m_extensionAssociativeHandles)
            if (handle == 0u || handle == DRW::NoHandle
                || !selected.insert(handle).second
                || associativeByHandle.count(handle) != 1u)
                return reject("selected associative handles are invalid or duplicated");

        const auto findDictionary = [this](std::uint32_t handle,
                const DRW_Dictionary*& result) {
            result = nullptr;
            std::size_t matches = 0u;
            if (cData->hasNamedObjectDictionary
                && cData->namedObjectDictionary.handle == handle) {
                result = &cData->namedObjectDictionary;
                ++matches;
            }
            for (const DRW_Dictionary& dictionary : cData->dictionaries) {
                if (dictionary.handle != handle)
                    continue;
                result = &dictionary;
                ++matches;
            }
            return matches == 1u;
        };

        std::size_t retainedBytes = 0u;
        for (const DRW_AssociativeObject& source :
             cData->dwgAssociativeObjects) {
            if (!asciiIdentifierEquals(source.m_recordName,
                                       "ACDBASSOCVARIABLE"))
                continue;
            if (selected.count(source.handle) == 0u)
                continue;
            if (selected.erase(source.handle) != 1u
                || source.tType != DRW::ASSOCIATIVEOBJECT
                || source.handle == 0u || source.handle == DRW::NoHandle
                || source.parentHandle == 0u
                || source.parentHandle == DRW::NoHandle
                || source.parentHandle
                    > (std::numeric_limits<std::uint32_t>::max)()
                || source.m_owningNetworkHandle
                    != static_cast<std::uint32_t>(source.parentHandle)
                || source.m_classVersion != 1u
                || !source.m_associativeVariableFieldsParsed
                || !source.m_associativeVariableWireComplete
                || !source.m_variableOwnedDependenciesParsed
                || source.m_variableOwnedDependencies.size() > 1u
                || source.m_variableSuffixMarkerPresent
                    != !source.m_variableOwnedDependencies.empty()
                || (source.m_variableSuffixMarkerPresent
                    && source.m_variableSuffixMarker != 0)
                || !source.m_variableValueParsed
                || source.m_variableClassVersion != 2
                || source.m_actionBodyHandle != 0u
                || source.m_maxDependencyIndex < 0
                || !source.m_dependencies.empty()
                || !source.m_ownedParams.empty()
                || !source.m_ownedActions.empty()
                || source.m_valueParamCount != 0u
                || source.m_valueParamsParsed
                || source.m_actionParamPrefixParsed
                || source.m_singleDependencyActionParamParsed
                || source.m_compoundActionParamParsed
                || !source.appData.empty() || source.xDictHandle != 0u
                || source.reactorHandles.size() > maxRecords
                || source.extData.size() > maxRecords
                || source.m_prefixStatuses.size() != 2u)
                return reject("variable is outside the consumed AC1024 profile");

            const bool supportedValue =
                (source.m_variableValueCode == 40
                    && source.m_variableValueKind
                        == DRW_AssociativeObject::EvalVariantKind::Real
                    && std::isfinite(source.m_variableValueReal))
                || (source.m_variableValueCode == 90
                    && source.m_variableValueKind
                        == DRW_AssociativeObject::EvalVariantKind::Int32);
            const auto completePrefix = [&source](
                    DRW_AssociativePrefixStatus::Kind kind,
                    std::uint16_t classVersion, std::size_t handles,
                    std::size_t values, std::int32_t count) {
                return std::count_if(source.m_prefixStatuses.begin(),
                    source.m_prefixStatuses.end(),
                    [kind, classVersion, handles, values, count](
                            const DRW_AssociativePrefixStatus& status) {
                        return status.m_kind == kind
                            && status.m_status
                                == DRW_AssociativePrefixStatus::ParseStatus::Complete
                            && status.m_classVersion == classVersion
                            && status.m_decodedHandleCount == handles
                            && status.m_decodedValueCount == values
                            && status.m_decodedCountValue == count;
                    }) == 1;
            };
            if (!supportedValue
                || !completePrefix(
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
                    1u, 2u, 0u, 0)
                || !completePrefix(
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocVariable,
                    2u, source.m_variableOwnedDependencies.size(), 10u,
                    static_cast<std::int32_t>(
                        source.m_variableOwnedDependencies.size())))
                return reject("variable prefix or EvalVariant is not complete");

            const auto networkIt = associativeByHandle.find(
                source.m_owningNetworkHandle);
            if (networkIt == associativeByHandle.end())
                return reject("owning network is missing");
            const DRW_AssociativeObject& network = *networkIt->second;
            const std::size_t ownedMemberships = static_cast<std::size_t>(
                std::count_if(network.m_actions.begin(), network.m_actions.end(),
                    [&source](const DRW_AssociativeHandleRef& action) {
                        return action.m_isOwned
                            && action.m_handle == source.handle;
                    }));
            if (!asciiIdentifierEquals(network.m_recordName,
                                       "ACDBASSOCNETWORK")
                || !network.m_networkFieldsParsed
                || ownedMemberships != 1u)
                return reject("variable is not owned by one parsed network action");

            std::size_t estimated = 0u;
            std::unordered_set<std::uint32_t> networkAncestors;
            std::uint32_t currentNetworkHandle = network.handle;
            while (currentNetworkHandle != 0u) {
                if (!networkAncestors.insert(currentNetworkHandle).second)
                    return reject("owning network ancestry contains a cycle");
                const auto currentIt = associativeByHandle.find(
                    currentNetworkHandle);
                if (currentIt == associativeByHandle.end())
                    return reject("owning network ancestry is incomplete");
                const DRW_AssociativeObject& currentNetwork =
                    *currentIt->second;
                if (!asciiIdentifierEquals(currentNetwork.m_recordName,
                                           "ACDBASSOCNETWORK")
                    || !currentNetwork.m_networkFieldsParsed
                    || currentNetwork.m_classVersion != 1u
                    || currentNetwork.m_networkVersion != 0
                    || currentNetwork.parentHandle == 0u
                    || currentNetwork.parentHandle == DRW::NoHandle
                    || currentNetwork.parentHandle
                        > (std::numeric_limits<std::uint32_t>::max)())
                    return reject("network ancestry record or owner is outside the admitted profile");

                const DRW_Dictionary* dictionary = nullptr;
                const std::uint32_t dictionaryHandle =
                    static_cast<std::uint32_t>(currentNetwork.parentHandle);
                if (!findDictionary(dictionaryHandle, dictionary)
                    || dictionary == nullptr
                    || dictionary->handle == 0u
                    || dictionary->handle == DRW::NoHandle
                    || dictionary->parentHandle == 0u
                    || dictionary->parentHandle == DRW::NoHandle
                    || dictionary->parentHandle
                        > (std::numeric_limits<std::uint32_t>::max)()
                    || !dictionary->hasCompleteDwgEntries()
                    || dictionary->countCap
                    || std::find(m_extensionDictionaryHandles.begin(),
                                 m_extensionDictionaryHandles.end(),
                                 dictionary->handle)
                        == m_extensionDictionaryHandles.end())
                    return reject("network parent dictionary is absent from the selected graph");
                const std::size_t networkMemberships =
                    static_cast<std::size_t>(std::count_if(
                        dictionary->m_entries.begin(),
                        dictionary->m_entries.end(), [&currentNetwork](
                                const DRW_Dictionary::Entry& entry) {
                            return asciiIdentifierEquals(
                                       entry.m_name, "ACAD_ASSOCNETWORK")
                                && entry.m_handle == currentNetwork.handle;
                        }));
                if (networkMemberships != 1u)
                    return reject("network dictionary key/target role is ambiguous");

                auto networkSnapshot =
                    m_dwgAssociativeVariableNetworks.find(
                        currentNetwork.handle);
                if (networkSnapshot
                    == m_dwgAssociativeVariableNetworks.end()) {
                    estimated = 0u;
                    if (!estimateAssociativeTypedBytes(
                            currentNetwork, estimated)
                        || !addAssociativeRetainedBytes(
                            sizeof(DwgAssociativeVariableNetworkSource),
                            estimated)
                        || !addAssociativeRetainedBytes(
                            sizeof(DwgAssociativeVariableGraphOutputProof),
                            estimated)
                        || estimated > kMaxAssociativeDxfRetainedBytes
                            - retainedBytes
                        || !m_dwgAssociativeVariableNetworks.emplace(
                            currentNetwork.handle,
                            DwgAssociativeVariableNetworkSource{
                                currentNetwork}).second)
                        return reject("network snapshots exceed bounds or alias");
                    retainedBytes += estimated;
                } else if (!associativeNetworkSourceModelEqual(
                               networkSnapshot->second.model,
                               currentNetwork)) {
                    return reject("network identity has conflicting source models");
                }

                auto dictionarySnapshot =
                    m_dwgAssociativeVariableDictionaries.find(
                        dictionary->handle);
                if (dictionarySnapshot
                    == m_dwgAssociativeVariableDictionaries.end()) {
                    std::size_t items = 0u;
                    estimated = 0u;
                    if (!estimateDictionaryTypedBytes(
                            *dictionary, estimated, items)
                        || !addAssociativeRetainedBytes(
                            sizeof(DRW_Dictionary), estimated)
                        || !addAssociativeRetainedBytes(
                            sizeof(DwgAssociativeVariableGraphOutputProof),
                            estimated)
                        || estimated > kMaxAssociativeDxfRetainedBytes
                            - retainedBytes
                        || !m_dwgAssociativeVariableDictionaries.emplace(
                            dictionary->handle, *dictionary).second)
                        return reject("network dictionary snapshots exceed bounds or alias");
                    retainedBytes += estimated;
                } else if (!standardDwgModelsEqual(
                               dictionarySnapshot->second, *dictionary,
                               DRW::AC1024, dwgObjType::DICTIONARY)) {
                    return reject("network dictionary identity has conflicting source models");
                }

                if (currentNetwork.m_owningNetworkHandle == 0u)
                    break;
                const auto parentNetworkIt = associativeByHandle.find(
                    currentNetwork.m_owningNetworkHandle);
                if (parentNetworkIt == associativeByHandle.end())
                    return reject("network parent action is missing");
                const DRW_AssociativeObject& parentNetwork =
                    *parentNetworkIt->second;
                const std::size_t parentMemberships =
                    static_cast<std::size_t>(std::count_if(
                        parentNetwork.m_actions.begin(),
                        parentNetwork.m_actions.end(),
                        [&currentNetwork](
                                const DRW_AssociativeHandleRef& action) {
                            return !action.m_isOwned
                                && action.m_handle == currentNetwork.handle;
                        }));
                if (!asciiIdentifierEquals(parentNetwork.m_recordName,
                                           "ACDBASSOCNETWORK")
                    || !parentNetwork.m_networkFieldsParsed
                    || parentMemberships != 1u)
                    return reject("nested network action role is not uniquely linked");
                currentNetworkHandle = parentNetwork.handle;
            }

            for (const DRW_AssociativeHandleRef& dependencyRef :
                 source.m_variableOwnedDependencies) {
                const auto dependency = associativeByHandle.find(
                    dependencyRef.m_handle);
                if (!dependencyRef.m_isOwned || dependencyRef.m_handle == 0u
                    || dependencyRef.m_handle == DRW::NoHandle
                    || dependencyRef.m_handle == source.handle
                    || dependency == associativeByHandle.end()
                    || !asciiIdentifierEquals(
                        dependency->second->m_recordName,
                        "ACDBASSOCVALUEDEPENDENCY")
                    || dependency->second->parentHandle != source.handle
                    || !dependency->second->m_dependencyFieldsParsed
                    || !dependency->second->m_dependencyWireComplete)
                    return reject("owned value-dependency child is not source-bound");
            }

            estimated = 0u;
            if (!estimateAssociativeTypedBytes(source, estimated)
                || !addAssociativeRetainedBytes(
                    sizeof(DwgAssociativeVariableSource)
                        + sizeof(DwgAssociativeVariableOutputProof),
                    estimated)
                || estimated > kMaxAssociativeDxfRetainedBytes
                    - retainedBytes
                || !m_dwgAssociativeVariableSources.emplace(
                    source.handle,
                    DwgAssociativeVariableSource{source}).second)
                return reject("variable snapshots exceed bounds or alias");
            retainedBytes += estimated;

        }

        const std::size_t selectedVariableCount = selectedGraph
            ? static_cast<std::size_t>(std::count_if(
                m_extensionAssociativeHandles.begin(),
                m_extensionAssociativeHandles.end(),
                [&associativeByHandle](std::uint32_t handle) {
                    const auto object = associativeByHandle.find(handle);
                    return object != associativeByHandle.end()
                        && asciiIdentifierEquals(
                            object->second->m_recordName,
                            "ACDBASSOCVARIABLE");
                }))
            : sourceVariableCount;
        if (m_dwgAssociativeVariableSources.size() != selectedVariableCount
            || m_dwgAssociativeVariableNetworks.empty()
            || m_dwgAssociativeVariableDictionaries.size()
                != m_dwgAssociativeVariableNetworks.size())
            return reject("selected variables, networks or dictionaries are incomplete");

        m_dwgAssociativeVariableSourceOwner = cData;
        m_dwgAssociativeVariableSourceGeneration = cData->importGeneration;
        m_dwgAssociativeVariableSourceBytes = retainedBytes;
        m_dwgAssociativeVariableOutputVersion = version;
        m_dwgAssociativeVariableOutputBinary = binary;
        return hasUnchangedDwgAssociativeVariables()
            || reject("source changed while the output snapshot was prepared");
    } catch (...) {
        m_dwgAssociativeVariableSources.clear();
        m_dwgAssociativeVariableNetworks.clear();
        m_dwgAssociativeVariableDictionaries.clear();
        m_dwgAssociativeVariableOutputProofs.clear();
        m_dwgAssociativeVariableGraphOutputProofs.clear();
        m_dwgAssociativeVariableSourceOwner = nullptr;
        m_dwgAssociativeVariableSourceBytes = 0u;
        return reject("allocation or source validation exception");
    }
}

bool dx_iface::hasUnchangedDwgAssociativeVariables() const noexcept {
    if (m_dwgAssociativeVariableSourceOwner == nullptr)
        return m_dwgAssociativeVariableSources.empty()
            && m_dwgAssociativeVariableNetworks.empty()
            && m_dwgAssociativeVariableDictionaries.empty()
            && m_dwgAssociativeVariableOutputProofs.empty()
            && m_dwgAssociativeVariableGraphOutputProofs.empty()
            && m_dwgAssociativeVariableSourceBytes == 0u;
    if (cData == nullptr || cData != m_dwgAssociativeVariableSourceOwner
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024
        || cData->importGeneration
            != m_dwgAssociativeVariableSourceGeneration
        || m_dwgAssociativeVariableOutputVersion != DRW::AC1024
        || m_dwgAssociativeVariableSourceBytes
            > kMaxAssociativeDxfRetainedBytes
        || cData->dwgAssociativeObjects.size() > 100000u
        || (m_selectedDwgAssociativeSource != cData
            && m_extensionAssociativeHandles.size()
                != cData->dwgAssociativeObjects.size())
        || m_dwgAssociativeVariableSources.empty()
        || m_dwgAssociativeVariableNetworks.empty()
        || m_dwgAssociativeVariableDictionaries.size()
            != m_dwgAssociativeVariableNetworks.size()
        || m_extensionDictionaryHandles.size()
            < m_dwgAssociativeVariableDictionaries.size())
        return false;
    try {
        std::unordered_map<std::uint32_t,
                           const DRW_AssociativeObject*> associativeByHandle;
        associativeByHandle.reserve(cData->dwgAssociativeObjects.size());
        std::size_t variableCount = 0u;
        for (const DRW_AssociativeObject& object :
             cData->dwgAssociativeObjects) {
            if (!associativeByHandle.emplace(object.handle, &object).second)
                return false;
            if (asciiIdentifierEquals(object.m_recordName,
                                      "ACDBASSOCVARIABLE")) {
                const auto source = m_dwgAssociativeVariableSources.find(
                    object.handle);
                if (m_selectedDwgAssociativeSource == cData
                    && source == m_dwgAssociativeVariableSources.end()) {
                    if (m_selectedDwgAssociativeExcludedHandles.count(
                            object.handle) == 0u)
                        return false;
                    continue;
                }
                ++variableCount;
                if (source == m_dwgAssociativeVariableSources.end()
                    || !associativeVariableSourceModelEqual(
                        source->second.model, object))
                    return false;
            }
        }
        const std::size_t expectedVariableCount =
            m_selectedDwgAssociativeSource == cData
                ? static_cast<std::size_t>(std::count_if(
                    m_extensionAssociativeHandles.begin(),
                    m_extensionAssociativeHandles.end(),
                    [&associativeByHandle](std::uint32_t handle) {
                        const auto object = associativeByHandle.find(handle);
                        return object != associativeByHandle.end()
                            && asciiIdentifierEquals(
                                object->second->m_recordName,
                                "ACDBASSOCVARIABLE");
                    }))
                : variableCount;
        if (variableCount != m_dwgAssociativeVariableSources.size()
            || variableCount != expectedVariableCount)
            return false;

        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionAssociativeHandles.size());
        for (const std::uint32_t handle : m_extensionAssociativeHandles)
            if (!selected.insert(handle).second
                || associativeByHandle.count(handle) != 1u)
                return false;
        for (const auto& item : m_dwgAssociativeVariableSources)
            if (selected.count(item.first) != 1u)
                return false;

        for (const auto& item : m_dwgAssociativeVariableNetworks) {
            const auto live = associativeByHandle.find(item.first);
            if (live == associativeByHandle.end()
                || std::find(m_extensionAssociativeHandles.begin(),
                             m_extensionAssociativeHandles.end(), item.first)
                    == m_extensionAssociativeHandles.end()
                || !associativeNetworkSourceModelEqual(
                    item.second.model, *live->second))
                return false;
        }

        const auto findDictionary = [this](std::uint32_t handle,
                const DRW_Dictionary*& result) {
            result = nullptr;
            std::size_t matches = 0u;
            if (cData->hasNamedObjectDictionary
                && cData->namedObjectDictionary.handle == handle) {
                result = &cData->namedObjectDictionary;
                ++matches;
            }
            for (const DRW_Dictionary& dictionary : cData->dictionaries) {
                if (dictionary.handle != handle)
                    continue;
                result = &dictionary;
                ++matches;
            }
            return matches == 1u;
        };
        for (const auto& item : m_dwgAssociativeVariableDictionaries) {
            const DRW_Dictionary* live = nullptr;
            if (std::find(m_extensionDictionaryHandles.begin(),
                          m_extensionDictionaryHandles.end(), item.first)
                    == m_extensionDictionaryHandles.end()
                || !findDictionary(item.first, live) || live == nullptr
                || !standardDwgModelsEqual(
                    item.second, *live, DRW::AC1024,
                    dwgObjType::DICTIONARY))
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}
