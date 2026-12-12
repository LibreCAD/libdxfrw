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
bool parseRawAcDbPlaceholderReferences(
        const DRW_RawDxfObject& object,
        RawAcDbPlaceholderReferences& references) {
    if (object.handle == 0 || object.handle == DRW::NoHandle
        || object.parentHandle == 0 || object.parentHandle == DRW::NoHandle
        || (object.hasRawValues
            && object.rawValues.size() != object.groups.size()))
        return false;

    const auto parseHandle = [](const DRW_Variant& value,
                                std::uint32_t& handle) {
        if (value.type() == DRW_Variant::INTEGER) {
            if (value.i_val() <= 0)
                return false;
            handle = static_cast<std::uint32_t>(value.i_val());
            return true;
        }
        if (value.type() != DRW_Variant::STRING
            || value.c_str() == nullptr)
            return false;
        const std::string_view text(value.c_str());
        if (text.empty() || text.size() > 16u)
            return false;
        std::uint64_t parsed = 0;
        const char* begin = text.data();
        const char* end = begin + text.size();
        const std::from_chars_result result =
            std::from_chars(begin, end, parsed, 16);
        if (result.ec != std::errc{} || result.ptr != end || parsed == 0
            || parsed > std::numeric_limits<std::uint32_t>::max())
            return false;
        handle = static_cast<std::uint32_t>(parsed);
        return true;
    };
    const auto rawHandleMatches = [&object, &parseHandle](
            std::size_t index, std::uint32_t handle) {
        if (!object.hasRawValues)
            return true;
        DRW_Variant rawValue(5, object.rawValues[index]);
        std::uint32_t rawHandle = 0;
        return parseHandle(rawValue, rawHandle) && rawHandle == handle;
    };

    RawAcDbPlaceholderReferences parsed;
    std::size_t handleCount = 0;
    std::size_t ownerCount = 0;
    std::size_t reactorCount = 0;
    bool inReactors = false;
    bool reactorsSeen = false;
    for (std::size_t index = 0; index < object.groups.size(); ++index) {
        const DRW_Variant& group = object.groups[index];
        if (group.code() == 5) {
            if (inReactors || reactorsSeen || ownerCount != 0
                || ++handleCount != 1u
                || !parseHandle(group, parsed.handle)
                || parsed.handle != object.handle
                || !rawHandleMatches(index, parsed.handle))
                return false;
        } else if (group.code() == 102) {
            if (group.type() != DRW_Variant::STRING
                || group.c_str() == nullptr)
                return false;
            const std::string_view marker(group.c_str());
            if (marker == "{ACAD_REACTORS") {
                if (inReactors || reactorsSeen || ownerCount != 0
                    || handleCount != 1u)
                    return false;
                inReactors = true;
                reactorsSeen = true;
            } else if (marker == "}") {
                if (!inReactors || reactorCount != 1u)
                    return false;
                inReactors = false;
            } else {
                return false;
            }
        } else if (group.code() == 330) {
            std::uint32_t handle = 0;
            if (!parseHandle(group, handle)
                || !rawHandleMatches(index, handle))
                return false;
            if (inReactors) {
                if (++reactorCount != 1u)
                    return false;
                parsed.reactors.push_back(handle);
            } else {
                if (++ownerCount != 1u
                    || index + 1u != object.groups.size())
                    return false;
                parsed.owner = handle;
            }
        } else {
            return false;
        }
    }
    if (inReactors || handleCount != 1u || ownerCount != 1u
        || parsed.owner != object.parentHandle)
        return false;
    references = std::move(parsed);
    return true;
}

bool backgroundNameMatchesKind(const std::string& sourceName,
                               DRW_Background::Kind kind) {
    const std::string name = normalizedObjectName(sourceName);
    switch (kind) {
    case DRW_Background::Solid:
        return name == "SOLIDBACKGROUND" || name == "SOLID_BACKGROUND";
    case DRW_Background::Gradient:
        return name == "GRADIENTBACKGROUND"
            || name == "GRADIENT_BACKGROUND";
    case DRW_Background::GroundPlane:
        return name == "GROUNDPLANEBACKGROUND"
            || name == "GROUND_PLANE_BACKGROUND";
    case DRW_Background::Image:
        return name == "IMAGEBACKGROUND" || name == "IMAGE_BACKGROUND";
    case DRW_Background::Ibl:
        return name == "IBLBACKGROUND" || name == "IBL_BACKGROUND";
    case DRW_Background::Skylight:
        return name == "SKYLIGHTBACKGROUND"
            || name == "SKYLIGHT_BACKGROUND";
    }
    return false;
}

bool backgroundRawHandleEdgeMatchesTyped(
        const DRW_RawDxfObject& raw, const DRW_Background& background) {
    if (raw.hasRawValues && raw.rawValues.size() != raw.groups.size())
        return false;
    std::uint32_t expectedHandle = 0;
    if (background.m_kind == DRW_Background::Ibl)
        expectedHandle = background.m_secondaryBackgroundHandle;
    else if (background.m_kind == DRW_Background::Skylight)
        expectedHandle = background.m_sunHandle;

    std::size_t secondaryEdgeCount = 0;
    std::size_t extensionDictionaryGroupCount = 0;
    std::size_t extensionDictionaryEdgeCount = 0;
    std::uint32_t rawSecondaryHandle = 0;
    std::uint32_t rawExtensionDictionaryHandle = 0;
    int applicationDepth = 0;
    std::string applicationName;
    bool inXdata = false;
    const auto parseHandle = [&raw](std::size_t index,
                                    const DRW_Variant& group,
                                    std::uint32_t& parsedHandle) {
        if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr)
            return false;
        const std::string_view text(group.c_str());
        std::uint64_t parsed = 0;
        const char* begin = text.data();
        const char* end = begin + text.size();
        const std::from_chars_result result =
            std::from_chars(begin, end, parsed, 16);
        if (result.ec != std::errc{} || result.ptr != end || parsed == 0
            || parsed > std::numeric_limits<std::uint32_t>::max())
            return false;
        if (raw.hasRawValues) {
            const std::string_view rawText(raw.rawValues[index]);
            std::uint64_t rawParsed = 0;
            const char* rawBegin = rawText.data();
            const char* rawEnd = rawBegin + rawText.size();
            const std::from_chars_result rawResult = std::from_chars(
                rawBegin, rawEnd, rawParsed, 16);
            if (rawResult.ec != std::errc{} || rawResult.ptr != rawEnd
                || rawParsed != parsed)
                return false;
        }
        parsedHandle = static_cast<std::uint32_t>(parsed);
        return true;
    };
    for (std::size_t index = 0; index < raw.groups.size(); ++index) {
        const DRW_Variant& group = raw.groups[index];
        if (group.code() == 102) {
            if (group.type() != DRW_Variant::STRING
                || group.c_str() == nullptr)
                return false;
            const std::string marker(group.c_str());
            if (marker.size() > 1u && marker.front() == '{') {
                if (applicationDepth == 0) {
                    applicationName.assign(marker.begin() + 1,
                                           marker.end());
                    if (applicationName == "ACAD_XDICTIONARY"
                        && ++extensionDictionaryGroupCount != 1u)
                        return false;
                    if (applicationName == "ACAD_REACTORS")
                        return false;
                }
                ++applicationDepth;
            } else if (marker == "}") {
                if (applicationDepth == 0)
                    return false;
                --applicationDepth;
                if (applicationDepth == 0)
                    applicationName.clear();
            } else {
                return false;
            }
            continue;
        }
        if (group.code() == 1001) {
            if (applicationDepth != 0)
                return false;
            inXdata = true;
            continue;
        }
        if (applicationDepth != 0) {
            if (applicationDepth == 1
                && applicationName == "ACAD_XDICTIONARY"
                && group.code() == 360) {
                if (++extensionDictionaryEdgeCount != 1u
                    || !parseHandle(index, group,
                                    rawExtensionDictionaryHandle))
                    return false;
            } else if (isDxfTranslatedHandleCode(group.code())) {
                // Only the standard ACAD_XDICTIONARY hard-owner edge has a
                // qualified remap path for this raw Background carrier.
                return false;
            }
            continue;
        }
        if (inXdata && group.code() >= 1000 && group.code() <= 1071) {
            if (group.code() == 1005) {
                std::uint32_t ignoredHandle = 0;
                if (!parseHandle(index, group, ignoredHandle))
                    return false;
                // The raw-object writer does not remap XDATA 1005 handles.
                return false;
            }
            continue;
        }
        inXdata = false;
        if (group.code() == 340) {
            if (++secondaryEdgeCount != 1u
                || !parseHandle(index, group, rawSecondaryHandle))
                return false;
        } else if (isDxfTranslatedHandleCode(group.code())
                   && group.code() != 5 && group.code() != 330) {
            return false;
        }
    }
    return applicationDepth == 0
        && (expectedHandle == 0 ? secondaryEdgeCount == 0u
                                : secondaryEdgeCount == 1u
                                    && rawSecondaryHandle == expectedHandle)
        && (background.xDictHandle == 0
                ? extensionDictionaryGroupCount == 0u
                    && extensionDictionaryEdgeCount == 0u
                : extensionDictionaryGroupCount == 1u
                    && extensionDictionaryEdgeCount == 1u
                    && rawExtensionDictionaryHandle
                        == background.xDictHandle);
}

