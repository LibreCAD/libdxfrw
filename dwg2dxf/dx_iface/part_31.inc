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
bool validateLayoutGraph(const dx_data& data, DRW::Version targetVersion,
                         const std::vector<std::uint32_t>& resolvedSunHandles,
                         std::vector<std::uint32_t>& resolvedLiveSectionHandles,
                         std::string& failure) {
    failure = "layout graph is incomplete or ambiguous";
    resolvedLiveSectionHandles.clear();
    std::vector<std::uint32_t> stagedLiveSectionHandles;
    const auto reject = [&failure](const std::string& reason) {
        failure = reason;
        return false;
    };
    const auto validateUcsAndViewportTargets =
        [&data, &reject, &resolvedSunHandles,
         &resolvedLiveSectionHandles, &stagedLiveSectionHandles,
         targetVersion](
            std::unordered_set<std::uint32_t>* structuralHandles) {
        std::unordered_map<std::uint32_t, const DRW_UCS*> ucsByHandle;
        std::unordered_set<std::string> ucsNames;
        for (const DRW_UCS& ucs : data.ucsList) {
            const std::string key = layoutSymbolKey(ucs.name);
            if (ucs.handle == 0 || ucs.handle == DRW::NoHandle
                || ucs.namedUcsHandle.ref != 0 || key.empty()
                || !ucsNames.insert(key).second
                || !ucsByHandle.emplace(ucs.handle, &ucs).second
                || (structuralHandles != nullptr
                    && !structuralHandles->insert(ucs.handle).second))
                return reject("UCS record handle/name identity is invalid");
        }

        const auto resolvesUcs = [&ucsByHandle](std::uint32_t handle) {
            return handle == 0 || ucsByHandle.count(handle) == 1u;
        };
        for (const DRW_Vport& vport : data.VPorts) {
            if (vport.ucsOrthoType < 0 || vport.ucsOrthoType > 6)
                return reject("VPORT orthographic UCS type is outside the documented range");
            if ((vport.namedUcsHandle != 0 || vport.baseUcsHandle != 0)
                && targetVersion <= DRW::AC1014)
                return reject("VPORT 345/346 UCS references require an R2000+ DXF target");
            if (!resolvesUcs(vport.namedUcsHandle))
                return reject("VPORT 345 named-UCS handle does not resolve uniquely to a UCS record");
            if (vport.baseUcsHandle != 0
                && (vport.ucsOrthoType == 0
                    || !resolvesUcs(vport.baseUcsHandle)))
                return reject("VPORT 346 base-UCS handle is inconsistent or does not resolve uniquely to a UCS record");
        }
        for (const DRW_View& view : data.views) {
            if (view.m_sunHandle != 0
                && std::find(resolvedSunHandles.begin(),
                             resolvedSunHandles.end(), view.m_sunHandle)
                    == resolvedSunHandles.end())
                return reject("VIEW 361 sun handle has no validated hard-owner closure");
            const bool hasUcsReferences = view.namedUCS_ID != 0
                || view.baseUCS_ID != 0;
            if ((!view.hasUCS && hasUcsReferences)
                || (view.hasUCS
                    && (view.ucsOrthoType < 0 || view.ucsOrthoType > 6)))
                return reject("VIEW UCS flag and orthographic UCS fields are inconsistent");
            if (view.hasUCS && targetVersion <= DRW::AC1009)
                return reject("VIEW UCS state is unavailable for a pre-R13 DXF target");
            if (!resolvesUcs(view.namedUCS_ID))
                return reject("VIEW 345 named-UCS handle does not resolve uniquely to a UCS record");
            if (view.baseUCS_ID != 0
                && (view.ucsOrthoType == 0
                    || !resolvesUcs(view.baseUCS_ID)))
                return reject("VIEW 346 base-UCS handle is inconsistent or does not resolve uniquely to a UCS record");
        }

        std::unordered_set<std::uint32_t> entityHandles;
        std::unordered_map<std::uint32_t, const DRW_Entity*> entitiesByHandle;
        std::unordered_set<std::uint32_t> ambiguousEntityHandles;
        std::unordered_set<std::uint32_t> mainContainerEntityHandles;
        std::vector<const DRW_Viewport*> viewports;
        const auto collectEntityHandles = [&entityHandles, &entitiesByHandle,
                &ambiguousEntityHandles, &mainContainerEntityHandles,
                &viewports](const std::list<DRW_Entity*>& entities,
                            bool mainContainer) {
            for (const DRW_Entity* entity : entities) {
                if (entity == nullptr)
                    continue;
                if (entity->eType == DRW::VIEWPORT) {
                    const auto* viewport =
                        dynamic_cast<const DRW_Viewport*>(entity);
                    if (viewport == nullptr)
                        return false;
                    viewports.push_back(viewport);
                }
                if (entity->handle == 0 || entity->handle == DRW::NoHandle)
                    continue;
                entityHandles.insert(entity->handle);
                if (mainContainer)
                    mainContainerEntityHandles.insert(entity->handle);
                if (!entitiesByHandle.emplace(entity->handle, entity).second)
                    ambiguousEntityHandles.insert(entity->handle);
            }
            return true;
        };
        if (data.mBlock != nullptr
            && !collectEntityHandles(data.mBlock->ent, true))
            return reject("VIEWPORT entity type does not match its payload");
        for (const dx_ifaceBlock* block : data.blocks) {
            if (block != nullptr
                && !collectEntityHandles(block->ent, false))
                return reject("VIEWPORT entity type does not match its payload");
        }

        if (!data.sectionRecords.empty()
            && targetVersion < DRW::AC1021)
            return reject(
                "SECTIONMANAGER/SECTIONSETTINGS output requires an AC1021+ target");
        std::unordered_map<std::uint32_t, const DRW_Section*> sectionsByHandle;
        std::unordered_map<std::uint32_t, const DRW_Section*> settingsByHandle;
        std::unordered_set<std::uint32_t> sectionHandles;
        std::unordered_set<std::uint32_t> settingsHandlesReferenced;
        std::unordered_map<std::uint32_t, const DRW_Block_Record*>
            sectionBlocksByHandle;
        std::unordered_set<std::uint32_t> ambiguousSectionBlockHandles;
        for (const DRW_Block_Record& blockRecord : data.blockRecords) {
            if (blockRecord.handle == 0u
                || blockRecord.handle == DRW::NoHandle)
                continue;
            if (!sectionBlocksByHandle.emplace(
                    blockRecord.handle, &blockRecord).second)
                ambiguousSectionBlockHandles.insert(blockRecord.handle);
        }
        for (const DRW_Section& section : data.sectionRecords) {
            if (section.handle == 0u || section.handle == DRW::NoHandle
                || (section.m_kind != DRW_Section::Manager
                    && section.m_kind != DRW_Section::Settings)
                || section.hasDwgRawData()
                || section.m_destinationFileHandle != 0u
                || section.parentHandle == 0u
                || section.parentHandle == DRW::NoHandle
                || !section.reactorHandles.empty()
                || section.xDictHandle != 0u
                || !section.appData.empty() || !section.extData.empty()
                || !section.pendingAppIdResolutions.empty()
                || !section.pendingLayerRefResolutions.empty()
                || !sectionHandles.insert(section.handle).second
                || entityHandles.count(section.handle) != 0u
                || sectionBlocksByHandle.count(section.handle) != 0u
                || ucsByHandle.count(section.handle) != 0u
                || section.handle == DRW::DwgNamedObjectsDictionaryHandle
                || (data.hasNamedObjectDictionary
                    && section.handle == data.namedObjectDictionary.handle))
                return reject(
                    "SECTIONMANAGER/SECTIONSETTINGS identity or unmodeled common data is invalid");
            if (section.parentHandle != 0u
                && section.parentHandle
                    != DRW::DwgNamedObjectsDictionaryHandle
                && (!data.hasNamedObjectDictionary
                    || section.parentHandle
                        != data.namedObjectDictionary.handle)) {
                const auto owner = entitiesByHandle.find(
                    section.parentHandle);
                const auto* ownerSection = owner == entitiesByHandle.end()
                    ? nullptr
                    : dynamic_cast<const DRW_SectionObject*>(owner->second);
                if (section.m_kind != DRW_Section::Settings
                    || owner == entitiesByHandle.end()
                    || ambiguousEntityHandles.count(section.parentHandle) != 0u
                    || ownerSection == nullptr
                    || ownerSection->eType != DRW::SECTION
                    || ownerSection->handle != section.parentHandle
                    || ownerSection->m_sectionSettingsHandle
                        != section.handle)
                    return reject(
                        "SECTIONMANAGER/SECTIONSETTINGS common owner is outside the closed NOD or reciprocal SECTIONOBJECT profile");
            }
            if (section.m_kind == DRW_Section::Manager) {
                if (section.m_sourceHandle != 0u
                    || section.m_destinationBlockHandle != 0u
                    || !section.m_destinationFile.empty()
                    || !section.m_types.empty()
                    || section.m_classVersion != 0
                    || section.m_sectionType != 0
                    || section.m_generationOptions != 0
                    || section.m_currentType != 0
                    || section.m_typeCount != 0
                    || section.m_sectionCount < 0
                    || section.m_sectionCount > DRW_Section::kMaxSectionCount
                    || section.m_sectionHandles.size()
                        != static_cast<std::size_t>(section.m_sectionCount))
                    return reject(
                        "SECTIONMANAGER count does not match its bounded section list");
                std::unordered_set<std::uint32_t> members;
                for (const std::uint32_t handle : section.m_sectionHandles) {
                    const auto target = entitiesByHandle.find(handle);
                    const auto* sectionEntity =
                        target == entitiesByHandle.end() ? nullptr
                        : dynamic_cast<const DRW_SectionObject*>(
                              target->second);
                    if (handle == 0u || handle == DRW::NoHandle
                        || !members.insert(handle).second
                        || target == entitiesByHandle.end()
                        || ambiguousEntityHandles.count(handle) != 0u
                        || sectionEntity == nullptr
                        || sectionEntity->eType != DRW::SECTION)
                        return reject(
                            "SECTIONMANAGER member does not resolve uniquely to a SECTIONOBJECT entity");
                }
            } else {
                if (section.m_isLive || section.m_sectionCount != 0
                    || !section.m_sectionHandles.empty()
                    || section.m_types.size()
                        > static_cast<std::size_t>(
                              DRW_Section::kMaxSectionTypeCount)
                    || (!section.m_types.empty()
                        && (section.m_typeCount < 0
                            || section.m_typeCount
                                != static_cast<std::int32_t>(
                                    section.m_types.size()))))
                    return reject(
                        "SECTIONSETTINGS type count is outside its modeled profile");
                if (section.m_types.empty()) {
                    if (section.m_sourceHandle != 0u
                        || !section.m_destinationFile.empty()
                        || section.m_currentType != section.m_classVersion
                        || section.m_typeCount != section.m_sectionType)
                        return reject(
                            "flat SECTIONSETTINGS contains an unrepresented source field or inconsistent legacy mirrors");
                } else {
                    const DRW_SectionTypeSettings& firstType =
                        section.m_types.front();
                    const std::uint32_t firstSourceHandle =
                        firstType.m_sourceHandles.empty()
                            ? 0u : firstType.m_sourceHandles.front();
                    if (section.m_classVersion != section.m_currentType
                        || section.m_sectionType
                            != static_cast<std::int32_t>(
                                section.m_types.size())
                        || section.m_typeCount
                            != static_cast<std::int32_t>(
                                section.m_types.size())
                        || section.m_generationOptions != 0
                        || section.m_sourceHandle != firstSourceHandle
                        || section.m_destinationBlockHandle
                            != firstType.m_destinationBlockHandle
                        || (!section.m_destinationFile.empty()
                            && section.m_destinationFile
                                != firstType.m_destinationFile))
                        return reject(
                            "SECTIONSETTINGS legacy mirrors disagree with the first nested type");
                }
                for (const DRW_SectionTypeSettings& type : section.m_types) {
                    if (type.m_numSources < 0
                        || type.m_numSources
                            > DRW_Section::kMaxSectionSourceCount
                        || type.m_sourceHandles.size()
                            != static_cast<std::size_t>(type.m_numSources)
                        || type.m_numGeometrySettings < 0
                        || type.m_numGeometrySettings
                            > DRW_Section::kMaxSectionGeometryCount
                        || type.m_geometry.size()
                            != static_cast<std::size_t>(
                                type.m_numGeometrySettings))
                        return reject(
                            "SECTIONSETTINGS nested source/geometry counts are inconsistent");
                    std::unordered_set<std::uint32_t> sources;
                    for (const std::uint32_t handle : type.m_sourceHandles) {
                        const auto target = entitiesByHandle.find(handle);
                        if (handle == 0u || handle == DRW::NoHandle
                            || !sources.insert(handle).second
                            || target == entitiesByHandle.end()
                            || ambiguousEntityHandles.count(handle) != 0u)
                            return reject(
                                "SECTIONSETTINGS source handle does not resolve uniquely to an entity");
                    }
                    if (type.m_destinationBlockHandle != 0u) {
                        const std::uint32_t handle =
                            type.m_destinationBlockHandle;
                        if (handle == DRW::NoHandle
                            || sectionBlocksByHandle.count(handle) != 1u
                            || ambiguousSectionBlockHandles.count(handle)
                                != 0u)
                            return reject(
                                "SECTIONSETTINGS destination does not resolve uniquely to a BLOCK_RECORD");
                    }
                }
                if (section.m_types.empty()
                    && section.m_destinationBlockHandle != 0u) {
                    const std::uint32_t handle =
                        section.m_destinationBlockHandle;
                    if (handle == DRW::NoHandle
                        || sectionBlocksByHandle.count(handle) != 1u
                        || ambiguousSectionBlockHandles.count(handle) != 0u)
                        return reject(
                            "flat SECTIONSETTINGS destination does not resolve uniquely to a BLOCK_RECORD");
                }
            }
            if (!sectionsByHandle.emplace(section.handle, &section).second)
                return reject("SECTION record identity is duplicated");
            if (section.m_kind == DRW_Section::Settings
                && !settingsByHandle.emplace(section.handle, &section).second)
                return reject("SECTIONSETTINGS identity is duplicated");
        }
        if (!data.hasUnchangedRawSectionRecords())
            return reject(
                "raw SECTION source carrier changed since import");
        if (data.rawSectionRecords.size() > data.sectionRecords.size())
            return reject(
                "raw SECTION record has no typed callback companion");
        std::unordered_set<std::uint32_t> rawSectionHandles;
        for (const DRW_RawDxfObject& raw : data.rawSectionRecords) {
            const auto typed = sectionsByHandle.find(raw.handle);
            if (raw.handle == 0u || raw.handle == DRW::NoHandle
                || typed == sectionsByHandle.end()
                || !rawSectionHandles.insert(raw.handle).second
                || raw.parentHandle
                    != typed->second->parentHandle
                || !sectionRawRecordHasOnlyModeledFields(
                    raw, typed->second->m_kind))
                return reject(
                    "SECTION source record has an unmatched typed callback or unmodeled DXF fields");
        }
        for (const auto& entity : entitiesByHandle) {
            const auto* section = dynamic_cast<const DRW_SectionObject*>(
                entity.second);
            if (section == nullptr)
                continue;
            if (section->eType != DRW::SECTION)
                return reject(
                    "SECTIONOBJECT runtime type does not match its entity tag");
            if (section->m_sectionSettingsHandle != 0u) {
                const std::uint32_t settingsHandle =
                    section->m_sectionSettingsHandle;
                const auto settings = settingsByHandle.find(settingsHandle);
                if (settingsHandle == DRW::NoHandle
                    || settings == settingsByHandle.end())
                    return reject(
                        "SECTIONOBJECT group-360 does not resolve uniquely to SECTIONSETTINGS");
                settingsHandlesReferenced.insert(settingsHandle);
            }
        }
        for (const auto& settings : settingsByHandle) {
            if (settingsHandlesReferenced.count(settings.first) == 0u)
                return reject(
                    "SECTIONSETTINGS record has no retained SECTIONOBJECT group-360 owner");
        }
        std::unordered_set<std::uint32_t> uniqueLiveSectionTargets;
        for (const DRW_View& view : data.views) {
            const std::uint32_t sourceHandle = view.m_liveSectionHandle;
            if (sourceHandle == 0u)
                continue;
            if (targetVersion < DRW::AC1021)
                return reject(
                    "VIEW code-334 LiveSection requires an AC1021+ target");
            const auto target = entitiesByHandle.find(sourceHandle);
            const auto* section = target == entitiesByHandle.end()
                ? nullptr
                : dynamic_cast<const DRW_SectionObject*>(target->second);
            if (target == entitiesByHandle.end()
                || ambiguousEntityHandles.count(sourceHandle) != 0u
                || section == nullptr || section->eType != DRW::SECTION
                || section->handle != sourceHandle)
                return reject(
                    "VIEW code-334 LiveSection does not resolve uniquely to a SECTIONOBJECT entity");
            if (uniqueLiveSectionTargets.insert(sourceHandle).second)
                stagedLiveSectionHandles.push_back(sourceHandle);
        }
        std::sort(stagedLiveSectionHandles.begin(),
                  stagedLiveSectionHandles.end());
        resolvedLiveSectionHandles = stagedLiveSectionHandles;

        if (data.sourceFormat == dx_source_format::DWG) {
            std::unordered_map<std::uint32_t, const DRW_Block_Record*>
                recordsByHandle;
            std::unordered_set<std::uint32_t> ambiguousRecordHandles;
            std::unordered_map<std::string, std::uint32_t> recordsByName;
            std::unordered_set<std::string> ambiguousRecordNames;
            for (const DRW_Block_Record& record : data.blockRecords) {
                if (record.handle == 0 || record.handle == DRW::NoHandle
                    || record.name.empty())
                    continue;
                if (!recordsByHandle.emplace(record.handle, &record).second)
                    ambiguousRecordHandles.insert(record.handle);
                const std::string key = layoutSymbolKey(record.name);
                if (!recordsByName.emplace(key, record.handle).second)
                    ambiguousRecordNames.insert(key);
            }
            std::unordered_set<std::uint32_t> layoutHandles;
            std::unordered_set<std::uint32_t> assignedViewportHandles;
            for (const DRW_Layout& layout : data.layouts) {
                if (layout.viewportCount < 0
                    || layout.viewportCount > DRW_Layout::kMaxViewportCount
                    || layout.viewportHandles.size()
                        != static_cast<std::size_t>(layout.viewportCount))
                    return reject("DWG LAYOUT viewport count does not match its bounded handle list");
                if (layout.viewportHandles.empty())
                    continue;
                const std::uint32_t ownerHandle =
                    layout.paperSpaceBlockRecordHandle.ref;
                const auto owner = recordsByHandle.find(ownerHandle);
                if (layout.handle == 0 || layout.handle == DRW::NoHandle
                    || ownerHandle == 0 || owner == recordsByHandle.end()
                    || ambiguousRecordHandles.count(ownerHandle) != 0
                    || owner->second->layoutHandle != layout.handle
                    || !layoutHandles.insert(layout.handle).second)
                    return reject("DWG LAYOUT viewport list has no unique reciprocal paper-space BLOCK_RECORD owner");
                std::unordered_set<std::uint32_t> listHandles;
                for (const std::uint32_t handle : layout.viewportHandles) {
                    const auto target = entitiesByHandle.find(handle);
                    const auto* viewport = target == entitiesByHandle.end()
                        ? nullptr
                        : dynamic_cast<const DRW_Viewport*>(target->second);
                    if (handle == 0 || handle == DRW::NoHandle
                        || !listHandles.insert(handle).second
                        || !assignedViewportHandles.insert(handle).second
                        || target == entitiesByHandle.end()
                        || ambiguousEntityHandles.count(handle) != 0
                        || viewport == nullptr
                        || viewport->space != DRW::PaperSpace)
                        return reject("DWG LAYOUT viewport list contains a missing, duplicate, or non-VIEWPORT target");
                    const bool explicitOwner =
                        viewport->parentHandle == ownerHandle;
                    // The LAYOUT list and its reciprocal BLOCK_RECORD link
                    // are the owner evidence for deferred paper-space
                    // VIEWPORTs delivered through ENTITIES. There may be
                    // several *PAPER_SPACE<n> records, so the canonical name
                    // cannot identify this layout's owner.
                    const bool implicitListedOwner =
                        viewport->parentHandle == 0
                        && mainContainerEntityHandles.count(handle) == 1u;
                    if (!explicitOwner && !implicitListedOwner)
                        return reject("DWG LAYOUT viewport-list target has a conflicting paper-space owner");
                }
            }
        }
        for (const auto& ucs : ucsByHandle) {
            if (entityHandles.count(ucs.first) != 0)
                return reject("UCS handle collides with an entity handle");
        }

        std::unordered_map<std::uint32_t, std::size_t> layerHandleCounts;
        for (const DRW_Layer& layer : data.layers) {
            if (layer.handle != 0 && layer.handle != DRW::NoHandle)
                ++layerHandleCounts[layer.handle];
        }
        constexpr int nonRectangularClipFlag = 0x10000;
        for (const DRW_Viewport* viewport : viewports) {
            if (viewport->ucsOrthographicType < 0
                || viewport->ucsOrthographicType > 6)
                return reject("VIEWPORT orthographic UCS type is outside the documented range");
            // Background records and consumer references are validated by
            // the rooted graph preflight after layout identity checks. SUN
            // ownership is still closed. Shade plot has a separate typed route:
            // ObjectARX defines modes 4/5
            // as VisualStyle/RenderSettings and null handles for modes 0-3.
            if (viewport->m_sunHandle != 0
                && std::find(resolvedSunHandles.begin(),
                             resolvedSunHandles.end(),
                             viewport->m_sunHandle)
                    == resolvedSunHandles.end())
                return reject("VIEWPORT 361 sun handle has no validated hard-owner closure");
            const bool extendedShadePlot = targetVersion > DRW::AC1018;
            const int maximumShadePlotMode = extendedShadePlot ? 5 : 3;
            const bool usesShadePlotTarget =
                viewport->shadePlotMode == 4 || viewport->shadePlotMode == 5;
            if (viewport->shadePlotMode < 0
                || viewport->shadePlotMode > maximumShadePlotMode
                || usesShadePlotTarget != (viewport->shadePlotHandle != 0))
                return reject("VIEWPORT 170/333 shade mode and optional handle are inconsistent with the target version");
            if (viewport->namedUcsHandle != 0
                && ucsByHandle.count(viewport->namedUcsHandle) != 1u)
                return reject("VIEWPORT 345 named-UCS handle does not resolve uniquely to a UCS record");
            if (viewport->baseUcsHandle != 0
                && (viewport->ucsOrthographicType == 0
                    || ucsByHandle.count(viewport->baseUcsHandle) != 1u))
                return reject("VIEWPORT 346 base-UCS handle is inconsistent or does not resolve uniquely to a UCS record");
            for (const std::uint32_t frozenLayerHandle :
                 viewport->frozenLayerHandles) {
                const auto layer = layerHandleCounts.find(frozenLayerHandle);
                if (frozenLayerHandle == 0 || layer == layerHandleCounts.end()
                    || layer->second != 1u)
                    return reject("VIEWPORT 331 frozen-layer handle does not resolve uniquely to a LAYER record");
            }
            for (const DRW_Viewport::LayerOverrideReference& reference :
                    viewport->layerOverrideReferences) {
                if ((reference.groupCode != 335
                     && reference.groupCode != 343
                     && reference.groupCode != 344)
                    || reference.handle == 0u
                    || reference.handle == DRW::NoHandle
                    || reference.handle
                        > std::numeric_limits<std::uint32_t>::max())
                    return reject("VIEWPORT layer-override reference has an unsupported code or handle width");
                const std::uint32_t handle =
                    static_cast<std::uint32_t>(reference.handle);
                const auto target = entitiesByHandle.find(handle);
                if (target == entitiesByHandle.end()
                    || ambiguousEntityHandles.count(handle) != 0
                    || dynamic_cast<const DRW_Viewport*>(target->second)
                        == nullptr)
                    return reject("VIEWPORT layer-override reference does not resolve uniquely to a VIEWPORT entity");
            }

            const bool nonRectangular =
                (viewport->statusFlags & nonRectangularClipFlag) != 0;
            if (viewport->clipBoundaryHandle == 0) {
                if (nonRectangular)
                    return reject("non-rectangular VIEWPORT has no 340 clipping-boundary entity");
                continue;
            }
            if (!nonRectangular)
                return reject("VIEWPORT 340 clipping-boundary entity requires the non-rectangular clipping flag");
            const auto boundary =
                entitiesByHandle.find(viewport->clipBoundaryHandle);
            if (boundary == entitiesByHandle.end()
                || ambiguousEntityHandles.count(viewport->clipBoundaryHandle) != 0
                || boundary->second == viewport)
                return reject("VIEWPORT 340 clipping-boundary handle does not resolve uniquely to another entity");
        }

        for (const DRW_UCS& ucs : data.ucsList) {
            if (ucs.baseUcsHandle.ref != 0
                && ucsByHandle.count(ucs.baseUcsHandle.ref) != 1u)
                return reject("UCS base-UCS handle does not resolve uniquely");
        }
        for (const DRW_Layout& layout : data.layouts) {
            if (layout.orthoViewType < 0 || layout.orthoViewType > 6
                || (layout.baseUcsHandle.ref != 0
                    && layout.orthoViewType == 0))
                return reject("LAYOUT orthographic UCS fields are inconsistent");
            const bool extendedShadePlot = targetVersion > DRW::AC1018;
            const int maximumShadePlotMode = extendedShadePlot ? 5 : 3;
            const bool usesShadePlotTarget = layout.shadePlotMode == 4
                || layout.shadePlotMode == 5;
            if (layout.shadePlotMode < 0
                || layout.shadePlotMode > maximumShadePlotMode
                || usesShadePlotTarget != (layout.shadePlotHandle.ref != 0))
                return reject("LAYOUT plot-settings shade mode and optional handle are inconsistent with the target version");
            const std::uint32_t refs[] = {
                layout.namedUcsHandle.ref, layout.baseUcsHandle.ref
            };
            for (const std::uint32_t handle : refs) {
                if (handle != 0 && ucsByHandle.count(handle) != 1u)
                    return reject("LAYOUT UCS handle does not resolve uniquely");
            }
        }
        return true;
    };
    // DWG space ownership is encoded through DWG header/control references,
    // not the DXF NOD/ACAD_LAYOUT dictionary. Keep that route on its own
    // decoder/adapter lane unless it explicitly supplies the DXF graph.
    if (data.sourceFormat == dx_source_format::DWG
        && !data.hasNamedObjectDictionary)
        return validateUcsAndViewportTargets(nullptr);
    const bool hasLayoutBacklink = std::any_of(
        data.blockRecords.begin(), data.blockRecords.end(),
        [](const DRW_Block_Record& record) { return record.layoutHandle != 0; });
    bool hasRootEntry = false;
    if (data.hasNamedObjectDictionary) {
        hasRootEntry = std::any_of(
            data.namedObjectDictionary.m_entries.begin(),
            data.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return layoutSymbolKey(entry.m_name) == "ACAD_LAYOUT";
            });
    }
    if (data.layouts.empty() && !hasLayoutBacklink && !hasRootEntry)
        return validateUcsAndViewportTargets(nullptr);

    if (!data.hasNamedObjectDictionary
        || data.namedObjectDictionary.handle == 0
        || data.layouts.empty())
        return reject("NOD or ACAD_LAYOUT records are missing");
    if (!validateNamedObjectRootForExport(
            data, "ACAD_LAYOUT", true))
        return reject(
            "ACAD_LAYOUT NOD root is duplicated, aliased, or not a unique NOD-owned DICTIONARY");

    std::unordered_set<std::uint32_t> structuralHandles;
    if (!structuralHandles.insert(data.namedObjectDictionary.handle).second)
        return reject("NOD handle is invalid");

    std::size_t rootLayoutEntryCount = 0;
    std::uint32_t layoutDictionaryHandle = 0;
    std::unordered_set<std::string> rootNames;
    for (const DRW_Dictionary::Entry& entry :
         data.namedObjectDictionary.m_entries) {
        const std::string key = layoutSymbolKey(entry.m_name);
        if (key.empty() || !rootNames.insert(key).second)
            return reject("NOD dictionary contains an empty or duplicate entry name");
        if (key == "ACAD_LAYOUT") {
            ++rootLayoutEntryCount;
            layoutDictionaryHandle = entry.m_handle;
        }
    }
    if (rootLayoutEntryCount != 1 || layoutDictionaryHandle == 0)
        return reject("NOD must reference exactly one ACAD_LAYOUT dictionary");

    const DRW_Dictionary* layoutDictionary = nullptr;
    std::unordered_set<std::uint32_t> dictionaryHandles;
    for (const DRW_Dictionary& dictionary : data.dictionaries) {
        if (dictionary.handle == 0
            || !dictionaryHandles.insert(dictionary.handle).second
            || !structuralHandles.insert(dictionary.handle).second)
            return reject("dictionary handle is invalid or duplicated");
        if (dictionary.handle == layoutDictionaryHandle)
            layoutDictionary = &dictionary;
    }
    if (layoutDictionary == nullptr
        || layoutDictionary->parentHandle != data.namedObjectDictionary.handle)
        return reject("ACAD_LAYOUT dictionary is missing or has the wrong owner");

    std::unordered_map<std::uint32_t, const DRW_Layout*> layoutsByHandle;
    std::unordered_map<std::string, std::uint32_t> layoutsByName;
    for (const DRW_Layout& layout : data.layouts) {
        const std::string key = layoutSymbolKey(layout.name);
        if (layout.handle == 0 || key.empty()
            || layout.parentHandle != layoutDictionaryHandle
            || !structuralHandles.insert(layout.handle).second
            || !layoutsByHandle.emplace(layout.handle, &layout).second
            || !layoutsByName.emplace(key, layout.handle).second)
            return reject("LAYOUT handle/name/owner identity is invalid");
    }
    if (layoutDictionary->m_entries.size() != data.layouts.size())
        return reject("ACAD_LAYOUT entry count does not match parsed LAYOUT records");
    std::unordered_set<std::uint32_t> dictionaryTargets;
    std::unordered_set<std::string> dictionaryNames;
    for (const DRW_Dictionary::Entry& entry : layoutDictionary->m_entries) {
        const std::string key = layoutSymbolKey(entry.m_name);
        const auto layout = layoutsByHandle.find(entry.m_handle);
        if (key.empty() || layout == layoutsByHandle.end()
            || layoutSymbolKey(layout->second->name) != key
            || !dictionaryTargets.insert(entry.m_handle).second
            || !dictionaryNames.insert(key).second)
            return reject("ACAD_LAYOUT entry does not uniquely match a LAYOUT record");
    }

    std::unordered_map<std::uint32_t, const DRW_Block_Record*> recordsByHandle;
    std::unordered_map<std::string, std::uint32_t> recordsByName;
    for (const DRW_Block_Record& record : data.blockRecords) {
        if (record.handle == 0)
            return reject("BLOCK_RECORD has a null handle");
        if (record.name.empty())
            return reject("BLOCK_RECORD has an empty name");
        if (!structuralHandles.insert(record.handle).second)
            return reject("BLOCK_RECORD handle collides with another structural object");
        if (!recordsByHandle.emplace(record.handle, &record).second)
            return reject("BLOCK_RECORD handle is duplicated");
        if (!recordsByName.emplace(layoutSymbolKey(record.name),
                                   record.handle).second)
            return reject("BLOCK_RECORD name '" + record.name
                + "' is duplicated");
    }
    if (!validateUcsAndViewportTargets(&structuralHandles))
        return false;
    std::unordered_map<std::uint32_t, const DRW_Vport*> vportsByHandle;
    for (const DRW_Vport& vport : data.VPorts) {
        if (vport.handle == 0 || vport.handle == DRW::NoHandle
            || !vportsByHandle.emplace(vport.handle, &vport).second
            || !structuralHandles.insert(vport.handle).second)
            return reject("VPORT handle is invalid, duplicated, or collides with a structural layout record");
    }
    const auto associationMode = dx_layout_associations::sourceMode(
        data.sourceFormat == dx_source_format::DWG, data.sourceVersion);
    const bool legacyForward = associationMode
        == dx_layout_associations::Mode::LegacyDwgForwardOnly;
    std::map<std::uint32_t, std::uint32_t> sourceAssociations;
    if (legacyForward) {
        std::vector<dx_layout_associations::BlockRecordProjection> projection;
        if (!dx_layout_associations::projectLegacyToR2000(
                layoutsByHandle, recordsByHandle, targetVersion,
                projection, failure))
            return false;
        for (const auto& record : projection)
            if (record.layoutHandle != 0u)
                sourceAssociations.emplace(record.handle, record.layoutHandle);
    } else if (!dx_layout_associations::resolve(layoutsByHandle, recordsByHandle,
                                         associationMode, sourceAssociations,
                                         failure))
        return false;

    // Model LAYOUT 331 identifies a VPORT table configuration; paper-layout
    // LAYOUT 331 identifies its last-active paperspace VIEWPORT entity. Resolve
    // the target only after the LAYOUT/BLOCK_RECORD association is known.
    // Active paperspace entities arrive through ENTITIES (mBlock); inactive
    // paperspaces arrive in their *Paper_Spacennnn block containers.
    const auto hasValidLastActiveViewport = [
            &data, &recordsByHandle, &recordsByName, &vportsByHandle,
            &sourceAssociations](
                std::uint32_t handle, const DRW_Layout& layout,
                std::string& reason) {
        const std::uint32_t blockRecordHandle =
            layout.paperSpaceBlockRecordHandle.ref;
        const auto associatedRecord = recordsByHandle.find(blockRecordHandle);
        const auto association = sourceAssociations.find(blockRecordHandle);
        const auto modelSpaceRecord = recordsByName.find("*MODEL_SPACE");
        const bool isModelSpaceLayout =
            layoutSymbolKey(layout.name) == "MODEL"
            && associatedRecord != recordsByHandle.end()
            && layoutSymbolKey(associatedRecord->second->name)
                == "*MODEL_SPACE"
            && association != sourceAssociations.end()
            && association->second == layout.handle
            && modelSpaceRecord != recordsByName.end()
            && modelSpaceRecord->second == blockRecordHandle;
        if (isModelSpaceLayout) {
            const auto target = vportsByHandle.find(handle);
            if (target == vportsByHandle.end()) {
                reason = "handle " + std::to_string(handle)
                    + " does not resolve to a unique VPORT table record";
                return false;
            }
            std::size_t entityMatches = 0;
            const auto inspect = [handle, &entityMatches](
                                     const std::list<DRW_Entity*>& entities) {
                for (const DRW_Entity* entity : entities) {
                    if (entity != nullptr && entity->handle == handle)
                        ++entityMatches;
                }
            };
            if (data.mBlock != nullptr)
                inspect(data.mBlock->ent);
            for (const dx_ifaceBlock* block : data.blocks) {
                if (block != nullptr)
                    inspect(block->ent);
            }
            if (entityMatches != 0) {
                reason = "handle " + std::to_string(handle)
                    + " collides with a retained entity instead of uniquely identifying a VPORT table record";
                return false;
            }
            return true;
        }

        const DRW_Entity* target = nullptr;
        std::size_t matches = 0;
        bool foundInMainContainer = false;
        const auto inspect = [handle, &target, &matches](
                                 const std::list<DRW_Entity*>& entities) {
            for (const DRW_Entity* entity : entities) {
                if (entity != nullptr && entity->handle == handle) {
                    target = entity;
                    ++matches;
                }
            }
        };
        if (data.mBlock != nullptr) {
            const std::size_t matchesBeforeMain = matches;
            inspect(data.mBlock->ent);
            foundInMainContainer = matches != matchesBeforeMain;
        }
        for (const dx_ifaceBlock* block : data.blocks) {
            if (block != nullptr)
                inspect(block->ent);
        }
        const auto* viewport = dynamic_cast<const DRW_Viewport*>(target);
        if (matches == 0) {
            reason = "handle " + std::to_string(handle)
                + " does not resolve to a retained entity";
            return false;
        }
        if (matches != 1) {
            reason = "handle " + std::to_string(handle) + " resolves to "
                + std::to_string(matches) + " retained entities";
            return false;
        }
        if (viewport == nullptr) {
            reason = "handle " + std::to_string(handle)
                + " resolves to entity type "
                + std::to_string(static_cast<unsigned>(target->eType));
            return false;
        }
        if (viewport->space != DRW::PaperSpace) {
            reason = "handle " + std::to_string(handle)
                + " is not marked as paperspace";
            return false;
        }
        if (viewport->parentHandle == blockRecordHandle)
            return true;

        // DWG ENTITIES stores the current space without an owner handle. Its
        // paperspace owner is recoverable only from the unique canonical
        // *PAPER_SPACE record and that record's reciprocal LAYOUT backlink.
        // Do not apply this inference to DXF or to entities in named blocks.
        if (data.sourceFormat != dx_source_format::DWG
            || !foundInMainContainer || viewport->parentHandle != 0)
        {
            reason = "handle " + std::to_string(handle) + " has owner "
                + std::to_string(viewport->parentHandle)
                + "; expected paper-space BLOCK_RECORD "
                + std::to_string(blockRecordHandle);
            return false;
        }
        const auto owner = recordsByHandle.find(blockRecordHandle);
        const auto currentPaperSpace = recordsByName.find("*PAPER_SPACE");
        const bool canonicalOwner = owner != recordsByHandle.end()
            && association != sourceAssociations.end()
            && association->second == layout.handle
            && currentPaperSpace != recordsByName.end()
            && currentPaperSpace->second == blockRecordHandle;
        if (!canonicalOwner) {
            reason = "ownerless handle " + std::to_string(handle)
                + " is not in the uniquely associated current *PAPER_SPACE";
        }
        return canonicalOwner;
    };
    for (const DRW_Block_Record& record : data.blockRecords) {
        if (record.layoutHandle == 0)
            continue;
        const auto layout = layoutsByHandle.find(record.layoutHandle);
        if (layout == layoutsByHandle.end()
            || layout->second->paperSpaceBlockRecordHandle.ref != record.handle)
            return reject("BLOCK_RECORD layout backlink does not match its LAYOUT");
    }
    for (const DRW_Layout& layout : data.layouts) {
        const std::uint32_t viewportHandle =
            layout.lastActiveViewportHandle.ref;
        if (viewportHandle != 0) {
            std::string viewportFailure;
            if (!hasValidLastActiveViewport(
                    viewportHandle, layout, viewportFailure)) {
                return reject("LAYOUT '" + layout.name + "' handle "
                    + std::to_string(layout.handle)
                    + " last-active viewport is invalid: " + viewportFailure);
            }
        }
    }
    if (layoutsByHandle.size() != data.layouts.size())
        return reject("not every LAYOUT has a unique paper-space BLOCK_RECORD");
    if (legacyForward)
        return reject("R13/R14 DWG LAYOUT forward references need a qualified target projection");
    return true;
}

} // namespace

