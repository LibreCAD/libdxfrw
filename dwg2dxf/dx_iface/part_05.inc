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

bool dx_iface::validateVisualStyleReferences(const dx_data& data,
                                              DRW::Version targetVersion,
                                              const char** failure) const {
    const auto reject = [failure](const char* reason) {
        if (failure != nullptr)
            *failure = reason;
        return false;
    };
    if (failure != nullptr)
        *failure = nullptr;
    const bool typedDwgVisualStyleRoute =
        data.sourceFormat == dx_source_format::DWG
        && targetVersion == data.sourceVersion
        && data.hasCompleteDwgVisualStyleSourceProfile();
    if (!data.headerC.canWriteDxfVisualStyleReferences(targetVersion))
        return reject("HEADER VisualStyle hard pointer is malformed or unavailable for the target version");
    const auto isVisualStyleKey = [](const std::string& name) {
        static constexpr char expected[] = "ACAD_VISUALSTYLE";
        if (name.size() != sizeof(expected) - 1u)
            return false;
        for (std::size_t i = 0; i < name.size(); ++i) {
            char character = name[i];
            if (character >= 'a' && character <= 'z')
                character = static_cast<char>(character - 'a' + 'A');
            if (character != expected[i])
                return false;
        }
        return true;
    };

    bool hasVisualStyleReference = false;
    if(!visitDxfFullStyles(data,[&](DxfCommonReferenceSource&&){hasVisualStyleReference=true;return true;}))
        return reject("common VisualStyle carrier target is missing or ambiguous");
    for (const char* name : dxfHeaderVisualStyleReferenceNames) {
        std::uint32_t handle = 0;
        bool present = false;
        if (!data.headerC.getDxfVisualStyleReferenceHandle(
                name, handle, present))
            return reject("HEADER VisualStyle hard pointer is ambiguous or malformed");
        hasVisualStyleReference |= present && handle != 0;
    }
    for (const DRW_Vport& vport : data.VPorts)
        hasVisualStyleReference |= vport.visualStyleHandle != 0;
    for (const DRW_View& view : data.views)
        hasVisualStyleReference |= view.m_visualStyleHandle != 0;
    for (const DRW_Layout& layout : data.layouts)
        hasVisualStyleReference |= layout.shadePlotMode == 4
            && layout.shadePlotHandle.ref != 0;
    const auto hasViewportReference = [&hasVisualStyleReference](
                                          const std::list<DRW_Entity*>& entities) {
        for (const DRW_Entity* entity : entities) {
            const auto* viewport = dynamic_cast<const DRW_Viewport*>(entity);
            if (viewport != nullptr
                && (viewport->visualStyleHandle != 0
                    || (viewport->shadePlotMode == 4
                        && viewport->shadePlotHandle != 0)))
                hasVisualStyleReference = true;
        }
    };
    if (data.mBlock != nullptr)
        hasViewportReference(data.mBlock->ent);
    for (const dx_ifaceBlock* block : data.blocks) {
        if (block != nullptr)
            hasViewportReference(block->ent);
    }

    if (!data.hasNamedObjectDictionary) {
        if (!data.visualStyles.empty() || !data.rawVisualStyleObjects.empty()
            || hasVisualStyleReference)
            return reject("VISUALSTYLE data or code-348 edge has no NOD root");
        return true;
    }

    const DRW_Dictionary* styleDictionary = nullptr;
    std::size_t styleDictionaryRootEntries = 0;
    for (const DRW_Dictionary::Entry& entry :
         data.namedObjectDictionary.m_entries) {
        if (!isVisualStyleKey(entry.m_name))
            continue;
        ++styleDictionaryRootEntries;
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle != entry.m_handle)
                continue;
            if (styleDictionary != nullptr)
                return reject("ACAD_VISUALSTYLE root target is ambiguous");
            styleDictionary = &dictionary;
        }
    }
    if (styleDictionaryRootEntries == 0) {
        if (!data.visualStyles.empty() || !data.rawVisualStyleObjects.empty()
            || hasVisualStyleReference)
            return reject("VISUALSTYLE data or code-348 edge is not rooted");
        return true;
    }
    if (styleDictionaryRootEntries != 1u || styleDictionary == nullptr
        || styleDictionary->parentHandle
            != data.namedObjectDictionary.handle
        || std::find(m_extensionDictionaryHandles.begin(),
                     m_extensionDictionaryHandles.end(),
                     styleDictionary->handle)
            == m_extensionDictionaryHandles.end())
        return reject("ACAD_VISUALSTYLE dictionary is missing or not closed");

    std::unordered_set<std::uint32_t> rootedStyleHandles;
    for (const DRW_Dictionary::Entry& entry : styleDictionary->m_entries) {
        std::size_t typedMatches = 0;
        const DRW_VisualStyle* style = nullptr;
        for (const DRW_VisualStyle& candidate : data.visualStyles) {
            if (candidate.handle != entry.m_handle)
                continue;
            style = &candidate;
            ++typedMatches;
        }
        std::size_t rawMatches = 0;
        for (const DRW_RawDxfObject& candidate : data.rawVisualStyleObjects) {
            if (candidate.handle == entry.m_handle
                && candidate.name == "VISUALSTYLE"
                && candidate.parentHandle == styleDictionary->handle)
                ++rawMatches;
        }
        if (typedMatches != 1u
            || (typedDwgVisualStyleRoute ? rawMatches != 0u
                                         : rawMatches != 1u)
            || style == nullptr
            || style->parentHandle != styleDictionary->handle
            || !rootedStyleHandles.insert(entry.m_handle).second
            || std::find(m_extensionVisualStyleHandles.begin(),
                         m_extensionVisualStyleHandles.end(), entry.m_handle)
                == m_extensionVisualStyleHandles.end())
            return reject("ACAD_VISUALSTYLE entry is not a unique closed style");
    }
    if (rootedStyleHandles.size() != data.visualStyles.size()
        || (typedDwgVisualStyleRoute
            ? !data.rawVisualStyleObjects.empty()
            : rootedStyleHandles.size() != data.rawVisualStyleObjects.size()))
        return reject("unrooted or unmatched VISUALSTYLE carrier remains");

    const auto targetIsRooted = [&rootedStyleHandles](std::uint32_t handle) {
        return handle == 0 || rootedStyleHandles.count(handle) != 0;
    };
    for (const char* name : dxfHeaderVisualStyleReferenceNames) {
        std::uint32_t handle = 0;
        bool present = false;
        if (!data.headerC.getDxfVisualStyleReferenceHandle(
                name, handle, present)
            || (present && !targetIsRooted(handle)))
            return reject("HEADER VisualStyle target is missing or wrongly typed");
    }
    for (const DRW_Vport& vport : data.VPorts) {
        if (!targetIsRooted(vport.visualStyleHandle))
            return reject("VPORT code-348 target is missing or wrongly typed");
    }
    for (const DRW_View& view : data.views) {
        if (!targetIsRooted(view.m_visualStyleHandle))
            return reject("VIEW code-348 target is missing or wrongly typed");
    }
    for (const DRW_Layout& layout : data.layouts) {
        if (layout.shadePlotMode == 4
            && !targetIsRooted(layout.shadePlotHandle.ref))
            return reject("LAYOUT mode 4 code-333 target is missing or wrongly typed");
    }
    const auto validateViewportTargets = [&targetIsRooted](
                                             const std::list<DRW_Entity*>& entities) {
        for (const DRW_Entity* entity : entities) {
            const auto* viewport = dynamic_cast<const DRW_Viewport*>(entity);
            if (viewport != nullptr
                && (!targetIsRooted(viewport->visualStyleHandle)
                    || (viewport->shadePlotMode == 4
                        && !targetIsRooted(viewport->shadePlotHandle))))
                return false;
        }
        return true;
    };
    if ((data.mBlock != nullptr
         && !validateViewportTargets(data.mBlock->ent)))
        return reject("VIEWPORT code-348 target is missing or wrongly typed");
    for (const dx_ifaceBlock* block : data.blocks) {
        if (block != nullptr && !validateViewportTargets(block->ent))
            return reject("VIEWPORT code-348 target is missing or wrongly typed");
    }
    if(!visitDxfFullStyles(data,[&](DxfCommonReferenceSource&& source){return targetIsRooted(source.target);}))
        return reject("common VisualStyle carrier is not a rooted VISUALSTYLE");
    return true;
}

namespace {
constexpr std::array<std::uint32_t, 3> ac1024DwgRenderHandles{{0x237u, 0x1CCu, 0x256u}};
constexpr std::array<std::size_t, 3> ac1024DwgRenderBodySizes{{26u, 413u, 292u}};
constexpr std::array<std::uint32_t, 2> ac1024AerialMLeaderHandles{{0x148u, 0x157u}};

template<class Records>
const typename Records::value_type* uniqueDwgSourceRecord(const Records& records,
                                                          std::uint32_t handle) {
    const typename Records::value_type* found = nullptr;
    for (const auto& record : records) {
        if (record.handle != handle) continue;
        if (found != nullptr) return nullptr;
        found = &record;
    }
    return found;
}

bool hasAc1024DwgRootMember(const dx_data& data, const char* name, std::uint32_t handle) {
    if (!data.hasNamedObjectDictionary || data.namedObjectDictionary.handle != 0xCu
        || data.namedObjectDictionary.hardOwner != 0
        || !data.namedObjectDictionary.hasCompleteDwgEntries()
        || !data.hasCompleteDwgDictionaryEntry(0xCu, name, handle))
        return false;
    const auto& entries = data.namedObjectDictionary.m_entries;
    return std::count_if(entries.begin(), entries.end(), [&](const auto& entry) {
            return entry.m_handle == handle || asciiIdentifierEquals(entry.m_name, name);
        }) == 1
        && std::any_of(entries.begin(), entries.end(), [&](const auto& entry) {
            return entry.m_name == name && entry.m_handle == handle;
        });
}
} // namespace

const DRW_UnsupportedObject* dx_iface::boundDwgClassObject(
        const dx_data& data, std::uint32_t handle, const DwgClassObjectPublication& receipt,
        DRW_Class* outputClass, DRW::Version expectedVersion) const {
    const auto generation = data.importGeneration;
    const auto& pub = receipt.publication;
    if (data.sourceFormat != dx_source_format::DWG || data.sourceVersion != expectedVersion
        || generation == 0u
        || receipt.generation != generation || receipt.attempt == 0u
        || !data.dwgReadOutcome.operationSucceeded || data.dwgReadOutcome.opaqueSourceCaptureFailed)
        return nullptr;
    const dx_data::StandardDwgFrameKey key{generation, handle};
    const auto rawFrame = data.m_opaqueDwgSourceFrames.find(key);
    if (rawFrame == data.m_opaqueDwgSourceFrames.end()
        || data.m_opaqueDwgSourceFrameIdentities.count(key) != 1u)
        return nullptr;
    const auto& raw = rawFrame->second;
    const auto type = raw.m_objectType;
    if (pub.m_version != raw.m_version || pub.m_handle != handle || pub.m_handle != raw.m_handle
        || !pub.m_hasSourceLocation || pub.m_sourceOffset != raw.m_objectOffset
        || (pub.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile
            && pub.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer)
        || pub.m_encodedType != type || pub.m_resolvedType != type || pub.m_isEntity
        || !pub.m_isCustomClass || !pub.m_classStreamOrdinal
        || pub.m_carrier != DRW_DwgFramePublication::Carrier::TypedAndRaw
        || pub.m_recordName != raw.m_recordName || pub.m_className != raw.m_className
        || pub.m_commonLinkEvidence != raw.m_commonLinkEvidence
        || pub.m_commonHandleDataValidated != raw.m_commonHandleDataValidated
        || pub.m_parentHandle != raw.m_parentHandle || pub.m_reactorHandles != raw.m_reactorHandles
        || pub.m_numReactors != raw.m_numReactors || pub.m_xDictFlag != raw.m_xDictFlag
        || pub.m_xDictHandle != raw.m_xDictHandle)
        return nullptr;

    const auto classIt = data.m_classEvidenceImports.find(generation);
    if (classIt == data.m_classEvidenceImports.end())
        return nullptr;
    const auto& table = classIt->second;
    const auto& outcome = data.dwgReadOutcome;
    const auto ordinal = *pub.m_classStreamOrdinal;
    if (!table.closed || table.result.state != dx_class_evidence::State::Joined
        || table.result.version != expectedVersion || table.result.generation != generation
        || table.result.attempt != receipt.attempt || !table.rows
        || ordinal >= table.rows->entries.size()
        || table.codePage != outcome.sourceCodePageId
        || table.codePagePresent != outcome.sourceCodePageFieldPresent
        || table.codePageRecognized != outcome.sourceCodePageRecognized)
        return nullptr;
    const auto& rows = *table.rows;
    const auto& row = rows.entries[static_cast<std::size_t>(ordinal)];
    if (row.ordinal != ordinal || row.number != type
        || row.state != DRW_DwgClassCoverageState::Published
        || row.reason != DRW_DwgClassCoverageReason::NoReason
        || row.descriptor < 0 || !row.data.m_present || !row.strings.m_present
        || row.proxy != raw.m_classProxyFlag || row.wasProxy != 0 || raw.m_classWasProxy
        || row.itemClass != raw.m_classEntityFlagRaw || row.entity != 0
        || row.version != raw.m_classDwgVersion || row.maintenance != raw.m_classMaintenanceVersion
        || row.unknown1 != raw.m_classUnknown1 || row.unknown2 != raw.m_classUnknown2
        || rows.name(row, 0u) != raw.m_classAppName || rows.name(row, 1u) != raw.m_className
        || rows.name(row, 2u) != raw.m_recordName
        || std::count_if(rows.entries.begin(), rows.entries.end(), [&](const auto& candidate) {
            return candidate.number == type || rows.name(candidate, 1u) == raw.m_className
                || rows.name(candidate, 2u) == raw.m_recordName;
        }) != 1)
        return nullptr;

    if (outputClass != nullptr) {
        DRW_Class selected;
        selected.recName = raw.m_recordName;
        selected.className = raw.m_className;
        selected.appName = raw.m_classAppName;
        selected.proxyFlag = row.proxy;
        selected.wasaProxyFlag = row.wasProxy;
        selected.entityFlag = row.entity;
        *outputClass = std::move(selected);
    }
    return &raw;
}

const DRW_UnsupportedObject* dx_iface::boundAc1024DwgClassObject(
        const dx_data& data, std::uint32_t handle, const DwgClassObjectPublication& receipt,
        DRW_Class* outputClass) const {
    return boundDwgClassObject(data, handle, receipt, outputClass, DRW::AC1024);
}

const DRW_UnsupportedObject* dx_iface::boundAc1024DwgRenderClass(
        const dx_data& data, std::size_t index, DRW_Class* outputClass) const {
    if (m_dwgRenderReadOwner != &data || m_dwgRenderBodyBaselines.at(index).empty())
        return nullptr;
    const auto& receipt = m_dwgRenderPublications.at(index);
    const auto& pub = receipt.publication;
    const auto generation = data.importGeneration;
    for (const auto& other : m_dwgRenderPublications) {
        if (&other == &receipt || other.attempt == 0u) continue;
        const auto& location = other.publication;
        if (other.generation != generation || other.attempt != receipt.attempt
            || location.m_sourceMapOrdinal == pub.m_sourceMapOrdinal
            || (location.m_sourceOffsetSpace == pub.m_sourceOffsetSpace
                && location.m_sourceOffset == pub.m_sourceOffset))
            return nullptr;
    }
    const auto* raw = boundAc1024DwgClassObject(data, ac1024DwgRenderHandles.at(index),
        receipt, outputClass);
    return raw && m_dwgRenderBodyBaselines.at(index) == raw->m_rawBytes ? raw : nullptr;
}