bool validateBackgroundSunCarrierPairs(const dx_data& data,
                                       std::string& failure) {
    const auto validatePairs = [&data, &failure](
            const auto& typedRecords, const auto& rawRecords,
            const char* family, const auto& nameMatchesKind) {
        if (typedRecords.size() > DRW_Dictionary::kMaxEntries
            || rawRecords.size() > DRW_Dictionary::kMaxEntries) {
            failure = std::string(family)
                + " typed/raw carrier count exceeds the graph limit";
            return false;
        }
        std::unordered_set<std::uint32_t> typedHandles;
        for (const auto& typed : typedRecords) {
            if (typed.handle == 0 || typed.handle == DRW::NoHandle
                || !typedHandles.insert(typed.handle).second) {
                failure = std::string(family)
                    + " typed handle is invalid or duplicated";
                return false;
            }
        }

        if (data.sourceFormat == dx_source_format::DWG) {
            if (!rawRecords.empty()) {
                failure = std::string(family)
                    + " DWG typed-only route contains DXF raw carriers";
                return false;
            }
            return true;
        }
        if (data.sourceFormat != dx_source_format::DXF
            || data.sourceVersion == DRW::UNKNOWNV) {
            failure = std::string(family)
                + " carriers lack a known DXF source profile";
            return typedRecords.empty() && rawRecords.empty();
        }

        std::unordered_set<std::uint32_t> pairedHandles;
        for (const DRW_RawDxfObject& raw : rawRecords) {
            const auto typed = std::find_if(
                typedRecords.begin(), typedRecords.end(),
                [&raw](const auto& candidate) {
                    return candidate.handle == raw.handle;
                });
            if (typed == typedRecords.end()
                || !pairedHandles.insert(raw.handle).second
                || !visualStyleRawIdentityMatches(raw)
                || raw.parentHandle != typed->parentHandle
                || raw.m_version != data.sourceVersion
                || !nameMatchesKind(raw.name, *typed)) {
                failure = std::string(family)
                    + " raw carrier identity/type/owner/version mismatch";
                return false;
            }
        }
        if (pairedHandles.size() != typedHandles.size()) {
            failure = std::string(family)
                + " typed/raw carrier coverage is incomplete";
            return false;
        }
        return true;
    };

    const auto backgroundKindMatches = [](const std::string& name,
                                          const DRW_Background& background) {
        return backgroundNameMatchesKind(name, background.m_kind);
    };
    const auto sunKindMatches = [](const std::string& name, const DRW_Sun&) {
        const std::string normalized = normalizedObjectName(name);
        return normalized == "SUN" || normalized == "ACDBSUN";
    };
    try {
        return validatePairs(data.backgrounds, data.rawBackgroundObjects,
                             "Background", backgroundKindMatches)
            && validatePairs(data.suns, data.rawSunObjects, "SUN",
                             sunKindMatches);
    } catch (...) {
        failure = "Background/SUN carrier pairing allocation failed";
        return false;
    }
}

bool sunRawPayloadHasOnlyClosedIdentityEdges(
        const DRW_RawDxfObject& raw, const DRW_Sun& sun) {
    if (raw.handle == 0 || raw.handle == DRW::NoHandle
        || raw.parentHandle == 0 || raw.parentHandle == DRW::NoHandle
        || !visualStyleRawIdentityMatches(raw)
        || sun.handle != raw.handle || sun.parentHandle != raw.parentHandle
        || !sun.reactorHandles.empty() || sun.xDictHandle != 0
        || !sun.appData.empty() || !sun.extData.empty()
        || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size()))
        return false;

    for (const DRW_Variant& group : raw.groups) {
        const int code = group.code();
        if (code == 102 || (code >= 1001 && code <= 1071))
            return false;
        if (isDxfTranslatedHandleCode(code) && code != 5 && code != 330)
            return false;
    }
    return true;
}