bool dx_iface::projectLegacyOutputBlockLayouts(
        DRW::Version version, std::vector<DRW_Block_Record>& identities,
        std::string& failure) const {
    if (cData == nullptr) {
        failure = "missing adapter data";
        return false;
    }
    if (cData->sourceFormat != dx_source_format::DWG
        || !dx_legacy_dwg_wire::supported(cData->sourceVersion)
        || cData->layouts.empty())
        return true;
    if (!hasBoundLegacyLayoutSources()) {
        failure = "R13/R14 LAYOUT source graph is unbound or changed";
        return false;
    }
    try {
        std::map<std::uint32_t, const DRW_Layout*> layouts;
        std::map<std::uint32_t, const DRW_Block_Record*> records;
        for (const DRW_Layout& layout : cData->layouts)
            if (!layouts.emplace(layout.handle, &layout).second)
                return false;
        for (const DRW_Block_Record& record : cData->blockRecords)
            if (!records.emplace(record.handle, &record).second)
                return false;
        std::vector<dx_layout_associations::BlockRecordProjection> projection;
        if (!dx_layout_associations::projectLegacyToR2000(
                layouts, records, version, projection, failure))
            return false;
        if (identities.size() != projection.size()) {
            failure = "legacy BLOCK_RECORD writer identity count differs";
            return false;
        }
        std::map<std::uint32_t, const dx_layout_associations::BlockRecordProjection*> byHandle;
        for (const auto& row : projection)
            byHandle.emplace(row.handle, &row);
        auto staged = identities;
        for (DRW_Block_Record& identity : staged) {
            const auto source = records.find(identity.handle);
            const auto target = byHandle.find(identity.handle);
            if (source == records.end() || target == byHandle.end()
                || identity.name != source->second->name
                || identity.layoutHandle != source->second->layoutHandle
                || (source->second->xDictHandle != 0u
                    && identity.xDictHandle != source->second->xDictHandle)) {
                failure = "legacy BLOCK_RECORD writer identity differs from source";
                return false;
            }
            identity.layoutHandle = target->second->layoutHandle;
            byHandle.erase(target);
        }
        if (!byHandle.empty()) {
            failure = "legacy BLOCK_RECORD writer identities are incomplete";
            return false;
        }
        identities.swap(staged);
        return true;
    } catch (...) {
        failure = "legacy BLOCK_RECORD projection failed";
        return false;
    }
}