const DRW_UnsupportedObject* dx_iface::boundAc1024DwgStandardObject(
        const dx_data& data, const DRW_TableEntry& live, int objectType) const {
    const auto generation = data.importGeneration;
    const dx_data::StandardDwgFrameKey key{generation, live.handle};
    const auto iter = data.m_standardDwgObjectFrames.find(key);
    if (iter == data.m_standardDwgObjectFrames.end()
        || data.m_opaqueDwgSourceFrameIdentities.count(key) != 1u)
        return nullptr;
    const auto& frame = iter->second;
    const auto& pub = frame.publication;
    const auto ordinal = data.m_standardDwgObjectOrdinals.find({generation, pub.m_sourceMapOrdinal});
    const auto location = data.m_standardDwgObjectLocations.find(
        {generation, {pub.m_sourceOffsetSpace, pub.m_sourceOffset}});
    if (frame.generation != generation || !frame.publicationSeen || !frame.sourceProfileBound
        || !frame.payloadMatched || frame.opaquePayload || !frame.typedBaseline
        || !frame.hasNoObservedTextDecodeIssues() || !pub.m_hasSourceLocation
        || ordinal == data.m_standardDwgObjectOrdinals.end() || ordinal->second != live.handle
        || location == data.m_standardDwgObjectLocations.end() || location->second != live.handle
        || !standardDwgModelsEqual(*frame.typedBaseline, live, DRW::AC1024, objectType))
        return nullptr;
    return &frame.raw;
}

const DRW_UnsupportedObject* dx_iface::boundAc1024DwgRenderCompanion(
        const dx_data& data, const DRW_TableEntry& live, int objectType) const {
    const auto* raw = boundAc1024DwgStandardObject(data, live, objectType);
    if (raw == nullptr) return nullptr;
    const auto& pub = data.m_standardDwgObjectFrames.at({data.importGeneration, live.handle}).publication;
    for (const auto& receipt : m_dwgRenderPublications) {
        if (receipt.attempt == 0u) continue;
        const auto& other = receipt.publication;
        if (other.m_sourceMapOrdinal == pub.m_sourceMapOrdinal
            || (other.m_sourceOffsetSpace == pub.m_sourceOffsetSpace
                && other.m_sourceOffset == pub.m_sourceOffset))
            return nullptr;
    }
    return raw;
}

bool dx_iface::hasQualifiedAc1024DwgRenderGlobal(const dx_data& data,
                                                DRW_Class* outputClass) const noexcept {
    try {
        if (!hasAc1024DwgRootMember(data, "ACAD_RENDER_GLOBAL", 0x237u)
            || !data.hasCompleteDwgDictionaryEntry(0x251u, "ADSK_XREC_RENDERGLOBALINFO", 0x252u))
            return false;
        const auto* global = uniqueDwgSourceRecord(data.renderSettings, 0x237u);
        const auto* dictionary = uniqueDwgSourceRecord(data.dictionaries, 0x251u);
        const auto* xrecord = uniqueDwgSourceRecord(data.xRecords, 0x252u);
        if (!global || !dictionary || !xrecord) return false;
        DRW_Class sourceClass;
        const auto* rawGlobal = boundAc1024DwgRenderClass(data, 0u, outputClass ? &sourceClass : nullptr);
        const auto* rawDictionary = boundAc1024DwgRenderCompanion(data, *dictionary, dwgObjType::DICTIONARY);
        const auto* rawXrecord = boundAc1024DwgRenderCompanion(data, *xrecord, dwgObjType::XRECORD);
        if (!rawGlobal || !rawDictionary || !rawXrecord
            || !dx_ac1024_renderglobal_wire::observeGlobal(*rawGlobal, *global)
            || !dx_ac1024_renderglobal_wire::observeDictionary(*rawDictionary, *dictionary)
            || !dx_ac1024_renderglobal_wire::observeXrecord(*rawXrecord, *xrecord))
            return false;
        if (outputClass != nullptr) {
            sourceClass.instanceCount = 1;
            *outputClass = std::move(sourceClass);
        }
        return true;
    } catch (...) { return false; }
}

bool dx_iface::hasQualifiedAc1024DwgMentalRay(const dx_data& data,
                                             DRW_Class* outputClass) const noexcept {
    try {
        if (!hasAc1024DwgRootMember(data, "ACAD_RENDER_ACTIVE_SETTINGS", 0x1CCu)
            || !hasAc1024DwgRootMember(data, "ACAD_RENDER_SETTINGS", 0x255u)
            || !data.hasCompleteDwgDictionaryEntry(0x1CDu, "ADSK_XREC_MENTALRAYSETTINGSINFO", 0x1CEu))
            return false;
        const auto* active = uniqueDwgSourceRecord(data.renderSettings, 0x1CCu);
        const auto* preset = uniqueDwgSourceRecord(data.renderSettings, 0x256u);
        const auto* extension = uniqueDwgSourceRecord(data.dictionaries, 0x1CDu);
        const auto* presets = uniqueDwgSourceRecord(data.dictionaries, 0x255u);
        const auto* xrecord = uniqueDwgSourceRecord(data.xRecords, 0x1CEu);
        if (!active || !preset || !extension || !presets || !xrecord
            || presets->m_entries.size() != 1u
            || !data.hasCompleteDwgDictionaryEntry(0x255u, presets->m_entries.front().m_name.c_str(), 0x256u))
            return false;
        DRW_Class sourceClass;
        const auto* rawActive = boundAc1024DwgRenderClass(data, 1u, outputClass ? &sourceClass : nullptr);
        const auto* rawPreset = boundAc1024DwgRenderClass(data, 2u, nullptr);
        const auto* rawExtension = boundAc1024DwgRenderCompanion(data, *extension, dwgObjType::DICTIONARY);
        const auto* rawPresets = boundAc1024DwgRenderCompanion(data, *presets, dwgObjType::DICTIONARY);
        const auto* rawXrecord = boundAc1024DwgRenderCompanion(data, *xrecord, dwgObjType::XRECORD);
        if (!rawActive || !rawPreset || !rawExtension || !rawPresets || !rawXrecord
            || m_dwgRenderPublications[1].publication.m_classStreamOrdinal
                != m_dwgRenderPublications[2].publication.m_classStreamOrdinal
            || !dx_ac1024_mentalray_wire::observeMentalRay(*rawActive, *active)
            || !dx_ac1024_mentalray_wire::observeMentalRay(*rawPreset, *preset)
            || !dx_ac1024_mentalray_wire::observeDictionary(*rawExtension, *extension)
            || !dx_ac1024_mentalray_wire::observeDictionary(*rawPresets, *presets)
            || !dx_ac1024_mentalray_wire::observeXrecord(*rawXrecord, *xrecord))
            return false;
        if (outputClass != nullptr) {
            sourceClass.instanceCount = 2;
            *outputClass = std::move(sourceClass);
        }
        return true;
    } catch (...) { return false; }
}

bool dx_iface::hasQualifiedAc1024DwgRenderSelection(const dx_data& data,
        DRW_Class* globalClass, DRW_Class* mentalRayClass) const noexcept {
    const auto& handles = m_extensionRenderSettingsHandles;
    if (handles.size() == 1u)
        return handles.front() == 0x237u && hasQualifiedAc1024DwgRenderGlobal(data, globalClass);
    return handles.size() == ac1024DwgRenderHandles.size()
        && std::all_of(ac1024DwgRenderHandles.begin(), ac1024DwgRenderHandles.end(),
            [&handles](auto handle) {
                return std::count(handles.begin(), handles.end(), handle) == 1;
            })
        && hasQualifiedAc1024DwgRenderGlobal(data, globalClass)
        && hasQualifiedAc1024DwgMentalRay(data, mentalRayClass);
}

bool dx_iface::writeDwgRenderSettings() {
    if (cData->renderSettings.size() != m_extensionRenderSettingsHandles.size()
        || !hasQualifiedAc1024DwgRenderSelection(*cData))
        return dxfW->writeRawDxfObject(nullptr);
    for (auto& record : cData->renderSettings) {
        const char* name = record.handle == 0x237u ? "RENDERGLOBAL" : "MENTALRAYRENDERSETTINGS";
        if (!dxfW->writeRenderSettings(&record, name))
            return false;
    }
    return true;
}

bool dx_iface::validateRenderSettingsGraph(const dx_data& data,
                                            DRW::Version targetVersion,
                                            const char** failure) const {
    const auto reject = [failure](const char* reason) {
        if (failure != nullptr)
            *failure = reason;
        return false;
    };
    if (failure != nullptr)
        *failure = nullptr;
    bool hasViewportRenderPresetReference = false;
    const auto inspectViewportRenderPresets =
        [&hasViewportRenderPresetReference](
            const std::list<DRW_Entity*>& entities) {
            for (const DRW_Entity* entity : entities) {
                const auto* viewport =
                    dynamic_cast<const DRW_Viewport*>(entity);
                if (viewport != nullptr && viewport->shadePlotMode == 5
                    && viewport->shadePlotHandle != 0)
                    hasViewportRenderPresetReference = true;
            }
        };
    if (data.mBlock != nullptr)
        inspectViewportRenderPresets(data.mBlock->ent);
    for (const dx_ifaceBlock* block : data.blocks) {
        if (block != nullptr)
            inspectViewportRenderPresets(block->ent);
    }
    for (const DRW_Layout& layout : data.layouts) {
        if (layout.shadePlotMode == 5
            && layout.shadePlotHandle.ref != 0)
            hasViewportRenderPresetReference = true;
    }
    if (data.renderSettings.empty() && data.rawRenderSettingsObjects.empty()
        && !hasViewportRenderPresetReference)
        return true;
    if (data.sourceFormat == dx_source_format::DWG) {
        if (targetVersion != DRW::AC1024 || hasViewportRenderPresetReference
            || !data.rawRenderSettingsObjects.empty()
            || data.renderSettings.size() != m_extensionRenderSettingsHandles.size()
            || !hasQualifiedAc1024DwgRenderSelection(data))
            return reject("DWG render settings lack a complete AC1024 render graph");
        return true;
    }
    if (data.sourceFormat != dx_source_format::DXF
        || data.sourceVersion != targetVersion
        || data.renderSettings.empty()
        || data.renderSettings.size() != data.rawRenderSettingsObjects.size())
        return reject("RenderSettings replay requires paired DXF carriers at the source version");
    std::unordered_map<std::uint32_t,const DRW_RenderSettings*> presetTargets;
    if (!indexRenderPresetRoots(data,presetTargets,[this](std::uint32_t handle)->const UTF8STRING* {
            const auto found=m_dxfRenderPresetSources.find(handle);
            return found!=m_dxfRenderPresetSources.end()&&found->second.renamed ? &found->second.name : nullptr;
        }))
        return reject("RenderSettings preset root, engine, owner or name is missing or ambiguous");

    const bool unchangedPreparedSources = hasUnchangedDxfRenderPresetSources();
    std::unordered_map<std::uint32_t, const DRW_RenderSettings*> typedByHandle;
    std::unordered_set<std::uint32_t> rootedHandles;
    typedByHandle.reserve(data.renderSettings.size());
    rootedHandles.reserve(data.renderSettings.size());
    for (const DRW_RenderSettings& settings : data.renderSettings) {
        if (settings.handle == 0 || settings.handle == DRW::NoHandle
            || !typedByHandle.emplace(settings.handle, &settings).second)
            return reject("RenderSettings typed identity is invalid or duplicated");
    }
    for (const DRW_RawDxfObject& raw : data.rawRenderSettingsObjects) {
        const auto typed = typedByHandle.find(raw.handle);
        if (typed == typedByHandle.end()
            || !visualStyleRawIdentityMatches(raw)
            || !renderSettingsNameMatchesKind(raw.name,
                                               typed->second->m_kind)
            || typed->second->parentHandle != raw.parentHandle
            || raw.m_version != targetVersion
            || std::find(m_extensionRenderSettingsHandles.begin(),
                         m_extensionRenderSettingsHandles.end(), raw.handle)
                == m_extensionRenderSettingsHandles.end()
            || !rootedHandles.insert(raw.handle).second)
            return reject("RenderSettings raw carrier is unpaired, unrooted, wrong-version, or owner-mismatched");
        // Raw replay must not silently discard edits to a retained model or
        // carrier when its actual original replay is available.
        const auto& captured=data.m_tableDxfSource.renderingAudit;
        if(captured){const auto original=captured->rows.find(raw.handle);
            if(original!=captured->rows.end()&&original->second.replayDecoded){
                const auto state=renderingModelReport(data).state;
                const auto* model=dynamic_cast<const DRW_RenderSettings*>(original->second.replayedModel.get());
                if(state==RenderingModelState::CaptureFailed||state==RenderingModelState::Limited||state==RenderingModelState::ContextMismatch
                    ||!model||(!dxfRendering::Observation::render(*typed->second,*model)
                        && (m_dxfRenderPresetSources.count(raw.handle)==0u || !unchangedPreparedSources))
                    ||!retainedRawDxfObjectsEqual(raw,*original->second.input->typedRaw))
                    return reject("RenderSettings live data differs from the immutable raw replay");
            }
        }
    }
    if (rootedHandles.size() != typedByHandle.size()
        || rootedHandles.size() != m_extensionRenderSettingsHandles.size())
        return reject("unrooted or unmatched RenderSettings record remains");
    const auto validateViewportRenderPresetTargets =
        [&typedByHandle, &rootedHandles, &presetTargets](
            const std::list<DRW_Entity*>& entities) {
            for (const DRW_Entity* entity : entities) {
                const auto* viewport =
                    dynamic_cast<const DRW_Viewport*>(entity);
                if (viewport == nullptr || viewport->shadePlotMode != 5)
                    continue;
                const std::uint32_t handle = viewport->shadePlotHandle;
                const auto target = typedByHandle.find(handle);
                if (handle == 0 || target == typedByHandle.end()
                    || rootedHandles.count(handle) != 1u
                    || presetTargets.count(handle) != 1u)
                    return false;
            }
            return true;
        };
    if (data.mBlock != nullptr
        && !validateViewportRenderPresetTargets(data.mBlock->ent))
        return reject("VIEWPORT mode 5 code-333 target is not a uniquely rooted render preset");
    for (const dx_ifaceBlock* block : data.blocks) {
        if (block != nullptr
            && !validateViewportRenderPresetTargets(block->ent))
            return reject("VIEWPORT mode 5 code-333 target is not a uniquely rooted render preset");
    }
    for (const DRW_Layout& layout : data.layouts) {
        if (layout.shadePlotMode != 5)
            continue;
        const std::uint32_t handle = layout.shadePlotHandle.ref;
        const auto target = typedByHandle.find(handle);
        if (handle == 0 || target == typedByHandle.end()
            || rootedHandles.count(handle) != 1u
            || presetTargets.count(handle) != 1u)
            return reject("LAYOUT mode 5 code-333 target is not a uniquely rooted render preset");
    }
    return true;
}