bool collectSunOwnerGraph(const dx_data& data, DRW::Version targetVersion,
                          std::vector<std::uint32_t>& sunHandles,
                          std::vector<std::uint32_t>& dictionaryHandles,
                          std::string& failure) {
    sunHandles.clear();
    dictionaryHandles.clear();
    failure = "SUN owner graph is incomplete or ambiguous";
    const auto reject = [&failure](const char* reason) {
        failure = reason;
        return false;
    };
    try {
        std::unordered_map<std::uint32_t, const DRW_Sun*> sunsByHandle;
        for (const DRW_Sun& sun : data.suns) {
            if (sun.handle == 0 || sun.handle == DRW::NoHandle
                || sun.parentHandle == 0
                || sun.parentHandle == DRW::NoHandle
                || !sunsByHandle.emplace(sun.handle, &sun).second)
                return reject("SUN typed identity/owner is invalid or duplicated");
        }

        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawByHandle;
        for (const DRW_RawDxfObject& raw : data.rawSunObjects) {
            if (raw.name != "SUN" && raw.name != "ACDBSUN")
                return reject("SUN raw carrier class identity is unsupported");
            if (!rawByHandle.emplace(raw.handle, &raw).second)
                return reject("SUN raw carrier handle is duplicated");
        }
        const bool hasSunOwners = std::any_of(
            data.VPorts.begin(), data.VPorts.end(),
            [](const DRW_Vport& vport) { return vport.m_sunHandle != 0; });
        const bool hasSunDictionaryRoot = data.hasNamedObjectDictionary
            && std::any_of(data.namedObjectDictionary.m_entries.begin(),
                           data.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_SUN";
                });
        const bool hasViewSunOwners = std::any_of(
            data.views.begin(), data.views.end(),
            [](const DRW_View& view) { return view.m_sunHandle != 0; });
        const auto hasViewportSun = [](const std::list<DRW_Entity*>& entities) {
            return std::any_of(entities.begin(), entities.end(),
                [](const DRW_Entity* entity) {
                    const auto* viewport =
                        dynamic_cast<const DRW_Viewport*>(entity);
                    return viewport != nullptr && viewport->m_sunHandle != 0;
                });
        };
        bool hasOwnerReference = hasSunOwners || hasViewSunOwners
            || hasSunDictionaryRoot
            || (data.mBlock != nullptr && hasViewportSun(data.mBlock->ent));
        for (const dx_ifaceBlock* block : data.blocks) {
            hasOwnerReference = hasOwnerReference
                || (block != nullptr && hasViewportSun(block->ent));
        }
        if (sunsByHandle.empty() && rawByHandle.empty() && !hasOwnerReference)
            return true;
        if (data.sourceVersion == DRW::UNKNOWNV
            || data.sourceVersion != targetVersion
            || targetVersion < DRW::AC1021 || targetVersion > DRW::AC1032)
            return reject("SUN graph requires a same-version AC1021+ source and target");
        if (data.sourceFormat == dx_source_format::DWG) {
            if (!rawByHandle.empty())
                return reject("DWG-origin SUN graph unexpectedly contains DXF raw carriers");
        } else if (data.sourceFormat == dx_source_format::DXF) {
            if (sunsByHandle.size() != rawByHandle.size())
                return reject("SUN typed/raw carrier coverage is incomplete");
            for (const auto& entry : sunsByHandle) {
                const auto raw = rawByHandle.find(entry.first);
                if (raw == rawByHandle.end()
                    || raw->second->m_version != data.sourceVersion
                    || !sunRawPayloadHasOnlyClosedIdentityEdges(
                        *raw->second, *entry.second))
                    return reject("SUN raw payload has an unclosed identity or reference edge");
            }
        } else {
            return reject("SUN graph requires a qualified DWG or DXF source");
        }
        if (sunsByHandle.empty())
            return reject("SUN owner edge has no typed SUN target");

        // ODA §20.4.44 describes dictionary item handles as soft or hard
        // ownership according to the dictionary flag. The physical AC1024
        // ACAD_SUN profile is rooted at NOD/ACAD_SUN, contains the canonical
        // "360" entry, and uses soft ownership (hardOwner=0). The SUN common
        // parent is reciprocal.
        std::uint32_t sunDictionaryHandle = 0u;
        const DRW_Dictionary* sunDictionary = nullptr;
        std::size_t sunRootMatches = 0u;
        if (data.hasNamedObjectDictionary) {
            for (const DRW_Dictionary::Entry& entry :
                 data.namedObjectDictionary.m_entries) {
                if (entry.m_name != "ACAD_SUN")
                    continue;
                ++sunRootMatches;
                sunDictionaryHandle = entry.m_handle;
            }
        }
        if (sunRootMatches != 0u) {
            if (data.sourceFormat != dx_source_format::DWG
                || data.sourceVersion != DRW::AC1024
                || targetVersion != DRW::AC1024
                || sunRootMatches != 1u
                || data.namedObjectDictionary.handle == 0u
                || data.namedObjectDictionary.handle == DRW::NoHandle
                || data.namedObjectDictionary.hardOwner != 0
                || sunDictionaryHandle == 0u
                || sunDictionaryHandle == DRW::NoHandle
                || std::count_if(
                       data.namedObjectDictionary.m_entries.begin(),
                       data.namedObjectDictionary.m_entries.end(),
                       [sunDictionaryHandle](
                               const DRW_Dictionary::Entry& entry) {
                           return entry.m_handle == sunDictionaryHandle;
                       }) != 1u)
                return reject("ACAD_SUN root dictionary identity is invalid or aliased");
            std::size_t dictionaryMatches = 0u;
            for (const DRW_Dictionary& candidate : data.dictionaries) {
                if (candidate.handle != sunDictionaryHandle)
                    continue;
                sunDictionary = &candidate;
                ++dictionaryMatches;
            }
            if (dictionaryMatches != 1u || sunDictionary == nullptr
                || !sunDictionary->hasCompleteDwgEntries()
                || sunDictionary->parentHandle
                    != data.namedObjectDictionary.handle
                || sunDictionary->hardOwner != 0
                || sunDictionary->m_entries.size() != 1u
                || sunDictionary->m_entries.front().m_name != "360"
                || sunDictionary->m_entries.front().m_handle == 0u
                || sunDictionary->m_entries.front().m_handle
                    == DRW::NoHandle)
                return reject("ACAD_SUN dictionary does not match the bounded soft-owner 360 profile");
            const std::uint32_t dictionaryOwnedSun =
                sunDictionary->m_entries.front().m_handle;
            const auto sun = sunsByHandle.find(dictionaryOwnedSun);
            if (sun == sunsByHandle.end()
                || sun->second->parentHandle != sunDictionaryHandle)
                return reject("ACAD_SUN 360 entry and SUN parent pointer are not reciprocal");
        }

        std::unordered_map<std::uint32_t, std::size_t> ownerCounts;
        std::unordered_set<std::uint32_t> ownerHandles;
        const auto acceptOwner = [&sunsByHandle, &ownerCounts, &ownerHandles,
                                  &reject](std::uint32_t ownerHandle,
                                           std::uint32_t sunHandle) {
            const auto sun = sunsByHandle.find(sunHandle);
            if (ownerHandle == 0 || ownerHandle == DRW::NoHandle
                || sun == sunsByHandle.end())
                return reject("SUN must have exactly one matching VIEW, VPORT, VIEWPORT, or validated dictionary owner");
            if (sun->second->parentHandle != ownerHandle) {
                std::ostringstream detail;
                detail << "SUN parent mismatch: owner 0x" << std::hex
                       << ownerHandle << ", SUN 0x" << sunHandle
                       << ", parent 0x" << sun->second->parentHandle;
                return reject(detail.str().c_str());
            }
            if (!ownerHandles.insert(ownerHandle).second
                || ++ownerCounts[sunHandle] != 1u)
                return reject("SUN must have exactly one matching VIEW, VPORT, VIEWPORT, or validated dictionary owner");
            return true;
        };
        for (const DRW_View& view : data.views) {
            if (view.m_sunHandle != 0
                && !acceptOwner(view.handle, view.m_sunHandle))
                return false;
        }
        for (const DRW_Vport& vport : data.VPorts) {
            if (vport.m_sunHandle == 0)
                continue;
            if (!acceptOwner(vport.handle, vport.m_sunHandle))
                return false;
        }

        if (sunDictionary != nullptr) {
            const std::uint32_t dictionaryOwnedSun =
                sunDictionary->m_entries.front().m_handle;
            if (!acceptOwner(sunDictionary->handle, dictionaryOwnedSun))
                return false;
            dictionaryHandles.push_back(sunDictionary->handle);
        }

        const auto collectViewportOwners = [&acceptOwner](
                const std::list<DRW_Entity*>& entities) {
            for (const DRW_Entity* entity : entities) {
                if (entity == nullptr || entity->eType != DRW::VIEWPORT)
                    continue;
                const auto* viewport =
                    dynamic_cast<const DRW_Viewport*>(entity);
                if (viewport == nullptr)
                    return false;
                if (viewport->m_sunHandle != 0
                    && !acceptOwner(viewport->handle,
                                    viewport->m_sunHandle))
                    return false;
            }
            return true;
        };
        if ((data.mBlock != nullptr
             && !collectViewportOwners(data.mBlock->ent)))
            return reject("VIEWPORT type/owner identity is invalid");
        for (const dx_ifaceBlock* block : data.blocks) {
            if (block != nullptr && !collectViewportOwners(block->ent))
                return reject("VIEWPORT type/owner identity is invalid");
        }
        for (const auto& entry : sunsByHandle) {
            if (ownerCounts[entry.first] != 1u)
                return reject("SUN object is orphaned or has multiple owners");
        }
        sunHandles.reserve(sunsByHandle.size());
        for (const auto& entry : sunsByHandle)
            sunHandles.push_back(entry.first);
        std::sort(sunHandles.begin(), sunHandles.end());
        std::sort(dictionaryHandles.begin(), dictionaryHandles.end());
        return true;
    } catch (...) {
        sunHandles.clear();
        dictionaryHandles.clear();
        return reject("SUN owner graph allocation failed");
    }
}