bool dx_iface::validateOutputLayoutGraph(DRW::Version version, std::string& failure) {
    if (cData == nullptr) {
        failure = "missing adapter data";
        return false;
    }
    return validateLayoutGraph(*cData, version, m_sunHandlesToWrite,
                               m_liveSectionHandlesToWrite, failure);
}

bool dx_iface::prepareDwgViewportProjection(std::string& failure) {
    m_dwgViewportProjections.clear();
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DWG)
        return true;

    failure = "DWG paper-space VIEWPORT owner/layout is unresolved or ambiguous";
    const auto reject = [&failure](const std::string& reason) {
        failure = reason;
        return false;
    };
    try {
        const auto hasPaperViewport = [](const dx_ifaceBlock* block) {
            if (block == nullptr)
                return false;
            return std::any_of(block->ent.begin(), block->ent.end(),
                [](const DRW_Entity* entity) {
                    return entity != nullptr
                        && entity->eType == DRW::VIEWPORT
                        && entity->space == DRW::PaperSpace;
                });
        };
        bool needsProjection = hasPaperViewport(cData->mBlock);
        for (const dx_ifaceBlock* block : cData->blocks)
            needsProjection = needsProjection || hasPaperViewport(block);
        if (!needsProjection)
            return true;

        std::unordered_map<std::uint32_t, const DRW_Block_Record*> recordsByHandle;
        std::unordered_map<std::string, const DRW_Block_Record*> recordsByName;
        std::unordered_set<std::uint32_t> ambiguousHandles;
        std::unordered_set<std::string> ambiguousNames;
        std::unordered_map<std::uint32_t, const DRW_Block_Record*> layoutOwners;
        std::unordered_set<std::uint32_t> ambiguousLayoutHandles;
        recordsByHandle.reserve(cData->blockRecords.size());
        recordsByName.reserve(cData->blockRecords.size());
        layoutOwners.reserve(cData->blockRecords.size());
        for (const DRW_Block_Record& record : cData->blockRecords) {
            const std::string name = layoutSymbolKey(record.name);
            if (record.handle == 0 || record.handle == DRW::NoHandle
                || name.empty())
                continue;
            if (!recordsByHandle.emplace(record.handle, &record).second)
                ambiguousHandles.insert(record.handle);
            if (!recordsByName.emplace(name, &record).second)
                ambiguousNames.insert(name);
            if (record.layoutHandle != 0
                && record.layoutHandle != DRW::NoHandle
                && !layoutOwners.emplace(record.layoutHandle, &record).second)
                ambiguousLayoutHandles.insert(record.layoutHandle);
        }

        std::unordered_map<std::uint32_t, const DRW_Layout*> layoutsByHandle;
        layoutsByHandle.reserve(cData->layouts.size());
        std::vector<std::pair<std::uint32_t, std::uint32_t>>
            declaredViewportOwners;
        if (!cData->layouts.empty())
            declaredViewportOwners.reserve(cData->layouts.size());
        for (const DRW_Layout& layout : cData->layouts) {
            layoutsByHandle.emplace(layout.handle, &layout);
            if (layout.viewportCount < 0
                || layout.viewportCount > DRW_Layout::kMaxViewportCount
                || layout.viewportHandles.size()
                    != static_cast<std::size_t>(layout.viewportCount))
                return reject("DWG LAYOUT viewport count does not match its bounded handle list");
            if (layout.handle == 0 || layout.handle == DRW::NoHandle) {
                if (!layout.viewportHandles.empty())
                    return reject("DWG LAYOUT viewport list has no valid layout identity");
                continue;
            }
            for (const std::uint32_t handle : layout.viewportHandles) {
                if (handle == 0 || handle == DRW::NoHandle)
                    return reject("DWG LAYOUT viewport list contains an invalid handle");
                declaredViewportOwners.emplace_back(handle, layout.handle);
            }
        }
        std::sort(declaredViewportOwners.begin(), declaredViewportOwners.end());
        for (std::size_t index = 1; index < declaredViewportOwners.size(); ++index) {
            if (declaredViewportOwners[index - 1].first
                == declaredViewportOwners[index].first)
                return reject("DWG LAYOUT viewport handle is listed more than once");
        }

        std::map<std::uint32_t, std::uint32_t> legacyAssociations;
        const bool legacyForward = dx_layout_associations::sourceMode(
            true, cData->sourceVersion) == dx_layout_associations::Mode::LegacyDwgForwardOnly;
        if (legacyForward && !cData->layouts.empty()) {
            if (!ambiguousHandles.empty() || layoutsByHandle.size() != cData->layouts.size()
                || !dx_layout_associations::resolve(layoutsByHandle, recordsByHandle,
                    dx_layout_associations::Mode::LegacyDwgForwardOnly,
                    legacyAssociations, failure))
                return false;
            for (const auto& association : legacyAssociations) {
                const auto record = recordsByHandle.find(association.first);
                if (record == recordsByHandle.end()
                    || !layoutOwners.emplace(association.second, record->second).second)
                    return reject("legacy paper-space LAYOUT association is ambiguous");
            }
        }
        const auto layoutHandleForOwner = [&](const DRW_Block_Record& record) {
            if (!legacyForward) return record.layoutHandle;
            const auto association = legacyAssociations.find(record.handle);
            return association == legacyAssociations.end() ? std::uint32_t{0} : association->second;
        };

        const auto recordByHandle = [&](std::uint32_t handle)
                -> const DRW_Block_Record* {
            if (handle == 0 || handle == DRW::NoHandle
                || ambiguousHandles.count(handle) != 0)
                return nullptr;
            const auto found = recordsByHandle.find(handle);
            return found == recordsByHandle.end() ? nullptr : found->second;
        };
        const auto recordByName = [&](const std::string& sourceName)
                -> const DRW_Block_Record* {
            const std::string name = layoutSymbolKey(sourceName);
            if (name.empty() || ambiguousNames.count(name) != 0)
                return nullptr;
            const auto found = recordsByName.find(name);
            return found == recordsByName.end() ? nullptr : found->second;
        };
        std::unordered_map<std::uint32_t, int> nextViewportByLayout;
        std::unordered_set<std::uint32_t> emittedListedViewports;
        const auto projectBlock = [&](const dx_ifaceBlock* block,
                                      bool mainContainer) {
            if (block == nullptr)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (entity == nullptr || entity->eType != DRW::VIEWPORT
                    || entity->space != DRW::PaperSpace)
                    continue;
                const auto* viewport = dynamic_cast<const DRW_Viewport*>(entity);
                if (viewport == nullptr)
                    return reject("VIEWPORT type code does not match its payload");

                const auto declaredViewport = std::lower_bound(
                    declaredViewportOwners.begin(),
                    declaredViewportOwners.end(), entity->handle,
                    [](const std::pair<std::uint32_t, std::uint32_t>& entry,
                       std::uint32_t handle) {
                        return entry.first < handle;
                    });
                const bool hasDeclaredLayout =
                    declaredViewport != declaredViewportOwners.end()
                    && declaredViewport->first == entity->handle;
                const DRW_Block_Record* owner = nullptr;
                if (entity->parentHandle != 0
                    && entity->parentHandle != DRW::NoHandle) {
                    owner = recordByHandle(entity->parentHandle);
                    if (owner == nullptr)
                        return reject("DWG paper-space VIEWPORT owner handle does not resolve uniquely");
                } else if (mainContainer) {
                    // Prefer the exact layout membership for deferred
                    // paper-space entities. Canonical-name fallback remains
                    // for older inputs that have no viewport list.
                    if (hasDeclaredLayout) {
                        const auto layout = layoutsByHandle.find(
                            declaredViewport->second);
                        if (layout == layoutsByHandle.end())
                            return reject("DWG LAYOUT-listed VIEWPORT has no unique LAYOUT record");
                        owner = recordByHandle(
                            layout->second->paperSpaceBlockRecordHandle.ref);
                        if (owner == nullptr
                            || layoutHandleForOwner(*owner) != layout->second->handle)
                            return reject("DWG LAYOUT-listed VIEWPORT has no reciprocal paper-space BLOCK_RECORD owner");
                    } else {
                        owner = recordByName("*PAPER_SPACE");
                    }
                    if (owner == nullptr)
                        return reject("implicit current paper-space BLOCK_RECORD is unresolved or ambiguous");
                } else if (block->parentHandle != 0
                           && block->parentHandle != DRW::NoHandle) {
                    owner = recordByHandle(block->parentHandle);
                    if (owner == nullptr)
                        return reject("containing block's BLOCK_RECORD owner does not resolve uniquely");
                } else {
                    return reject("containing paper-space block has no explicit BLOCK_RECORD owner");
                }

                if (!mainContainer
                    && layoutSymbolKey(block->name)
                        != layoutSymbolKey(owner->name))
                    return reject("paper-space VIEWPORT owner disagrees with its containing block");
                if (!mainContainer
                    && block->parentHandle != 0
                    && block->parentHandle != DRW::NoHandle
                    && block->parentHandle != owner->handle)
                    return reject("containing block and VIEWPORT BLOCK_RECORD handles disagree");

                const std::string ownerName = layoutSymbolKey(owner->name);
                if (ownerName == "*MODEL_SPACE")
                    return reject("paper-space VIEWPORT is owned by model space");
                const std::uint32_t ownerLayout = layoutHandleForOwner(*owner);
                if (ownerLayout == 0 || ownerLayout == DRW::NoHandle) {
                    if (mainContainer)
                        return reject("current paper-space VIEWPORT owner has no LAYOUT backlink");
                    // A VIEWPORT stored in an ordinary named block is not a
                    // paper-layout viewport; leave its literal fields alone.
                    continue;
                }
                if (ambiguousLayoutHandles.count(ownerLayout) != 0
                    || layoutOwners.find(ownerLayout) == layoutOwners.end()
                    || layoutOwners.at(ownerLayout) != owner)
                    return reject("paper-space LAYOUT backlink is shared or ambiguous");
                if (!cData->layouts.empty()) {
                    const auto layout = layoutsByHandle.find(ownerLayout);
                    if (layout == layoutsByHandle.end()
                        || layout->second->paperSpaceBlockRecordHandle.ref
                            != owner->handle
                        || layoutSymbolKey(layout->second->name) == "MODEL")
                        return reject("paper-space BLOCK_RECORD does not match a unique non-model LAYOUT");
                    if (entity->handle == 0 || entity->handle == DRW::NoHandle)
                        return reject("emitted paper-space VIEWPORT has an invalid identity");
                    if (hasDeclaredLayout) {
                        if (declaredViewport->second != ownerLayout)
                            return reject("DWG LAYOUT viewport-list target resolves to a different paper-space LAYOUT");
                        emittedListedViewports.insert(entity->handle);
                    }
                }

                int& next = nextViewportByLayout[ownerLayout];
                if (next >= DRW_Layout::kMaxViewportCount)
                    return reject("paper-space VIEWPORT count exceeds the bounded per-layout limit");
                ++next;
                if (!m_dwgViewportProjections.emplace(
                        viewport, std::make_pair(next, next)).second)
                    return reject("one VIEWPORT payload occurs more than once in the emitted block sequence");
            }
            return true;
        };

        if (!projectBlock(cData->mBlock, true))
            return false;
        // Match output ordering: ENTITIES, fixed-space block bodies, then
        // ordinary/named block bodies. Counters are isolated per LAYOUT.
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (isFixedSpaceBlock(block) && !projectBlock(block, false))
                return false;
        }
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (!isFixedSpaceBlock(block) && !projectBlock(block, false))
                return false;
        }
        if (!cData->layouts.empty()) {
            for (const DRW_Layout& layout : cData->layouts) {
                for (const std::uint32_t listedHandle :
                     layout.viewportHandles) {
                    if (emittedListedViewports.count(listedHandle) != 1u)
                        return reject("DWG LAYOUT viewport-list target is absent from the emitted paper-space VIEWPORT set");
                }
            }
        }
    } catch (...) {
        m_dwgViewportProjections.clear();
        return reject("DWG paper-space VIEWPORT projection preflight could not be completed");
    }
    return true;
}