bool dx_iface::validatePlotSettingsGraph(const dx_data& data,
                                          DRW::Version targetVersion,
                                          const char** failure) const {
    const auto reject = [failure](const char* reason) {
        if (failure != nullptr)
            *failure = reason;
        return false;
    };
    if (failure != nullptr)
        *failure = nullptr;

    if (data.plotSettings.empty())
        return true;

    std::size_t rootEntries = 0;
    std::uint32_t dictionaryHandle = 0;
    if (data.hasNamedObjectDictionary) {
        for (const DRW_Dictionary::Entry& entry :
             data.namedObjectDictionary.m_entries) {
            if (layoutSymbolKey(entry.m_name) != "ACAD_PLOTSETTINGS")
                continue;
            ++rootEntries;
            dictionaryHandle = entry.m_handle;
        }
    }
    if (!data.hasNamedObjectDictionary
        || data.namedObjectDictionary.handle == 0
        || data.namedObjectDictionary.handle == DRW::NoHandle
        || rootEntries != 1u || dictionaryHandle == 0
        || dictionaryHandle == DRW::NoHandle)
        return reject("ACAD_PLOTSETTINGS must be one valid NOD dictionary edge");

    if (targetVersion < DRW::AC1014)
        return reject("standalone PLOTSETTINGS requires an R14+ DXF target");

    const DRW_Dictionary* plotDictionary = nullptr;
    std::size_t dictionaryMatches = 0;
    for (const DRW_Dictionary& dictionary : data.dictionaries) {
        if (dictionary.handle != dictionaryHandle)
            continue;
        ++dictionaryMatches;
        plotDictionary = &dictionary;
    }
    if (dictionaryMatches != 1u || plotDictionary == nullptr
        || plotDictionary->parentHandle != data.namedObjectDictionary.handle
        || !plotDictionary->hasCompleteDxfEntries()
        || std::find(m_extensionDictionaryHandles.begin(),
                     m_extensionDictionaryHandles.end(), dictionaryHandle)
            == m_extensionDictionaryHandles.end())
        return reject("ACAD_PLOTSETTINGS dictionary is missing, ambiguous, or not NOD-owned");

    std::unordered_map<std::uint32_t, const DRW_PlotSettings*> byHandle;
    byHandle.reserve(data.plotSettings.size());
    for (const DRW_PlotSettings& settings : data.plotSettings) {
        if (settings.handle == 0 || settings.handle == DRW::NoHandle
            || settings.parentHandle != dictionaryHandle
            || settings.pageSetupName.empty()
            || settings.shadePlotMode < 0 || settings.shadePlotMode > 5
            || (settings.shadePlotMode == 4 || settings.shadePlotMode == 5
                ? settings.shadePlotHandle.ref == 0
                : settings.shadePlotHandle.ref != 0)
            || !std::isfinite(settings.marginLeft)
            || !std::isfinite(settings.marginBottom)
            || !std::isfinite(settings.marginRight)
            || !std::isfinite(settings.marginTop)
            || !std::isfinite(settings.paperWidth)
            || !std::isfinite(settings.paperHeight)
            || !std::isfinite(settings.plotOriginX)
            || !std::isfinite(settings.plotOriginY)
            || !std::isfinite(settings.windowMinX)
            || !std::isfinite(settings.windowMinY)
            || !std::isfinite(settings.windowMaxX)
            || !std::isfinite(settings.windowMaxY)
            || !std::isfinite(settings.realWorldUnits)
            || !std::isfinite(settings.drawingUnits)
            || !std::isfinite(settings.scaleFactor)
            || !std::isfinite(settings.paperImageOriginX)
            || !std::isfinite(settings.paperImageOriginY)
            || !byHandle.emplace(settings.handle, &settings).second)
            return reject("PLOTSETTINGS record has an unsupported identity, owner, field, or shade mode/reference pair");
    }

    const auto hasClosedVisualStyleTarget = [this, &data](
            std::uint32_t targetHandle) {
        std::size_t rootMatches = 0;
        std::uint32_t styleDictionaryHandle = 0;
        for (const DRW_Dictionary::Entry& entry :
             data.namedObjectDictionary.m_entries) {
            if (layoutSymbolKey(entry.m_name) != "ACAD_VISUALSTYLE")
                continue;
            ++rootMatches;
            styleDictionaryHandle = entry.m_handle;
        }
        if (rootMatches != 1u || styleDictionaryHandle == 0
            || styleDictionaryHandle == DRW::NoHandle)
            return false;

        const DRW_Dictionary* styleDictionary = nullptr;
        std::size_t dictionaryMatches = 0;
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle != styleDictionaryHandle)
                continue;
            ++dictionaryMatches;
            styleDictionary = &dictionary;
        }
        if (dictionaryMatches != 1u || styleDictionary == nullptr
            || styleDictionary->parentHandle
                != data.namedObjectDictionary.handle
            || std::find(m_extensionDictionaryHandles.begin(),
                         m_extensionDictionaryHandles.end(),
                         styleDictionaryHandle)
                == m_extensionDictionaryHandles.end())
            return false;

        std::size_t entryMatches = 0;
        for (const DRW_Dictionary::Entry& entry :
             styleDictionary->m_entries) {
            if (entry.m_handle == targetHandle)
                ++entryMatches;
        }
        if (entryMatches != 1u)
            return false;

        std::size_t typedMatches = 0;
        const DRW_VisualStyle* typedStyle = nullptr;
        for (const DRW_VisualStyle& style : data.visualStyles) {
            if (style.handle != targetHandle)
                continue;
            ++typedMatches;
            typedStyle = &style;
        }
        std::size_t rawMatches = 0;
        const DRW_RawDxfObject* rawStyle = nullptr;
        for (const DRW_RawDxfObject& raw : data.rawVisualStyleObjects) {
            if (raw.handle != targetHandle || raw.name != "VISUALSTYLE")
                continue;
            ++rawMatches;
            rawStyle = &raw;
        }
        return typedMatches == 1u && rawMatches == 1u
            && typedStyle != nullptr && rawStyle != nullptr
            && typedStyle->parentHandle == styleDictionaryHandle
            && rawStyle->parentHandle == styleDictionaryHandle
            && visualStyleRawIdentityMatches(*rawStyle)
            && std::find(m_extensionVisualStyleHandles.begin(),
                         m_extensionVisualStyleHandles.end(), targetHandle)
                != m_extensionVisualStyleHandles.end();
    };
    std::unordered_map<std::uint32_t,const DRW_RenderSettings*> presetTargets;
    if(!indexRenderPresetRoots(data,presetTargets,[this](std::uint32_t handle)->const UTF8STRING* {
            const auto found=m_dxfRenderPresetSources.find(handle);
            return found!=m_dxfRenderPresetSources.end()&&found->second.renamed ? &found->second.name : nullptr;
        }))
        return reject("PLOTSETTINGS render-preset roots are missing, ambiguous or engine-mismatched");
    const auto hasClosedRenderSettingsTarget = [this, &data, targetVersion, &presetTargets](std::uint32_t targetHandle) {
        const auto found=presetTargets.find(targetHandle);if(found==presetTargets.end())return false;
        const DRW_RawDxfObject* raw=nullptr;std::size_t matches=0u;
        for(const auto& value:data.rawRenderSettingsObjects)if(value.handle==targetHandle){raw=&value;++matches;}
        return matches==1u&&raw&&raw->parentHandle==found->second->parentHandle&&raw->m_version==targetVersion
            &&renderSettingsNameMatchesKind(raw->name,found->second->m_kind)&&visualStyleRawIdentityMatches(*raw)
            &&std::find(m_extensionRenderSettingsHandles.begin(),m_extensionRenderSettingsHandles.end(),targetHandle)!=m_extensionRenderSettingsHandles.end();
    };
    for (const DRW_PlotSettings& settings : data.plotSettings) {
        if (settings.shadePlotMode == 4
            && !hasClosedVisualStyleTarget(settings.shadePlotHandle.ref))
            return reject("PLOTSETTINGS mode 4 shade handle is not a uniquely rooted VISUALSTYLE");
        if (settings.shadePlotMode == 5
            && !hasClosedRenderSettingsTarget(settings.shadePlotHandle.ref))
            return reject("PLOTSETTINGS mode 5 shade handle is not a uniquely rooted RapidRT/MentalRay render preset");
    }

    std::unordered_set<std::string> keys;
    std::unordered_set<std::uint32_t> rootedHandles;
    keys.reserve(plotDictionary->m_entries.size());
    rootedHandles.reserve(plotDictionary->m_entries.size());
    for (const DRW_Dictionary::Entry& entry : plotDictionary->m_entries) {
        const std::string key = layoutSymbolKey(entry.m_name);
        const auto settings = byHandle.find(entry.m_handle);
        if (key.empty() || settings == byHandle.end()
            || key != layoutSymbolKey(settings->second->pageSetupName)
            || !keys.insert(key).second
            || !rootedHandles.insert(entry.m_handle).second
            || std::find(m_extensionPlotSettingsHandles.begin(),
                         m_extensionPlotSettingsHandles.end(), entry.m_handle)
                == m_extensionPlotSettingsHandles.end())
            return reject("ACAD_PLOTSETTINGS entry is not a unique matching named page setup");
    }
    if (rootedHandles.size() != byHandle.size()
        || rootedHandles.size() != m_extensionPlotSettingsHandles.size())
        return reject("unrooted or unmatched standalone PLOTSETTINGS record remains");
    return true;
}


void dx_iface::reportDwgReadOutcome(std::ostream& output,
                                   const dx_dwgReadOutcome& outcome) try {
    if (!outcome.attempted)
        return;
    DwgReadReportBuffer buffer;
    buffer.append("DWG read observations: schema=1 ");
    buffer.append(outcome.operationSucceeded ? "operationSucceeded=true "
                                             : "operationSucceeded=false ");
    buffer.append("sourceVersion=");
    buffer.append(canonicalDwgReadVersion(outcome.sourceVersion));
    buffer.append(" sourceVersionEnum="); buffer.integer(static_cast<int>(outcome.sourceVersion));
    buffer.append(" legacyError="); buffer.integer(static_cast<int>(outcome.error));
    buffer.append("\nsourceCodePage: fieldPresent=");
    buffer.append(outcome.sourceCodePageFieldPresent ? "true" : "false");
    buffer.append(" id="); buffer.integer(outcome.sourceCodePageId);
    buffer.append(" codecRecognized=");
    buffer.append(outcome.sourceCodePageRecognized ? "true" : "false");
    if (outcome.hasUnsupportedSourceCodePage())
        buffer.append(" fallback=version-selected textMayBeMisdecoded=true");
    buffer.append("\n");
    buffer.append(observedDwgSemanticGaps(outcome.observations)
        ? " semanticCoverage=partial-observed\n" : " semanticCoverage=unknown\n");
    buffer.append("Observations overlap; decodedRecordTotal=unknown "
                  "uniqueSkippedRecordTotal=unknown carrierLossTotal=unknown "
                  "exportCompleteness=unknown\n");
    buffer.append("Raw name prefixes can collide and are not complete identities.\n");
    const DwgReadObservations& value = outcome.observations;
    buffer.field("entityParseFailures", value.entityParseFailures);
    buffer.field("objectParseFailures", value.objectParseFailures);
    buffer.field("classesCrcMismatch", value.classesCrcMismatch);
    buffer.field("reader21Ac1021CrcMismatch", value.reader21CrcMismatch);
    buffer.field("reader18FamilyHeaderCrcMismatch", value.reader18HeaderCrcMismatch);
    buffer.field("dataStorageLinkFailures", value.dataStorageLinkFailures);
    buffer.field("dataStorageOrphanRecords", value.dataStorageOrphanRecords);
    buffer.field("decodedProxyPrimitives", value.decodedProxyPrimitives);
    buffer.append("\n");
    formatNamedDwgObservations(buffer, "skippedCustomClasses", value.skippedCustomClasses);
    formatNamedDwgObservations(buffer, "skippedUnsupportedObjects", value.skippedUnsupportedObjects);
    buffer.field("frameCoverageStatus", static_cast<std::size_t>(value.frames.status));
    buffer.append(value.frames.status == DRW_DwgFrameCoverageStatus::NotAvailable
        ? "frameSourceDenominator=unknown " : "frameSourceDenominator=observed ");
    buffer.field("sourceFrames", value.frames.sourceFrames);
    static constexpr std::array<const char*, 7> dispositions{{
        "pending", "deferred", "staged", "published", "quarantined", "failed", "unresolved"}};
    for (std::size_t index = 0; index < dispositions.size(); ++index)
        buffer.field(dispositions[index], value.frames.dispositions[index]);
    buffer.field("unrecognizedDispositions", value.frames.unrecognizedDispositions);
    buffer.append("\nObserved receipt callbacks (not terminal delivery): ");
    static constexpr std::array<const char*, 4> carriers{{
        "typed", "raw", "typedAndRaw", "control"}};
    for (std::size_t index = 0; index < carriers.size(); ++index)
        buffer.field(carriers[index], outcome.observedReceiptCarriers[index]);
    buffer.append("\nOpaque callback dispositions: ");
    buffer.field("opaqueViewCallbacks", outcome.opaqueViewCallbacks);
    buffer.field("opaqueSourceFramesCaptured", outcome.opaqueSourceFramesCaptured);
    buffer.field("opaqueFramesOutputQualified", outcome.opaqueFramesOutputQualified);
    buffer.append(outcome.opaqueSourceCaptureFailed
        ? "opaqueSourceCaptureFailed=true "
        : "opaqueSourceCaptureFailed=false ");
    buffer.field("opaqueFramesRetainedForCorrelation", outcome.opaqueFramesRetainedByAdapter);
    buffer.field("standardObjectFramesCaptured", outcome.standardObjectFramesCaptured);
    buffer.field("standardObjectSourceReceiptsMatched", outcome.standardObjectSourceReceiptsMatched);
    buffer.field("standardObjectTypedPayloadsMatched", outcome.standardObjectTypedPayloadsMatched);
    buffer.field("standardObjectOpaquePayloadsMatched", outcome.standardObjectOpaquePayloadsMatched);
    buffer.append(outcome.standardObjectCaptureFailed
        ? "standardObjectCaptureFailed=true " : "standardObjectCaptureFailed=false ");
    buffer.append(outcome.standardObjectPayloadValidationFailed
        ? "standardObjectPayloadValidationFailed=true " : "standardObjectPayloadValidationFailed=false ");
    buffer.append(outcome.callbackCountsSaturated ? "callbackCountsSaturated=true\n"
                                                : "callbackCountsSaturated=false\n");
    buffer.append("Opaque callbacks are not CLI retention/export or terminal delivery.\n");
    buffer.append("Integrity observations: ");
    buffer.field("sourceRecorded", value.integrity.sourceRecorded);
    buffer.field("retainedRows", value.integrity.retained);
    buffer.field("extractionOmitted", value.integrity.extractionOmitted);
    buffer.field("reportedUpstreamDroppedLowerBound", value.integrity.reportedUpstreamDropped);
    buffer.field("truncatedRetainedNames", value.integrity.truncatedRetainedNames);
    buffer.field("omittedNameBytes", value.integrity.omittedNameBytes);
    buffer.append(value.integrity.aggregateSaturated ? "aggregateSaturated=true\n"
                                                    : "aggregateSaturated=false\n");
    for (std::size_t index = 0;
         index < std::min(value.integrity.retained, value.integrity.rows.size()); ++index) {
        const DwgReadIntegrityObservation& row = value.integrity.rows[index];
        buffer.append("integrity row: version="); buffer.integer(static_cast<int>(row.version));
        buffer.append(" ");
        buffer.field("severity", static_cast<std::size_t>(row.severity));
        buffer.field("phase", static_cast<std::size_t>(row.phase));
        buffer.field("kind", static_cast<std::size_t>(row.kind));
        buffer.field("offsetSpace", static_cast<std::size_t>(row.offsetSpace));
        buffer.append("logicalSectionId="); buffer.integer(row.logicalSectionId);
        buffer.append(" sectionDescriptorId="); buffer.integer(row.sectionDescriptorId);
        buffer.append(" "); buffer.prefix(row.sectionName);
        buffer.field("hasPageId", row.hasPageId); buffer.field("pageId", row.pageId);
        buffer.field("hasFileOffset", row.hasFileOffset); buffer.field("fileOffset", row.fileOffset);
        buffer.field("hasLogicalHandle", row.hasLogicalHandle); buffer.field("logicalHandle", row.logicalHandle);
        buffer.field("hasExpected", row.hasExpected); buffer.field("expected", row.expected);
        buffer.field("hasObserved", row.hasObserved); buffer.field("observed", row.observed);
        buffer.append("\n");
    }
    buffer.write(output);
} catch (...) {
    // Optional reporting must not change the legacy import Boolean/error or
    // output-publication policy, even when the caller's stream throws.
}