bool collectBackgroundDictionaryGraph(
        const dx_data& data, DRW::Version targetVersion,
        const std::vector<std::uint32_t>& stagedExtensionDictionaryHandles,
        std::vector<std::uint32_t>& dictionaryHandles,
        std::vector<std::uint32_t>& backgroundHandles,
        std::vector<std::pair<std::string, std::uint32_t>>& rootEntries,
        std::string& failure) {
    dictionaryHandles.clear();
    backgroundHandles.clear();
    rootEntries.clear();
    if (data.backgrounds.empty() && data.rawBackgroundObjects.empty())
        return true;
    if (data.sourceFormat != dx_source_format::DXF
        || data.sourceVersion == DRW::UNKNOWNV
        || data.sourceVersion != targetVersion
        || data.sourceVersion < DRW::AC1021
        || data.sourceVersion > DRW::AC1032
        || !data.hasNamedObjectDictionary
        || data.namedObjectDictionary.handle == 0
        || data.namedObjectDictionary.handle == DRW::NoHandle) {
        failure = "Background output requires a known DXF source and NOD";
        return false;
    }

    const DRW_Dictionary::Entry* rootEntry = nullptr;
    std::size_t rootEntryCount = 0;
    for (const DRW_Dictionary::Entry& entry :
         data.namedObjectDictionary.m_entries) {
        if (normalizedObjectName(entry.m_name) != "ACAD_BACKGROUND")
            continue;
        rootEntry = &entry;
        ++rootEntryCount;
    }
    if (rootEntryCount != 1u || rootEntry == nullptr
        || rootEntry->m_handle == 0
        || rootEntry->m_handle == DRW::NoHandle) {
        failure = "Background graph requires exactly one ACAD_BACKGROUND NOD entry";
        return false;
    }

    if (std::count_if(data.namedObjectDictionary.m_entries.begin(),
                      data.namedObjectDictionary.m_entries.end(),
            [rootEntry](const DRW_Dictionary::Entry& entry) {
                return entry.m_handle == rootEntry->m_handle;
            }) != 1) {
        failure = "ACAD_BACKGROUND dictionary is aliased by another NOD key";
        return false;
    }

    const DRW_Dictionary* backgroundDictionary = nullptr;
    std::size_t dictionaryMatches = 0;
    for (const DRW_Dictionary& dictionary : data.dictionaries) {
        if (dictionary.handle != rootEntry->m_handle)
            continue;
        backgroundDictionary = &dictionary;
        ++dictionaryMatches;
    }
    if (dictionaryMatches != 1u || backgroundDictionary == nullptr
        || backgroundDictionary->parentHandle
               != data.namedObjectDictionary.handle
        || backgroundDictionary->m_entries.size()
               > DRW_Dictionary::kMaxEntries
        || data.backgrounds.size() > DRW_Dictionary::kMaxEntries
        || data.rawBackgroundObjects.size()
               > DRW_Dictionary::kMaxEntries
        || !backgroundDictionary->hasCompleteDxfEntries()) {
        failure = "ACAD_BACKGROUND target is not one complete NOD-owned DICTIONARY";
        return false;
    }

    try {
        std::unordered_set<std::string> entryNames;
        std::unordered_set<std::uint32_t> entryHandles;
        std::unordered_map<std::uint32_t, const DRW_Background*>
            backgroundsByHandle;
        for (const DRW_Dictionary::Entry& entry :
             backgroundDictionary->m_entries) {
            const std::string key = normalizedObjectName(entry.m_name);
            if (key.empty() || entry.m_handle == 0
                || entry.m_handle == DRW::NoHandle
                || !entryNames.insert(key).second
                || !entryHandles.insert(entry.m_handle).second) {
                failure = "ACAD_BACKGROUND has an empty or duplicate entry identity";
                return false;
            }
            const DRW_Background* background = nullptr;
            std::size_t typedMatches = 0;
            for (const DRW_Background& candidate : data.backgrounds) {
                if (candidate.handle != entry.m_handle)
                    continue;
                background = &candidate;
                ++typedMatches;
            }
            const DRW_RawDxfObject* raw = nullptr;
            std::size_t rawMatches = 0;
            for (const DRW_RawDxfObject& candidate :
                 data.rawBackgroundObjects) {
                if (candidate.handle != entry.m_handle)
                    continue;
                raw = &candidate;
                ++rawMatches;
            }
            if (typedMatches != 1u || rawMatches != 1u
                || background == nullptr || raw == nullptr
                || background->parentHandle != backgroundDictionary->handle
                || background->m_classVersion <= 0
                || background->m_sunHandle != 0
                || !background->reactorHandles.empty()
                || (background->xDictHandle != 0
                    && std::find(stagedExtensionDictionaryHandles.begin(),
                                 stagedExtensionDictionaryHandles.end(),
                                 background->xDictHandle)
                        == stagedExtensionDictionaryHandles.end())
                || raw->parentHandle != backgroundDictionary->handle
                || raw->m_version != data.sourceVersion
                || !backgroundNameMatchesKind(raw->name,
                                               background->m_kind)
                || !backgroundRawHandleEdgeMatchesTyped(*raw, *background)
                || !visualStyleRawIdentityMatches(*raw)) {
                failure = "ACAD_BACKGROUND entry does not resolve to one paired, owned Background carrier with matching raw edges";
                return false;
            }
            backgroundHandles.push_back(entry.m_handle);
            backgroundsByHandle.emplace(entry.m_handle, background);
        }
        if (backgroundHandles.size() != data.backgrounds.size()
            || backgroundHandles.size() != data.rawBackgroundObjects.size()) {
            failure = "ACAD_BACKGROUND dictionary does not cover every Background carrier exactly once";
            return false;
        }
        std::unordered_set<std::uint32_t> secondaryBackgroundTargets;
        for (const DRW_Background& background : data.backgrounds) {
            const std::uint32_t secondary =
                background.m_secondaryBackgroundHandle;
            if (background.m_kind != DRW_Background::Ibl) {
                if (secondary != 0) {
                    failure = "non-IBL Background has an IBL secondary-background edge";
                    return false;
                }
                continue;
            }
            if (secondary == 0)
                continue;
            const auto target = backgroundsByHandle.find(secondary);
            if (target == backgroundsByHandle.end()
                || target->second == nullptr
                || (target->second->m_kind != DRW_Background::Solid
                    && target->second->m_kind != DRW_Background::Gradient
                    && target->second->m_kind != DRW_Background::Image)
                || target->second->handle == background.handle
                || target->second->m_secondaryBackgroundHandle != 0
                || target->second->m_sunHandle != 0
                || !secondaryBackgroundTargets.insert(secondary).second) {
                failure = "IBL secondary-background edge is unrooted, shared, or targets a disallowed class";
                return false;
            }
        }
        dictionaryHandles.push_back(backgroundDictionary->handle);
        rootEntries.emplace_back(rootEntry->m_name, rootEntry->m_handle);
        return true;
    } catch (...) {
        dictionaryHandles.clear();
        backgroundHandles.clear();
        rootEntries.clear();
        failure = "ACAD_BACKGROUND graph inventory allocation failed";
        return false;
    }
}