bool dx_iface::inspectDwgViewportXrecords(
        const dxfRW::DxfObjectsWriteView& view) noexcept {
    m_dwgViewportXrecordOutputProofs.clear();
    m_dwgViewportXrecordsInspected = false;
    if (cData == nullptr || dxfW == nullptr
        || cData->sourceFormat != dx_source_format::DWG
        || (cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024)
        || view.version != cData->sourceVersion)
        return true;

    const std::array<std::uint32_t, 2> viewportHandles =
        cData->sourceVersion == DRW::AC1021
            ? std::array<std::uint32_t, 2>{{0x266u, 0x26Au}}
            : std::array<std::uint32_t, 2>{{0x28Bu, 0x290u}};
    const std::array<std::uint32_t, 2> expectedXrecordHandles =
        cData->sourceVersion == DRW::AC1021
            ? std::array<std::uint32_t, 2>{{0x268u, 0x26Cu}}
            : std::array<std::uint32_t, 2>{{0x28Du, 0x292u}};
    for (std::size_t index = 0u; index < viewportHandles.size(); ++index) {
        const dx_data::StandardDwgFrameKey key{
            cData->importGeneration, viewportHandles[index]};
        const auto frame = cData->m_opaqueDwgSourceFrames.find(key);
        if (frame == cData->m_opaqueDwgSourceFrames.end()
            || frame->second.m_objectType != 34
            || !frame->second.m_isEntity)
            return true; // This is not the witnessed AC1024 viewport profile.
    }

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
    try {
        if (m_xrecordWriteSourceOwner != cData
            || !hasUnchangedXrecordWriteSources())
            return false;
        struct ExpectedXrecord {
            std::uint32_t sourceHandle{0u};
            std::uint32_t emittedHandle{0u};
            std::uint32_t sourceViewport{0u};
            std::uint32_t sourceExtension{0u};
            std::uint32_t emittedExtension{0u};
            const DRW_XRecord* frozenSource{nullptr};
        };
        std::map<std::uint32_t, ExpectedXrecord> expected;
        for (std::size_t index = 0u; index < viewportHandles.size(); ++index) {
            const DRW_Viewport* viewport = nullptr;
            std::size_t viewportCount = 0u;
            const auto findViewport = [&](const dx_ifaceBlock* block) {
                if (block == nullptr)
                    return true;
                for (const DRW_Entity* entity : block->ent) {
                    if (entity == nullptr
                        || entity->handle != viewportHandles[index])
                        continue;
                    const auto* candidate =
                        dynamic_cast<const DRW_Viewport*>(entity);
                    if (candidate == nullptr)
                        return false;
                    viewport = candidate;
                    ++viewportCount;
                }
                return true;
            };
            if (!findViewport(cData->mBlock))
                return true;
            for (const dx_ifaceBlock* block : cData->blocks)
                if (!findViewport(block))
                    return true;
            if (viewportCount != 1u || viewport == nullptr
                || viewport->xDictHandle == 0u
                || viewport->xDictHandle == DRW::NoHandle)
                return true;

            const DRW_Dictionary* extension = nullptr;
            std::size_t extensionCount = 0u;
            for (const DRW_Dictionary& candidate : cData->dictionaries) {
                if (candidate.handle != viewport->xDictHandle)
                    continue;
                extension = &candidate;
                ++extensionCount;
            }
            if (extensionCount != 1u || extension == nullptr
                || extension->parentHandle != viewport->handle
                || extension->hardOwner != 1 || extension->cloning != 1
                || extension->countCap
                || !extension->hasCompleteDwgEntries()
                || extension->m_entries.size() != 1u
                || extension->m_entries.front().m_name
                    != "ASDK_XREC_ANNOTATION_SCALE_INFO"
                || extension->m_entries.front().m_handle
                    != expectedXrecordHandles[index])
                return true;

            const std::uint32_t sourceXrecord =
                extension->m_entries.front().m_handle;
            const DRW_XRecord* sourceRecord = nullptr;
            std::size_t sourceRecordCount = 0u;
            for (const DRW_XRecord& candidate : cData->xRecords) {
                if (candidate.handle != sourceXrecord)
                    continue;
                sourceRecord = &candidate;
                ++sourceRecordCount;
            }
            const dx_data::StandardDwgFrameKey sourceKey{
                cData->importGeneration, sourceXrecord};
            const auto sourceFrame =
                cData->m_standardDwgObjectFrames.find(sourceKey);
            const auto frozen = std::find_if(
                m_xrecordWriteSources.begin(), m_xrecordWriteSources.end(),
                [sourceXrecord](const DRW_XRecord& candidate) {
                    return candidate.handle == sourceXrecord;
                });
            if (sourceRecordCount != 1u || sourceRecord == nullptr
                || sourceRecord->parentHandle != extension->handle
                || sourceFrame == cData->m_standardDwgObjectFrames.end()
                || sourceFrame->second.raw.m_objectType != 79
                || sourceFrame->second.raw.m_handle != sourceXrecord
                || !sourceFrame->second.payloadMatched
                || !sourceFrame->second.typedBaseline
                || frozen == m_xrecordWriteSources.end())
                return true;

            std::uint32_t emittedXrecord = 0u;
            std::uint32_t emittedExtension = 0u;
            if (!mapHandle(sourceXrecord, emittedXrecord)
                || !mapHandle(extension->handle, emittedExtension))
                return false;
            const auto inserted = expected.emplace(emittedXrecord,
                ExpectedXrecord{sourceXrecord, emittedXrecord,
                    viewport->handle, extension->handle, emittedExtension,
                    &*frozen});
            if (!inserted.second)
                return false;
        }
        if (expected.size() != expectedXrecordHandles.size())
            return false;

        dx_standard_output::Decoder decoder(view);
        if (!decoder.good())
            return false;
        std::set<std::uint32_t> seen;
        std::string_view selectedName;
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&expected, &selectedName](std::string_view name,
                                      std::uint32_t handle) {
                selectedName = name;
                return expected.count(handle) != 0u;
            },
            [&](const dx_standard_output::Shape& shape,
                std::string_view body) {
                const auto source = expected.find(shape.handle);
                if (source == expected.end()
                    || selectedName != "XRECORD"
                    || !seen.insert(shape.handle).second)
                    return false;
                std::vector<std::uint32_t> references;
                const bool decoded = decoder.decodeRecord<DRW_XRecord>(
                    body, [&](const DRW_XRecord& actual) {
                        return actual.handle == shape.handle
                            && actual.parentHandle
                                == source->second.emittedExtension
                            && dx_standard_output::equal(
                                *source->second.frozenSource, actual,
                                mapHandle, references);
                    });
                if (!decoded)
                    return false;
                for (const std::uint32_t reference : references)
                    if (reference == 0u || reference == DRW::NoHandle
                        || dxfW->dxfWriteRecordHandleCount(reference) != 1u)
                        return false;
                DwgViewportXrecordOutputProof proof;
                proof.emitted = shape.handle;
                proof.sourceViewport = source->second.sourceViewport;
                proof.sourceExtensionDictionary =
                    source->second.sourceExtension;
                proof.emittedExtensionDictionary =
                    source->second.emittedExtension;
                return m_dwgViewportXrecordOutputProofs.emplace(
                    source->second.sourceHandle, std::move(proof)).second;
            });
        if (!inspected || seen.size() != expected.size()
            || m_dwgViewportXrecordOutputProofs.size() != expected.size())
            return false;
        m_dwgViewportXrecordsInspected = true;
        return true;
    } catch (...) {
        m_dwgViewportXrecordOutputProofs.clear();
        m_dwgViewportXrecordsInspected = false;
        return false;
    }
}