namespace {

void snapshotDxfPrefix(dx_dxfTextPrefix& output, std::string_view source) noexcept {
    output.sourceBytes = source.size();
    output.length = std::min(source.size(), output.bytes.size());
    std::copy_n(source.begin(), output.length, output.bytes.begin());
    output.truncated = output.length != output.sourceBytes;
}

void snapshotDxfReadOutcome(dx_data& data, const dxfRW& reader) noexcept {
    auto& outcome = data.dxfReadOutcome;
    outcome.sourceVersion = reader.getSourceVersion();
    outcome.codecVersion = reader.getVersion();
    outcome.error = reader.getError();
    outcome.observations = reader.getTextReadObservations();
    if (outcome.headerDelivered) {
        outcome.hasCodePageDeclaration = data.headerC.hasDxfCodePageDeclaration();
        const auto& declaration = data.headerC.dxfCodePageDeclaration();
        snapshotDxfPrefix(outcome.finalDeclaration, declaration);
        const auto selection = outcome.hasCodePageDeclaration
            ? DRW_TextCodec::classifyCodePage(declaration)
            : DRW_CodePageSelection{};
        switch (selection.kind) {
        case DRW_CodePageKind::Unspecified: outcome.finalDeclarationKind = dx_dxfCodePageKind::Unspecified; break;
        case DRW_CodePageKind::Canonical: outcome.finalDeclarationKind = dx_dxfCodePageKind::Canonical; break;
        case DRW_CodePageKind::ExactAlias: outcome.finalDeclarationKind = dx_dxfCodePageKind::ExactAlias; break;
        case DRW_CodePageKind::CompatibilityAlias: outcome.finalDeclarationKind = dx_dxfCodePageKind::CompatibilityAlias; break;
        case DRW_CodePageKind::Unavailable: outcome.finalDeclarationKind = dx_dxfCodePageKind::Unavailable; break;
        case DRW_CodePageKind::Unknown: outcome.finalDeclarationKind = dx_dxfCodePageKind::Unknown; break;
        }
        snapshotDxfPrefix(outcome.finalDeclarationSelection,
            selection.selectedName == nullptr ? std::string_view{} : selection.selectedName);
        // Avoid constructing a lookup std::string during exception unwind;
        // small-string allocation is an implementation detail, not a contract.
        const auto normalized = std::find_if(data.headerC.vars.begin(), data.headerC.vars.end(),
            [](const auto& entry) { return std::string_view(entry.first) == "$DWGCODEPAGE"; });
        if (normalized != data.headerC.vars.end() && normalized->second != nullptr
            && normalized->second->type() == DRW_Variant::STRING
            && normalized->second->content.s != nullptr)
            snapshotDxfPrefix(outcome.finalNormalizedCodePage, *normalized->second->content.s);
    }
    // All read-side code/message producers are fixed literals (including the
    // error mapper and codepage advisories); no unbounded source copy precedes
    // this snapshot. Keep allocation failure separate from source-text loss.
    try {
        outcome.diagnostic = reader.getLastDiagnostic();
        outcome.diagnosticAvailable = true;
    } catch (...) {
        outcome.diagnosticCaptureFailed = true;
    }
}

bool isAssociativeDxfName(std::string_view name) noexcept {
    return asciiIdentifierEquals(name, "PERSISTENTSUBENTITYMANAGER")
        || asciiIdentifierEquals(name, "PERSUBENTMGR")
        || asciiIdentifierEquals(name, "ACDBPERSSUBENTMANAGER")
        || asciiIdentifierStartsWith(name, "ACDBASSOC")
        || asciiIdentifierStartsWith(name, "ASSOC");
}

constexpr std::size_t kMaxAssociativeRecords = 100000u;
constexpr std::size_t kMaxAssociativeDwgActionReferences = 100000u;
constexpr std::size_t kMaxAssociativeDwgOwnerChainWork = 100000u;
constexpr std::size_t kMaxAssociativeDwgConstraintNodeWork = 100000u;
constexpr std::size_t kMaxDwgBlockControlPublicationBytes = 1024u * 1024u;
constexpr std::size_t kMaxAssociativeDxfRawGroups = 4000000u;
constexpr std::size_t kMaxAssociativeOwnerNodes = 200000u;
constexpr std::size_t kMaxAssociativeDictionaryEdges = 200000u;
constexpr std::size_t kMaxAssociativeDxfRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterMaterialRecords = 100000u;
constexpr std::size_t kMaxAdapterMaterialRawGroups = 4000000u;
constexpr std::size_t kMaxAdapterMaterialRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterMaterialTypedRecords = 100000u;
constexpr std::size_t kMaxAdapterMaterialTypedRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterDbColorRawRecords = 100000u;
constexpr std::size_t kMaxAdapterDbColorRawGroups = 4000000u;
constexpr std::size_t kMaxAdapterDbColorRawRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterModelDocViewStyleRecords = 100000u;
constexpr std::size_t kMaxAdapterModelDocViewStyleRawGroups = 4000000u;
constexpr std::size_t kMaxAdapterModelDocViewStyleRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterModelDocViewStyleTypedItems = 1000000u;
constexpr std::size_t kMaxAdapterSpatialFilterRecords = 100000u;
constexpr std::size_t kMaxAdapterSpatialFilterRawGroups = 4000000u;
constexpr std::size_t kMaxAdapterSpatialFilterRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterAcShHistoryRecords = 100000u;
constexpr std::size_t kMaxAdapterAcShHistoryRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterAcDsHistoryDwgFrameRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterEvaluationGraphRecords = 100000u;
constexpr std::size_t kMaxAdapterEvaluationGraphRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterDynamicBlockRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterProxyObjectRecords = 100000u;
constexpr std::size_t kMaxAdapterProxyObjectRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterRawDxfEntityRecords = 100000u;
constexpr std::size_t kMaxAdapterRawDxfEntityRawGroups = 4000000u;
constexpr std::size_t kMaxAdapterRawDxfEntityRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterRawVisualStyleRecords = 100000u;
constexpr std::size_t kMaxAdapterRawVisualStyleRawGroups = 4000000u;
constexpr std::size_t kMaxAdapterRawVisualStyleRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterDictionaryDefaultRawRecords = 100000u;
constexpr std::size_t kMaxAdapterDictionaryDefaultRawGroups = 4000000u;
constexpr std::size_t kMaxAdapterDictionaryDefaultRawRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterRawRenderCompanionRecords = 100000u;
constexpr std::size_t kMaxAdapterRawRenderCompanionGroups = 4000000u;
constexpr std::size_t kMaxAdapterRawRenderCompanionRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterBackgroundSunTypedRecords = 100000u;
constexpr std::size_t kMaxAdapterBackgroundSunTypedRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterFieldCarrierRawRecords = 100000u;
constexpr std::size_t kMaxAdapterFieldCarrierRawGroups = 4000000u;
constexpr std::size_t kMaxAdapterFieldCarrierRawRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterFieldTypedRecords = 100000u;
constexpr std::size_t kMaxAdapterFieldTypedItems = 1000000u;
constexpr std::size_t kMaxAdapterFieldTypedRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterDataLinkRecords = 100000u;
constexpr std::size_t kMaxAdapterDataLinkItems = 1000000u;
constexpr std::size_t kMaxAdapterDataLinkRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterPointCloudObjectRecords = 100000u;
constexpr std::size_t kMaxAdapterPointCloudObjectItems = 1000000u;
constexpr std::size_t kMaxAdapterPointCloudObjectRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterTableContentRecords = 100000u;
constexpr std::size_t kMaxAdapterTableContentRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterTableGeometryRecords = 100000u;
constexpr std::size_t kMaxAdapterTableGeometryRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;

bool standardDwgCommonEqual(const DRW_TableEntry& left,
                            const DRW_TableEntry& right,
                            DRW::Version version, bool compareName) noexcept;
bool standardDwgVariantEqual(const DRW_Variant& left,
                             const DRW_Variant& right,
                             DRW::Version version) noexcept;
constexpr std::size_t kMaxAdapterXRecordRecords = 100000u;
constexpr std::size_t kMaxAdapterXRecordItems = 1000000u;
constexpr std::size_t kMaxAdapterXRecordRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterDictionaryDefaultTypedRecords = 100000u;
constexpr std::size_t kMaxAdapterDictionaryDefaultTypedItems = 1000000u;
constexpr std::size_t kMaxAdapterDictionaryDefaultTypedRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterDictionaryTypedRecords = 100000u;
constexpr std::size_t kMaxAdapterDictionaryTypedEntries = 1000000u;
constexpr std::size_t kMaxAdapterDictionaryTypedRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterDxfClassRecords = 100000u;
constexpr std::size_t kMaxAdapterDxfClassRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterBasicTableRecords =
    DRW::kMaxDxfTypedTableRecords;
constexpr std::size_t kMaxAdapterBasicTableItems =
    DRW::kMaxDxfTypedTableItems;
constexpr std::size_t kMaxAdapterBasicTableRetainedBytes =
    DRW::kMaxDxfTypedTableRetainedBytes;
constexpr std::size_t kMaxAdapterMLineStyleRecords = 100000u;
constexpr std::size_t kMaxAdapterMLineStyleItems = 1000000u;
constexpr std::size_t kMaxAdapterMLineStyleRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterMLineDependencyProofWork =
    512u * 1024u * 1024u;
constexpr std::size_t kMaxAdapterNamedResourceTypedRecords = 100000u;
constexpr std::size_t kMaxAdapterNamedResourceTypedRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterGeoDataRecords = 100000u;
constexpr std::size_t kMaxAdapterGeoDataRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterRasterVariablesRecords = 1024u;
constexpr std::size_t kMaxAdapterRasterVariablesRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterWipeoutVariablesRecords = 1024u;
constexpr std::size_t kMaxAdapterWipeoutVariablesRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterDimensionAssociationRecords = 100000u;
constexpr std::size_t kMaxAdapterDimensionAssociationRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterRawNamedResourceRecords = 100000u;
constexpr std::size_t kMaxAdapterRawNamedResourceGroups = 4000000u;
constexpr std::size_t kMaxAdapterRawNamedResourceRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterRawSortTableStyleRecords = 100000u;
constexpr std::size_t kMaxAdapterRawSortTableStyleGroups = 4000000u;
constexpr std::size_t kMaxAdapterRawSortTableStyleRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterRenderSettingsRecords = 100000u;
constexpr std::size_t kMaxAdapterRenderSettingsValues = 4000000u;
constexpr std::size_t kMaxAdapterRenderSettingsRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterSortEntsRecords = 100000u;
constexpr std::size_t kMaxAdapterSortEntsEntries = 1000000u;
constexpr std::size_t kMaxAdapterSortEntsRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterDwgSortEntsReceiptRecords = 100000u;
constexpr std::size_t kMaxAdapterDwgSortEntsReceiptEntries = 1000000u;
constexpr std::size_t kMaxAdapterDwgSortEntsReceiptRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterGroupRecords = 100000u;
constexpr std::size_t kMaxAdapterGroupMembers = 1000000u;
constexpr std::size_t kMaxAdapterGroupRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterTableStyleRecords = 100000u;
constexpr std::size_t kMaxAdapterTableStyleItems = 4000000u;
constexpr std::size_t kMaxAdapterTableStyleRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterTypedEntityRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterTypedBlockRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterImageDefinitionRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;

bool addAssociativeRetainedBytes(
        std::size_t amount, std::size_t& total) noexcept {
    if (amount > kMaxAssociativeDxfRetainedBytes - total)
        return false;
    total += amount;
    return true;
}

bool addAssociativeSlotBytes(
        std::size_t count, std::size_t slotSize,
        std::size_t& total) noexcept {
    if (slotSize != 0u
        && count > kMaxAssociativeDxfRetainedBytes / slotSize)
        return false;
    return addAssociativeRetainedBytes(count * slotSize, total);
}

bool estimateAssociativeVariantBytes(
        const DRW_Variant* value, std::size_t& total) noexcept {
    if (value == nullptr)
        return true;
    if (!addAssociativeRetainedBytes(sizeof(DRW_Variant), total))
        return false;
    std::size_t payload = 0u;
    return value->estimateRetainedPayloadBytes(kMaxAssociativeDxfRetainedBytes, payload)
        && addAssociativeRetainedBytes(payload, total);
}

bool estimateTableEntryVariantBytes(
        const DRW_Variant* value, std::size_t& total) noexcept {
    return estimateAssociativeVariantBytes(value, total);
}

bool addTableEntryRetainedBytes(
        const DRW_TableEntry& entry, std::size_t& estimate) noexcept {
    if (!addAssociativeRetainedBytes(entry.name.size() + 1u, estimate)
        || !addAssociativeSlotBytes(entry.reactorHandles.size(),
                                    sizeof(std::uint32_t), estimate)
        || !addAssociativeSlotBytes(entry.pendingAppIdResolutions.size(),
                sizeof(DRW_TableEntry::PendingHandleRef), estimate)
        || !addAssociativeSlotBytes(entry.pendingLayerRefResolutions.size(),
                sizeof(DRW_TableEntry::PendingHandleRef), estimate)
        || !addAssociativeSlotBytes(entry.extData.size(),
                                    sizeof(DRW_Variant*), estimate)
        || !addAssociativeSlotBytes(entry.appData.size(),
                sizeof(std::list<DRW_Variant>), estimate))
        return false;
    for (const DRW_Variant* value : entry.extData) {
        if (!estimateTableEntryVariantBytes(value, estimate))
            return false;
    }
    for (const auto& appGroup : entry.appData) {
        for (const DRW_Variant& value : appGroup) {
            if (!estimateTableEntryVariantBytes(&value, estimate))
                return false;
        }
    }
    return true;
}

template <typename ActionPathObject>
void retainActionPathObject(dx_data* data,
                            std::list<ActionPathObject>& destination,
                            const ActionPathObject& object) noexcept {
    if (data == nullptr || data->actionPathObjectCaptureFailed)
        return;
    if (data->actionPathObjectRetainedRecords
        >= dx_iface::ActionPathObjectCaptureMaxRecords) {
        data->actionPathObjectCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = sizeof(ActionPathObject);
    if (!addTableEntryRetainedBytes(object, estimatedBytes)
        || estimatedBytes
            > dx_iface::ActionPathObjectCaptureMaxRetainedBytes
                - dx_iface::ActionPathObjectListNodeBytes
        || data->actionPathObjectRetainedBytes
            > dx_iface::ActionPathObjectCaptureMaxRetainedBytes
        || estimatedBytes + dx_iface::ActionPathObjectListNodeBytes
            > dx_iface::ActionPathObjectCaptureMaxRetainedBytes
                - data->actionPathObjectRetainedBytes) {
        data->actionPathObjectCaptureFailed = true;
        return;
    }

    estimatedBytes += dx_iface::ActionPathObjectListNodeBytes;
    try {
        destination.push_back(object);
        ++data->actionPathObjectRetainedRecords;
        data->actionPathObjectRetainedBytes += estimatedBytes;
    } catch (...) {
        data->actionPathObjectCaptureFailed = true;
    }
}

bool addImageDefinitionRetainedBytes(
        const DRW_ImageDef& definition, std::size_t& estimate) noexcept {
    using ImageDefinitionMapValue =
        std::pair<const dx_data::ImageDefinitionKey, DRW_ImageDef>;
    using ReactorMapValue = std::pair<const std::string, std::string>;
    estimate = sizeof(ImageDefinitionMapValue) + 3u * sizeof(void*);
    if (!addTableEntryRetainedBytes(
            static_cast<const DRW_TableEntry&>(definition), estimate)
        || !addAssociativeRetainedBytes(definition.name.size() + 1u, estimate)
        || !addAssociativeSlotBytes(definition.reactors.size(),
                sizeof(ReactorMapValue) + 3u * sizeof(void*), estimate))
        return false;
    for (const auto& reactor : definition.reactors) {
        if (!addAssociativeRetainedBytes(reactor.first.size() + 1u, estimate)
            || !addAssociativeRetainedBytes(reactor.second.size() + 1u,
                                            estimate))
            return false;
    }
    return estimate <= kMaxAdapterImageDefinitionRetainedBytes;
}

bool addStringPayloadBytes(
        const UTF8STRING& value, std::size_t& total) noexcept {
    return addAssociativeRetainedBytes(value.size() + 1u, total);
}

template <typename T>
bool addVectorPayloadBytes(
        const std::vector<T>& values, std::size_t& total) noexcept {
    return addAssociativeSlotBytes(values.size(), sizeof(T), total);
}

bool addStringVectorPayloadBytes(
        const std::vector<UTF8STRING>& values,
        std::size_t& total) noexcept {
    if (!addVectorPayloadBytes(values, total))
        return false;
    for (const UTF8STRING& value : values) {
        if (!addStringPayloadBytes(value, total))
            return false;
    }
    return true;
}

bool estimateSunStudyTypedRetainedBytes(
        const DRW_SunStudy& study, std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_SunStudy);
    return study.m_dates.size() <= DRW_SunStudy::kMaxDateCount
        && study.m_hours.size() <= DRW_SunStudy::kMaxHourCount
        && addTableEntryRetainedBytes(study, estimate)
        && addStringPayloadBytes(study.m_setupName, estimate)
        && addStringPayloadBytes(study.m_description, estimate)
        && addStringPayloadBytes(study.m_sheetSetName, estimate)
        && addStringPayloadBytes(study.m_sheetSubsetName, estimate)
        && addVectorPayloadBytes(study.m_dates, estimate)
        // vector<bool> packs its bits; one byte per logical value is a
        // conservative retained-memory estimate for the copied hour flags.
        && addAssociativeSlotBytes(study.m_hours.size(), sizeof(bool), estimate);
}

void retainSunStudy(dx_data* data, const DRW_SunStudy& study) noexcept {
    if (data == nullptr || data->sunStudyCaptureFailed)
        return;
    if (data->sunStudyRetainedRecords
        >= dx_iface::SunStudyCaptureMaxRecords) {
        data->sunStudyCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateSunStudyTypedRetainedBytes(study, estimatedBytes)
        || estimatedBytes > dx_iface::SunStudyCaptureMaxRetainedBytes
                - dx_iface::SunStudyListNodeBytes
        || data->sunStudyRetainedBytes
            > dx_iface::SunStudyCaptureMaxRetainedBytes
        || estimatedBytes + dx_iface::SunStudyListNodeBytes
            > dx_iface::SunStudyCaptureMaxRetainedBytes
                - data->sunStudyRetainedBytes) {
        data->sunStudyCaptureFailed = true;
        return;
    }

    estimatedBytes += dx_iface::SunStudyListNodeBytes;
    try {
        data->sunStudies.push_back(study);
        ++data->sunStudyRetainedRecords;
        data->sunStudyRetainedBytes += estimatedBytes;
    } catch (...) {
        data->sunStudyCaptureFailed = true;
    }
}

bool estimateLightListRetainedBytes(
        const DRW_LightList& lightList, std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_LightList);
    if (lightList.m_lightCount > DRW_LightList::kMaxLightCount
        || lightList.m_lights.size() > DRW_LightList::kMaxLightCount
        || !addTableEntryRetainedBytes(lightList, estimate)
        || !addVectorPayloadBytes(lightList.m_lights, estimate))
        return false;
    for (const DRW_LightListEntry& light : lightList.m_lights) {
        if (!addStringPayloadBytes(light.m_name, estimate))
            return false;
    }
    return true;
}