bool validateBackgroundConsumerReferences(
        const dx_data& data, DRW::Version targetVersion,
        const std::vector<std::uint32_t>& rootedBackgrounds,
        std::string& failure) {
    std::unordered_set<std::uint32_t> targets;
    for (const std::uint32_t handle : rootedBackgrounds) {
        if (handle == 0 || handle == DRW::NoHandle
            || !targets.insert(handle).second) {
            failure = "rooted Background handle set is invalid or duplicated";
            return false;
        }
    }
    std::unordered_set<std::uint32_t> secondaryBackgroundTargets;
    for (const DRW_Background& background : data.backgrounds) {
        if (background.m_kind == DRW_Background::Ibl
            && background.m_secondaryBackgroundHandle != 0)
            secondaryBackgroundTargets.insert(
                background.m_secondaryBackgroundHandle);
    }
    std::unordered_set<std::uint32_t> viewportTargets;
    std::size_t examinedReferences = 0;
    const auto validateTarget = [&failure, &targets, &viewportTargets,
                                 &secondaryBackgroundTargets,
                                 &examinedReferences, targetVersion](
            std::uint32_t handle, bool viewportOwner) {
        if (handle == 0)
            return true;
        if (++examinedReferences > DRW_Dictionary::kMaxEntries
            || targetVersion < DRW::AC1021
            || targets.count(handle) != 1u) {
            failure = "Background consumer reference is unrooted or unavailable for the target revision";
            return false;
        }
        if (secondaryBackgroundTargets.count(handle) != 0u) {
            failure = "IBL secondary Background is also referenced by a view or viewport";
            return false;
        }
        if (viewportOwner && !viewportTargets.insert(handle).second) {
            failure = "Background is shared by multiple viewport owners";
            return false;
        }
        return true;
    };
    for (const DRW_View& view : data.views) {
        if (!validateTarget(view.m_backgroundHandle, false))
            return false;
    }
    for (const DRW_Vport& vport : data.VPorts) {
        if (!validateTarget(vport.backgroundHandle, true))
            return false;
    }
    const auto validateViewportEntities = [&validateTarget, &failure](
            const std::list<DRW_Entity*>& entities) {
        for (const DRW_Entity* entity : entities) {
            if (entity == nullptr || entity->eType != DRW::VIEWPORT)
                continue;
            const auto* viewport = dynamic_cast<const DRW_Viewport*>(entity);
            if (viewport == nullptr) {
                failure = "VIEWPORT background carrier has an incompatible payload";
                return false;
            }
            if (!validateTarget(viewport->backgroundHandle, true))
                return false;
        }
        return true;
    };
    if (data.mBlock != nullptr
        && !validateViewportEntities(data.mBlock->ent))
        return false;
    for (const dx_ifaceBlock* block : data.blocks) {
        if (block != nullptr && !validateViewportEntities(block->ent))
            return false;
    }
    return true;
}

const char* canonicalDwgReadVersion(DRW::Version version) noexcept {
    switch (version) {
    case DRW::MC00: return "MC0.0";
    case DRW::AC12: return "AC1.2";
    case DRW::AC14: return "AC1.40";
    case DRW::AC150: return "AC1.50";
    case DRW::AC210: return "AC2.10";
    case DRW::AC1002: return "AC1002";
    case DRW::AC1003: return "AC1003";
    case DRW::AC1004: return "AC1004";
    case DRW::AC1006: return "AC1006";
    case DRW::AC1009: return "AC1009";
    case DRW::AC1012: return "AC1012";
    case DRW::AC1014: return "AC1014";
    case DRW::AC1015: return "AC1015";
    case DRW::AC1018: return "AC1018";
    case DRW::AC1021: return "AC1021";
    case DRW::AC1024: return "AC1024";
    case DRW::AC1027: return "AC1027";
    case DRW::AC1032: return "AC1032";
    default: return "unknown";
    }
}