bool dx_iface::finalizeDwgViewportOutputQualifications() noexcept {
    if (cData == nullptr || dxfW == nullptr
        || cData->sourceFormat != dx_source_format::DWG
        || (cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024)
        || !cData->dwgReadOutcome.attempted)
        return true;

    struct ExpectedViewport {
        std::uint32_t handle;
        int status;
        int id;
        const char* layoutName;
    };
    // Admit only exact physical source profiles whose complete typed-field
    // readback is exercised by physicalViewportOutputReadback. Other AC1024
    // type-34 identities remain unqualified until their source and output
    // dependencies receive their own proof.
    std::set<std::uint32_t> type34Entities;
    for (const auto& row : cData->m_opaqueDwgSourceFrames) {
        if (row.first.first != cData->importGeneration
            || row.second.m_objectType != 34 || !row.second.m_isEntity)
            continue;
        type34Entities.insert(row.second.m_handle);
    }
    constexpr std::array<ExpectedViewport, 2> mechanicalProfile{{
        {0x28Bu, 1, 1, "Layout1"},
        {0x290u, 2, 2, "Layout1"}}};
    constexpr std::array<ExpectedViewport, 1> titleBlockProfile{{
        {0x52u, 1, 1, "Architectural Title Block"}}};
    constexpr std::array<ExpectedViewport, 2> ac1021Profile{{
        {0x266u, 1, 1, "dwgmodels.com"},
        {0x26Au, 2, 2, "dwgmodels.com"}}};
    constexpr std::array<ExpectedViewport, 4> ac1021LineweightsProfile{{
        {0x104u, 1, 1, "ISO A4 Size"},
        {0x105u, 2, 2, "ISO A4 Size"},
        {0x10Au, 1, 1, "Letter Size"},
        {0x10Bu, 2, 2, "Letter Size"}}};
    constexpr std::array<ExpectedViewport, 4> ac1021TabletProfile{{
        {0x1B1Au, 1, 1, "ISO A2 Plot"},
        {0x1B1Bu, 2, 2, "ISO A2 Plot"},
        {0x2B18u, 1, 1, "ANSI C Plot"},
        {0x2B19u, 2, 2, "ANSI C Plot"}}};
    constexpr std::array<ExpectedViewport, 6> ac1021ColorwhProfile{{
        {0x6A7u, 1, 1, "AutoCAD Color Index"},
        {0x6A8u, 2, 2, "AutoCAD Color Index"},
        {0x6AAu, 3, 3, "AutoCAD Color Index"},
        {0x6ABu, 4, 4, "AutoCAD Color Index"},
        {0x1D7Eu, 1, 1, "True Color"},
        {0x1D81u, 2, 2, "True Color"}}};
    constexpr std::array<ExpectedViewport, 4> ac1021TrueTypeProfile{{
        {0x190u, 1, 1, "ANSI A Plot"},
        {0x191u, 2, 2, "ANSI A Plot"},
        {0x196u, 1, 1, "ISO A4 Plot"},
        {0x197u, 2, 2, "ISO A4 Plot"}}};
    constexpr std::array<ExpectedViewport, 12> ac1021PlotScreeningProfile{{
        {0x2BFu, 1, 1, "Fill Patterns"},
        {0x2C0u, 2, 2, "Fill Patterns"},
        {0x2C7u, 1, 1, "Grayscales"},
        {0x2C8u, 2, 2, "Grayscales"},
        {0x2CFu, 1, 1, "Screening 100%"},
        {0x2D0u, 2, 2, "Screening 100%"},
        {0x2D6u, 1, 1, "Screening 25%"},
        {0x2D7u, 2, 2, "Screening 25%"},
        {0x2DDu, 1, 1, "Screening 50%"},
        {0x2DEu, 2, 2, "Screening 50%"},
        {0x2E4u, 1, 1, "Screening 75%"},
        {0x2E5u, 2, 2, "Screening 75%"}}};
    const auto matchesProfile = [&type34Entities](const auto& profile) {
        return type34Entities.size() == profile.size()
            && std::all_of(profile.begin(), profile.end(),
                [&type34Entities](const ExpectedViewport& item) {
                    return type34Entities.count(item.handle) == 1u;
                });
    };
    const bool ac1021Source = cData->sourceVersion == DRW::AC1021
        && matchesProfile(ac1021Profile);
    const bool ac1021LineweightsSource =
        cData->sourceVersion == DRW::AC1021
        && matchesProfile(ac1021LineweightsProfile);
    const bool ac1021TabletSource = cData->sourceVersion == DRW::AC1021
        && matchesProfile(ac1021TabletProfile);
    const bool ac1021ColorwhSource = cData->sourceVersion == DRW::AC1021
        && matchesProfile(ac1021ColorwhProfile);
    const bool ac1021TrueTypeSource = cData->sourceVersion == DRW::AC1021
        && matchesProfile(ac1021TrueTypeProfile);
    const bool ac1021PlotScreeningSource =
        cData->sourceVersion == DRW::AC1021
        && matchesProfile(ac1021PlotScreeningProfile);
    const bool mechanicalSource = cData->sourceVersion == DRW::AC1024
        && matchesProfile(mechanicalProfile);
    const bool titleBlockSource = matchesProfile(titleBlockProfile);
    // Do not generalize from oType alone. The single-title-viewport route is
    // accepted only without an extension dictionary; that would add an
    // unqualified child graph and must stay refused until separately proved.
    if (!ac1021Source && !ac1021LineweightsSource
        && !ac1021TabletSource && !ac1021ColorwhSource
        && !ac1021TrueTypeSource && !ac1021PlotScreeningSource
        && !mechanicalSource && !titleBlockSource)
        return true;
    const ExpectedViewport* expected = ac1021Source
        ? ac1021Profile.data()
        : ac1021LineweightsSource ? ac1021LineweightsProfile.data()
        : ac1021TabletSource ? ac1021TabletProfile.data()
        : ac1021ColorwhSource ? ac1021ColorwhProfile.data()
        : ac1021TrueTypeSource ? ac1021TrueTypeProfile.data()
        : ac1021PlotScreeningSource ? ac1021PlotScreeningProfile.data()
        : mechanicalSource ? mechanicalProfile.data()
                           : titleBlockProfile.data();
    const std::size_t expectedCount = ac1021Source
        ? ac1021Profile.size()
        : ac1021LineweightsSource ? ac1021LineweightsProfile.size()
        : ac1021TabletSource ? ac1021TabletProfile.size()
        : ac1021ColorwhSource ? ac1021ColorwhProfile.size()
        : ac1021TrueTypeSource ? ac1021TrueTypeProfile.size()
        : ac1021PlotScreeningSource ? ac1021PlotScreeningProfile.size()
        : mechanicalSource ? mechanicalProfile.size()
                           : titleBlockProfile.size();
    const bool xrecordSource = ac1021Source || mechanicalSource;
    if (xrecordSource
        && !m_dwgViewportXrecordsInspected)
        return true;

    for (std::size_t expectedIndex = 0u;
         expectedIndex < expectedCount; ++expectedIndex) {
        const ExpectedViewport& item = expected[expectedIndex];
        const dx_data::StandardDwgFrameKey key{
            cData->importGeneration, item.handle};
        const auto frame = cData->m_opaqueDwgSourceFrames.find(key);
        if (frame == cData->m_opaqueDwgSourceFrames.end()
            || frame->second.m_objectType != 34
            || !frame->second.m_isEntity
            || frame->second.m_handle != item.handle
            || frame->second.m_version != cData->sourceVersion
            || cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u) {
            if (m_debugDwgOutputQualification)
                std::cerr << "VIEWPORT source-frame identity failed: handle=0x"
                          << std::hex << item.handle << std::dec << '\n';
            return false;
        }

        const DRW_Viewport* viewport = nullptr;
        const dx_ifaceBlock* containingBlock = nullptr;
        std::size_t viewportCount = 0u;
        const auto findViewport = [&](const dx_ifaceBlock* block) {
            if (block == nullptr)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (entity == nullptr || entity->handle != item.handle)
                    continue;
                const auto* candidate =
                    dynamic_cast<const DRW_Viewport*>(entity);
                if (candidate == nullptr)
                    return false;
                viewport = candidate;
                containingBlock = block;
                ++viewportCount;
            }
            return true;
        };
        if (!findViewport(cData->mBlock))
            return false;
        for (const dx_ifaceBlock* block : cData->blocks)
            if (!findViewport(block))
                return false;
        if (viewportCount != 1u || viewport == nullptr
            || containingBlock == nullptr
            || viewport->space != DRW::PaperSpace
            || viewport->handle != item.handle) {
            if (m_debugDwgOutputQualification)
                std::cerr << "VIEWPORT typed identity failed: handle=0x"
                          << std::hex << item.handle << std::dec
                          << " count=" << viewportCount << " object="
                          << static_cast<const void*>(viewport)
                          << " container="
                          << static_cast<const void*>(containingBlock) << '\n';
            return false;
        }
        if (titleBlockSource && viewport->xDictHandle != 0u)
            return true;
        const auto projection = m_dwgViewportProjections.find(viewport);
        if (projection == m_dwgViewportProjections.end()
            || projection->second.first != item.status
            || projection->second.second != item.id) {
            if (m_debugDwgOutputQualification)
                std::cerr << "VIEWPORT projection mismatch: handle=0x"
                          << std::hex << item.handle << std::dec
                          << " expected=" << item.status << '/' << item.id
                          << " actual="
                          << (projection == m_dwgViewportProjections.end()
                                  ? -1 : projection->second.first)
                          << '/'
                          << (projection == m_dwgViewportProjections.end()
                                  ? -1 : projection->second.second) << '\n';
            return false;
        }

        const DRW_Layout* layout = nullptr;
        std::size_t layoutCount = 0u;
        for (const DRW_Layout& candidate : cData->layouts) {
            if (std::count(candidate.viewportHandles.begin(),
                           candidate.viewportHandles.end(), item.handle) == 0)
                continue;
            if (std::count(candidate.viewportHandles.begin(),
                           candidate.viewportHandles.end(), item.handle) != 1)
                return false;
            layout = &candidate;
            ++layoutCount;
        }
        if (layoutCount != 1u || layout == nullptr
            || layout->name != item.layoutName) {
            if (m_debugDwgOutputQualification)
                std::cerr << "VIEWPORT layout membership mismatch: handle=0x"
                          << std::hex << item.handle << std::dec
                          << " count=" << layoutCount << " actual="
                          << (layout == nullptr ? "<none>" : layout->name)
                          << " expected=" << item.layoutName << '\n';
            return false;
        }
        const std::uint32_t sourceOwner =
            layout->paperSpaceBlockRecordHandle.ref;
        const DRW_Block_Record* owner = nullptr;
        std::size_t ownerCount = 0u;
        for (const DRW_Block_Record& candidate : cData->blockRecords) {
            if (candidate.handle != sourceOwner)
                continue;
            owner = &candidate;
            ++ownerCount;
        }
        if (ownerCount != 1u || owner == nullptr
            || sourceOwner == 0u || sourceOwner == DRW::NoHandle
            || owner->layoutHandle != layout->handle
            || (viewport->parentHandle != 0u
                && viewport->parentHandle != DRW::NoHandle
                && viewport->parentHandle != sourceOwner)
            || (containingBlock != cData->mBlock
                && (layoutSymbolKey(containingBlock->name)
                        != layoutSymbolKey(owner->name)
                    || (containingBlock->parentHandle != 0u
                        && containingBlock->parentHandle != DRW::NoHandle
                        && containingBlock->parentHandle != sourceOwner))))
            return false;

        const bool fixedPaperSpace =
            asciiIdentifierEquals(owner->name, "*PAPER_SPACE");
        const std::uint32_t emittedOwner = fixedPaperSpace
            ? DRW::DxfPaperSpaceBlockRecordHandle
            : dxfW->getBlockRecordHandleToWrite(owner->name);
        const std::uint32_t emitted =
            dxfW->remapEntityHandle(item.handle);
        const char* section = containingBlock != cData->mBlock
                && !isFixedSpaceBlock(containingBlock)
            ? "BLOCKS" : "ENTITIES";
        if (emittedOwner == 0u || emittedOwner == DRW::NoHandle
            || emitted == 0u || emitted == DRW::NoHandle
            || dxfW->dxfWriteRecordHandleCount(emitted) != 1u
            || !dxfW->dxfWriteRecordHasIdentity(
                emitted, "VIEWPORT", section)
            || !dxfW->dxfWriteRecordHasOwner(emitted, emittedOwner)
            || !dxfW->dxfWriteSourceEntityHasIdentity(
                item.handle, emitted, "VIEWPORT", section, emittedOwner)
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedOwner, "BLOCK_RECORD", "TABLES")
            || !recordOpaqueDwgOutputQualification(item.handle))
        {
            if (m_debugDwgOutputQualification)
                std::cerr << "VIEWPORT emitted identity/owner proof failed: source=0x"
                          << std::hex << item.handle << " emitted=0x"
                          << emitted << " owner=0x" << emittedOwner << std::dec
                          << " section=" << section << '\n';
            return false;
        }
    }
    if (!xrecordSource)
        return m_dwgViewportXrecordOutputProofs.empty();
    if (m_dwgViewportXrecordOutputProofs.size() != 2u)
        return false;
    for (const auto& row : m_dwgViewportXrecordOutputProofs) {
        const std::uint32_t sourceHandle = row.first;
        const DwgViewportXrecordOutputProof& proof = row.second;
        const dx_data::StandardDwgFrameKey key{
            cData->importGeneration, sourceHandle};
        const auto source = cData->m_standardDwgObjectFrames.find(key);
        const auto* sourceRecord =
            source == cData->m_standardDwgObjectFrames.end()
                ? nullptr
                : dynamic_cast<const DRW_XRecord*>(
                    source->second.typedBaseline.get());
        if (source == cData->m_standardDwgObjectFrames.end()
            || source->second.raw.m_objectType != 79
            || source->second.raw.m_handle != sourceHandle
            || sourceRecord == nullptr
            || sourceRecord->parentHandle
                != proof.sourceExtensionDictionary
            || cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u
            || dxfW->remapHandle(sourceHandle) != proof.emitted
            || dxfW->dxfWriteRecordHandleCount(proof.emitted) != 1u
            || !dxfW->dxfWriteRecordHasIdentity(
                proof.emitted, "XRECORD", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(
                proof.emitted, proof.emittedExtensionDictionary)
            || !dxfW->dxfWriteRecordHasIdentity(
                proof.emittedExtensionDictionary, "DICTIONARY", "OBJECTS")
            || dxfW->remapHandle(proof.sourceExtensionDictionary)
                != proof.emittedExtensionDictionary
            || !dxfW->dxfWriteRecordHasOwner(
                proof.emittedExtensionDictionary,
                dxfW->remapEntityHandle(proof.sourceViewport)))
            return false;
        const OpaqueDwgOutputKey ownerKey{
            cData->importGeneration, proof.sourceExtensionDictionary};
        if (m_pendingOpaqueDwgOutputQualificationFrameIdentities.count(
                ownerKey) != 1u)
            return false;
        if (!recordOpaqueDwgOutputQualification(sourceHandle))
            return false;
    }
    return true;
}