void retainLightList(dx_data* data, const DRW_LightList& lightList) noexcept {
    if (data == nullptr || data->lightListCaptureFailed)
        return;
    if (data->lightListRetainedRecords
        >= dx_iface::LightListCaptureMaxRecords
        || data->lightListRetainedItems
            > dx_iface::LightListCaptureMaxItems
        || lightList.m_lights.size()
            > dx_iface::LightListCaptureMaxItems
                - data->lightListRetainedItems) {
        data->lightListCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateLightListRetainedBytes(lightList, estimatedBytes)
        || estimatedBytes > dx_iface::LightListCaptureMaxRetainedBytes
                - dx_iface::LightListNodeBytes
        || data->lightListRetainedBytes
            > dx_iface::LightListCaptureMaxRetainedBytes
        || estimatedBytes + dx_iface::LightListNodeBytes
            > dx_iface::LightListCaptureMaxRetainedBytes
                - data->lightListRetainedBytes) {
        data->lightListCaptureFailed = true;
        return;
    }

    estimatedBytes += dx_iface::LightListNodeBytes;
    try {
        data->lightLists.push_back(lightList);
        ++data->lightListRetainedRecords;
        data->lightListRetainedItems += lightList.m_lights.size();
        data->lightListRetainedBytes += estimatedBytes;
    } catch (...) {
        data->lightListCaptureFailed = true;
    }
}

bool estimateGeoMapImageRetainedBytes(
        const DRW_GeoMapImage& image, std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_GeoMapImage);
    return addTableEntryRetainedBytes(image, estimate);
}

void retainGeoMapImage(dx_data* data, const DRW_GeoMapImage& image) noexcept {
    if (data == nullptr || data->geoMapImageCaptureFailed)
        return;
    if (data->geoMapImageRetainedRecords
        >= dx_iface::GeoMapImageCaptureMaxRecords) {
        data->geoMapImageCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateGeoMapImageRetainedBytes(image, estimatedBytes)
        || estimatedBytes > dx_iface::GeoMapImageCaptureMaxRetainedBytes
                - dx_iface::GeoMapImageListNodeBytes
        || data->geoMapImageRetainedBytes
            > dx_iface::GeoMapImageCaptureMaxRetainedBytes
        || estimatedBytes + dx_iface::GeoMapImageListNodeBytes
            > dx_iface::GeoMapImageCaptureMaxRetainedBytes
                - data->geoMapImageRetainedBytes) {
        data->geoMapImageCaptureFailed = true;
        return;
    }

    estimatedBytes += dx_iface::GeoMapImageListNodeBytes;
    try {
        data->geoMapImages.push_back(image);
        ++data->geoMapImageRetainedRecords;
        data->geoMapImageRetainedBytes += estimatedBytes;
    } catch (...) {
        data->geoMapImageCaptureFailed = true;
    }
}

template <typename T>
bool addNestedVectorPayloadBytes(
        const std::vector<std::vector<T>>& values,
        std::size_t& total) noexcept {
    if (!addAssociativeSlotBytes(values.size(), sizeof(std::vector<T>), total))
        return false;
    for (const std::vector<T>& inner : values) {
        if (!addVectorPayloadBytes(inner, total))
            return false;
    }
    return true;
}

bool addNestedStringVectorPayloadBytes(
        const std::vector<std::vector<UTF8STRING>>& values,
        std::size_t& total) noexcept {
    if (!addAssociativeSlotBytes(
            values.size(), sizeof(std::vector<UTF8STRING>), total))
        return false;
    for (const std::vector<UTF8STRING>& inner : values) {
        if (!addStringVectorPayloadBytes(inner, total))
            return false;
    }
    return true;
}