void formatNamedDwgObservations(DwgReadReportBuffer& buffer, const char* label,
                                 const DwgReadNamedObservations& value) noexcept {
    buffer.append(label); buffer.append(": ");
    buffer.field("sourceNames", value.sourceNames);
    buffer.field("observedInstances", value.instances);
    buffer.field("retainedRows", value.retained);
    buffer.field("omittedNames", value.omittedNames);
    buffer.field("omittedRowInstances", value.omittedInstances);
    buffer.field("truncatedRetainedNames", value.truncatedRetainedNames);
    buffer.field("omittedNameBytes", value.omittedNameBytes);
    buffer.append(value.aggregateSaturated ? "aggregateSaturated=true\n"
                                          : "aggregateSaturated=false\n");
    for (std::size_t index = 0; index < std::min(value.retained, value.rows.size());
         ++index) {
        buffer.append(label); buffer.append(" row: ");
        buffer.prefix(value.rows[index].name);
        buffer.field("instances", value.rows[index].instances);
        buffer.append("\n");
    }
}

DRW::Version sourceVersionFromDxfHeader(
    const DRW_Header& header, DRW::Version fallback) {
    const DRW::Version accepted = header.dxfSourceVersion();
    return accepted == DRW::UNKNOWNV ? fallback : accepted;
}

void addAcdsSchemaHeader(DRW_RawDxfSection& section, int index,
                         const char* schemaName, const char* payloadName) {
    section.m_groups.emplace_back(0, "ACDSSCHEMA");
    section.m_groups.emplace_back(90, index);
    section.m_groups.emplace_back(1, schemaName);
    section.m_groups.emplace_back(2, "AcDbDs::ID");
    section.m_groups.emplace_back(280, 10);
    section.m_groups.emplace_back(91, 8);
    section.m_groups.emplace_back(2, payloadName);
    section.m_groups.emplace_back(280, 15);
    section.m_groups.emplace_back(91, 0);
}

void addAcdsSchemaAttributes(DRW_RawDxfSection& section, int index) {
    section.m_groups.emplace_back(101, "ACDSRECORD");
    section.m_groups.emplace_back(95, index);
    section.m_groups.emplace_back(90, 2);
    section.m_groups.emplace_back(2, "AcDbDs::TreatedAsObjectData");
    section.m_groups.emplace_back(280, 1);
    section.m_groups.emplace_back(291, 1);

    section.m_groups.emplace_back(101, "ACDSRECORD");
    section.m_groups.emplace_back(95, index);
    section.m_groups.emplace_back(90, 3);
    section.m_groups.emplace_back(2, "AcDbDs::Legacy");
    section.m_groups.emplace_back(280, 1);
    section.m_groups.emplace_back(291, 1);

    section.m_groups.emplace_back(101, "ACDSRECORD");
    section.m_groups.emplace_back(1, "AcDbDs::ID");
    section.m_groups.emplace_back(90, 4);
    section.m_groups.emplace_back(2, "AcDs:Indexable");
    section.m_groups.emplace_back(280, 1);
    section.m_groups.emplace_back(291, 1);

    section.m_groups.emplace_back(101, "ACDSRECORD");
    section.m_groups.emplace_back(1, "AcDbDs::ID");
    section.m_groups.emplace_back(90, 5);
    section.m_groups.emplace_back(2, "AcDbDs::HandleAttribute");
    section.m_groups.emplace_back(280, 7);
    section.m_groups.emplace_back(282, 1);
}

void addAcdsMarkerSchema(DRW_RawDxfSection& section, int index,
                         const char* name, const char* member) {
    section.m_groups.emplace_back(0, "ACDSSCHEMA");
    section.m_groups.emplace_back(90, index);
    section.m_groups.emplace_back(1, name);
    section.m_groups.emplace_back(2, member);
    section.m_groups.emplace_back(280, 1);
    section.m_groups.emplace_back(91, 0);
}

bool hasSabSignature(const std::vector<std::uint8_t>& payload) {
    return drw_hasSabMinimumHeader(payload);
}

bool hasPngSignature(const std::vector<std::uint8_t>& payload) {
    static constexpr std::uint8_t signature[] = {
        0x89u, 'P', 'N', 'G', 0x0Du, 0x0Au, 0x1Au, 0x0Au};
    return payload.size() >= sizeof(signature)
        && std::equal(std::begin(signature), std::end(signature),
                      payload.begin());
}

bool matchesDataStorageSchemaProperty(
    const DRW_DataStorageSchemaProperty& property, std::uint32_t nameIndex,
    const char* name, std::uint32_t type, std::uint32_t flags,
    std::uint16_t valueCount,
    const std::vector<std::vector<std::uint8_t>>& values) {
    return name != nullptr && property.nameIndex == nameIndex
        && property.name == name && property.type == type
        && property.flags == flags && property.valueCount == valueCount
        && property.values == values;
}

bool isR2013PlusAcdsDxfVersion(DRW::Version version) {
    return version == DRW::AC1027 || version == DRW::AC1032;
}