bool dx_iface::validateHatchBoundaryGraph(const dx_data& data) {
    m_hatchGraphStats = {};
    m_hatchGraphFailure = ExtensionGraphFailure::None;
    m_hatchSourceHandles.clear();
    m_hatchTargets.clear();
    m_hatchOwnerAliases.clear();
    m_hatchOwnerBlocks.clear();
    m_preserveGraphSourceIdentities = false;
    const auto reject = [this](ExtensionGraphFailure reason = ExtensionGraphFailure::InvalidGraph) {
        if (m_hatchGraphFailure == ExtensionGraphFailure::None)
            m_hatchGraphFailure = reason;
        m_hatchSourceHandles.clear();
        m_hatchTargets.clear();
        m_hatchOwnerAliases.clear();
        m_hatchOwnerBlocks.clear();
        m_preserveGraphSourceIdentities = false;
        return false;
    };
    const auto sourceRecord = [this, &reject]() {
        if (m_hatchGraphStats.sourceRecords >= m_hatchGraphLimits.maxSourceRecords)
            return reject(ExtensionGraphFailure::SourceRecordLimit);
        ++m_hatchGraphStats.sourceRecords;
        return true;
    };
    const auto edge = [this, &reject]() {
        if (m_hatchGraphStats.examinedEdges >= m_hatchGraphLimits.maxEdges)
            return reject(ExtensionGraphFailure::EdgeLimit);
        ++m_hatchGraphStats.examinedEdges;
        return true;
    };
    // Never retain borrowed entity pointers after this preflight returns.
    struct Candidate {
        const DRW_Entity* entity{nullptr};
        std::string owner;
    };
    try {
        std::unordered_map<std::uint32_t, Candidate> selected;
        const auto select = [this, &selected, &reject](std::uint32_t handle) {
            if (handle == DRW::NoHandle)
                return reject();
            if (selected.count(handle) != 0)
                return true;
            if (m_hatchGraphStats.visitedNodes >= m_hatchGraphLimits.maxNodes)
                return reject(ExtensionGraphFailure::NodeLimit);
            if (m_hatchGraphStats.stagedHandles >= m_hatchGraphLimits.maxStagedHandles)
                return reject(ExtensionGraphFailure::StagedHandleLimit);
            selected.emplace(handle, Candidate{});
            m_hatchSourceHandles.push_back(handle);
            ++m_hatchGraphStats.visitedNodes;
            ++m_hatchGraphStats.stagedHandles;
            return true;
        };
        const auto inspectBlocks = [&data, &sourceRecord](const auto& inspect) {
            if (data.mBlock == nullptr || !sourceRecord() || !inspect(*data.mBlock, true))
                return false;
            for (const dx_ifaceBlock* block : data.blocks) {
                if (!sourceRecord() || block == nullptr || !inspect(*block, false))
                    return false;
            }
            return true;
        };
        const auto gather = [this, &sourceRecord, &edge, &select, &reject](
                                const dx_ifaceBlock& block, bool) {
            for (const DRW_Entity* entity : block.ent) {
                if (!sourceRecord() || entity == nullptr)
                    return reject();
                const auto* hatch = dynamic_cast<const DRW_Hatch*>(entity);
                if (hatch == nullptr
                    || (entity->eType != DRW::HATCH
                        && entity->eType != DRW::MPOLYGON))
                    continue;
                m_preserveGraphSourceIdentities = true;
                for (const auto& loop : hatch->looplist) {
                    if (!sourceRecord() || !loop)
                        return reject();
                    for (std::uint32_t handle : loop->m_boundaryHandles) {
                        if (!edge() || !select(hatch->handle) || !select(handle))
                            return false;
                    }
                }
            }
            return true;
        };
        if (!inspectBlocks(gather))
            return m_hatchGraphFailure == ExtensionGraphFailure::None ? reject() : false;
        if (selected.empty())
            return true; // Detached/no-reference HATCH and unrelated drawings.

        // Match the codec's source BLOCK_RECORD aliases and ASCII symbol key.
        // Explicit entity parentHandle wins over physical container/space.
        std::unordered_map<std::uint32_t, std::string> owners;
        std::unordered_map<std::string, std::uint32_t> ownerNames;
        std::unordered_set<std::string> emittedBlocks{"*MODEL_SPACE", "*PAPER_SPACE"};
        const auto ownerRecord = [&](std::uint32_t handle, const std::string& name) {
            if (handle == DRW::NoHandle || name.empty())
                return reject();
            const std::string key = layoutSymbolKey(name);
            const auto identity = owners.emplace(handle, key);
            const auto symbol = ownerNames.emplace(key, handle);
            if ((!identity.second && identity.first->second != key)
                || (!symbol.second && symbol.first->second != handle)
                || selected.count(handle) != 0)
                return reject();
            return true;
        };
        for (const DRW_Block_Record& record : data.blockRecords) {
            if (!sourceRecord() || !ownerRecord(record.handle, record.name))
                return false;
        }
        for (const dx_ifaceBlock* block : data.blocks) {
            if (!sourceRecord())
                return false;
            if (!isFixedSpaceBlock(block))
                emittedBlocks.insert(layoutSymbolKey(block->name));
            if (selected.count(block->handle) != 0
                || (block->parentHandle != DRW::NoHandle
                    && !ownerRecord(block->parentHandle, block->name)))
                return reject();
        }
        const auto otherIdentity = [&](std::uint32_t handle) {
            return sourceRecord() && (selected.count(handle) == 0 || reject());
        };
        const auto otherEntries = [&otherIdentity](const auto& entries) {
            for (const auto& entry : entries)
                if (!otherIdentity(entry.handle))
                    return false;
            return true;
        };
        if (!otherEntries(data.lineTypes) || !otherEntries(data.layers)
            || !otherEntries(data.dimStyles) || !otherEntries(data.VPorts)
            || !otherEntries(data.views) || !otherEntries(data.ucsList)
            || !otherEntries(data.textStyles) || !otherEntries(data.appIds)
            || !otherEntries(data.layouts) || !otherEntries(data.dictionaries)
            || !otherEntries(data.xRecords) || !otherEntries(data.materials)
            || !otherEntries(data.backgrounds) || !otherEntries(data.suns)
            || !otherEntries(data.rawBackgroundObjects)
            || !otherEntries(data.rawSunObjects)
            || !otherEntries(data.visualStyles) || !otherEntries(data.rawVisualStyleObjects)
            || !otherEntries(data.proxyObjects) || !otherEntries(data.rawProxyObjects)
            || !otherEntries(data.evaluationGraphs) || !otherEntries(data.acshHistoryObjects)
            || !otherEntries(data.dynamicBlockObjects)
            || (data.hasNamedObjectDictionary
                && !otherIdentity(data.namedObjectDictionary.handle)))
            return false;

        const auto inventory = [&](const dx_ifaceBlock& block, bool mainContainer) {
            for (const DRW_Entity* entity : block.ent) {
                if (!sourceRecord())
                    return false;
                const auto found = selected.find(entity->handle);
                if (found != selected.end()) {
                    Candidate& candidate = found->second;
                    if (candidate.entity != nullptr)
                        return reject(); // Duplicate identity or publication.
                    if (entity->parentHandle != DRW::NoHandle) {
                        const auto owner = owners.find(entity->parentHandle);
                        if (owner == owners.end() || emittedBlocks.count(owner->second) == 0)
                            return reject();
                        // A named BLOCK entity must be physically emitted in
                        // the same block whose BLOCK_RECORD it names. Merely
                        // matching another entity's explicit owner does not
                        // prove the enclosing BLOCK/ENDBLK pair is correct.
                        if (!mainContainer && !isFixedSpaceBlock(&block)
                            && owner->second != layoutSymbolKey(block.name))
                            return reject();
                        candidate.owner = owner->second;
                    } else if (!mainContainer && !isFixedSpaceBlock(&block)) {
                        candidate.owner = layoutSymbolKey(block.name);
                    } else {
                        candidate.owner = entity->space == DRW::PaperSpace
                            ? "*PAPER_SPACE" : "*MODEL_SPACE";
                    }
                    candidate.entity = entity;
                }
                // Children/terminators are not independently dispatched top-
                // level HATCH boundaries. Also catch collisions with parents.
                if (const auto* polyline = dynamic_cast<const DRW_Polyline*>(entity)) {
                    for (const auto& vertex : polyline->vertlist)
                        if (!vertex || !otherIdentity(vertex->handle))
                            return reject();
                    if (!otherIdentity(polyline->dwgSeqEndHandle()))
                        return false;
                }
                if (const auto* insert = dynamic_cast<const DRW_Insert*>(entity)) {
                    for (const auto& attribute : insert->attlist)
                        if (!attribute || !otherIdentity(attribute->handle))
                            return reject();
                    if (!otherIdentity(insert->seqendH.ref))
                        return false;
                }
            }
            return true;
        };
        if (!inspectBlocks(inventory))
            return m_hatchGraphFailure == ExtensionGraphFailure::None ? reject() : false;
        for (const auto& entry : selected) {
            if (entry.second.entity == nullptr)
                return reject();
            const auto* hatch = dynamic_cast<const DRW_Hatch*>(entry.second.entity);
            if (hatch == nullptr
                || (hatch->eType != DRW::HATCH
                    && hatch->eType != DRW::MPOLYGON))
                continue;
            for (const auto& loop : hatch->looplist) {
                if (!sourceRecord())
                    return false;
                for (std::uint32_t handle : loop->m_boundaryHandles) {
                    const auto target = selected.find(handle);
                    if (target == selected.end() || target->second.entity == nullptr
                        || target->second.owner != entry.second.owner
                        || target->second.entity == hatch)
                        return reject();
                }
            }
        }
        for (const auto& entry : selected) {
            const DRW_Entity& entity = *entry.second.entity;
            HatchPublication target;
            target.type = entity.eType;
            target.owner = entry.second.owner;
            m_hatchTargets.emplace(entry.first, std::move(target));
            if (entity.parentHandle != DRW::NoHandle)
                m_hatchOwnerAliases.emplace(entity.parentHandle, entry.second.owner);
            if (entry.second.owner != "*MODEL_SPACE"
                && entry.second.owner != "*PAPER_SPACE")
                m_hatchOwnerBlocks.emplace(entry.second.owner, false);
        }
        return true;
    } catch (...) {
        return reject();
    }
}