bool addEntityCommonRetainedBytes(
        const DRW_Entity& entity, std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(entity.layer, estimate)
        || !addStringPayloadBytes(entity.lineType, estimate)
        || !addStringPayloadBytes(entity.proxyGraphics, estimate)
        || !addStringPayloadBytes(entity.colorName, estimate)
        || !addStringPayloadBytes(entity.dataStorageHandleKey, estimate)
        || !addStringPayloadBytes(
                entity.dataStoragePayloadMarkerSection, estimate)
        || !addStringPayloadBytes(
                entity.proxyGraphicsProvenance().sourceCodePage, estimate)
        || !addVectorPayloadBytes(entity.reactorHandles, estimate)
        || !addVectorPayloadBytes(entity.pendingAppIdResolutions, estimate)
        || !addVectorPayloadBytes(entity.pendingLayerRefResolutions, estimate)
        || !addVectorPayloadBytes(entity.dataStorageData, estimate)
        || !addVectorPayloadBytes(entity.extData, estimate))
        return false;

    for (const auto& value : entity.extData) {
        if (!estimateTableEntryVariantBytes(value.get(), estimate))
            return false;
    }

    if (!addAssociativeSlotBytes(entity.appData.size(),
            sizeof(std::list<DRW_Variant>) + 2u * sizeof(void*), estimate))
        return false;
    for (const auto& group : entity.appData) {
        if (!addAssociativeSlotBytes(group.size(),
                sizeof(DRW_Variant) + 2u * sizeof(void*), estimate))
            return false;
        for (const DRW_Variant& value : group) {
            if (!estimateTableEntryVariantBytes(&value, estimate))
                return false;
        }
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addAcisWireframeRetainedBytes(
        const DRW_AcisBrep& brep, std::size_t& estimate) noexcept {
    if (!addVectorPayloadBytes(brep.vertices, estimate)
        || !addVectorPayloadBytes(brep.edges, estimate)
        || !addVectorPayloadBytes(brep.faces, estimate)
        || !addStringVectorPayloadBytes(brep.diagnostics, estimate))
        return false;
    for (const DRW_AcisEdge& edge : brep.edges) {
        if (!addVectorPayloadBytes(edge.controlPoints, estimate))
            return false;
    }
    for (const DRW_AcisFace& face : brep.faces) {
        if (!addVectorPayloadBytes(face.loops, estimate))
            return false;
    }
    return true;
}

bool addModelerGeometryRetainedBytes(
        const DRW_ModelerGeometry& modeler,
        std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(modeler.m_dxfModelerUid, estimate)
        || !addVectorPayloadBytes(modeler.m_rawBytes, estimate)
        || !addVectorPayloadBytes(modeler.m_dwgAcisPayload, estimate)
        || !addVectorPayloadBytes(modeler.m_dxfPayloadChunks, estimate)
        || !addVectorPayloadBytes(modeler.m_payloadRanges, estimate)
        || !addAcisWireframeRetainedBytes(modeler.m_wireframe, estimate))
        return false;
    for (const DRW_ModelerPayloadRange& range : modeler.m_payloadRanges) {
        if (!addStringPayloadBytes(range.m_markerText, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addSurfaceRetainedBytes(
        const DRW_Surface& surface, std::size_t& estimate) noexcept {
    if (!addVectorPayloadBytes(surface.rawAcisData, estimate)
        || !addVectorPayloadBytes(surface.dxfPayloadChunks, estimate)
        || !addVectorPayloadBytes(surface.crossSectionHandles, estimate)
        || !addVectorPayloadBytes(surface.guideCurveHandles, estimate)
        || !addAcisWireframeRetainedBytes(surface.m_wireframe, estimate))
        return false;
    if (const auto* extruded =
            dynamic_cast<const DRW_ExtrudedSurface*>(&surface)) {
        if (!addVectorPayloadBytes(extruded->dxfBinaryData, estimate))
            return false;
    } else if (const auto* revolved =
            dynamic_cast<const DRW_RevolvedSurface*>(&surface)) {
        if (!addVectorPayloadBytes(revolved->dxfBinaryData, estimate))
            return false;
    } else if (const auto* swept =
            dynamic_cast<const DRW_SweptSurface*>(&surface)) {
        if (!addVectorPayloadBytes(swept->sweepData, estimate)
            || !addVectorPayloadBytes(swept->pathData, estimate))
            return false;
    } else if (const auto* lofted =
            dynamic_cast<const DRW_LoftedSurface*>(&surface)) {
        if (!addVectorPayloadBytes(lofted->dxfReferenceData, estimate))
            return false;
        for (const DRW_Variant& value : lofted->dxfReferenceData) {
            if (!estimateTableEntryVariantBytes(&value, estimate))
                return false;
        }
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addMeshRetainedBytes(
        const DRW_Mesh& mesh, std::size_t& estimate) noexcept {
    if (!addVectorPayloadBytes(mesh.subdivVertices, estimate)
        || !addVectorPayloadBytes(mesh.vertices, estimate)
        || !addNestedVectorPayloadBytes(mesh.faces, estimate)
        || !addVectorPayloadBytes(mesh.edges, estimate)
        || !addVectorPayloadBytes(mesh.creases, estimate)
        || !addVectorPayloadBytes(mesh.propertyOverrides, estimate))
        return false;
    for (const DRW_MeshPropertyOverride& overrideValue :
            mesh.propertyOverrides) {
        if (!addVectorPayloadBytes(
                overrideValue.propertyTypes, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addImageRetainedBytes(
        const DRW_Image& image, std::size_t& estimate) noexcept {
    return addVectorPayloadBytes(image.clipPath, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addViewportRetainedBytes(
        const DRW_Viewport& viewport, std::size_t& estimate) noexcept {
    return addStringPayloadBytes(viewport.styleSheet, estimate)
        && addStringPayloadBytes(viewport.ambientColorName, estimate)
        && addVectorPayloadBytes(viewport.frozenLayerHandles, estimate)
        && addVectorPayloadBytes(viewport.layerOverrideReferences, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addSplineRetainedBytes(
        const DRW_Spline& spline, std::size_t& estimate) noexcept {
    if (!addVectorPayloadBytes(spline.knotslist, estimate)
        || !addVectorPayloadBytes(spline.weightlist, estimate)
        || !addVectorPayloadBytes(spline.controllist, estimate)
        || !addVectorPayloadBytes(spline.fitlist, estimate))
        return false;
    for (const auto& point : spline.controllist) {
        if (point != nullptr
            && !addAssociativeRetainedBytes(sizeof(DRW_Coord), estimate))
            return false;
    }
    for (const auto& point : spline.fitlist) {
        if (point != nullptr
            && !addAssociativeRetainedBytes(sizeof(DRW_Coord), estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addLWPolylineRetainedBytes(
        const DRW_LWPolyline& polyline, std::size_t& estimate) noexcept {
    if (!addVectorPayloadBytes(polyline.vertlist, estimate))
        return false;
    for (const auto& vertex : polyline.vertlist) {
        if (vertex != nullptr
            && !addAssociativeRetainedBytes(sizeof(DRW_Vertex2D), estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addPolylineRetainedBytes(
        const DRW_Polyline& polyline, std::size_t& estimate) noexcept {
    if (!addVectorPayloadBytes(polyline.vertlist, estimate)
        || !addAssociativeSlotBytes(polyline.dwgHandleListSize(),
                sizeof(std::uint32_t) + 2u * sizeof(void*), estimate))
        return false;
    for (const auto& vertex : polyline.vertlist) {
        if (vertex == nullptr)
            continue;
        if (!addAssociativeRetainedBytes(sizeof(DRW_Vertex), estimate)
            || !addEntityCommonRetainedBytes(*vertex, estimate))
            return false;
    }
    if (polyline.seqEndEntity != nullptr) {
        if (!addAssociativeRetainedBytes(sizeof(DRW_SeqEnd), estimate)
            || !addEntityCommonRetainedBytes(
                    *polyline.seqEndEntity, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addMLineRetainedBytes(
        const DRW_MLine& mline, std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(mline.styleName, estimate)
        || !addVectorPayloadBytes(mline.vertlist, estimate))
        return false;
    for (const DRW_MLineVertex& vertex : mline.vertlist) {
        if (!addNestedVectorPayloadBytes(vertex.segParms, estimate)
            || !addNestedVectorPayloadBytes(
                    vertex.areaFillParms, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addHatchBoundaryEntityRetainedBytes(
        const DRW_Entity& entity, std::size_t& estimate) noexcept {
    if (const auto* spline = dynamic_cast<const DRW_Spline*>(&entity)) {
        return addAssociativeRetainedBytes(sizeof(DRW_Spline), estimate)
            && addEntityCommonRetainedBytes(*spline, estimate)
            && addSplineRetainedBytes(*spline, estimate);
    }
    if (const auto* polyline =
            dynamic_cast<const DRW_LWPolyline*>(&entity)) {
        return addAssociativeRetainedBytes(sizeof(DRW_LWPolyline), estimate)
            && addEntityCommonRetainedBytes(*polyline, estimate)
            && addLWPolylineRetainedBytes(*polyline, estimate);
    }
    if (const auto* arc = dynamic_cast<const DRW_Arc*>(&entity)) {
        return addAssociativeRetainedBytes(sizeof(DRW_Arc), estimate)
            && addEntityCommonRetainedBytes(*arc, estimate);
    }
    if (const auto* ellipse = dynamic_cast<const DRW_Ellipse*>(&entity)) {
        return addAssociativeRetainedBytes(sizeof(DRW_Ellipse), estimate)
            && addEntityCommonRetainedBytes(*ellipse, estimate);
    }
    if (const auto* line = dynamic_cast<const DRW_Line*>(&entity)) {
        return addAssociativeRetainedBytes(sizeof(DRW_Line), estimate)
            && addEntityCommonRetainedBytes(*line, estimate);
    }
    return false;
}

bool addHatchRetainedBytes(
        const DRW_Hatch& hatch, std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(hatch.name, estimate)
        || !addStringPayloadBytes(hatch.gradName, estimate)
        || !addVectorPayloadBytes(hatch.patternLines, estimate)
        || !addVectorPayloadBytes(hatch.looplist, estimate)
        || !addVectorPayloadBytes(hatch.gradColors, estimate)
        || !addVectorPayloadBytes(hatch.seedPoints, estimate))
        return false;
    for (const DRW_Hatch::PatternLine& line : hatch.patternLines) {
        if (!addVectorPayloadBytes(line.dashList, estimate))
            return false;
    }
    for (const DRW_Hatch::GradientStop& stop : hatch.gradColors) {
        if (!addStringPayloadBytes(stop.colorName, estimate)
            || !addStringPayloadBytes(stop.colorBookName, estimate))
            return false;
    }
    for (const auto& loop : hatch.looplist) {
        if (loop == nullptr)
            continue;
        if (!addAssociativeRetainedBytes(sizeof(DRW_HatchLoop), estimate)
            || !addVectorPayloadBytes(loop->objlist, estimate)
            || !addVectorPayloadBytes(loop->m_boundaryHandles, estimate))
            return false;
        for (const auto& entity : loop->objlist) {
            if (entity == nullptr
                || !addHatchBoundaryEntityRetainedBytes(*entity, estimate))
                return false;
        }
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addMPolygonRetainedBytes(
        const DRW_MPolygon& polygon, std::size_t& estimate) noexcept {
    return addStringPayloadBytes(polygon.fillColorName, estimate)
        && addStringPayloadBytes(polygon.fillColorBookName, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addMTextRetainedBytes(
        const DRW_MText& mtext, std::size_t& estimate) noexcept {
    return addStringPayloadBytes(mtext.m_backgroundColorName, estimate)
        && addVectorPayloadBytes(mtext.m_r2018ColumnHeights, estimate)
        && addVectorPayloadBytes(mtext.m_r2018AnnotativeData, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addArcAlignedTextRetainedBytes(
        const DRW_ArcAlignedText& text, std::size_t& estimate) noexcept {
    return addStringPayloadBytes(text.m_textSize, estimate)
        && addStringPayloadBytes(text.m_xScale, estimate)
        && addStringPayloadBytes(text.m_charSpacing, estimate)
        && addStringPayloadBytes(text.m_offsetFromArc, estimate)
        && addStringPayloadBytes(text.m_rightOffset, estimate)
        && addStringPayloadBytes(text.m_leftOffset, estimate)
        && addStringPayloadBytes(text.m_fontName, estimate)
        && addStringPayloadBytes(text.m_bigFontName, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addTextRetainedBytes(
        const DRW_Text& text, std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(text.text, estimate)
        || !addStringPayloadBytes(text.style, estimate))
        return false;
    if (const auto* mtext = dynamic_cast<const DRW_MText*>(&text)) {
        if (!addMTextRetainedBytes(*mtext, estimate))
            return false;
    }
    if (const auto* columns = dynamic_cast<const DRW_MTextLegacyColumns*>(&text)) {
        if (columns->columnSource
            && (!addAssociativeRetainedBytes(sizeof(DRW_MTextLegacyColumns::Source), estimate)
                || !addVectorPayloadBytes(columns->columnSource->groups, estimate)))
            return false;
    }
    if (const auto* arcText =
            dynamic_cast<const DRW_ArcAlignedText*>(&text)) {
        if (!addArcAlignedTextRetainedBytes(*arcText, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addToleranceRetainedBytes(
        const DRW_Tolerance& tolerance, std::size_t& estimate) noexcept {
    return addStringPayloadBytes(tolerance.text, estimate)
        && addStringPayloadBytes(tolerance.dimStyleName, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addGeoPositionMarkerRetainedBytes(
        const DRW_GeoPositionMarker& marker,
        std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(marker.m_notes, estimate))
        return false;
    if (marker.mtext != nullptr) {
        // The callback copy owns a separate embedded MTEXT object, including
        // its common entity payload as well as text-specific storage.
        if (!addAssociativeRetainedBytes(sizeof(DRW_MText), estimate)
            || !addEntityCommonRetainedBytes(*marker.mtext, estimate)
            || !addTextRetainedBytes(*marker.mtext, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addSectionObjectRetainedBytes(
        const DRW_SectionObject& section,
        std::size_t& estimate) noexcept {
    return section.m_verts.size() <= DRW_SectionObject::kMaxVertices
        && section.m_blVerts.size() <= DRW_SectionObject::kMaxVertices
        && addStringPayloadBytes(section.m_name, estimate)
        && addVectorPayloadBytes(section.m_verts, estimate)
        && addVectorPayloadBytes(section.m_blVerts, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool estimateSectionRetainedBytes(
        const DRW_Section& section, std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_Section);
    if (section.m_sectionHandles.size()
            > static_cast<std::size_t>(DRW_Section::kMaxSectionCount)
        || section.m_types.size()
            > static_cast<std::size_t>(DRW_Section::kMaxSectionTypeCount)
        || section.dwgRawData().size()
            > DRW::kMaxDxfBinaryPayloadBytes
        || !addTableEntryRetainedBytes(section, estimate)
        || !addVectorPayloadBytes(section.m_sectionHandles, estimate)
        || !addStringPayloadBytes(section.m_destinationFile, estimate)
        || !addVectorPayloadBytes(section.m_types, estimate)
        || !addVectorPayloadBytes(section.dwgRawData(), estimate))
        return false;

    for (const DRW_SectionTypeSettings& type : section.m_types) {
        if (type.m_sourceHandles.size()
                > static_cast<std::size_t>(DRW_Section::kMaxSectionSourceCount)
            || type.m_geometry.size()
                > static_cast<std::size_t>(DRW_Section::kMaxSectionGeometryCount)
            || !addVectorPayloadBytes(type.m_sourceHandles, estimate)
            || !addStringPayloadBytes(type.m_destinationFile, estimate)
            || !addVectorPayloadBytes(type.m_geometry, estimate))
            return false;
        for (const DRW_SectionGeometrySettings& geometry : type.m_geometry) {
            if (!addStringPayloadBytes(geometry.m_layer, estimate)
                || !addStringPayloadBytes(geometry.m_lineType, estimate)
                || !addStringPayloadBytes(geometry.m_plotStyle, estimate)
                || !addStringPayloadBytes(geometry.m_hatchPattern, estimate)
                || !addStringPayloadBytes(geometry.m_colorName, estimate)
                || !addStringPayloadBytes(geometry.m_colorBookName, estimate))
                return false;
        }
    }
    return estimate <= dx_iface::SectionCaptureMaxRetainedBytes;
}

bool addOle2FrameRetainedBytes(
        const DRW_Ole2Frame& frame, std::size_t& estimate) noexcept {
    return frame.m_payloadBytes.size() <= DRW_Ole2Frame::kMaxOlePayloadBytes
        && addStringPayloadBytes(frame.m_oleClient, estimate)
        && addVectorPayloadBytes(frame.m_rawBytes, estimate)
        && addVectorPayloadBytes(frame.m_payloadBytes, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addOleFrameRetainedBytes(
        const DRW_OleFrame& frame, std::size_t& estimate) noexcept {
    return frame.m_payloadBytes.size() <= DRW_OleFrame::kMaxOlePayloadBytes
        && addVectorPayloadBytes(frame.m_rawBytes, estimate)
        && addVectorPayloadBytes(frame.m_payloadBytes, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addShapeRetainedBytes(
        const DRW_Shape& shape, std::size_t& estimate) noexcept {
    return addStringPayloadBytes(shape.m_styleName, estimate)
        && addVectorPayloadBytes(shape.m_rawBytes, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addAttributeRetainedBytes(
        const DRW_Attrib& attribute, std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(attribute.tag, estimate)
        || !addStringPayloadBytes(attribute.m_r2018OuterAnnotativeAppIdName,
                                  estimate)
        || !addVectorPayloadBytes(
                attribute.m_r2018OuterAnnotativeData, estimate)
        || !addTextRetainedBytes(attribute, estimate))
        return false;
    if (attribute.mtext != nullptr) {
        if (!addAssociativeRetainedBytes(
                sizeof(DRW_MText), estimate)
            // Nested MTEXT owns the same common strings, variants and
            // metadata vectors as a standalone entity. Its copy retains all
            // of them, not only the text/column/background-specific payload.
            || !addEntityCommonRetainedBytes(*attribute.mtext, estimate)
            || !addMTextRetainedBytes(*attribute.mtext, estimate)
            || !addStringPayloadBytes(
                    attribute.mtext->text, estimate)
            || !addStringPayloadBytes(
                    attribute.mtext->style, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addInsertRetainedBytes(
        const DRW_Insert& insert, std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(insert.name, estimate)
        || !addVectorPayloadBytes(insert.attribHandles, estimate)
        || !addVectorPayloadBytes(insert.attlist, estimate))
        return false;
    for (const auto& attribute : insert.attlist) {
        if (attribute == nullptr)
            continue;
        if (!addAssociativeRetainedBytes(sizeof(DRW_Attrib), estimate)
            || !addEntityCommonRetainedBytes(*attribute, estimate)
            || !addAttributeRetainedBytes(*attribute, estimate))
            return false;
    }
    if (insert.seqEndEntity != nullptr) {
        if (!addAssociativeRetainedBytes(sizeof(DRW_SeqEnd), estimate)
            || !addEntityCommonRetainedBytes(*insert.seqEndEntity, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addCadValueRetainedBytes(
        const DRW_CadValue& value, std::size_t& estimate) noexcept {
    return estimateTableEntryVariantBytes(&value.m_value, estimate)
        && addStringPayloadBytes(value.m_formatString, estimate)
        && addStringPayloadBytes(value.m_valueString, estimate)
        && addVectorPayloadBytes(value.m_rawData, estimate);
}

bool addTableContentRetainedBytes(
        const DRW_TableContent& content, std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(content.m_name, estimate)
        || !addStringPayloadBytes(content.m_description, estimate)
        || !addVectorPayloadBytes(content.m_columns, estimate)
        || !addVectorPayloadBytes(content.m_rows, estimate)
        || !addVectorPayloadBytes(content.m_fieldHandles, estimate)
        || !addVectorPayloadBytes(content.m_mergedRanges, estimate)
        || !addVectorPayloadBytes(content.m_subrecordRanges, estimate))
        return false;
    for (const auto& range : content.m_subrecordRanges)
        if (!addStringPayloadBytes(range.m_name, estimate)) return false;
    for (const DRW_TableColumn& column : content.m_columns) {
        if (!addStringPayloadBytes(column.m_name, estimate))
            return false;
    }
    for (const DRW_TableRow& row : content.m_rows) {
        if (!addVectorPayloadBytes(row.m_cells, estimate))
            return false;
        for (const DRW_TableCell& cell : row.m_cells) {
            if (!addStringPayloadBytes(cell.m_toolTip, estimate)
                || !addStringPayloadBytes(cell.m_textStyleName, estimate)
                || !addVectorPayloadBytes(cell.m_attributes, estimate)
                || !addVectorPayloadBytes(cell.m_contents, estimate))
                return false;
            for (const DRW_TableCellAttribute& attribute :
                    cell.m_attributes) {
                if (!addStringPayloadBytes(attribute.m_text, estimate))
                    return false;
            }
            for (const DRW_TableCellContent& cellContent : cell.m_contents) {
                if (!addStringPayloadBytes(cellContent.m_text, estimate)
                    || !addCadValueRetainedBytes(
                            cellContent.m_value, estimate))
                    return false;
            }
        }
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addTableRetainedBytes(
        const DRW_Table& table, std::size_t& estimate) noexcept {
    return addTableContentRetainedBytes(table.m_content, estimate);
}

bool addTableSourceColorBytes(
        const DRW_TableStyleCmcColor& color, std::size_t& bytes) noexcept {
    return addStringPayloadBytes(color.m_name, bytes)
        && addStringPayloadBytes(color.m_bookName, bytes);
}

bool addTableSourceFormatBytes(
        const DRW_TableStyleContentFormat& format, std::size_t& bytes) noexcept {
    return addStringPayloadBytes(format.m_valueFormatString, bytes)
        && addTableSourceColorBytes(format.m_contentColorCmc, bytes);
}

bool addTableSourceStyleBytes(
        const DRW_TableStyleCellStyle& style, std::size_t& bytes) noexcept {
    if (!addStringPayloadBytes(style.m_name, bytes)
        || !addTableSourceColorBytes(style.m_backgroundColorCmc, bytes)
        || !addTableSourceFormatBytes(style.m_contentFormat, bytes)
        || !addVectorPayloadBytes(style.m_borders, bytes))
        return false;
    for (const auto& border : style.m_borders)
        if (!addTableSourceColorBytes(border.m_colorCmc, bytes)) return false;
    return true;
}

bool addTableSourceObjectNodeBytes(
        const DRW_TableEntry& object, std::size_t& bytes) noexcept {
    // The reusable object estimator charges the list headers and variants;
    // these source snapshots also charge both levels of list-node links.
    if (!addAssociativeSlotBytes(object.appData.size(), 2u * sizeof(void*), bytes)) return false;
    for (const auto& group : object.appData)
        if (!addAssociativeSlotBytes(group.size(), 2u * sizeof(void*), bytes)) return false;
    return true;
}

bool estimateTableContentSourceBytes(
        const DRW_TableContentObject& content, std::size_t& bytes) noexcept {
    bytes = sizeof(DRW_TableContentObject);
    if (!addTableEntryRetainedBytes(content, bytes)
        || !addTableSourceObjectNodeBytes(content, bytes)
        || !addTableContentRetainedBytes(content.m_content, bytes)) return false;
    if (!content.m_dxfMetadata) return true;
    const auto& metadata = *content.m_dxfMetadata;
    const auto scopeBytes = [&bytes](const DRW_TableContentDxfMetadata::Scope& scope) {
        if (!addVectorPayloadBytes(scope.m_customItems, bytes)
            || !addTableSourceStyleBytes(scope.m_style, bytes)) return false;
        for (const auto& item : scope.m_customItems)
            if (!addStringPayloadBytes(item.m_name, bytes)
                || !addCadValueRetainedBytes(item.m_value, bytes)) return false;
        return true;
    };
    // Charge the full shared companion per baseline, including its control
    // block/lease overhead. Sharing is never used to bypass adapter ceilings.
    if (!addAssociativeRetainedBytes(sizeof(DRW_TableContentDxfMetadata)
            + 8u * sizeof(void*), bytes)
        || !addVectorPayloadBytes(metadata.m_columns, bytes)
        || !addVectorPayloadBytes(metadata.m_rows, bytes)
        || !addTableSourceStyleBytes(metadata.m_tableStyle, bytes)) return false;
    for (const auto& column : metadata.m_columns)
        if (!scopeBytes(column)) return false;
    for (const auto& row : metadata.m_rows) {
        if (!scopeBytes(row.m_scope) || !addVectorPayloadBytes(row.m_cells, bytes)) return false;
        for (const auto& cell : row.m_cells) {
            if (!scopeBytes(cell.m_scope)
                || !addVectorPayloadBytes(cell.m_contentFormats, bytes)
                || !addVectorPayloadBytes(cell.m_geometry, bytes)) return false;
            for (const auto& format : cell.m_contentFormats) {
                if (format && (!addAssociativeRetainedBytes(
                        sizeof(DRW_TableStyleContentFormat) + 4u * sizeof(void*), bytes)
                    || !addTableSourceFormatBytes(*format, bytes))) return false;
            }
        }
    }
    return bytes <= kMaxAdapterTypedEntityRetainedBytes;
}

bool estimateTableGeometrySourceBytes(
        const DRW_TableGeometry& geometry, std::size_t& bytes) noexcept {
    bytes = sizeof(DRW_TableGeometry);
    if (!addTableEntryRetainedBytes(geometry, bytes)
        || !addTableSourceObjectNodeBytes(geometry, bytes)
        || !addVectorPayloadBytes(geometry.m_cells, bytes)) return false;
    for (const auto& cell : geometry.m_cells)
        if (!addVectorPayloadBytes(cell.m_contents, bytes)) return false;
    return bytes <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addDimensionRetainedBytes(
        const DRW_Dimension& dimension, std::size_t& estimate) noexcept {
    return addAssociativeRetainedBytes(
               dimension.retainedStringPayloadBytes(), estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addLeaderRetainedBytes(
        const DRW_Leader& leader, std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(leader.style, estimate)
        || !addVectorPayloadBytes(leader.vertexlist, estimate))
        return false;
    for (const auto& point : leader.vertexlist) {
        if (point != nullptr
            && !addAssociativeRetainedBytes(sizeof(DRW_Coord), estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addMLeaderRetainedBytes(
        const DRW_MLeader& mleader, std::size_t& estimate) noexcept {
    const DRW_MLeaderAnnotContext& context = mleader.context;
    if (!addVectorPayloadBytes(mleader.arrowHeads, estimate)
        || !addVectorPayloadBytes(mleader.blockLabels, estimate)
        // DXF parsing keeps one retained-string accounting slot per label;
        // charge the bounded cardinality even for caller-built MLeaders.
        || !addAssociativeSlotBytes(mleader.blockLabels.size(),
                sizeof(std::size_t), estimate)
        || !addStringPayloadBytes(context.textLabel, estimate)
        || !addVectorPayloadBytes(context.columnSizes, estimate)
        || !addVectorPayloadBytes(context.roots, estimate))
        return false;
    for (const DRW_MLeader::BlockLabelEntry& label : mleader.blockLabels) {
        if (!addStringPayloadBytes(label.labelText, estimate))
            return false;
    }
    for (const DRW_MLeaderRoot& root : context.roots) {
        if (!addVectorPayloadBytes(root.breaks, estimate)
            || !addVectorPayloadBytes(root.leaderLines, estimate))
            return false;
        for (const DRW_MLeaderLeaderLine& line : root.leaderLines) {
            if (!addVectorPayloadBytes(line.points, estimate)
                || !addVectorPayloadBytes(line.breaks, estimate))
                return false;
        }
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool estimateTypedEntityRetainedBytes(
        const DRW_Entity& entity, std::size_t inlineBytes,
        std::size_t& estimate) noexcept {
    estimate = inlineBytes;
    if (!addEntityCommonRetainedBytes(entity, estimate))
        return false;
    if (const auto* proxy = dynamic_cast<const DRW_ProxyEntity*>(&entity)) {
        if (!addStringPayloadBytes(proxy->m_proxySubclass, estimate)
            || !addVectorPayloadBytes(proxy->m_entityData, estimate)
            || !addVectorPayloadBytes(proxy->m_unknownData, estimate)
            || !addVectorPayloadBytes(proxy->m_objectIdRefs, estimate))
            return false;
    }
    if (const auto* modeler =
            dynamic_cast<const DRW_ModelerGeometry*>(&entity)) {
        if (!addModelerGeometryRetainedBytes(*modeler, estimate))
            return false;
    }
    if (const auto* surface = dynamic_cast<const DRW_Surface*>(&entity)) {
        if (!addSurfaceRetainedBytes(*surface, estimate))
            return false;
    }
    if (const auto* mesh = dynamic_cast<const DRW_Mesh*>(&entity)) {
        if (!addMeshRetainedBytes(*mesh, estimate))
            return false;
    }
    if (const auto* image = dynamic_cast<const DRW_Image*>(&entity)) {
        if (!addImageRetainedBytes(*image, estimate))
            return false;
    }
    if (const auto* cloud =
            dynamic_cast<const DRW_PointCloudEx*>(&entity)) {
        if (cloud->croppings.size() > DRW_PointCloudEx::kMaxItems
            || !addStringPayloadBytes(cloud->name, estimate)
            || !addStringPayloadBytes(cloud->intensityColorScheme, estimate)
            || !addStringPayloadBytes(cloud->currentColorScheme, estimate)
            || !addStringPayloadBytes(cloud->classificationColorScheme,
                                      estimate)
            || !addAssociativeSlotBytes(cloud->croppings.size(),
                    sizeof(DRW_PointCloudExCropping), estimate))
            return false;
        for (const DRW_PointCloudExCropping& cropping : cloud->croppings) {
            if (cropping.points.size() > DRW_PointCloudEx::kMaxItems
                || !addAssociativeSlotBytes(cropping.points.size(),
                        sizeof(DRW_Coord), estimate))
                return false;
        }
    }
    if (const auto* viewport =
            dynamic_cast<const DRW_Viewport*>(&entity)) {
        if (!addViewportRetainedBytes(*viewport, estimate))
            return false;
    }
    if (const auto* spline = dynamic_cast<const DRW_Spline*>(&entity)) {
        if (!addSplineRetainedBytes(*spline, estimate))
            return false;
    }
    if (const auto* lwPolyline =
            dynamic_cast<const DRW_LWPolyline*>(&entity)) {
        if (!addLWPolylineRetainedBytes(*lwPolyline, estimate))
            return false;
    }
    if (const auto* polyline = dynamic_cast<const DRW_Polyline*>(&entity)) {
        if (!addPolylineRetainedBytes(*polyline, estimate))
            return false;
    }
    if (const auto* mline = dynamic_cast<const DRW_MLine*>(&entity)) {
        if (!addMLineRetainedBytes(*mline, estimate))
            return false;
    }
    if (const auto* hatch = dynamic_cast<const DRW_Hatch*>(&entity)) {
        if (!addHatchRetainedBytes(*hatch, estimate))
            return false;
    }
    if (const auto* polygon = dynamic_cast<const DRW_MPolygon*>(&entity)) {
        if (!addMPolygonRetainedBytes(*polygon, estimate))
            return false;
    }
    if (const auto* text = dynamic_cast<const DRW_Text*>(&entity)) {
        if (!addTextRetainedBytes(*text, estimate))
            return false;
    }
    if (const auto* tolerance =
            dynamic_cast<const DRW_Tolerance*>(&entity)) {
        if (!addToleranceRetainedBytes(*tolerance, estimate))
            return false;
    }
    if (const auto* marker =
            dynamic_cast<const DRW_GeoPositionMarker*>(&entity)) {
        if (!addGeoPositionMarkerRetainedBytes(*marker, estimate))
            return false;
    }
    if (const auto* section =
            dynamic_cast<const DRW_SectionObject*>(&entity)) {
        if (!addSectionObjectRetainedBytes(*section, estimate))
            return false;
    }
    if (const auto* shape = dynamic_cast<const DRW_Shape*>(&entity)) {
        if (!addShapeRetainedBytes(*shape, estimate))
            return false;
    }
    if (const auto* ole2 = dynamic_cast<const DRW_Ole2Frame*>(&entity)) {
        if (!addOle2FrameRetainedBytes(*ole2, estimate))
            return false;
    }
    if (const auto* ole = dynamic_cast<const DRW_OleFrame*>(&entity)) {
        if (!addOleFrameRetainedBytes(*ole, estimate))
            return false;
    }
    if (const auto* attribute = dynamic_cast<const DRW_Attrib*>(&entity)) {
        if (!addAttributeRetainedBytes(*attribute, estimate))
            return false;
    }
    if (const auto* attdef = dynamic_cast<const DRW_Attdef*>(&entity)) {
        if (!addStringPayloadBytes(attdef->prompt, estimate))
            return false;
    }
    if (const auto* insert = dynamic_cast<const DRW_Insert*>(&entity)) {
        if (!addInsertRetainedBytes(*insert, estimate))
            return false;
    }
    if (const auto* table = dynamic_cast<const DRW_Table*>(&entity)) {
        if (!addTableRetainedBytes(*table, estimate))
            return false;
    }
    if (const auto* dimension =
            dynamic_cast<const DRW_Dimension*>(&entity)) {
        if (!addDimensionRetainedBytes(*dimension, estimate))
            return false;
    }
    if (const auto* leader = dynamic_cast<const DRW_Leader*>(&entity)) {
        if (!addLeaderRetainedBytes(*leader, estimate))
            return false;
    }
    if (const auto* mleader = dynamic_cast<const DRW_MLeader*>(&entity)) {
        if (!addMLeaderRetainedBytes(*mleader, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool estimateTypedBlockRetainedBytes(
        const DRW_Block& block, bool includeContainerStorage,
        std::size_t& estimate) noexcept {
    estimate = includeContainerStorage
        ? sizeof(dx_ifaceBlock) + dx_iface::TypedBlockListNodeBytes : 0u;
    return addEntityCommonRetainedBytes(block, estimate)
        && addStringPayloadBytes(block.name, estimate)
        && addStringPayloadBytes(block.xrefPath, estimate)
        && addStringPayloadBytes(block.description, estimate)
        && addVectorPayloadBytes(block.previewData, estimate)
        && estimate <= kMaxAdapterTypedBlockRetainedBytes;
}

bool estimateAppIdTypedBytes(
        const DRW_AppId& appId, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_AppId);
    itemCount = 0u;
    return addTableEntryRetainedBytes(appId, estimate)
        && addAssociativeRetainedBytes(appId.dwgNameSourceRetainedBytes(), estimate)
        && estimate <= kMaxAdapterBasicTableRetainedBytes;
}

bool estimateLayerTypedBytes(
        const DRW_Layer& layer, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_Layer);
    itemCount = 0u;
    return addTableEntryRetainedBytes(layer, estimate)
        && addAssociativeRetainedBytes(layer.dwgNameSourceRetainedBytes(), estimate)
        && addStringPayloadBytes(layer.lineType, estimate)
        && addStringPayloadBytes(layer.colorName, estimate)
        && addStringPayloadBytes(layer.colorDwgName(), estimate)
        && addStringPayloadBytes(layer.colorDwgBookName(), estimate)
        && addStringPayloadBytes(layer.handlePlotS, estimate)
        && addStringPayloadBytes(layer.handleMaterialS, estimate)
        && estimate <= kMaxAdapterBasicTableRetainedBytes;
}

bool estimateLTypeTypedBytes(
        const DRW_LType& lineType, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_LType);
    itemCount = 0u;
    const auto addItems = [&itemCount](std::size_t count) {
        if (itemCount > kMaxAdapterBasicTableItems
            || count > kMaxAdapterBasicTableItems - itemCount)
            return false;
        itemCount += count;
        return true;
    };
    if (!addTableEntryRetainedBytes(lineType, estimate)
        || !addStringPayloadBytes(lineType.desc, estimate)
        || !addVectorPayloadBytes(lineType.path, estimate)
        || !addItems(lineType.path.size())
        || !addVectorPayloadBytes(lineType.segments, estimate)
        || !addItems(lineType.segments.size())
        || !addVectorPayloadBytes(lineType.shapeHandles, estimate)
        || !addItems(lineType.shapeHandles.size())
        || !addAssociativeSlotBytes(lineType.synchronizedLengthCount(),
                sizeof(double), estimate)
        || !addItems(lineType.synchronizedLengthCount())
        || !addAssociativeSlotBytes(lineType.retainedSegmentTextCount(),
                sizeof(std::size_t), estimate)
        || !addItems(lineType.retainedSegmentTextCount()))
        return false;
    for (const DRW_LTypeSegment& segment : lineType.segments) {
        if (!addStringPayloadBytes(segment.text, estimate))
            return false;
    }
    return estimate <= kMaxAdapterBasicTableRetainedBytes;
}

bool estimateViewTypedBytes(
        const DRW_View& view, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_View);
    itemCount = 0u;
    return addTableEntryRetainedBytes(view, estimate)
        && addStringPayloadBytes(view.m_ambientColorName, estimate)
        && addStringPayloadBytes(view.ambientColorDwgCmc().colorName,
                                 estimate)
        && addStringPayloadBytes(view.ambientColorDwgCmc().bookName,
                                 estimate)
        && estimate <= kMaxAdapterBasicTableRetainedBytes;
}

bool estimateVportTypedBytes(
        const DRW_Vport& vport, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_Vport);
    itemCount = 0u;
    return addTableEntryRetainedBytes(vport, estimate)
        && addStringPayloadBytes(vport.ambientColorName, estimate)
        && addStringPayloadBytes(vport.ambientColorDwgCmc().colorName,
                                 estimate)
        && addStringPayloadBytes(vport.ambientColorDwgCmc().bookName,
                                 estimate)
        && estimate <= kMaxAdapterBasicTableRetainedBytes;
}

bool estimateTextStyleTypedBytes(
        const DRW_Textstyle& textStyle, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_Textstyle);
    itemCount = 0u;
    return addTableEntryRetainedBytes(textStyle, estimate)
        && addStringPayloadBytes(textStyle.font, estimate)
        && addStringPayloadBytes(textStyle.bigFont, estimate)
        && estimate <= kMaxAdapterBasicTableRetainedBytes;
}

bool estimateLayoutTypedBytes(
        const DRW_Layout& layout, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_Layout);
    itemCount = layout.viewportHandles.size();
    if (itemCount > DRW_Layout::kMaxViewportCount
        || !addTableEntryRetainedBytes(layout, estimate)
        || !addStringPayloadBytes(layout.pageSetupName, estimate)
        || !addStringPayloadBytes(layout.printerConfig, estimate)
        || !addStringPayloadBytes(layout.paperSize, estimate)
        || !addStringPayloadBytes(layout.plotViewName, estimate)
        || !addStringPayloadBytes(layout.currentStyleSheet, estimate)
        || !addVectorPayloadBytes(layout.viewportHandles, estimate))
        return false;
    return estimate <= kMaxAdapterBasicTableRetainedBytes;
}

bool estimatePlotSettingsTypedBytes(
        const DRW_PlotSettings& settings,
        std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_PlotSettings);
    return addTableEntryRetainedBytes(settings, estimate)
        && addStringPayloadBytes(settings.pageSetupName, estimate)
        && addStringPayloadBytes(settings.printerConfig, estimate)
        && addStringPayloadBytes(settings.paperSize, estimate)
        && addStringPayloadBytes(settings.plotViewName, estimate)
        && addStringPayloadBytes(settings.currentStyleSheet, estimate)
        && addVectorPayloadBytes(settings.dwgEedAppIdReferences, estimate)
        && addVectorPayloadBytes(settings.dwgEedLayerReferences, estimate)
        && addAssociativeSlotBytes(1u, 2u * sizeof(void*), estimate)
        && estimate <= dx_iface::PlotSettingsCaptureMaxRetainedBytes;
}

bool estimateGeoDataTypedBytes(
        const DRW_GeoData& data, std::size_t& estimate) noexcept {
    using GeoDataMapValue =
        std::pair<const dx_data::GeoDataKey, DRW_GeoData>;
    using GeoDataSourceRoleValue = std::pair<const dx_data::GeoDataKey,
        std::pair<std::int32_t, std::uint32_t>>;
    estimate = sizeof(GeoDataMapValue) + sizeof(GeoDataSourceRoleValue)
        + 8u * sizeof(void*);
    if (data.m_points.size() > DRW_GeoData::kMaxMeshItems
        || data.m_faces.size() > DRW_GeoData::kMaxMeshItems
        || !addTableEntryRetainedBytes(data, estimate)
        || !addVectorPayloadBytes(data.m_points, estimate)
        || !addVectorPayloadBytes(data.m_faces, estimate)
        || !addStringPayloadBytes(data.m_coordinateSystemDefinition, estimate)
        || !addStringPayloadBytes(data.m_geoRssTag, estimate)
        || !addStringPayloadBytes(data.m_observationFromTag, estimate)
        || !addStringPayloadBytes(data.m_observationToTag, estimate)
        || !addStringPayloadBytes(data.m_observationCoverageTag, estimate)
        || !addStringPayloadBytes(
               data.m_legacy.m_coordinateSystemDescription, estimate)
        || !addStringPayloadBytes(data.m_legacy.m_coordinateSystemDatum,
                                  estimate))
        return false;
    return estimate <= kMaxAdapterGeoDataRetainedBytes;
}

bool estimateRasterVariablesTypedBytes(
        const DRW_RasterVariables& data, std::size_t& estimate) noexcept {
    using RasterVariablesMapValue = std::pair<
        const dx_data::RasterVariablesKey, DRW_RasterVariables>;
    estimate = sizeof(RasterVariablesMapValue) + 4u * sizeof(void*);
    return addTableEntryRetainedBytes(data, estimate)
        && estimate <= kMaxAdapterRasterVariablesRetainedBytes;
}

bool estimateWipeoutVariablesTypedBytes(
        const DRW_WipeoutVariables& data, std::size_t& estimate) noexcept {
    using WipeoutVariablesMapValue = std::pair<
        const dx_data::WipeoutVariablesKey, DRW_WipeoutVariables>;
    estimate = sizeof(WipeoutVariablesMapValue) + 4u * sizeof(void*);
    return addTableEntryRetainedBytes(data, estimate)
        && estimate <= kMaxAdapterWipeoutVariablesRetainedBytes;
}

bool estimateDimensionAssociationTypedBytes(
        const DRW_DimensionAssociation& data,
        std::size_t& estimate) noexcept {
    using DimensionAssociationMapValue = std::pair<
        const dx_data::DimensionAssociationKey,
        DRW_DimensionAssociation>;
    estimate = sizeof(DimensionAssociationMapValue) + 4u * sizeof(void*);
    if (!addTableEntryRetainedBytes(data, estimate)
        || !addVectorPayloadBytes(data.m_osnapRefs, estimate))
        return false;
    for (const DRW_DimensionAssociationOsnapRef& ref : data.m_osnapRefs) {
        if (!addStringPayloadBytes(ref.m_className, estimate)
            || !addVectorPayloadBytes(ref.m_objectHandles, estimate)
            || !addStringPayloadBytes(ref.m_xrefObjectHandleString, estimate)
            || !addStringPayloadBytes(
                   ref.m_intersectionXrefObjectHandleString, estimate))
            return false;
    }
    return estimate <= kMaxAdapterDimensionAssociationRetainedBytes;
}

bool estimateDbColorTypedBytes(
        const DRW_DbColor& data, std::size_t& estimate) noexcept {
    using DbColorMapValue = std::pair<
        const dx_data::DwgDbColorKey, DRW_DbColor>;
    estimate = sizeof(DbColorMapValue) + 4u * sizeof(void*);
    return addTableEntryRetainedBytes(data, estimate)
        && addStringPayloadBytes(data.bookName, estimate)
        && estimate <= dx_iface::DwgDbColorCaptureMaxRetainedBytes;
}

bool samePlotSettingsPendingReference(
        const DRW_TableEntry::PendingHandleRef& left,
        const DRW_TableEntry::PendingHandleRef& right) noexcept {
    return left.indexInExtData == right.indexInExtData
        && left.handleRef == right.handleRef
        && left.rawHandleRef == right.rawHandleRef
        && left.useRawHandleRef == right.useRawHandleRef;
}

bool samePlotSettingsSourceModel(const DRW_PlotSettings& left,
                                 const DRW_PlotSettings& right) noexcept {
    if (left.tType != right.tType || left.handle != right.handle
        || left.parentHandle != right.parentHandle || left.name != right.name
        || left.flags != right.flags || left.reactorHandles != right.reactorHandles
        || left.xDictHandle != right.xDictHandle
        || left.extensionDictionaryFlag() != right.extensionDictionaryFlag()
        || left.reactorCount() != right.reactorCount()
        || left.hasDwgCommonLinkTail() != right.hasDwgCommonLinkTail()
        || left.hasDataStorageBinaryData() != right.hasDataStorageBinaryData()
        || left.extData.size() != right.extData.size()
        || left.appData.size() != right.appData.size()
        || left.dwgEedAppIdReferences.size()
            != right.dwgEedAppIdReferences.size()
        || left.dwgEedLayerReferences.size()
            != right.dwgEedLayerReferences.size())
        return false;

    for (std::size_t index = 0; index < left.extData.size(); ++index) {
        const DRW_Variant* a = left.extData[index];
        const DRW_Variant* b = right.extData[index];
        if (a == nullptr || b == nullptr || !retainedVariantEqual(*a, *b)
            || a->rawDwgLayerReference() != b->rawDwgLayerReference())
            return false;
    }
    auto leftApp = left.appData.begin();
    auto rightApp = right.appData.begin();
    for (; leftApp != left.appData.end(); ++leftApp, ++rightApp) {
        if (leftApp->size() != rightApp->size())
            return false;
        auto a = leftApp->begin();
        auto b = rightApp->begin();
        for (; a != leftApp->end(); ++a, ++b)
            if (!retainedVariantEqual(*a, *b)
                || a->rawDwgLayerReference()
                    != b->rawDwgLayerReference())
                return false;
    }
    for (std::size_t index = 0;
         index < left.dwgEedAppIdReferences.size(); ++index)
        if (!samePlotSettingsPendingReference(
                left.dwgEedAppIdReferences[index],
                right.dwgEedAppIdReferences[index]))
            return false;
    for (std::size_t index = 0;
         index < left.dwgEedLayerReferences.size(); ++index)
        if (!samePlotSettingsPendingReference(
                left.dwgEedLayerReferences[index],
                right.dwgEedLayerReferences[index]))
            return false;

    const std::array<double, 17> leftDoubles{{
        left.marginLeft, left.marginBottom, left.marginRight, left.marginTop,
        left.paperWidth, left.paperHeight, left.plotOriginX, left.plotOriginY,
        left.windowMinX, left.windowMinY, left.windowMaxX, left.windowMaxY,
        left.realWorldUnits, left.drawingUnits, left.scaleFactor,
        left.paperImageOriginX, left.paperImageOriginY}};
    const std::array<double, 17> rightDoubles{{
        right.marginLeft, right.marginBottom, right.marginRight, right.marginTop,
        right.paperWidth, right.paperHeight, right.plotOriginX, right.plotOriginY,
        right.windowMinX, right.windowMinY, right.windowMaxX, right.windowMaxY,
        right.realWorldUnits, right.drawingUnits, right.scaleFactor,
        right.paperImageOriginX, right.paperImageOriginY}};
    for (std::size_t index = 0; index < leftDoubles.size(); ++index)
        if (!retainedDoubleEqual(leftDoubles[index], rightDoubles[index]))
            return false;
    return left.plotLayoutFlags == right.plotLayoutFlags
        && left.paperUnits == right.paperUnits
        && left.plotRotation == right.plotRotation
        && left.pageSetupName == right.pageSetupName
        && left.printerConfig == right.printerConfig
        && left.paperSize == right.paperSize
        && left.plotViewName == right.plotViewName
        && left.currentStyleSheet == right.currentStyleSheet
        && left.plotType == right.plotType
        && left.scaleType == right.scaleType
        && left.shadePlotMode == right.shadePlotMode
        && left.shadePlotResLevel == right.shadePlotResLevel
        && left.shadePlotCustomDPI == right.shadePlotCustomDPI
        && left.plotViewHandle.ref == right.plotViewHandle.ref
        && left.shadePlotHandle.ref == right.shadePlotHandle.ref;
}

bool samePlotSettingsFields(const DRW_PlotSettings& source,
                            const DRW_PlotSettings& actual) noexcept {
    const std::array<double, 17> sourceDoubles{{
        source.marginLeft, source.marginBottom, source.marginRight,
        source.marginTop, source.paperWidth, source.paperHeight,
        source.plotOriginX, source.plotOriginY, source.windowMinX,
        source.windowMinY, source.windowMaxX, source.windowMaxY,
        source.realWorldUnits, source.drawingUnits, source.scaleFactor,
        source.paperImageOriginX, source.paperImageOriginY}};
    const std::array<double, 17> actualDoubles{{
        actual.marginLeft, actual.marginBottom, actual.marginRight,
        actual.marginTop, actual.paperWidth, actual.paperHeight,
        actual.plotOriginX, actual.plotOriginY, actual.windowMinX,
        actual.windowMinY, actual.windowMaxX, actual.windowMaxY,
        actual.realWorldUnits, actual.drawingUnits, actual.scaleFactor,
        actual.paperImageOriginX, actual.paperImageOriginY}};
    for (std::size_t index = 0; index < sourceDoubles.size(); ++index)
        if (!retainedDoubleEqual(sourceDoubles[index], actualDoubles[index]))
            return false;
    return source.pageSetupName == actual.pageSetupName
        && source.printerConfig == actual.printerConfig
        && source.paperSize == actual.paperSize
        && source.plotViewName == actual.plotViewName
        && source.currentStyleSheet == actual.currentStyleSheet
        && source.plotLayoutFlags == actual.plotLayoutFlags
        && source.paperUnits == actual.paperUnits
        && source.plotRotation == actual.plotRotation
        && source.plotType == actual.plotType
        && source.scaleType == actual.scaleType
        && source.shadePlotMode == actual.shadePlotMode
        && source.shadePlotResLevel == actual.shadePlotResLevel
        && source.shadePlotCustomDPI == actual.shadePlotCustomDPI
        && source.plotViewHandle.ref == actual.plotViewHandle.ref
        && source.shadePlotHandle.ref == actual.shadePlotHandle.ref;
}

bool isAsciiPlotSettingsText(const std::string& value) noexcept {
    return std::all_of(value.begin(), value.end(), [](unsigned char ch) {
        return ch < 0x80u;
    });
}

bool isSupportedDwgPlotSettingsSourceProfile(
        const DRW_PlotSettings& source, DRW::Version version) noexcept {
    const std::array<double, 17> values{{
        source.marginLeft, source.marginBottom, source.marginRight,
        source.marginTop, source.paperWidth, source.paperHeight,
        source.plotOriginX, source.plotOriginY, source.windowMinX,
        source.windowMinY, source.windowMaxX, source.windowMaxY,
        source.realWorldUnits, source.drawingUnits, source.scaleFactor,
        source.paperImageOriginX, source.paperImageOriginY}};
    return version >= DRW::AC1015 && version <= DRW::AC1027
        && source.tType == DRW::PLOTSETTINGS
        && source.handle != 0u && source.handle != DRW::NoHandle
        && source.parentHandle != 0u
        && source.parentHandle != DRW::NoHandle
        && source.pageSetupName.size()
            <= dx_iface::PlotSettingsCaptureMaxRetainedBytes
        && !source.pageSetupName.empty()
        && isAsciiPlotSettingsText(source.pageSetupName)
        && isAsciiPlotSettingsText(source.printerConfig)
        && isAsciiPlotSettingsText(source.paperSize)
        && isAsciiPlotSettingsText(source.plotViewName)
        && isAsciiPlotSettingsText(source.currentStyleSheet)
        && source.name.empty() && source.flags == 0
        && source.shadePlotMode >= 0 && source.shadePlotMode <= 3
        && source.shadePlotHandle.ref == 0u
        && source.plotViewHandle.ref == 0u
        && !source.hasDataStorageBinaryData()
        && std::all_of(values.begin(), values.end(), [](double value) {
            return std::isfinite(value);
        });
}

bool isPlotSettingsFieldCode(int code, DRW::Version version) noexcept {
    switch (code) {
    case 1: case 2: case 4: case 6: case 7:
    case 40: case 41: case 42: case 43: case 44: case 45: case 46:
    case 47: case 48: case 49: case 70: case 72: case 73: case 74:
    case 75: case 140: case 141: case 142: case 143: case 147: case 148:
    case 149:
        return true;
    case 76: case 77: case 78:
        return version > DRW::AC1015;
    default:
        return false;
    }
}

bool isSupportedPlotSettingsXdataCode(int code) noexcept {
    return (code >= 1000 && code <= 1005)
        || (code >= 1010 && code <= 1013)
        || (code >= 1020 && code <= 1023)
        || (code >= 1030 && code <= 1033)
        || (code >= 1040 && code <= 1042)
        || code == 1070 || code == 1071;
}

bool parsePlotSettingsHexHandle(std::string_view text,
                                std::uint32_t& handle) noexcept {
    handle = 0u;
    if (text.empty())
        return false;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(),
                                        handle, 16);
    return parsed.ec == std::errc{}
        && parsed.ptr == text.data() + text.size()
        && handle != 0u && handle != DRW::NoHandle;
}

// Independently inspect physical DXF group boundaries before trusting the
// production parseCode result. Every writer-owned AcDbPlotSettings field must
// occur once; appdata and XDATA are admitted only as separately compared
// common metadata.
}