// The DXF ACDSSCHEMA writer below reconstructs an observed R2013 DataStorage
// table. ODA v5.4.1 §8 says R2018 is structurally identical to R2013; §24
// describes the shared AcDs section. Restrict the bridge to the matching DWG
// DataStorage schema fingerprint; a six-schema count alone must never relabel
// a different property layout. This is a sample-qualified guard, not a
// general DataStorage schema codec.
bool matchesQualifiedOdaR2013PlusAcdsSchemas(
    const DRW_DataStorageSection& storage) {
    try {
    static const std::array<const char*, 7> expectedPropertyNames = {
        "AcDbDs::ID", "Thumbnail_Data", "ASM_Data",
        "AcDbDs::TreatedAsObjectData", "AcDbDs::Legacy",
        "AcDs:Indexable", "AcDbDs::HandleAttribute"};
    if (storage.schemaCount != 6u || storage.schemas.size() != 6u
        || storage.schemaPropertyNameCount != expectedPropertyNames.size()
        || storage.schemaPropertyNames.size() != expectedPropertyNames.size()) {
        return false;
    }
    for (std::size_t index = 0; index < expectedPropertyNames.size(); ++index) {
        if (storage.schemaPropertyNames[index] != expectedPropertyNames[index])
            return false;
    }

    std::array<const DRW_DataStorageSchema*, 6> schemasByIndex{};
    for (const DRW_DataStorageSchema& schema : storage.schemas) {
        if (schema.index >= schemasByIndex.size()
            || schemasByIndex[schema.index] != nullptr) {
            return false;
        }
        schemasByIndex[schema.index] = &schema;
    }
    if (!std::all_of(schemasByIndex.begin(), schemasByIndex.end(),
                     [](const DRW_DataStorageSchema* schema) {
                         return schema != nullptr;
                     })) {
        return false;
    }
    const auto propertyMatches = [](const DRW_DataStorageSchema& schema,
                                    std::size_t propertyIndex,
                                    std::uint32_t nameIndex,
                                    const char* name,
                                    std::uint32_t type,
                                    std::uint32_t flags,
                                    std::uint16_t valueCount,
                                    const std::vector<std::vector<std::uint8_t>>&
                                        values) {
        return propertyIndex < schema.properties.size()
            && matchesDataStorageSchemaProperty(
                schema.properties[propertyIndex], nameIndex, name, type, flags,
                valueCount, values);
    };
    const std::vector<std::vector<std::uint8_t>> idValues0 = {
        {6u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
        {7u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}};
    const std::vector<std::vector<std::uint8_t>> idValues1 = {
        {2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
        {3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}};
    const std::vector<std::vector<std::uint8_t>> handleValue = {{0u}};
    const auto& thumbnail = *schemasByIndex[0];
    const auto& asmData = *schemasByIndex[1];
    const auto& treatedAsObjectData = *schemasByIndex[2];
    const auto& legacy = *schemasByIndex[3];
    const auto& indexable = *schemasByIndex[4];
    const auto& handleAttribute = *schemasByIndex[5];
    return thumbnail.indexes == std::vector<std::uint64_t>{4u, 5u}
        && thumbnail.properties.size() == 2u
        && propertyMatches(thumbnail, 0u, 0u, "AcDbDs::ID", 10u, 0u, 2u,
                           idValues0)
        && propertyMatches(thumbnail, 1u, 1u, "Thumbnail_Data", 15u, 0u, 0u,
                           {})
        && asmData.indexes == std::vector<std::uint64_t>{0u, 1u}
        && asmData.properties.size() == 2u
        && propertyMatches(asmData, 0u, 0u, "AcDbDs::ID", 10u, 0u, 2u,
                           idValues1)
        && propertyMatches(asmData, 1u, 2u, "ASM_Data", 15u, 0u, 0u, {})
        && treatedAsObjectData.indexes.empty()
        && treatedAsObjectData.properties.size() == 1u
        && propertyMatches(treatedAsObjectData, 0u, 3u,
                           "AcDbDs::TreatedAsObjectData", 1u, 0u, 0u, {})
        && legacy.indexes.empty() && legacy.properties.size() == 1u
        && propertyMatches(legacy, 0u, 4u, "AcDbDs::Legacy", 1u, 0u, 0u, {})
        && indexable.indexes.empty() && indexable.properties.size() == 1u
        && propertyMatches(indexable, 0u, 5u, "AcDs:Indexable", 1u, 0u, 0u,
                           {})
        && handleAttribute.indexes.empty()
        && handleAttribute.properties.size() == 1u
        && propertyMatches(handleAttribute, 0u, 6u,
                           "AcDbDs::HandleAttribute", 7u, 8u, 1u,
                           handleValue);
    } catch (...) {
        return false;
    }
}

struct AcdsOutputSchemaRoles {
    std::uint32_t thumbnailSchemaIndex = 0;
    std::uint32_t modelerSchemaIndex = 0;
};

bool matchesQualifiedAcadSharpR2013PlusAcdsSchemas(
    const DRW_DataStorageSection& storage,
    AcdsOutputSchemaRoles& outputRoles) {
    try {
        static const std::array<const char*, 8> expectedPropertyNames = {
            "AcDbDs::ID", "Thumbnail_Data", "AcDbDs::TreatedAsObjectData",
            "AcDbDs::Legacy", "AcDs:Indexable", "AcDbDs::HandleAttribute",
            "AcDbDs::ID", "ASM_Data"};
        if (storage.schemaCount != 6u || storage.schemas.size() != 6u
            || storage.schemaPropertyNameCount != 2u
            || storage.schemaPropertyNames.size() != expectedPropertyNames.size()) {
            return false;
        }
        for (std::size_t index = 0; index < expectedPropertyNames.size();
             ++index) {
            if (storage.schemaPropertyNames[index]
                != expectedPropertyNames[index]) {
                return false;
            }
        }

        std::array<const DRW_DataStorageSchema*, 6> schemasByIndex{};
        for (const DRW_DataStorageSchema& schema : storage.schemas) {
            if (schema.index >= schemasByIndex.size()
                || schemasByIndex[schema.index] != nullptr) {
                return false;
            }
            schemasByIndex[schema.index] = &schema;
        }
        if (!std::all_of(schemasByIndex.begin(), schemasByIndex.end(),
                         [](const DRW_DataStorageSchema* schema) {
                             return schema != nullptr;
                         })) {
            return false;
        }
        const auto propertyMatches = [](
            const DRW_DataStorageSchema& schema, std::size_t propertyIndex,
            std::uint32_t nameIndex, const char* name, std::uint32_t type,
            std::uint32_t flags, std::uint16_t valueCount,
            std::size_t valueSize) {
            if (propertyIndex >= schema.properties.size())
                return false;
            const DRW_DataStorageSchemaProperty& property =
                schema.properties[propertyIndex];
            if (property.nameIndex != nameIndex || property.name != name
                || property.type != type || property.flags != flags
                || property.valueCount != valueCount
                || (valueCount == 0u && !property.values.empty())
                || (valueCount != 0u
                    && property.values.size() != valueCount)) {
                return false;
            }
            return std::all_of(
                property.values.begin(), property.values.end(),
                [valueSize](const std::vector<std::uint8_t>& value) {
                    return value.size() == valueSize;
                });
        };
        const auto idPropertyMatches = [&propertyMatches](
            const DRW_DataStorageSchema& schema, std::size_t propertyIndex) {
            return propertyMatches(schema, propertyIndex, 0u, "AcDbDs::ID",
                                   10u, 0u, 2u, 8u);
        };
        const auto& thumbnail = *schemasByIndex[0];
        const auto& treated = *schemasByIndex[1];
        const auto& legacy = *schemasByIndex[2];
        const auto& indexable = *schemasByIndex[3];
        const auto& handleAttribute = *schemasByIndex[4];
        const auto& modeler = *schemasByIndex[5];
        const bool profileMatches =
            thumbnail.indexes == std::vector<std::uint64_t>{0u, 1u}
            && thumbnail.properties.size() == 2u
            && idPropertyMatches(thumbnail, 0u)
            && propertyMatches(thumbnail, 1u, 1u, "Thumbnail_Data", 15u,
                               0u, 0u, 0u)
            && treated.indexes.empty() && treated.properties.size() == 1u
            && propertyMatches(treated, 0u, 2u,
                               "AcDbDs::TreatedAsObjectData", 1u, 0u, 0u,
                               0u)
            && legacy.indexes.empty() && legacy.properties.size() == 1u
            && propertyMatches(legacy, 0u, 3u, "AcDbDs::Legacy", 1u, 0u,
                               0u, 0u)
            && indexable.indexes.empty() && indexable.properties.size() == 1u
            && propertyMatches(indexable, 0u, 4u, "AcDs:Indexable", 1u,
                               0u, 0u, 0u)
            && handleAttribute.indexes.empty()
            && handleAttribute.properties.size() == 1u
            && propertyMatches(handleAttribute, 0u, 5u,
                               "AcDbDs::HandleAttribute", 7u, 8u, 1u, 1u)
            && modeler.indexes == std::vector<std::uint64_t>{6u, 4u}
            && modeler.properties.size() == 2u
            && idPropertyMatches(modeler, 0u)
            && propertyMatches(modeler, 1u, 1u, "ASM_Data", 15u, 0u, 0u,
                               0u)
            && thumbnail.segmentIndex == treated.segmentIndex
            && thumbnail.segmentIndex == legacy.segmentIndex
            && thumbnail.segmentIndex == indexable.segmentIndex
            && thumbnail.segmentIndex == handleAttribute.segmentIndex
            && thumbnail.segmentIndex != modeler.segmentIndex;
        if (!profileMatches)
            return false;

        outputRoles.thumbnailSchemaIndex = 0u;
        outputRoles.modelerSchemaIndex = 5u;
        return true;
    } catch (...) {
        return false;
    }
}

bool matchesQualifiedR2013PlusAcdsSchemas(
    const DRW_DataStorageSection& storage,
    AcdsOutputSchemaRoles& outputRoles) {
    if (matchesQualifiedOdaR2013PlusAcdsSchemas(storage)) {
        outputRoles.thumbnailSchemaIndex = 0u;
        outputRoles.modelerSchemaIndex = 1u;
        return true;
    }
    return matchesQualifiedAcadSharpR2013PlusAcdsSchemas(
        storage, outputRoles);
}

std::string proxyHandleString(std::uint64_t handle) {
    std::array<char, 17> digits{};
    const auto converted = std::to_chars(digits.data(), digits.data() + 16,
                                         handle, 16);
    if (converted.ec != std::errc())
        return {};
    std::string value(digits.data(), converted.ptr);
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char ch) {
                       return static_cast<char>(std::toupper(ch));
                   });
    return value;
}