void dx_iface::failHatchPublication() noexcept {
    m_hatchPlanningFailed = true;
    if (m_hatchGraphFailure == ExtensionGraphFailure::None)
        m_hatchGraphFailure = ExtensionGraphFailure::InvalidGraph;
}

bool dx_iface::validateDxfBlockRecordInsertReferences(
        bool outputReady) const noexcept {
    try {
        if (cData == nullptr || dxfW == nullptr)
            return false;
        struct Reference {
            std::uint32_t handle{0u};
            const DRW_Block_Record* record{nullptr};
            const DRW_Insert* insert{nullptr};
            const dx_ifaceBlock* container{nullptr};
            std::size_t matches{0u};
        };
        const auto validHandle = [](std::uint32_t handle) noexcept {
            return handle != 0u && handle != DRW::NoHandle;
        };
        std::size_t expectedReferenceCount = 0u;
        for (const DRW_Block_Record& record : cData->blockRecords) {
            if (record.insertHandles.empty())
                continue;
            if (record.name.empty() || record.name.size() > 255u
                || record.insertHandles.size()
                    > DRW::kMaxDxfBlockRecordInsertHandles
                || expectedReferenceCount
                    > DRW::kMaxDxfBlockRecordInsertHandles
                        - record.insertHandles.size())
                return false;
            expectedReferenceCount += record.insertHandles.size();
        }
        if (expectedReferenceCount == 0u)
            return true;
        if (cData->blockRecords.size() > DRW::kMaxDxfTypedTableRecords)
            return false;
        std::vector<const DRW_Block_Record*> recordsByHandle;
        if (!DRW::reserve(recordsByHandle,
                          static_cast<int>(cData->blockRecords.size())))
            return false;
        for (const DRW_Block_Record& record : cData->blockRecords)
            if (validHandle(record.handle))
                recordsByHandle.push_back(&record);
        std::sort(recordsByHandle.begin(), recordsByHandle.end(),
                  [](const DRW_Block_Record* left,
                     const DRW_Block_Record* right) {
                      return left->handle < right->handle;
                  });
        using NamedRecord = std::pair<std::string, const DRW_Block_Record*>;
        const std::size_t recordIndexBytesPerEntry =
            sizeof(const DRW_Block_Record*) + sizeof(NamedRecord);
        if (cData->blockRecords.size()
            > DRW::kMaxDxfTypedTableRetainedBytes
                / recordIndexBytesPerEntry)
            return false;
        const std::size_t recordIndexBytes =
            cData->blockRecords.size() * recordIndexBytesPerEntry;
        std::size_t nameBytes = 0u;
        std::vector<NamedRecord> recordsByName;
        if (!DRW::reserve(recordsByName,
                          static_cast<int>(cData->blockRecords.size())))
            return false;
        for (const DRW_Block_Record& record : cData->blockRecords) {
            if (record.name.size() > 255u)
                return false;
            std::string key = layoutSymbolKey(record.name);
            if (!key.empty()) {
                if (key.size() > DRW::kMaxDxfTypedTableRetainedBytes
                        - recordIndexBytes - nameBytes)
                    return false;
                nameBytes += key.size();
                recordsByName.emplace_back(std::move(key), &record);
            }
        }
        std::sort(recordsByName.begin(), recordsByName.end(),
                  [](const NamedRecord& left, const NamedRecord& right) {
                      return left.first < right.first;
                  });
        if (cData->blocks.size() > DRW::kMaxDxfTypedTableRecords)
            return false;
        const std::size_t blockIndexBytes =
            cData->blocks.size() * sizeof(const dx_ifaceBlock*);
        if (blockIndexBytes
            > DRW::kMaxDxfTypedTableRetainedBytes
                - recordIndexBytes - nameBytes)
            return false;
        std::vector<const dx_ifaceBlock*> blocksByParent;
        if (!DRW::reserve(blocksByParent,
                          static_cast<int>(cData->blocks.size())))
            return false;
        for (const dx_ifaceBlock* block : cData->blocks)
            if (block != nullptr)
                blocksByParent.push_back(block);
        std::sort(blocksByParent.begin(), blocksByParent.end(),
                  [](const dx_ifaceBlock* left, const dx_ifaceBlock* right) {
                      return left->parentHandle < right->parentHandle;
                  });
        const std::size_t indexedBytes =
            recordIndexBytes + nameBytes + blockIndexBytes;
        const std::size_t remainingBytes =
            DRW::kMaxDxfTypedTableRetainedBytes - indexedBytes;
        if (expectedReferenceCount > remainingBytes / sizeof(Reference))
            return false;
        const auto recordForHandle = [&recordsByHandle](
                std::uint32_t handle, const DRW_Block_Record*& out) {
            out = nullptr;
            const auto found = std::lower_bound(
                recordsByHandle.begin(), recordsByHandle.end(), handle,
                [](const DRW_Block_Record* record, std::uint32_t value) {
                    return record->handle < value;
                });
            if (found == recordsByHandle.end() || (*found)->handle != handle
                || ((found + 1) != recordsByHandle.end()
                    && (*(found + 1))->handle == handle))
                return false;
            out = *found;
            return true;
        };
        const auto uniqueBlockRecord = [&recordsByName, &recordForHandle](
                std::uint32_t handle, std::string_view name,
                const DRW_Block_Record*& out) {
            const std::string key = layoutSymbolKey(std::string(name));
            out = nullptr;
            if (key.empty() || !recordForHandle(handle, out))
                return false;
            const auto named = std::lower_bound(
                recordsByName.begin(), recordsByName.end(), key,
                [](const NamedRecord& record, const std::string& value) {
                    return record.first < value;
                });
            if (named == recordsByName.end() || named->first != key
                || named->second != out)
                return false;
            return (named + 1) == recordsByName.end()
                || (named + 1)->first != key;
        };
        const auto blockForRecord = [&blocksByParent](
                std::uint32_t handle, const dx_ifaceBlock*& out) {
            out = nullptr;
            const auto found = std::lower_bound(
                blocksByParent.begin(), blocksByParent.end(), handle,
                [](const dx_ifaceBlock* block, std::uint32_t value) {
                    return block->parentHandle < value;
                });
            if (found == blocksByParent.end()
                || (*found)->parentHandle != handle
                || ((found + 1) != blocksByParent.end()
                    && (*(found + 1))->parentHandle == handle))
                return false;
            out = *found;
            return true;
        };
        const auto sourceFixedOwner = [&validHandle, &uniqueBlockRecord,
                                       &recordsByHandle](
                const DRW_Entity& entity, std::string_view fixedName) {
            const std::uint32_t fixedHandle = fixedName == "*PAPER_SPACE"
                ? DRW::DxfPaperSpaceBlockRecordHandle
                : DRW::DxfModelSpaceBlockRecordHandle;
            const DRW::Space fixedSpace = fixedName == "*PAPER_SPACE"
                ? DRW::PaperSpace : DRW::ModelSpace;
            if (entity.parentHandle == DRW::NoHandle)
                return entity.space == fixedSpace;
            if (!validHandle(entity.parentHandle))
                return false;
            const DRW_Block_Record* owner = nullptr;
            if (uniqueBlockRecord(entity.parentHandle, fixedName, owner))
                return true;
            const auto found = std::lower_bound(
                recordsByHandle.begin(), recordsByHandle.end(),
                entity.parentHandle,
                [](const DRW_Block_Record* record, std::uint32_t handle) {
                    return record->handle < handle;
                });
            return (found == recordsByHandle.end()
                    || (*found)->handle != entity.parentHandle)
                && entity.parentHandle == fixedHandle;
        };
        std::vector<Reference> references;
        if (!DRW::reserve(references,
                          static_cast<int>(expectedReferenceCount)))
            return false;
        for (const DRW_Block_Record& record : cData->blockRecords) {
            if (record.insertHandles.empty())
                continue;
            if (!validHandle(record.handle)
                || record.insertHandles.size()
                    > DRW::kMaxDxfBlockRecordInsertHandles
                || dxfW->getVersion() <= DRW::AC1014
                || layoutSymbolKey(record.name).empty())
                return false;
            const DRW_Block_Record* uniqueRecord = nullptr;
            if (!uniqueBlockRecord(record.handle, record.name, uniqueRecord)
                || uniqueRecord != &record)
                return false;

            // The adapter does not serialize BLKREFS on implicit fixed-space
            // records, so refuse rather than silently dropping those edges.
            const std::string recordName = layoutSymbolKey(record.name);
            if (recordName == "*MODEL_SPACE" || recordName == "*PAPER_SPACE")
                return false;

            const dx_ifaceBlock* definition = nullptr;
            if (!blockForRecord(record.handle, definition)
                || definition == nullptr
                || isFixedSpaceBlock(definition)
                || !dx_block_membership::equal(definition->name, record.name)
                || !validHandle(definition->handle)
                || !definition->hasEndBlockData
                || !validHandle(definition->endBlockData.handle)
                || definition->endBlockData.parentHandle != record.handle)
                return false;
            for (const std::uint32_t sourceHandle : record.insertHandles) {
                if (!validHandle(sourceHandle))
                    return false;
                references.push_back({sourceHandle, &record, nullptr, nullptr,
                                      0u});
            }
        }
        if (references.empty())
            return true;
        std::sort(references.begin(), references.end(),
                  [](const Reference& left, const Reference& right) {
                      return left.handle < right.handle;
                  });
        for (std::size_t i = 1u; i < references.size(); ++i)
            if (references[i - 1u].handle == references[i].handle)
                return false;

        const auto inspect = [&references](const dx_ifaceBlock* block) {
            if (block == nullptr)
                return;
            for (const DRW_Entity* entity : block->ent) {
                if (entity == nullptr)
                    continue;
                const auto found = std::lower_bound(
                    references.begin(), references.end(), entity->handle,
                    [](const Reference& reference, std::uint32_t handle) {
                        return reference.handle < handle;
                    });
                if (found == references.end() || found->handle != entity->handle)
                    continue;
                ++found->matches;
                found->insert = dynamic_cast<const DRW_Insert*>(entity);
                found->container = block;
            }
        };
        inspect(cData->mBlock);
        for (const dx_ifaceBlock* block : cData->blocks)
            inspect(block);

        for (const Reference& reference : references) {
            const DRW_Block_Record& record = *reference.record;
            const DRW_Insert* insert = reference.insert;
            const dx_ifaceBlock* container = reference.container;
            if (reference.matches != 1u || insert == nullptr
                || container == nullptr
                || !dx_block_membership::equal(insert->name, record.name))
                return false;

            std::string section;
            std::uint32_t outputOwner = 0u;
            if (container == cData->mBlock
                || isFixedSpaceBlock(container)) {
                const std::string expectedName =
                    insert->space == DRW::PaperSpace
                        ? "*PAPER_SPACE" : "*MODEL_SPACE";
                if (container != cData->mBlock
                    && layoutSymbolKey(container->name) != expectedName)
                    return false;
                if (!sourceFixedOwner(*insert, expectedName))
                    return false;
                section = "ENTITIES";
                outputOwner = expectedName == "*PAPER_SPACE"
                    ? DRW::DxfPaperSpaceBlockRecordHandle
                    : DRW::DxfModelSpaceBlockRecordHandle;
            } else {
                if (!validHandle(container->parentHandle)
                    || insert->parentHandle != container->parentHandle)
                    return false;
                const DRW_Block_Record* sourceOwner = nullptr;
                if (!uniqueBlockRecord(container->parentHandle,
                                       container->name, sourceOwner)
                    || sourceOwner->handle != container->parentHandle)
                    return false;
                section = "BLOCKS";
                outputOwner = outputReady
                    ? dxfW->getBlockRecordHandleToWrite(container->name) : 0u;
            }
            if (outputReady && !validHandle(outputOwner))
                return false;
            if (outputReady) {
                const std::uint32_t emittedInsert =
                    dxfW->remapEntityHandle(reference.handle);
                if (!validHandle(emittedInsert)
                    || dxfW->dxfWriteRecordHandleCount(emittedInsert) != 1u
                    || !dxfW->dxfWriteRecordHasIdentity(
                        emittedInsert, "INSERT", section.c_str())
                    || !dxfW->dxfWriteRecordHasOwner(
                        emittedInsert, outputOwner)
                    || !dxfW->dxfWriteSourceEntityHasIdentity(
                        reference.handle, emittedInsert, "INSERT",
                        section.c_str(), outputOwner))
                    return false;
            }
        }

        if (outputReady) {
            for (const DRW_Block_Record& record : cData->blockRecords) {
                if (record.insertHandles.empty())
                    continue;
                const dx_ifaceBlock* definition = nullptr;
                if (!blockForRecord(record.handle, definition))
                    return false;
                const std::uint32_t emittedBlockRecord =
                    dxfW->getBlockRecordHandleToWrite(record.name);
                const std::uint32_t emittedBegin = definition == nullptr
                    ? 0u : dxfW->remapEntityHandle(definition->handle);
                const std::uint32_t emittedEnd = definition == nullptr
                    ? 0u : dxfW->remapEntityHandle(
                          definition->endBlockData.handle);
                if (!validHandle(emittedBlockRecord)
                    || dxfW->dxfWriteRecordHandleCount(emittedBlockRecord) != 1u
                    || !dxfW->dxfWriteRecordHasIdentity(
                        emittedBlockRecord, "BLOCK_RECORD", "TABLES")
                    || !dxfW->dxfWriteRecordHasOwner(emittedBlockRecord, 1u)
                    || !validHandle(emittedBegin) || !validHandle(emittedEnd)
                    || !dxfW->dxfWriteSourceEntityHasIdentity(
                        definition->handle, emittedBegin, "BLOCK", "BLOCKS",
                        emittedBlockRecord)
                    || !dxfW->dxfWriteSourceEntityHasIdentity(
                        definition->endBlockData.handle, emittedEnd, "ENDBLK",
                        "BLOCKS", emittedBlockRecord))
                    return false;
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

void dx_iface::recordHatchBlockPublication(const std::string& name, bool written) {
    if (m_hatchOwnerBlocks.empty())
        return;
    const auto block = m_hatchOwnerBlocks.find(layoutSymbolKey(name));
    if (block == m_hatchOwnerBlocks.end())
        return;
    if (!written || block->second)
        failHatchPublication();
    else
        block->second = true;
}