bool appendProxyBinaryGroups(DRW_RawDxfObject& raw, int code,
                             const std::vector<std::uint8_t>& bytes) {
    constexpr std::size_t bytesPerChunk = 127u;
    for (std::size_t offset = 0; offset < bytes.size();
         offset += bytesPerChunk) {
        const std::size_t count = std::min(bytesPerChunk,
                                           bytes.size() - offset);
        static constexpr char hex[] = "0123456789ABCDEF";
        std::string chunk;
        chunk.reserve(count * 2u);
        for (std::size_t index = 0; index < count; ++index) {
            const std::uint8_t byte = bytes[offset + index];
            chunk.push_back(hex[byte >> 4u]);
            chunk.push_back(hex[byte & 0x0Fu]);
        }
        raw.groups.emplace_back(code, std::move(chunk));
    }
    return true;
}

bool makeRawProxyObject(const DRW_ProxyObject& proxy,
                        std::int32_t outputClassId,
                        DRW_RawDxfObject& raw);

constexpr std::size_t kMaxAdapterAcDsHistoryDwgFrameRecords = 100000u;

bool makeAc1024OpaqueProxyDxfClass(
                            const DRW_DwgClassCoverageEntry& source,
                            int instanceCount, DRW_Class& output) {
    const auto safeString = [](const std::string& value) {
        return value.find_first_of("\r\n") == std::string::npos
            && value.find('\0') == std::string::npos;
    };
    const bool acdsClass = source.m_recordName == "ACAD_EVALUATION_GRAPH"
        || source.m_recordName.rfind("ACSH_", 0u) == 0u;
    // The AC1024 persistent subentity manager has the same independently
    // observed proxy envelope, but is not an AcDs history record. Keep it as
    // an explicit second class profile rather than broadening all custom
    // class admission.
    const bool persistentSubentManager =
        source.m_recordName == "ACDBASSOCPERSSUBENTMANAGER"
        && source.m_className == "AcDbAssocPersSubentManager"
        && source.m_appName == "ObjectDBX Classes";
    const bool barePersistentSubentManager =
        source.m_recordName == "ACDBPERSSUBENTMANAGER"
        && source.m_className == "AcDbPersSubentManager"
        && source.m_appName == "AcDbPersSubentManager";
    const bool managerOutputInstanceCountProfile =
        (persistentSubentManager || barePersistentSubentManager)
        && source.m_instanceCount == 1 && instanceCount == 2;
    // Both retained ODA projections write these two manager CLASS rows with
    // instanceCount 2 although the source row reports 1 and one proxy of
    // that class is emitted. Do not extend this adjustment to other classes.
    if ((!acdsClass && !persistentSubentManager
            && !barePersistentSubentManager)
        || source.m_state != DRW_DwgClassCoverageState::Published
        || source.m_reason != DRW_DwgClassCoverageReason::None
        || source.m_classNumber < 500u || source.m_recordName.empty()
        || source.m_className.empty() || !safeString(source.m_recordName)
        || !safeString(source.m_className) || !safeString(source.m_appName)
        || source.m_proxyFlag < 0 || source.m_proxyFlag > 65535
        || source.m_wasAProxyFlag < 0 || source.m_wasAProxyFlag > 1
        || source.m_entityFlag != 0 || instanceCount < 0
        || (source.m_instanceCount != instanceCount
            && !managerOutputInstanceCountProfile))
        return false;
    output = DRW_Class{};
    output.recName = source.m_recordName;
    output.className = source.m_className;
    output.appName = source.m_appName;
    output.proxyFlag = source.m_proxyFlag;
    output.instanceCount = instanceCount;
    output.wasaProxyFlag = source.m_wasAProxyFlag;
    output.entityFlag = source.m_entityFlag;
    output.classNum = source.m_classNumber;
    output.dwgVersion = source.m_dwgVersion;
    output.maintenanceVersion = source.m_maintenanceVersion;
    output.unknown1 = source.m_unknown1;
    output.unknown2 = source.m_unknown2;
    output.entityFlagRaw = source.m_entityFlagRaw;
    return true;
}

bool copyAcdsProxyBitRange(const std::vector<std::uint8_t>& source,
                           std::uint64_t startBit, std::uint64_t bitCount,
                           std::vector<std::uint8_t>& output) {
    if (source.size() > std::numeric_limits<std::uint64_t>::max() / 8u)
        return false;
    const std::uint64_t sourceBits =
        static_cast<std::uint64_t>(source.size()) * 8u;
    if (startBit > sourceBits || bitCount > sourceBits - startBit
        || bitCount > DRW::kMaxDxfBinaryPayloadBytes * 8u
        || bitCount > std::numeric_limits<std::uint32_t>::max())
        return false;
    const std::uint64_t outputBytes = bitCount / 8u
        + ((bitCount & 7u) != 0u ? 1u : 0u);
    if (outputBytes > DRW::kMaxDxfBinaryPayloadBytes
        || outputBytes > std::numeric_limits<std::size_t>::max())
        return false;
    try {
        output.assign(static_cast<std::size_t>(outputBytes), 0u);
        for (std::uint64_t index = 0u; index < bitCount; ++index) {
            const std::uint64_t sourceOffset = startBit + index;
            const unsigned value =
                (source[static_cast<std::size_t>(sourceOffset >> 3u)]
                 >> (7u - static_cast<unsigned>(sourceOffset & 7u))) & 1u;
            if (value != 0u) {
                output[static_cast<std::size_t>(index >> 3u)]
                    |= static_cast<std::uint8_t>(
                        1u << (7u - static_cast<unsigned>(index & 7u)));
            }
        }
        return true;
    } catch (...) {
        output.clear();
        return false;
    }
}
}
