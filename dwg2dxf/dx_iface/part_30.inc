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
bool dx_data::hasSingleSuccessfulDictionaryDefaultImport() const {
    constexpr std::size_t kMaxRecords = 100000u;
    const dx_dictionaryDefaultImportReceipt& receipt = dictionaryDefaultImport;
    const auto rangeMatches = [](const dx_importedRecordRange& range,
                                 std::size_t size) {
        return range.begin == 0 && range.end == size;
    };
    if (!receipt.successful || receipt.captureFailed
        || receipt.resourceLimitExceeded || rawDictionaryDefaultCaptureFailed
        || dictionaryDefaultTypedCaptureFailed
        || importGeneration != 1
        || receipt.generation != importGeneration
        || receipt.sourceVersion == DRW::UNKNOWNV
        || sourceFormat != receipt.sourceFormat
        || sourceVersion != receipt.sourceVersion
        || !rangeMatches(receipt.dictionaryWithDefaultRange,
                         dictionaryWithDefaults.size())
        || !rangeMatches(receipt.placeholderRange, placeholders.size())
        || !rangeMatches(receipt.rawDictionaryWithDefaultRange,
                         rawDictionaryWithDefaults.size())
        || !rangeMatches(receipt.rawPlaceholderRange, rawPlaceholders.size())
        || dictionaryWithDefaults.size() > kMaxRecords
        || placeholders.size() > kMaxRecords
        || dictionaryDefaultTypedRetainedRecords
            > kMaxAdapterDictionaryDefaultTypedRecords
        || dictionaryDefaultTypedRetainedItems
            > kMaxAdapterDictionaryDefaultTypedItems
        || dictionaryDefaultTypedRetainedBytes
            > kMaxAdapterDictionaryDefaultTypedRetainedBytes
        || rawDictionaryWithDefaults.size() > kMaxRecords
        || rawPlaceholders.size() > kMaxRecords
        || receipt.rawCallbacks > kMaxAdapterDictionaryDefaultRawRecords
        || receipt.rawGroupCount
            > kMaxAdapterDictionaryDefaultRawGroups
        || receipt.retainedBytes
            > kMaxAdapterDictionaryDefaultRawRetainedBytes
        || rawDictionaryDefaultRetainedRecords
            > kMaxAdapterDictionaryDefaultRawRecords
        || rawDictionaryDefaultRawGroups
            > kMaxAdapterDictionaryDefaultRawGroups
        || rawDictionaryDefaultRetainedBytes
            > kMaxAdapterDictionaryDefaultRawRetainedBytes)
        return false;

    if (receipt.sourceFormat == dx_source_format::DXF) {
        if (!dxfReadOutcome.attempted || !dxfReadOutcome.readReturned
            || !dxfReadOutcome.operationSucceeded
            || dxfReadOutcome.sourceVersion != receipt.sourceVersion
            || !placeholders.empty()
            || dictionaryWithDefaults.size()
                != rawDictionaryWithDefaults.size()
            || receipt.rawCallbacks
                != rawDictionaryWithDefaults.size() + rawPlaceholders.size())
            return false;
        // Captured raw groups remain intentionally mutable for adapter and
        // caller validation. The counters describe the bounded callback-time
        // capture, so only record cardinality is stable enough to cross-check
        // here; live payload edits are validated by the graph/parser below.
        if (rawDictionaryDefaultRetainedRecords
            != rawDictionaryWithDefaults.size() + rawPlaceholders.size())
            return false;
    } else if (receipt.sourceFormat == dx_source_format::DWG) {
        if (!dwgReadOutcome.attempted || !dwgReadOutcome.operationSucceeded
            || dwgReadOutcome.sourceVersion != receipt.sourceVersion
            || !rawDictionaryWithDefaults.empty() || !rawPlaceholders.empty()
            || receipt.rawCallbacks != 0u || receipt.rawGroupCount != 0u
            || receipt.retainedBytes != 0u
            || rawDictionaryDefaultRetainedRecords != 0u
            || rawDictionaryDefaultRawGroups != 0u
            || rawDictionaryDefaultRetainedBytes != 0u)
            return false;
    } else {
        return false;
    }

    try {
        const auto normalizedName = [](std::string value) {
            for (char& character : value) {
                if (character >= 'a' && character <= 'z')
                    character = static_cast<char>(character - 'a' + 'A');
            }
            return value;
        };
        const auto rawHandle = [](const DRW_Variant& value,
                                  std::uint32_t& result) {
            if (value.type() == DRW_Variant::INTEGER) {
                if (value.i_val() < 0)
                    return false;
                result = static_cast<std::uint32_t>(value.i_val());
                return true;
            }
            if (value.type() != DRW_Variant::STRING
                || value.content.s == nullptr)
                return false;
            const std::string& text = *value.content.s;
            std::uint64_t parsed = 0;
            const auto conversion = std::from_chars(
                text.data(), text.data() + text.size(), parsed, 16);
            if (conversion.ec != std::errc{}
                || conversion.ptr != text.data() + text.size()
                || parsed == 0
                || parsed > std::numeric_limits<std::uint32_t>::max())
                return false;
            result = static_cast<std::uint32_t>(parsed);
            return true;
        };
        std::unordered_map<std::uint32_t,
                           const DRW_DictionaryWithDefault*> typedDefaults;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawDefaults;
        std::unordered_map<std::uint32_t, const DRW_AcDbPlaceholder*> typedPlaceholders;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawPlaceholderByHandle;
        for (const DRW_DictionaryWithDefault& dictionary : dictionaryWithDefaults) {
            const bool complete = receipt.sourceFormat == dx_source_format::DXF
                ? dictionary.hasCompleteDxfPayload()
                : dictionary.hasCompleteDwgEntries()
                    && dictionary.m_defaultEntryHandle != 0;
            if (!complete || dictionary.handle == 0
                || dictionary.handle == DRW::NoHandle
                || dictionary.parentHandle == 0
                || dictionary.parentHandle == DRW::NoHandle
                || dictionary.m_defaultEntryHandle == 0
                || dictionary.m_defaultEntryHandle == DRW::NoHandle
                || !typedDefaults.emplace(dictionary.handle, &dictionary).second)
                return false;
        }
        for (const DRW_AcDbPlaceholder& placeholder : placeholders) {
            if (placeholder.handle == 0 || placeholder.handle == DRW::NoHandle
                || placeholder.parentHandle == 0
                || placeholder.parentHandle == DRW::NoHandle
                || !typedPlaceholders.emplace(placeholder.handle, &placeholder).second)
                return false;
        }

        for (const DRW_RawDxfObject& raw : rawDictionaryWithDefaults) {
            if ((normalizedName(raw.name) != "DICTIONARYWDFLT"
                 && normalizedName(raw.name) != "ACDBDICTIONARYWDFLT")
                || raw.m_version != receipt.sourceVersion
                || raw.handle == 0 || raw.handle == DRW::NoHandle
                || raw.parentHandle == 0 || raw.parentHandle == DRW::NoHandle
                || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size()))
                return false;
            std::uint32_t code5 = 0;
            std::uint32_t code340 = 0;
            std::size_t code5Count = 0;
            std::size_t code340Count = 0;
            for (const DRW_Variant& group : raw.groups) {
                if (group.code() == 5) {
                    ++code5Count;
                    if (!rawHandle(group, code5))
                        return false;
                } else if (group.code() == 340) {
                    ++code340Count;
                    if (!rawHandle(group, code340))
                        return false;
                }
            }
            const auto typed = typedDefaults.find(raw.handle);
            if (code5Count != 1u || code340Count != 1u
                || code5 != raw.handle || typed == typedDefaults.end()
                || typed->second->parentHandle != raw.parentHandle
                || typed->second->m_defaultEntryHandle != code340
                || !rawDefaults.emplace(raw.handle, &raw).second)
                return false;
        }
        if (receipt.sourceFormat == dx_source_format::DXF
            && rawDefaults.size() != typedDefaults.size())
            return false;

        for (const DRW_RawDxfObject& raw : rawPlaceholders) {
            if (normalizedName(raw.name) != "ACDBPLACEHOLDER"
                || raw.m_version != receipt.sourceVersion
                || raw.handle == 0 || raw.handle == DRW::NoHandle
                || raw.parentHandle == 0 || raw.parentHandle == DRW::NoHandle
                || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size()))
                return false;
            RawAcDbPlaceholderReferences references;
            if (!parseRawAcDbPlaceholderReferences(raw, references)
                || references.handle != raw.handle
                || references.owner != raw.parentHandle
                || !rawPlaceholderByHandle.emplace(raw.handle, &raw).second)
                return false;
        }

        const auto placeholderOwner = [&](std::uint32_t handle,
                                          std::uint32_t owner) {
            if (receipt.sourceFormat == dx_source_format::DXF) {
                const auto found = rawPlaceholderByHandle.find(handle);
                if (found == rawPlaceholderByHandle.end()
                    || found->second->parentHandle != owner)
                    return false;
                RawAcDbPlaceholderReferences references;
                return parseRawAcDbPlaceholderReferences(
                           *found->second, references)
                    && references.owner == owner
                    && (references.reactors.empty()
                        || references.reactors.front() == owner);
            }
            const auto found = typedPlaceholders.find(handle);
            return found != typedPlaceholders.end()
                && found->second->parentHandle == owner
                && found->second->reactorHandles.size() <= 1u
                && (found->second->reactorHandles.empty()
                    || found->second->reactorHandles.front() == owner)
                && found->second->xDictHandle == 0
                && found->second->appData.empty()
                && found->second->extData.empty();
        };
        for (const auto& item : typedDefaults) {
            const DRW_DictionaryWithDefault& dictionary = *item.second;
            if (!placeholderOwner(dictionary.m_defaultEntryHandle,
                                  dictionary.handle))
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_data::hasSingleSuccessfulFieldCarrierImport() const {
    constexpr std::size_t kMaxFieldCarrierRecords = 100000u;
    const dx_fieldCarrierImportReceipt& receipt = fieldCarrierImport;
    if (!receipt.successful || receipt.captureFailed
        || receipt.resourceLimitExceeded || receipt.typedCaptureFailed
        || receipt.typedResourceLimitExceeded || rawFieldCarrierCaptureFailed
        || fieldCarrierTypedCaptureFailed
        || importGeneration != 1
        || receipt.generation != importGeneration
        || receipt.sourceFormat != dx_source_format::DXF
        || receipt.sourceVersion == DRW::UNKNOWNV
        || sourceFormat != receipt.sourceFormat
        || sourceVersion != receipt.sourceVersion
        || !dxfReadOutcome.attempted || !dxfReadOutcome.readReturned
        || !dxfReadOutcome.operationSucceeded
        || dxfReadOutcome.sourceVersion != receipt.sourceVersion
        || receipt.rawCallbacks > kMaxAdapterFieldCarrierRawRecords
        || receipt.rawGroupCount > kMaxAdapterFieldCarrierRawGroups
        || receipt.retainedBytes
            > kMaxAdapterFieldCarrierRawRetainedBytes
        || rawFieldCarrierRetainedRecords
            > kMaxAdapterFieldCarrierRawRecords
        || rawFieldCarrierRawGroups > kMaxAdapterFieldCarrierRawGroups
        || rawFieldCarrierRetainedBytes
            > kMaxAdapterFieldCarrierRawRetainedBytes
        || receipt.typedCallbacks > kMaxAdapterFieldTypedRecords
        || receipt.typedItemCount > kMaxAdapterFieldTypedItems
        || receipt.typedRetainedBytes
            > kMaxAdapterFieldTypedRetainedBytes
        || fieldCarrierTypedRetainedRecords
            > kMaxAdapterFieldTypedRecords
        || fieldCarrierTypedItemCount > kMaxAdapterFieldTypedItems
        || fieldCarrierTypedRetainedBytes
            > kMaxAdapterFieldTypedRetainedBytes)
        return false;

    const std::array<dx_importedRecordRange, 4> ranges{
        receipt.fieldRange, receipt.fieldListRange,
        receipt.rawFieldRange, receipt.rawFieldListRange};
    const std::array<std::size_t, 4> sizes{
        fields.size(), fieldLists.size(), rawFields.size(), rawFieldLists.size()};
    for (std::size_t index = 0; index < ranges.size(); ++index) {
        if (ranges[index].begin != 0 || ranges[index].end != sizes[index]
            || ranges[index].end > kMaxFieldCarrierRecords)
            return false;
    }
    const std::size_t typedCount = receipt.fieldRange.end
        + receipt.fieldListRange.end;
    const std::size_t rawCount = receipt.rawFieldRange.end
        + receipt.rawFieldListRange.end;
    if (typedCount > kMaxFieldCarrierRecords
        || rawCount > kMaxFieldCarrierRecords
        || receipt.fieldRange.end != receipt.rawFieldRange.end
        || receipt.fieldListRange.end != receipt.rawFieldListRange.end
        || receipt.rawCallbacks != rawCount
        || rawFieldCarrierRetainedRecords != rawCount
        || receipt.typedCallbacks != typedCount
        || fieldCarrierTypedRetainedRecords != typedCount)
        return false;

    try {
        std::unordered_map<std::uint64_t, std::uint32_t> expected;
        expected.reserve(typedCount);
        std::unordered_set<std::uint32_t> allHandles;
        allHandles.reserve(typedCount);
        const auto addTyped = [&expected, &allHandles](
                const auto& record, std::uint32_t family) {
            if (record.handle == 0 || record.handle == DRW::NoHandle
                || record.parentHandle == DRW::NoHandle
                || !allHandles.insert(record.handle).second)
                return false;
            const std::uint64_t key =
                (static_cast<std::uint64_t>(family) << 32) | record.handle;
            return expected.emplace(key, record.parentHandle).second;
        };
        for (const DRW_Field& field : fields) {
            if (field.m_childHandles.size() > DRW_Field::kMaxItems
                || field.m_objectHandles.size() > DRW_Field::kMaxItems
                || field.m_childValues.size() > DRW_Field::kMaxItems
                || !addTyped(field, 1u))
                return false;
        }
        for (const DRW_FieldList& list : fieldLists) {
            if (list.m_fieldHandles.size() > DRW_Field::kMaxItems
                || !addTyped(list, 2u))
                return false;
        }
        if (expected.size() != rawCount)
            return false;

        const auto familyForName = [](const std::string& input) {
            std::string name = input;
            for (char& character : name) {
                if (character >= 'a' && character <= 'z')
                    character = static_cast<char>(character - 'a' + 'A');
            }
            if (name == "FIELD" || name == "ACDBFIELD" || name == "ACAD_FIELD") return 1u;
            if (name == "FIELDLIST" || name == "ACDBFIELDLIST") return 2u;
            return 0u;
        };
        const auto checkRaw = [&expected, &receipt, &familyForName](
                const DRW_RawDxfObject& raw) {
            const std::uint32_t family = familyForName(raw.name);
            if (family == 0 || raw.m_version != receipt.sourceVersion
                || raw.handle == 0 || raw.handle == DRW::NoHandle
                || raw.parentHandle == DRW::NoHandle
                || (raw.hasRawValues
                    && raw.rawValues.size() != raw.groups.size()))
                return false;
            const std::uint64_t key =
                (static_cast<std::uint64_t>(family) << 32) | raw.handle;
            const auto typed = expected.find(key);
            if (typed == expected.end()
                || typed->second != raw.parentHandle)
                return false;
            expected.erase(typed);
            return true;
        };
        for (const DRW_RawDxfObject& raw : rawFields)
            if (familyForName(raw.name) != 1u || !checkRaw(raw))
                return false;
        for (const DRW_RawDxfObject& raw : rawFieldLists)
            if (familyForName(raw.name) != 2u || !checkRaw(raw))
                return false;
        return expected.empty();
    } catch (...) {
        return false;
    }
}

bool dx_data::hasCompleteAutoCadFieldGraph() const {
    constexpr std::size_t kMaxFieldGraphRecords = 100000u;
    static constexpr std::size_t kMaxFieldGraphEdges = 1000000u;
    if (!hasSingleSuccessfulFieldCarrierImport()
        || !hasNamedObjectDictionary || fields.empty()
        || fieldLists.size() != 1u
        || !namedObjectDictionary.hasCompleteDxfEntries()
        || namedObjectDictionary.handle == 0
        || namedObjectDictionary.handle == DRW::NoHandle
        || fields.size() > kMaxFieldGraphRecords
        || tables.size() > kMaxFieldGraphRecords
        || dictionaries.size() > kMaxFieldGraphRecords)
        return false;

    try {
        std::size_t examinedEdges = 0;
        const auto examineEdge = [&examinedEdges]() {
            if (examinedEdges >= kMaxFieldGraphEdges)
                return false;
            ++examinedEdges;
            return true;
        };

        std::unordered_set<std::uint32_t> knownObjectHandles;
        std::unordered_map<std::uint32_t, std::uint32_t> ownerExtensionHandles;
        const auto addHandle = [&knownObjectHandles](std::uint32_t handle) {
            if (handle != 0 && handle != DRW::NoHandle)
                knownObjectHandles.insert(handle);
        };
        const auto addOwner = [&knownObjectHandles, &ownerExtensionHandles](
                std::uint32_t handle, std::uint32_t extensionHandle) {
            if (handle == 0 || handle == DRW::NoHandle)
                return true;
            knownObjectHandles.insert(handle);
            if (extensionHandle == 0)
                return true;
            const auto inserted = ownerExtensionHandles.emplace(
                handle, extensionHandle);
            return inserted.second || inserted.first->second == extensionHandle;
        };
        const auto addOwnedRecord = [&addOwner](const auto& record) {
            return addOwner(record.handle, record.xDictHandle);
        };
        const auto addOwnedRecords = [&addOwnedRecord](const auto& records) {
            for (const auto& record : records) {
                if (!addOwnedRecord(record))
                    return false;
            }
            return true;
        };
        const auto addEntity = [&addOwner](const DRW_Entity* entity) {
            return entity == nullptr
                || addOwner(entity->handle, entity->xDictHandle);
        };
        if (!addOwnedRecords(lineTypes) || !addOwnedRecords(layers)
            || !addOwnedRecords(dimStyles) || !addOwnedRecords(VPorts)
            || !addOwnedRecords(views) || !addOwnedRecords(ucsList)
            || !addOwnedRecords(textStyles) || !addOwnedRecords(appIds)
            || !addOwnedRecords(blockRecords) || !addOwnedRecords(layouts)
            || !addOwnedRecords(dictionaries)
            || !addOwnedRecords(sortEntsTables)
            || !addOwnedRecords(fields) || !addOwnedRecords(fieldLists)
            || !addOwnedRecords(dictionaryWithDefaults)
            || !addOwnedRecords(placeholders) || !addOwnedRecords(mLineStyles)
            || !addOwnedRecords(mLeaderStyles) || !addOwnedRecords(tableStyles)
            || !addOwnedRecords(detailViewStyles)
            || !addOwnedRecords(sectionViewStyles) || !addOwnedRecords(scales)
            || !addOwnedRecords(dictionaryVars) || !addOwnedRecords(xRecords)
            || !addOwnedRecords(materials) || !addOwnedRecords(renderSettings)
            || !addOwnedRecords(backgrounds) || !addOwnedRecords(suns)
            || !addOwnedRecords(visualStyles)
            || !addOwnedRecords(proxyObjects)
            || !addOwnedRecords(evaluationGraphs)
            || !addOwnedRecords(acshHistoryObjects)
            || !addOwnedRecords(dynamicBlockObjects))
            return false;

        addHandle(namedObjectDictionary.handle);
        for (const DRW_RawDxfObject& object : rawVisualStyleObjects)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : rawRenderSettingsObjects)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : rawBackgroundObjects)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : rawSunObjects)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : rawTableStyles)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : rawSortEntsTables)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : rawFields)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : rawFieldLists)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : rawNamedResourceObjects)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : rawProxyObjects)
            addHandle(object.handle);
        if (mBlock != nullptr) {
            if (!addEntity(mBlock))
                return false;
            for (const DRW_Entity* entity : mBlock->ent) {
                if (!addEntity(entity))
                    return false;
            }
        }
        for (const dx_ifaceBlock* block : blocks) {
            if (!addEntity(block))
                return false;
            if (block == nullptr)
                continue;
            for (const DRW_Entity* entity : block->ent) {
                if (!addEntity(entity))
                    return false;
            }
        }
        for (const DRW_Table& table : tables) {
            if (!addEntity(&table))
                return false;
        }
        for (const dx_ifaceImg* image : images) {
            if (!addEntity(image))
                return false;
        }

        const DRW_FieldList& fieldList = fieldLists.front();
        if (fieldList.handle == 0 || fieldList.handle == DRW::NoHandle
            || fieldList.parentHandle != namedObjectDictionary.handle
            || fieldList.m_fieldHandles.size() != fields.size()
            || fieldList.m_fieldHandles.size() > DRW_Field::kMaxItems)
            return false;

        std::size_t fieldListRootCount = 0;
        for (const DRW_Dictionary::Entry& entry :
                namedObjectDictionary.m_entries) {
            if (!examineEdge())
                return false;
            const std::string key = layoutSymbolKey(entry.m_name);
            if (key != "ACAD_FIELDLIST") {
                if (entry.m_handle == fieldList.handle)
                    return false;
                continue;
            }
            if (entry.m_handle != fieldList.handle)
                return false;
            ++fieldListRootCount;
        }
        if (fieldListRootCount != 1u)
            return false;

        std::unordered_map<std::uint32_t, const DRW_Field*> fieldsByHandle;
        fieldsByHandle.reserve(fields.size());
        std::unordered_set<std::uint32_t> allHandles;
        allHandles.reserve(fields.size() + fieldLists.size()
                           + tables.size() + dictionaries.size() + 1u);
        if (!allHandles.insert(namedObjectDictionary.handle).second
            || !allHandles.insert(fieldList.handle).second)
            return false;
        for (const DRW_Field& field : fields) {
            if (field.handle == 0 || field.handle == DRW::NoHandle
                || field.parentHandle == DRW::NoHandle
                || field.m_childHandles.size() > DRW_Field::kMaxItems
                || field.m_objectHandles.size() > DRW_Field::kMaxItems
                || field.m_childValues.size() > DRW_Field::kMaxItems
                || !allHandles.insert(field.handle).second
                || !fieldsByHandle.emplace(field.handle, &field).second)
                return false;
            addHandle(field.handle);
        }
        addHandle(fieldList.handle);

        std::unordered_set<std::uint32_t> members;
        members.reserve(fieldList.m_fieldHandles.size());
        for (const std::uint32_t member : fieldList.m_fieldHandles) {
            if (!examineEdge() || member == 0 || member == DRW::NoHandle
                || fieldsByHandle.find(member) == fieldsByHandle.end()
                || !members.insert(member).second)
                return false;
        }
        if (members.size() != fieldsByHandle.size())
            return false;

        std::unordered_map<std::uint32_t, const DRW_Dictionary*> dictionariesByHandle;
        dictionariesByHandle.reserve(dictionaries.size());
        for (const DRW_Dictionary& dictionary : dictionaries) {
            if (dictionary.handle == 0 || dictionary.handle == DRW::NoHandle
                || !dictionary.hasCompleteDxfEntries()
                || !allHandles.insert(dictionary.handle).second
                || !dictionariesByHandle.emplace(
                    dictionary.handle, &dictionary).second)
                return false;
        }
        std::unordered_set<std::uint32_t> roots;
        roots.reserve(fields.size());
        for (const DRW_Field& field : fields) {
            if (fieldsByHandle.find(field.parentHandle)
                != fieldsByHandle.end())
                continue;
            if (field.parentHandle == namedObjectDictionary.handle) {
                // Top-level FIELD objects in the supported ACAD_FIELDLIST
                // profile are owned by the NOD; the FIELDLIST membership
                // vector is their source edge. Nested FIELDs remain owned by
                // their parent FIELD and are checked below.
                roots.insert(field.handle);
                continue;
            }
            const auto dictionary = dictionariesByHandle.find(field.parentHandle);
            if (dictionary == dictionariesByHandle.end())
                return false;
            const DRW_Dictionary& extensionDictionary = *dictionary->second;
            const auto owner = ownerExtensionHandles.find(
                extensionDictionary.parentHandle);
            if (extensionDictionary.parentHandle == 0
                || extensionDictionary.parentHandle == DRW::NoHandle
                || owner == ownerExtensionHandles.end()
                || owner->second != extensionDictionary.handle)
                return false;
            std::size_t dictionaryEntryMatches = 0;
            for (const DRW_Dictionary::Entry& entry :
                    extensionDictionary.m_entries) {
                if (!examineEdge())
                    return false;
                if (entry.m_handle == field.handle)
                    ++dictionaryEntryMatches;
            }
            if (dictionaryEntryMatches != 1u)
                return false;
            roots.insert(field.handle);
        }

        std::size_t tableReferenceCount = 0;
        for (const DRW_Table& table : tables) {
            if (table.m_content.m_fieldHandles.empty())
                continue;
            if (table.handle == 0 || table.handle == DRW::NoHandle
                || table.xDictHandle == 0
                || table.xDictHandle == DRW::NoHandle
                || table.m_content.m_fieldHandles.size()
                    > DRW_Field::kMaxItems
                || !allHandles.insert(table.handle).second)
                return false;
            const auto owner = ownerExtensionHandles.find(table.handle);
            const auto extensionDictionary =
                dictionariesByHandle.find(table.xDictHandle);
            if (owner == ownerExtensionHandles.end()
                || owner->second != table.xDictHandle
                || extensionDictionary == dictionariesByHandle.end()
                || extensionDictionary->second->parentHandle != table.handle)
                return false;

            tableReferenceCount += table.m_content.m_fieldHandles.size();
            if (tableReferenceCount > kMaxFieldGraphEdges)
                return false;
            for (const std::uint32_t fieldHandle :
                    table.m_content.m_fieldHandles) {
                if (!examineEdge() || fieldHandle == 0
                    || fieldHandle == DRW::NoHandle)
                    return false;
                const auto field = fieldsByHandle.find(fieldHandle);
                if (field == fieldsByHandle.end()
                    || field->second->parentHandle
                        != extensionDictionary->second->handle
                    || roots.count(fieldHandle) == 0)
                    return false;
                std::size_t dictionaryEntryMatches = 0;
                for (const DRW_Dictionary::Entry& entry :
                        extensionDictionary->second->m_entries) {
                    if (!examineEdge())
                        return false;
                    if (entry.m_handle == fieldHandle)
                        ++dictionaryEntryMatches;
                }
                if (dictionaryEntryMatches != 1u)
                    return false;
            }
        }
        if (roots.empty())
            return false;

        const auto hasAdmittedObject = [&knownObjectHandles](
                std::uint32_t handle) {
            return handle != 0 && handle != DRW::NoHandle
                && knownObjectHandles.count(handle) != 0;
        };
        const auto validCadValueReference = [&hasAdmittedObject](
                const DRW_CadValue& value) {
            if (value.m_dataType != 64)
                return true;
            std::uint32_t handle = value.m_handle;
            if (handle == 0 && value.m_value.type() == DRW_Variant::INTEGER) {
                const std::int64_t integer = value.m_value.i_val();
                if (integer > 0
                    && static_cast<std::uint64_t>(integer)
                        <= std::numeric_limits<std::uint32_t>::max())
                    handle = static_cast<std::uint32_t>(integer);
            }
            return hasAdmittedObject(handle);
        };
        for (const DRW_Field& field : fields) {
            for (const std::uint32_t objectHandle : field.m_objectHandles) {
                if (!examineEdge() || !hasAdmittedObject(objectHandle))
                    return false;
            }
            if (!validCadValueReference(field.m_value))
                return false;
            for (const DRW_Field::ChildValue& childValue : field.m_childValues) {
                if (!validCadValueReference(childValue.m_value))
                    return false;
            }
        }

        for (const auto& item : fieldsByHandle) {
            const DRW_Field& field = *item.second;
            std::unordered_set<std::uint32_t> childHandles;
            childHandles.reserve(field.m_childHandles.size());
            for (const std::uint32_t childHandle : field.m_childHandles) {
                if (!examineEdge() || childHandle == 0
                    || childHandle == DRW::NoHandle
                    || !childHandles.insert(childHandle).second)
                    return false;
                const auto child = fieldsByHandle.find(childHandle);
                if (child == fieldsByHandle.end()
                    || child->second->parentHandle != field.handle)
                    return false;
            }
        }

        struct Frame {
            std::uint32_t handle;
            std::size_t nextChild;
        };
        std::unordered_map<std::uint32_t, std::uint8_t> colors;
        colors.reserve(fields.size());
        std::unordered_set<std::uint32_t> reached;
        reached.reserve(fields.size());
        std::vector<Frame> stack;
        for (const std::uint32_t root : roots) {
            if (colors[root] == 2u)
                continue;
            if (colors[root] == 1u)
                return false;
            colors[root] = 1u;
            stack.push_back({root, 0u});
            while (!stack.empty()) {
                Frame& frame = stack.back();
                const DRW_Field& field = *fieldsByHandle.at(frame.handle);
                if (frame.nextChild == field.m_childHandles.size()) {
                    colors[frame.handle] = 2u;
                    reached.insert(frame.handle);
                    stack.pop_back();
                    continue;
                }
                const std::uint32_t child =
                    field.m_childHandles[frame.nextChild++];
                if (colors[child] == 1u)
                    return false;
                if (colors[child] == 2u)
                    continue;
                colors[child] = 1u;
                stack.push_back({child, 0u});
            }
        }
        return reached.size() == fieldsByHandle.size();
    } catch (...) {
        return false;
    }
}

namespace {

bool resolveGroupNames(dx_data& data, std::size_t groupBegin) {
    if (groupBegin == data.groups.size())
        return true;
    const bool dxfSource = data.sourceFormat == dx_source_format::DXF;
    const bool dwgSource = data.sourceFormat == dx_source_format::DWG;
    if (groupBegin > data.groups.size()
        || (!dxfSource && !dwgSource)
        || data.groupCaptureFailed
        || data.associativeDxfImport.namedObjectDictionaryCallbackAmbiguous
        || !data.associativeDxfImport.namedObjectDictionaryCallbackSeen
        || !data.hasNamedObjectDictionary
        || data.namedObjectDictionary.handle == 0
        || data.namedObjectDictionary.handle == DRW::NoHandle
        || (dxfSource
            && !data.namedObjectDictionary.hasCompleteDxfEntries())
        || (dwgSource
            && !data.namedObjectDictionary.hasCompleteDwgEntries()))
        return false;

    try {
        struct GroupNameOwner {
            std::string name;
            std::uint32_t ownerHandle;
        };
        const auto hasOwner = [](std::uint32_t handle) {
            return handle != 0 && handle != DRW::NoHandle;
        };
        std::unordered_set<std::uint32_t> groupHandles;
        const std::size_t expectedGroups = data.groups.size() - groupBegin;
        groupHandles.reserve(expectedGroups);
        auto group = data.groups.begin();
        std::advance(group, static_cast<std::ptrdiff_t>(groupBegin));
        for (auto current = group; current != data.groups.end(); ++current) {
            if (current->handle == 0 || current->handle == DRW::NoHandle
                || !groupHandles.insert(current->handle).second)
                return false;
        }

        std::unordered_map<std::uint32_t, GroupNameOwner> namesByHandle;
        std::unordered_set<std::string> names;
        namesByHandle.reserve(expectedGroups);
        names.reserve(expectedGroups);
        const auto addName = [&namesByHandle, &names, &hasOwner](
                const DRW_Dictionary::Entry& entry,
                std::uint32_t ownerHandle) {
            const std::string key = layoutSymbolKey(entry.m_name);
            if (key.empty() || entry.m_handle == 0
                || entry.m_handle == DRW::NoHandle
                || !hasOwner(ownerHandle)
                || !names.insert(key).second
                || !namesByHandle.emplace(entry.m_handle,
                    GroupNameOwner{entry.m_name, ownerHandle}).second)
                return false;
            return true;
        };

        const DRW_Dictionary::Entry* groupRootEntry = nullptr;
        for (const DRW_Dictionary::Entry& entry :
             data.namedObjectDictionary.m_entries) {
            if (layoutSymbolKey(entry.m_name) != "ACAD_GROUP")
                continue;
            if (groupRootEntry != nullptr)
                return false;
            groupRootEntry = &entry;
        }
        if (groupRootEntry == nullptr) {
            return false;
        } else {
            if (groupRootEntry->m_handle == 0
                || groupRootEntry->m_handle == DRW::NoHandle)
                return false;
            const DRW_Dictionary* groupDictionary = nullptr;
            for (const DRW_Dictionary& dictionary : data.dictionaries) {
                if (dictionary.handle != groupRootEntry->m_handle)
                    continue;
                if (groupDictionary != nullptr)
                    return false;
                groupDictionary = &dictionary;
            }
            if (groupDictionary == nullptr
                || (dxfSource
                    && !groupDictionary->hasCompleteDxfEntries())
                || (dwgSource
                    && !groupDictionary->hasCompleteDwgEntries())
                || groupDictionary->parentHandle
                    != data.namedObjectDictionary.handle)
                return false;
            for (const DRW_Dictionary::Entry& entry :
                 groupDictionary->m_entries) {
                if (!addName(entry, groupDictionary->handle))
                    return false;
            }
        }

        if (namesByHandle.size() != expectedGroups)
            return false;

        for (; group != data.groups.end(); ++group) {
            const auto name = namesByHandle.find(group->handle);
            if (name == namesByHandle.end()
                || group->parentHandle != name->second.ownerHandle)
                return false;
            if (!group->name.empty()
                && layoutSymbolKey(group->name)
                    != layoutSymbolKey(name->second.name)) {
                return false;
            } else {
                group->name = name->second.name;
            }
            namesByHandle.erase(name);
        }
        return namesByHandle.empty();
    } catch (...) {
        return false;
    }
}

bool validateNamedObjectRootForExport(const dx_data& data,
                                      const char* rootName,
                                      bool requireRoot) {
    if (!data.hasNamedObjectDictionary)
        return !requireRoot;
    if (data.namedObjectDictionary.handle == 0
        || data.namedObjectDictionary.handle == DRW::NoHandle
        || data.namedObjectDictionary.parentHandle != 0)
        return false;

    const DRW_Dictionary::Entry* canonicalRoot = nullptr;
    for (const DRW_Dictionary::Entry& entry :
         data.namedObjectDictionary.m_entries) {
        if (layoutSymbolKey(entry.m_name) != rootName)
            continue;
        if (canonicalRoot != nullptr)
            return false;
        canonicalRoot = &entry;
    }
    // Authored typed objects without a source NOD entry are supported: the
    // DXF writer creates the canonical dictionary and root. Once the source
    // has a canonical key, however, it must identify one unaliased NOD-owned
    // DICTIONARY rather than being silently regenerated over an ambiguous
    // graph.
    if (canonicalRoot == nullptr)
        return !requireRoot;
    if (canonicalRoot->m_handle == 0
        || canonicalRoot->m_handle == DRW::NoHandle)
        return false;

    std::size_t dictionaryMatches = 0;
    for (const DRW_Dictionary& dictionary : data.dictionaries) {
        if (dictionary.handle != canonicalRoot->m_handle)
            continue;
        ++dictionaryMatches;
        if (dictionary.parentHandle != data.namedObjectDictionary.handle)
            return false;
    }
    if (dictionaryMatches != 1u)
        return false;

    for (const DRW_Dictionary::Entry& entry :
         data.namedObjectDictionary.m_entries) {
        if (&entry != canonicalRoot
            && entry.m_handle == canonicalRoot->m_handle)
            return false;
    }
    return true;
}

} // namespace

bool dx_iface::prepareImportAttempt(dx_data* fData) {
    m_pendingMLinePreview = {};
    m_mlinePreviewFailed = false;
    m_previewFailedEntity = m_previewFailedStyle = 0u;
    m_ac1024LineLayerObservation = {};
    m_ac1024LineLayerSelection = 0u;
    // The bounded first-LINE observation also supports ordinary exports;
    // debug controls only reporting, not whether its source proof is captured.
    m_ac1024LineLayerObservationEnabled = true;
    if (fData) {
        fData->m_ac1024LineLayerReadToken.reset();
        fData->m_ac1024BlockWitnessReadToken.reset();
        fData->m_ac1024BlockWitnessOwner = nullptr;
        fData->m_ac1024BlockWitnessGeneration = 0u;
        fData->m_ac1024BlockWitnessRequired = false;
        fData->m_ac1024GeneratedBlockCandidate = false;
        fData->dwgReadOutcome.firstLineLayerSourceSelected = false;
        fData->dwgReadOutcome.firstLineLayerSourceVerified = false;
    }
    if (fData != nullptr) {
        fData->m_legacyBlockRecordSources.clear();
        fData->m_legacyBlockRecordSourceBytes = 0u;
        fData->m_legacyBlockRecordSourceFailed = false;
    }
    m_dwgAerialMaterialAppId = {};
    m_dwgAerialMaterialAppIdControl = {};
    m_dwgAerialGlobalMaterialEed = {};
    m_dwgAerialOtherMaterialEed = {};
    m_dwgMechanicalBasicMaterials = {};
    m_dwgAerialGlobalMaterialEedTablesInspected = false;
    m_dwgAerialGlobalMaterialEedObjectsInspected = false;
    m_dwgLayerControlSourceProof.reset();
    m_dwgLayerControlSourceOwner = nullptr;
    m_dwgLayerControlSourceGeneration = 0u;
    m_dwgLayerControlSourceCaptureFailed = false;
    m_dwgLayerStateScalePublications.clear();
    m_dwgLayerStateScaleSourceOwner = nullptr;
    m_dwgLayerStateScaleCaptureFailed = false;
    m_dwgRenderReadOwner = nullptr;
    m_dwgRenderPublications = {};
    m_dwgRenderBodyBaselines = {};
    m_dwgAerialMLeaderPublications = {};
    m_dwgAerialMLeaderBodies = {};
    m_dwgAerialMLeaderLType.reset();
    m_dwgAc1024StandardTextStyle.reset();
    m_dwgAerialTableStylePublication = {};
    m_dwgAerialTableStyleBody.clear();
    m_dwgAerialTableStyleReadOwner = nullptr;
    m_dwgAerialTableStyleTablesInspected = false;
    m_dwgAerialVisualStyleSources.clear();
    m_dwgAerialVisualStyleDictionaryBody.clear();
    m_dwgAerialVisualStyleReadOwner = nullptr;
    m_dwgAerialVisualStyleCaptureFailed = false;
    m_dwgAerialByBlockMaterial = {};
    m_dwgAerialByLayerMaterial = {};
    m_dwgAerialByBlockMaterialInspected = false;
    m_dwgAerialMLeaderReadOwner = nullptr;
    m_dwgAerialMLeaderTableCaptureFailed = false;
    m_dwgAerialMLeaderSourceRecognized = false;
    m_dwgAerialMLeaderProofRequired = false;
    m_dwgAerialMLeaderTablesInspected = false;
    if (m_verifiedXRecordReadData) {
        m_verifiedXRecordFailed = true;
        m_verifiedXRecordReadData->m_verifiedXRecordSource.reset();
        m_verifiedXRecordReadData->m_verifiedTableCandidateSource.reset();
        m_verifiedXRecordReadData->m_verifiedXRecordImportToken.reset();
        return false;
    }
    if (fData) {
        // Every new attempt invalidates the previous read's authority, even
        // if this attempt fails before a reader or a frame is constructed.
        fData->m_verifiedXRecordSource.reset();
        fData->m_verifiedTableCandidateSource.reset();
        fData->m_verifiedXRecordImportToken.reset();
    }
    if (fData && hasStrictDxfExportLease(fData)) return false;
    if (fData) fData->m_dxfWideProjection.reset();
    // Every attempt invalidates a previous accepted whole-source owner before
    // any early failure; reentry also invalidates the still-active owner.
    const auto invalidateWhole=[](dx_data& data) noexcept {
        auto& source=data.m_tableDxfSource;
        if(source.wholeSelected||source.wholeInput||source.wholePending||source.wholeFinished) {
            source.wholeFailed=true;source.wholeInput.reset();source.wholeInputOwner.reset();source.wholeSourceOwner.reset();
        }
    };
    if(!fData) {if(m_tableSourceReadData)invalidateWhole(*m_tableSourceReadData);return false;}
    invalidateWhole(*fData);
    if(m_tableSourceReadData&&m_tableSourceReadData!=fData)invalidateWhole(*m_tableSourceReadData);
    const auto invalidateLegacy=[](dx_data& data) noexcept {
        auto& source=data.m_tableDxfSource;
        if(source.generation) {
            source.legacyIdentityCaptureFailed=true;
            source.legacyAttdefScopeJoins.clear();source.legacyAttdefScopeBytes=source.legacyAttdefScopeWork=0u;
            source.legacyEntitiesCompoundJoins.clear();source.legacyEntitiesCompoundBytes=source.legacyEntitiesCompoundWork=0u;
            source.legacyIdentityObservation.reset();source.legacyIdentityObservationOwner.reset();
            source.legacyIdentityContextSnapshot.reset();source.legacyIdentitySourceOwner.reset();
            source.legacyIdentityReadInput=nullptr;
            source.legacyIdentityBytes=source.legacyIdentityWork=0u;
        }
    };
    invalidateLegacy(*fData);
    if (m_tableSourceReadData != nullptr) {
        if(m_tableSourceReadData!=fData)invalidateLegacy(*m_tableSourceReadData);
        m_tableSourceReadData->m_tableDxfSource.contextFailed = true;
        fData->m_tableDxfSource.contextFailed = true;
        return false;
    }
    if (m_classEvidenceReadData != nullptr || fData->m_classEvidenceOwner != nullptr) {
        if (m_classEvidenceReadData != nullptr)
            rejectDwgClassEvidence(*m_classEvidenceReadData, ClassEvidenceState::ContextMismatch);
        if (fData->m_classEvidenceOwner != nullptr)
            rejectDwgClassEvidence(*fData, ClassEvidenceState::ContextMismatch);
        return false;
    }
    fData->m_classEvidenceFallback = true;
    fData->m_classEvidenceGeneration = 0u;
    fData->m_classEvidenceFailure = {};
    if (fData->m_classEvidenceAttempt == (std::numeric_limits<std::uint64_t>::max)())
        fData->m_classEvidenceFailure.state = ClassEvidenceState::ContextMismatch;
    else {
        ++fData->m_classEvidenceAttempt;
        fData->m_classEvidenceFailure.state = ClassEvidenceState::NotDwg;
    }
    fData->m_classEvidenceFailure.attempt = fData->m_classEvidenceAttempt;
    if (fData->importGeneration == (std::numeric_limits<std::uint64_t>::max)()) {
        fData->m_classEvidenceFailure.state = ClassEvidenceState::ContextMismatch;
        return false;
    }
    return true;
}

void dx_iface::initializeImportReceipts(dx_data* fData) {
    ++fData->importGeneration;
    fData->m_dwgOle2FrameSources.clear();
    fData->m_dwgOle2FrameSourceRetainedBytes = 0u;
    fData->m_dwgOle2FrameSourceGeneration = fData->importGeneration;
    fData->m_dwgOle2FrameSourceCaptureFailed = false;
    fData->dimensionAssociationCaptureFailed = false;
    fData->dwgProxyLayerNameOrder.clear();
    fData->dwgProxyLinetypeNameOrder.clear();
    fData->dwgProxyResourceOrderCaptured = false;
    fData->dwgProxyResourceOrderCaptureFailed = false;
    fData->m_classEvidenceGeneration = fData->importGeneration;
    fData->m_classEvidenceFailure.generation = fData->importGeneration;
    if (fData->importGeneration <= fData->m_classEvidenceHighWater) {
        fData->m_classEvidenceFailure.state = ClassEvidenceState::ContextMismatch;
        const auto collided = fData->m_classEvidenceImports.find(fData->importGeneration);
        if (collided != fData->m_classEvidenceImports.end()
            && collided->second.result.state == ClassEvidenceState::Joined)
            collided->second.result.state = ClassEvidenceState::ContextMismatch;
    }
    else fData->m_classEvidenceHighWater = fData->importGeneration;
    fData->visualStyleImport = {};
    fData->visualStyleImport.generation = fData->importGeneration;
    fData->visualStyleImport.visualStyleBegin = fData->visualStyles.size();
    fData->visualStyleImport.rawVisualStyleBegin = fData->rawVisualStyleObjects.size();
    fData->namedResourceImport = {};
    fData->namedResourceImport.generation = fData->importGeneration;
    fData->namedResourceImport.scaleRange.begin = fData->scales.size();
    fData->namedResourceImport.dictionaryVarRange.begin = fData->dictionaryVars.size();
    fData->namedResourceImport.mLineStyleRange.begin = fData->mLineStyles.size();
    fData->namedResourceImport.mLeaderStyleRange.begin = fData->mLeaderStyles.size();
    fData->namedResourceImport.rawRange.begin = fData->rawNamedResourceObjects.size();
    fData->materialImport = {};
    fData->materialImport.generation = fData->importGeneration;
    fData->materialImport.typedRange.begin = fData->materials.size();
    fData->materialImport.rawRange.begin = fData->rawMaterialObjects.size();
    fData->modelDocViewStyleImport = {};
    fData->modelDocViewStyleImport.generation = fData->importGeneration;
    fData->modelDocViewStyleImport.detailRange.begin =
        fData->detailViewStyles.size();
    fData->modelDocViewStyleImport.sectionRange.begin =
        fData->sectionViewStyles.size();
    fData->modelDocViewStyleImport.rawDetailRange.begin =
        fData->rawDetailViewStyles.size();
    fData->modelDocViewStyleImport.rawSectionRange.begin =
        fData->rawSectionViewStyles.size();
    fData->modelDocViewStyleImport.dictionaryRange.begin =
        fData->dictionaries.size();
    fData->dictionaryDefaultImport = {};
    fData->dictionaryDefaultImport.generation = fData->importGeneration;
    fData->dictionaryDefaultImport.dictionaryWithDefaultRange.begin =
        fData->dictionaryWithDefaults.size();
    fData->dictionaryDefaultImport.placeholderRange.begin =
        fData->placeholders.size();
    fData->dictionaryDefaultImport.rawDictionaryWithDefaultRange.begin =
        fData->rawDictionaryWithDefaults.size();
    fData->dictionaryDefaultImport.rawPlaceholderRange.begin =
        fData->rawPlaceholders.size();
    fData->fieldCarrierImport = {};
    fData->fieldCarrierImport.generation = fData->importGeneration;
    fData->fieldCarrierImport.fieldRange.begin = fData->fields.size();
    fData->fieldCarrierImport.fieldListRange.begin = fData->fieldLists.size();
    fData->fieldCarrierImport.rawFieldRange.begin = fData->rawFields.size();
    fData->fieldCarrierImport.rawFieldListRange.begin =
        fData->rawFieldLists.size();
    fData->spatialFilterImport = {};
    fData->spatialFilterImport.generation = fData->importGeneration;
    fData->spatialFilterImport.typedRange.begin =
        fData->spatialFilters.size();
    fData->spatialFilterImport.rawRange.begin =
        fData->rawSpatialFilterObjects.size();
    fData->spatialFilterImport.dictionaryRange.begin =
        fData->dictionaries.size();
    fData->dxfReadOutcome = {};
    fData->dwgReadOutcome = {};
    fData->pointCloudExSourceBoundEntities = 0u;
    fData->pointCloudExSourceBindingAttempted = false;
    fData->pointCloudExSourceBindingComplete = false;
    fData->pointCloudExSourceFieldProfileComplete = false;
    fData->pointCloudSourceBoundEntities = 0u;
    fData->pointCloudSourceBindingAttempted = false;
    fData->pointCloudSourceBindingComplete = false;
    fData->pointCloudSourceFieldProfileComplete = false;
    fData->acdsHistoryDxfImport = {};
    fData->acdsHistoryDxfImport.generation = fData->importGeneration;
    fData->acdsHistoryDxfImport.failed = !fData->rawAcdsHistoryObjects.empty();
    fData->associativeDxfImport = {};
    fData->associativeDxfImport.generation = fData->importGeneration;
    fData->associativeDxfImport.typedRange.begin =
        fData->associativeObjects.size();
    fData->associativeDxfImport.rawRange.begin =
        fData->rawAssociativeObjects.size();
    fData->associativeDxfImport.dictionaryRange.begin =
        fData->dictionaries.size();
    if (!fData->associativeObjects.empty()
        || !fData->rawAssociativeObjects.empty())
        fData->associativeDxfImport.captureFailed = true;
    fData->associativeDwgImport = {};
    fData->associativeDwgImport.generation = fData->importGeneration;
    fData->associativeDwgImport.typedRange.begin =
        fData->dwgAssociativeObjects.size();
    fData->associativeDwgImport.captureFailed =
        fData->dwgAssociativeCaptureFailed;
    fData->m_dwgBlockControlPublication = {};
    fData->m_dwgGeoHostGeneration = 0u;
    fData->m_dwgGeoHostHandle = 0u;
    fData->m_dwgGeoHostParent = 0u;
    fData->m_dwgGeoHostDictionary = 0u;
    fData->m_dwgGeoHostSeen = false;
    fData->m_dwgGeoHostCaptureFailed = false;
    fData->m_dwgGeoHostProfile = false;
    fData->m_dwgBlockControlGeneration = 0u;
    fData->m_dwgBlockControlPublicationSeen = false;
    fData->m_dwgBlockControlCaptureFailed = false;
    fData->m_dwgLtypeControlPublication = {};
    fData->m_dwgLtypeControlGeneration = 0u;
    fData->m_dwgLtypeControlPublicationSeen = false;
    fData->m_dwgLtypeControlCaptureFailed = false;
    fData->m_dwgLtypeDependencySubsetGeneration = 0u;
    fData->m_dwgLtypeDependencySubsetControl = 0u;
    fData->m_dwgLtypeDependencySubsetSources.clear();
    fData->m_dwgLayerControlPublication = {};
    fData->m_ac1024NoExtensionLayerControlSource.reset();
    fData->m_ac1024NoExtensionLayerControlCaptureFailed = false;
    fData->m_dwgLayerControlGeneration = 0u;
    fData->m_dwgLayerControlPublicationSeen = false;
    fData->m_dwgLayerControlCaptureFailed = false;
    fData->m_dxfLayerControlHandle = 0u;
    fData->m_dxfLayerControlXDictHandle = 0u;
    fData->m_dxfLayerControlGeneration = 0u;
    fData->m_dxfLayerControlSourceSeen = false;
    fData->m_dxfLayerControlCaptureFailed = false;
    fData->sourceFormat = dx_source_format::Unknown;
    fData->sourceVersion = DRW::UNKNOWNV;
    fData->m_ac1021DictionaryVarPublication = {};
    fData->m_ac1021DictionaryVarSourceOwner = nullptr;
    fData->m_ac1021DictionaryVarCaptureFailed = false;
    fData->m_ac1027DefaultLayerSource.reset();
    fData->m_ac1027LayerPublication = {};
    fData->m_ac1027DefaultLayerGeneration = 0u;
    fData->m_ac1024LayerSources.clear();
    fData->m_ac1024LayerPublications.clear();
    fData->m_ac1024LayerGeneration = 0u;
    fData->m_ac1024LayerEvidenceFailed = false;
    fData->m_ac1027DefaultLayerDuplicate = false;
    fData->m_ac1027HeaderMaterialSource.reset();
    fData->m_ac1027HeaderMaterialGeneration = 0u;
    fData->m_ac1027HeaderMaterialDuplicate = false;
    fData->m_ac1024HeaderMaterialSource.reset();
    fData->m_ac1024HeaderMaterialBaseline.reset();
    fData->m_ac1024HeaderMaterialGeneration = 0u;
    fData->m_ac1024HeaderMaterialDuplicate = false;
}

void dx_iface::finishVisualStyleImport(dx_data* fData, bool success) {
    dx_visualStyleImportReceipt& receipt = fData->visualStyleImport;
    receipt.sourceFormat = fData->sourceFormat;
    receipt.sourceVersion = fData->sourceVersion;
    receipt.visualStyleEnd = fData->visualStyles.size();
    receipt.rawVisualStyleEnd = fData->rawVisualStyleObjects.size();
    receipt.typedRetainedRecords =
        fData->visualStyleTypedRetainedRecords;
    receipt.typedRetainedBytes =
        fData->visualStyleTypedRetainedBytes;
    receipt.successful = success && !fData->rawVisualStyleCaptureFailed
        && !fData->visualStyleTypedCaptureFailed
        && !receipt.captureFailed
        && !receipt.resourceLimitExceeded
        && !receipt.typedCaptureFailed
        && !receipt.typedResourceLimitExceeded;
}

void dx_iface::finishNamedResourceImport(dx_data* fData, bool success) {
    dx_namedResourceImportReceipt& receipt = fData->namedResourceImport;
    receipt.sourceFormat = fData->sourceFormat;
    receipt.sourceVersion = fData->sourceVersion;
    receipt.scaleRange.end = fData->scales.size();
    receipt.dictionaryVarRange.end = fData->dictionaryVars.size();
    receipt.mLineStyleRange.end = fData->mLineStyles.size();
    receipt.mLeaderStyleRange.end = fData->mLeaderStyles.size();
    receipt.rawRange.end = fData->rawNamedResourceObjects.size();
    receipt.typedRetainedRecords = fData->namedResourceTypedRetainedRecords;
    receipt.typedRetainedBytes = fData->namedResourceTypedRetainedBytes;
    receipt.typedResourceLimitExceeded =
        fData->namedResourceTypedResourceLimitExceeded;
    receipt.typedCaptureFailed = fData->namedResourceTypedCaptureFailed;
    receipt.successful = success && !fData->mLineStyleCaptureFailed
        && !fData->namedResourceTypedCaptureFailed
        && !fData->namedResourceTypedResourceLimitExceeded
        && !fData->rawNamedResourceCaptureFailed
        && !receipt.captureFailed && !receipt.resourceLimitExceeded;
}

void dx_iface::finishMaterialImport(dx_data* fData, bool success) {
    dx_materialImportReceipt& receipt = fData->materialImport;
    receipt.sourceFormat = fData->sourceFormat;
    receipt.sourceVersion = fData->sourceVersion;
    receipt.typedRange.end = fData->materials.size();
    receipt.rawRange.end = fData->rawMaterialObjects.size();
    receipt.captureFailed = receipt.captureFailed
        || fData->materialCaptureFailed;
    receipt.successful = success && !fData->materialCaptureFailed;
}

void dx_iface::finishModelDocViewStyleImport(dx_data* fData, bool success) {
    dx_modelDocViewStyleImportReceipt& receipt =
        fData->modelDocViewStyleImport;
    receipt.sourceFormat = fData->sourceFormat;
    receipt.sourceVersion = fData->sourceVersion;
    receipt.detailRange.end = fData->detailViewStyles.size();
    receipt.sectionRange.end = fData->sectionViewStyles.size();
    receipt.rawDetailRange.end = fData->rawDetailViewStyles.size();
    receipt.rawSectionRange.end = fData->rawSectionViewStyles.size();
    receipt.dictionaryRange.end = fData->dictionaries.size();
    receipt.typedCallbacks =
        fData->modelDocViewStyleTypedRetainedRecords;
    receipt.typedItemCount =
        fData->modelDocViewStyleTypedRetainedItems;
    receipt.typedRetainedBytes =
        fData->modelDocViewStyleTypedRetainedBytes;
    receipt.typedResourceLimitExceeded =
        fData->modelDocViewStyleTypedResourceLimitExceeded;
    receipt.typedCaptureFailed =
        fData->modelDocViewStyleTypedCaptureFailed;
    receipt.successful = success
        && !fData->modelDocViewStyleTypedResourceLimitExceeded
        && !fData->modelDocViewStyleTypedCaptureFailed;
}

void dx_iface::finishDictionaryDefaultImport(dx_data* fData, bool success) {
    dx_dictionaryDefaultImportReceipt& receipt =
        fData->dictionaryDefaultImport;
    receipt.sourceFormat = fData->sourceFormat;
    receipt.sourceVersion = fData->sourceVersion;
    receipt.dictionaryWithDefaultRange.end =
        fData->dictionaryWithDefaults.size();
    receipt.placeholderRange.end = fData->placeholders.size();
    receipt.rawDictionaryWithDefaultRange.end =
        fData->rawDictionaryWithDefaults.size();
    receipt.rawPlaceholderRange.end = fData->rawPlaceholders.size();
    receipt.successful = success && !receipt.captureFailed
        && !receipt.resourceLimitExceeded
        && !fData->dictionaryDefaultTypedCaptureFailed
        && !fData->rawDictionaryDefaultCaptureFailed;
}

void dx_iface::finishFieldCarrierImport(dx_data* fData, bool success) {
    dx_fieldCarrierImportReceipt& receipt = fData->fieldCarrierImport;
    receipt.sourceFormat = fData->sourceFormat;
    receipt.sourceVersion = fData->sourceVersion;
    receipt.fieldRange.end = fData->fields.size();
    receipt.fieldListRange.end = fData->fieldLists.size();
    receipt.rawFieldRange.end = fData->rawFields.size();
    receipt.rawFieldListRange.end = fData->rawFieldLists.size();
    receipt.successful = success && !receipt.captureFailed
        && !receipt.resourceLimitExceeded
        && !receipt.typedCaptureFailed
        && !receipt.typedResourceLimitExceeded
        && !fData->fieldCarrierTypedCaptureFailed
        && !fData->rawFieldCarrierCaptureFailed;
}

bool dx_iface::fileImport(const std::string& fileI, dx_data *fData, bool debug,
                          DRW::DxfCodePagePolicy codePagePolicy){
    if (!prepareImportAttempt(fData)) return false;
    const DRW::Version previousSourceVersion = fData->sourceVersion;
    const std::size_t groupBegin = fData->groups.size();
    const StandardDwgObjectImportRange standardObjectRange{
        fData->dictionaries.size(), groupBegin, fData->xRecords.size(),
        fData->appIds.size(), fData->layers.size()};
    initializeImportReceipts(fData);
    unsigned int found = fileI.find_last_of(".");
    std::string fileExt = fileI.substr(found+1);
    std::transform(fileExt.begin(), fileExt.end(), fileExt.begin(),
                   [](unsigned char ch) {
                       if (ch >= 'a' && ch <= 'z')
                           ch = static_cast<unsigned char>(ch - 'a' + 'A');
                       return static_cast<char>(ch);
                   });
    cData = fData;
    currentBlock = cData->mBlock;
    auto& tableSource = fData->m_tableDxfSource;
    if (tableSource.generation != 0u || fData->importGeneration != 1u
        || !fData->tables.empty() || fData->standaloneTableContentPresent
        || fData->standaloneTableGeometryPresent)
        tableSource.contextFailed = true;
    if (tableSource.generation == 0u) tableSource.generation = fData->importGeneration;
    tableSource.reader = this;
    m_tableSourceReadData = fData;
    struct TableSourceReadScope {
        dx_iface& owner;
        ~TableSourceReadScope() { owner.finishTableSourceRead(false); }
    } tableSourceScope{*this};
    const auto finishSpatialFilterImport = [fData](bool success) {
        completeSpatialFilterImportReceipt(*fData, success);
    };
    if (fileExt == "DXF"){
        fData->sourceFormat = dx_source_format::DXF;
        fData->associativeDxfImport.sourceFormat = fData->sourceFormat;
        fData->visualStyleImport.sourceFormat = fData->sourceFormat;
        std::shared_ptr<dx_data::DxfWideProjection> wideProjection;
        // Source-observation opt-ins promise the original physical stream.
        // Until they can bind that stream to the projection, do not publish
        // normalized bytes under those existing observation contracts.
        if (m_dxfWideGraphProjectionEnabled && !m_wholeEnabled
            && !m_legacyIdentityObservationEnabled) {
            // Snapshot once before either source observation or typed import.
            // The inexpensive lexical screen leaves ordinary drawings on the
            // historical file-backed path; an unqualified wide file also keeps
            // that path and its existing failure behavior.
            try {
                constexpr std::size_t maxBytes=8u*1024u*1024u;
                std::ifstream input(std::filesystem::u8path(fileI),std::ios::binary|std::ios::ate);
                const auto length=input.tellg();
                if(input&&length>0&&static_cast<std::uint64_t>(length)<=maxBytes) {
                    std::string original(static_cast<std::size_t>(length),'\0');
                    input.seekg(0,std::ios::beg);
                    input.read(original.data(),static_cast<std::streamsize>(original.size()));
                    bool maybeWide=false;unsigned run=0u;
                    if(input&&static_cast<std::size_t>(input.gcount())==original.size()) {
                        for(const unsigned char ch:original) {
                            const bool hex=(ch>='0'&&ch<='9')||(ch>='a'&&ch<='f')||(ch>='A'&&ch<='F');
                            run=hex?run+1u:0u;
                            if(run>=9u){maybeWide=true;break;}
                        }
                    }
                    dx_wide_dictionary_source::Normalized normalized;
                    if(maybeWide&&dx_wide_dictionary_source::normalize(original,"","",normalized)) {
                        wideProjection=std::make_shared<dx_data::DxfWideProjection>();
                        wideProjection->owner=fData;wideProjection->generation=fData->importGeneration;
                        wideProjection->original=std::move(original);
                        wideProjection->normalized=std::move(normalized);
                    }
                }
            } catch (...) {wideProjection.reset();}
        }
        //loads dxf
        fData->dxfReadOutcome.attempted = true;
        fData->dxfReadOutcome.requestedCodePagePolicy = codePagePolicy;
        dxfRW dxf(fileI.c_str());
        tableSource.entitiesReadInput=&dxf;
        const std::size_t acdsBaselineStart = fData->m_acdsRawDxfSectionBaselines.size();
        (void)dxf.enableDxfAcdsSourceLedger();
        if(m_legacyIdentityObservationEnabled) {
            (void)dxf.enableDxfIdentityDeliveryLedger();
            (void)dxf.enableDxfEntitiesDeliveryLedger();
        }
        dxf.setDxfCodePagePolicy(codePagePolicy);
        if (debug) {
            dxf.setDebug(DRW::DebugLevel::Debug);
        }
        bool success = false;
        try {
            if (wideProjection) fData->m_dxfWideProjectionRequired=true;
            success = wideProjection
                ? dxf.readBuffer(this, false, wideProjection->normalized.bytes)
                : dxf.read(this, false);
        } catch (...) {
            const auto& acds = dxf.dxfAcdsSourceLedger();
            if (acds.failed || !acds.sections.empty())
                fData->m_acdsRawDxfSectionCaptureFailed = true;
            fData->dxfReadOutcome.readThrew = true;
            if (fData->groups.size() != groupBegin)
                fData->groupNameResolutionFailed = true;
            snapshotDxfReadOutcome(*fData, dxf);
            finishVisualStyleImport(fData, false);
            finishNamedResourceImport(fData, false);
            finishMaterialImport(fData, false);
            finishModelDocViewStyleImport(fData, false);
            finishDictionaryDefaultImport(fData, false);
            finishFieldCarrierImport(fData, false);
            finishSpatialFilterImport(false);
            completeAssociativeDxfImportReceipt(*fData, false);
            // Keep the legacy caller-visible version on exceptional unwind;
            // the attempt-specific outcome above remains UNKNOWN unless a
            // complete read established a source version.
            fData->sourceVersion = previousSourceVersion;
            throw;
        }
        fData->dxfReadOutcome.readReturned = true;
        if (success && wideProjection) fData->m_dxfWideProjection=std::move(wideProjection);
        fData->dxfReadOutcome.operationSucceeded = success;
        snapshotDxfReadOutcome(*fData, dxf);
        if(m_legacyIdentityObservationEnabled&&success&&dxf.getSourceVersion()==DRW::AC1018) {
            const auto state=dxf.dxfIdentityDeliveryState();
            const auto& captured=tableSource.legacyIdentityObservation;
            if(!captured||!captured->source||!state.complete
                ||!dxf.dxfIdentityDeliveryMatches(*captured->source,captured->deliveryTicket)) {
                tableSource.legacyIdentityCaptureFailed=true;
                tableSource.legacyIdentityObservation.reset();tableSource.legacyIdentityObservationOwner.reset();
                tableSource.legacyIdentityContextSnapshot.reset();tableSource.legacyIdentitySourceOwner.reset();
                tableSource.legacyIdentityReadInput=nullptr;
                tableSource.legacyIdentityBytes=tableSource.legacyIdentityWork=0u;
            }
        }
        if(m_legacyIdentityObservationEnabled&&success&&dxf.getSourceVersion()==DRW::AC1018) {
            const auto state=dxf.dxfEntitiesDeliveryState();
            bool valid=state.complete&&!state.failed&&state.scopes==tableSource.entitiesSources.size()
                &&state.deliveryScopes==tableSource.entitiesDeliveries.size();
            for(const auto& row:tableSource.entitiesSources) {
                if(!valid||!row.physical||!dxf.dxfEntitiesSourceMatches(*row.physical,row.ticket)) {valid=false;break;}
            }
            for(const auto& row:tableSource.entitiesDeliveries) {
                if(!valid||row.section>=tableSource.entitiesSources.size()||!row.delivery
                    ||!dxf.dxfEntitiesManifestMatches(*row.delivery,tableSource.entitiesSources[row.section].ticket)) {valid=false;break;}
            }
            if(!valid) {tableSource.entitiesCaptureFailed=true;tableSource.entitiesDeliveryCaptureFailed=true;}
        }
        {
            const auto& ledger = dxf.dxfAcdsSourceLedger();
            bool valid = ledger.enabled && !ledger.failed
                && (ledger.complete || ledger.sections.empty())
                && acdsBaselineStart <= fData->m_acdsRawDxfSectionBaselines.size();
            auto actual = fData->m_acdsRawDxfSectionBaselines.begin();
            if (valid) std::advance(actual,static_cast<std::ptrdiff_t>(acdsBaselineStart));
            for (const auto& expected : ledger.sections) {
                if (!valid || actual == fData->m_acdsRawDxfSectionBaselines.end()) { valid=false; break; }
                const auto& captured = actual->section;
                if (actual->generation != fData->importGeneration
                    || captured.m_name != expected.m_name || captured.m_version != expected.m_version
                    || captured.m_hasRawValues != expected.m_hasRawValues
                    || captured.m_rawValues != expected.m_rawValues
                    || captured.m_groups.size() != expected.m_groups.size()) { valid=false; break; }
                for (std::size_t i=0u;i<captured.m_groups.size();++i)
                    if (!retainedVariantEqual(captured.m_groups[i],expected.m_groups[i])) { valid=false; break; }
                if (!valid) break;
                ++actual;
            }
            if (valid && actual != fData->m_acdsRawDxfSectionBaselines.end()) valid=false;
            if (!valid) fData->m_acdsRawDxfSectionCaptureFailed = true;
        }
        if (success)
            fData->sourceVersion = sourceVersionFromDxfHeader(
                fData->headerC, dxf.getVersion());
        if (success && !resolveGroupNames(*fData, groupBegin))
            fData->groupNameResolutionFailed = true;
        fData->modelDocViewStyleImport.nameAssociationsResolved = success;
        finishVisualStyleImport(fData, success);
        finishNamedResourceImport(fData, success);
        finishMaterialImport(fData, success);
        finishModelDocViewStyleImport(fData, success);
        finishDictionaryDefaultImport(fData, success);
        finishFieldCarrierImport(fData, success);
        finishSpatialFilterImport(success);
        completeAssociativeDxfImportReceipt(*fData, success);
        fData->acdsHistoryDxfImport.successful = success;
        fData->acdsHistoryDxfImport.version = success ? fData->sourceVersion : DRW::UNKNOWNV;
        finishTableSourceRead(success);
        if (!success) {
            std::cout << "DXF file error: format " << dxf.getVersion() << " error " << dxf.getError() << std::endl;
        }
        return success;
    } else if (fileExt == "DWG"){
        fData->sourceFormat = dx_source_format::DWG;
        fData->associativeDwgImport.sourceVersion = DRW::UNKNOWNV;
        fData->visualStyleImport.sourceFormat = fData->sourceFormat;
        //loads dwg
        dwgRW dwg(fileI.c_str());
        m_activeDwgEedLayerByteOrder = m_dwgEedLayerByteOrder;
        if (!dwg.setDwgEedLayerByteOrder(m_activeDwgEedLayerByteOrder)) return false;
        fData->dwgReadOutcome.attempted = true;
        m_verifiedXRecordFailed = false;
        m_verifiedXRecordPending.clear();
        m_verifiedXRecordPendingBytes=0u;
        m_verifiedTableCandidatePending.clear();
        m_verifiedTableCandidatePendingBytes=0u;
        m_verifiedStyleResourcePending.clear();
        m_verifiedStyleResourcePendingBytes=0u;
        m_verifiedLTypeResourcePending.clear();
        m_verifiedLTypeResourcePendingBytes=0u;
        if (!m_verifiedXRecordSelected.empty()
            || m_verifiedStyleControlSelected != 0u
            || m_verifiedLTypeControlSelected != 0u) {
            try {
                fData->m_verifiedXRecordImportToken = std::make_shared<const unsigned char>(0u);
                m_verifiedXRecordReadData = fData;
                m_verifiedXRecordReadToken = fData->m_verifiedXRecordImportToken;
                m_verifiedXRecordReadGeneration = fData->importGeneration;
            } catch (...) { m_verifiedXRecordFailed = true; }
        }
        struct VerifiedXRecordReadScope {
            dx_iface& owner;
            ~VerifiedXRecordReadScope() {
                owner.m_verifiedXRecordPending.clear();
                owner.m_verifiedXRecordPendingBytes=0u;
                owner.m_verifiedTableCandidatePending.clear();
                owner.m_verifiedTableCandidatePendingBytes=0u;
                owner.m_verifiedStyleResourcePending.clear();
                owner.m_verifiedStyleResourcePendingBytes=0u;
                owner.m_verifiedLTypeResourcePending.clear();
                owner.m_verifiedLTypeResourcePendingBytes=0u;
                owner.m_verifiedXRecordReadData = nullptr;
                owner.m_verifiedXRecordReadToken.reset();
                owner.m_verifiedXRecordReadGeneration = 0u;
            }
        } verifiedXRecordScope{*this};
        if (debug) {
            dwg.setDebug(DRW::DebugLevel::Debug);
        }
        beginDwgClassEvidenceRead(*fData);
        struct ClassEvidenceReadScope {
            dx_iface& owner;
            ~ClassEvidenceReadScope() { owner.abortDwgClassEvidenceRead(); }
        } classEvidenceScope{*this};
        m_dwgDimensionImport.reset();
        m_collectDwgDimensionImport = true;
        m_dwgLightImport.reset();
        m_collectDwgLightImport = true;
        struct DimensionImportScope {
            dx_iface& owner;
            ~DimensionImportScope() {
                owner.m_collectDwgDimensionImport = false;
                owner.m_dwgDimensionImport.reset();
                owner.m_collectDwgLightImport = false;
                owner.m_dwgLightImport.reset();
            }
        } dimensionImportScope{*this};
        // A nested export during import must not observe a temporarily
        // unguarded DWG. Retain the marker for AC1027 and for reentrant reads.
        const bool priorUnqualifiedAc1027 = fData->m_unqualifiedAc1027DwgImport;
        const auto guardedImportGeneration = fData->importGeneration;
        fData->m_unqualifiedAc1027DwgImport = true;
        const bool success = dwg.read(this, false);
        if (dwg.getVersion() != DRW::AC1027
            && fData->importGeneration == guardedImportGeneration)
            fData->m_unqualifiedAc1027DwgImport = priorUnqualifiedAc1027;
        m_collectDwgDimensionImport = false;
        m_collectDwgLightImport = false;
        if (m_dwgDimensionImport) {
            m_dwgDimensionImport->version = dwg.getVersion();
            m_dwgDimensionImport->sealedVersion = dwg.getVersion();
            m_dwgDimensionImport->accepted = success && dwg.getError() == DRW::BAD_NONE;
        }
        if (m_dwgLightImport) {
            m_dwgLightImport->version = dwg.getVersion();
            m_dwgLightImport->sealedVersion = dwg.getVersion();
            m_dwgLightImport->accepted = success && dwg.getError() == DRW::BAD_NONE;
        }
        finishDwgClassEvidenceRead(success && dwg.getError() == DRW::BAD_NONE, dwg.getVersion(),
            dwg.getSourceCodePageId(), dwg.hasSourceCodePageField(), dwg.hasRecognizedSourceCodePage());
        fData->dwgReadOutcome.operationSucceeded = success;
        fData->dwgReadOutcome.error = dwg.getError();
        fData->dwgReadOutcome.sourceVersion = dwg.getVersion();
        fData->dwgReadOutcome.sourceCodePageId = dwg.getSourceCodePageId();
        fData->dwgReadOutcome.sourceCodePageFieldPresent =
            dwg.hasSourceCodePageField();
        fData->dwgReadOutcome.sourceCodePageRecognized =
            dwg.hasRecognizedSourceCodePage();
        fData->dwgReadOutcome.observations = dwg.getReadObservations();
        fData->m_legacyFrameTypeCensus.seal(
            dwg.getVersion(), success && dwg.getError() == DRW::BAD_NONE,
            fData->dwgReadOutcome.observations.frames);
        finishStandardDwgObjectCapture(success);
        finishRasterDwgSources(success, standardObjectRange.appIdBegin, standardObjectRange.layerBegin);
        if (success) {
            fData->sourceVersion = dwg.getVersion();
            for (dx_ifaceUnderlay* underlay : fData->underlays) {
                if (underlay != nullptr
                    && underlay->sourceImportGeneration == fData->importGeneration
                    && underlay->sourceDwgPdfRotationRadians)
                    underlay->sourceDwgPdfVersion = dwg.getVersion();
            }
            fData->resolveDwgModelDocViewStyleNames();
            if (!resolveGroupNames(*fData, groupBegin))
                fData->groupNameResolutionFailed = true;
            // Freeze the correlated model only after dictionary-derived
            // GROUP names have their final import value. The raw GROUP body
            // still compares its independent description, not that name.
            validateStandardDwgObjectPayloads(standardObjectRange);
        }
        if (dwg.getVersion() == DRW::AC1024) {
            fData->dwgReadOutcome.firstLineLayerSourceSelected = m_ac1024LineLayerSelection != 0u;
            fData->dwgReadOutcome.firstLineLayerSourceVerified = hasAc1024LineLayerObservation(*fData);
        }
        finishAerialMaterialAppIdSource(
            success && dwg.getError() == DRW::BAD_NONE);
        finishVerifiedXRecordSource(success && dwg.getError() == DRW::BAD_NONE);
        finishVisualStyleImport(fData, success);
        finishNamedResourceImport(fData, success);
        finishMaterialImport(fData, success);
        finishModelDocViewStyleImport(fData, success);
        finishDictionaryDefaultImport(fData, success);
        finishFieldCarrierImport(fData, success);
        finishSpatialFilterImport(success);
        completeAssociativeDwgImportReceipt(*fData, success);
        if (success && dwg.getError() == DRW::BAD_NONE) {
            finishAerialDwgMLeaderSource();
            finishAerialDwgTableStyleSource();
            finishAerialDwgVisualStyleSource();
            finishAerialDwgByBlockMaterialSource();
            finishAerialDwgGlobalMaterialEedSource();
            finishAerialDwgOtherMaterialEedSources();
            finishMechanicalBasicMaterialSources();
        }
        if (!success) {
            std::cout << "DWG file error: format " << dwg.getVersion() << " error " << dwg.getError() << std::endl;
            try {
                const DRW_OperationDiagnostic diagnostic = dwg.getLastDiagnostic();
                if (diagnostic.code == "unsupported-legacy-repeat"
                    || diagnostic.code == "unsupported-legacy-endrep"
                    || diagnostic.code == "unsupported-legacy-load"
                    || diagnostic.code == "unsupported-legacy-shape"
                    || diagnostic.code == "unsupported-r11-repeat"
                    || diagnostic.code == "unsupported-r11-endrep"
                    || diagnostic.code == "unsupported-r11-load")
                    std::cerr << "DWG conversion incomplete: "
                              << diagnostic.code << ": " << diagnostic.message
                              << '\n';
            } catch (...) {
                // Optional detail must not change the DWG read result.
            }
        }
        if (debug || hasDwgReadWarning(fData->dwgReadOutcome))
            reportDwgReadOutcome(std::cerr, fData->dwgReadOutcome);
        return success;
    }
    finishVisualStyleImport(fData, false);
    finishNamedResourceImport(fData, false);
    finishMaterialImport(fData, false);
    finishModelDocViewStyleImport(fData, false);
    finishDictionaryDefaultImport(fData, false);
    finishFieldCarrierImport(fData, false);
    finishSpatialFilterImport(false);
    std::cout << "file extension can be dxf or dwg" << std::endl;
    return false;
}

namespace {

std::string layoutSymbolKey(std::string value) {
    for (char& character : value) {
        const unsigned char byte = static_cast<unsigned char>(character);
        if (byte >= 'a' && byte <= 'z')
            character = static_cast<char>(byte - 'a' + 'A');
    }
    return value;
}

bool isAsciiName(std::string_view value) noexcept {
    return std::all_of(value.begin(), value.end(), [](unsigned char byte) {
        return byte < 0x80u;
    });
}

bool readUcsBaseHeaderValue(const DRW_Header& header, const char* key,
                            std::string& value) {
    if (key == nullptr || key[0] != '$')
        return false;
    const auto found = header.vars.find(key);
    const auto alternate = header.vars.find(key + 1);
    const DRW_Variant* variant = found != header.vars.end()
        ? found->second
        : alternate != header.vars.end() ? alternate->second : nullptr;
    value.clear();
    if (variant == nullptr)
        return found == header.vars.end() && alternate == header.vars.end();
    if (variant->type() != DRW_Variant::STRING || variant->code() != 2)
        return false;
    value = variant->c_str();
    return true;
}

bool validateUcsBaseHeaderTargets(const dx_data& data,
                                  std::string& failure) {
    failure.clear();
    try {
        if (!data.headerC.canWriteDxfUcsBaseVariables()) {
            failure = "UCSBASE/PUCSBASE HEADER values are malformed or aliased";
            return false;
        }

        std::map<std::string, std::pair<const DRW_UCS*, std::size_t>> names;
        for (const DRW_UCS& ucs : data.ucsList) {
            std::string key;
            if (!dx_symbol_output::nameKey(ucs.name, key) || key.empty()) {
                failure = "UCS table contains an invalid UTF-8 or empty symbol name";
                return false;
            }
            auto& target = names[key];
            if (target.second == 0u)
                target.first = &ucs;
            ++target.second;
        }

        const auto resolve = [&data, &names, &failure](const char* variable) {
            std::string name;
            if (!readUcsBaseHeaderValue(data.headerC, variable, name)) {
                failure = std::string(variable)
                    + " is not a writable group-2 string";
                return false;
            }
            // Autodesk documents the empty initial value and the built-in
            // WORLD UCS. Neither requires a serialized named-UCS record.
            if (name.empty())
                return true;
            std::string key;
            if (!dx_symbol_output::nameKey(name, key)) {
                failure = std::string(variable)
                    + " is not valid UTF-8 or exceeds the bounded symbol-name size";
                return false;
            }
            const auto target = names.find(key);
            const bool worldName = isAsciiName(name) && key == "world";
            if (target == names.end())
                return worldName;
            if (target->second.second != 1u) {
                failure = std::string(variable)
                    + " resolves to multiple case-insensitive UCS table names";
                return false;
            }
            const std::string& tableName = target->second.first->name;
            if ((!isAsciiName(name) || !isAsciiName(tableName))
                && name != tableName) {
                failure = std::string(variable)
                    + " has a non-ASCII case variant whose native symbol collation is unqualified";
                return false;
            }
            return true;
        };

        // The canonical DXF writer emits these as standard HEADER variables.
        // A copy in customVars would also be emitted through the unknown-
        // variable path, making the effective value depend on duplicate order.
        for (const char* key : {"$UCSBASE", "UCSBASE", "$PUCSBASE", "PUCSBASE"}) {
            if (data.headerC.customVars.find(key)
                != data.headerC.customVars.end()) {
                failure = "UCSBASE/PUCSBASE must use the standard HEADER variable map";
                return false;
            }
        }
        return resolve("$UCSBASE") && resolve("$PUCSBASE");
    } catch (...) {
        failure.clear();
        return false;
    }
}

bool sectionRawRecordNameMatches(
        const DRW_RawDxfObject& raw, DRW_Section::Kind kind) noexcept {
    if (kind == DRW_Section::Manager)
        return asciiIdentifierEquals(raw.name, "SECTIONMANAGER");
    return asciiIdentifierEquals(raw.name, "SECTIONSETTINGS")
        || asciiIdentifierEquals(raw.name, "ACDBSECTIONSETTINGS")
        || asciiIdentifierEquals(raw.name, "SECTION_SETTINGS");
}

bool sectionRawRecordHasOnlyModeledFields(
        const DRW_RawDxfObject& raw, DRW_Section::Kind kind) noexcept {
    if (!sectionRawRecordNameMatches(raw, kind))
        return false;
    bool sawRecord = false;
    bool sawObjectSubclass = false;
    bool sawRecordSubclass = false;
    bool inBody = false;
    bool inSectionType = false;
    bool inGeometry = false;
    bool sawNestedType = false;
    std::size_t flatScalarCount = 0u;
    for (const DRW_Variant& group : raw.groups) {
        switch (group.code()) {
        case 0: {
            if (sawRecord)
                return false;
            if (group.type() != DRW_Variant::STRING
                || group.c_str() == nullptr)
                return false;
            const std::string_view name(group.c_str());
            if (kind == DRW_Section::Manager) {
                if (!asciiIdentifierEquals(name, "SECTIONMANAGER"))
                    return false;
            } else if (!asciiIdentifierEquals(name, "SECTIONSETTINGS")
                       && !asciiIdentifierEquals(
                           name, "ACDBSECTIONSETTINGS")
                       && !asciiIdentifierEquals(name,
                                                "SECTION_SETTINGS")) {
                return false;
            }
            sawRecord = true;
            break;
        }
        case 100: {
            if (group.type() != DRW_Variant::STRING
                || group.c_str() == nullptr)
                return false;
            const std::string_view subclass(group.c_str());
            if (subclass == "AcDbObject") {
                if (sawObjectSubclass || sawRecordSubclass)
                    return false;
                sawObjectSubclass = true;
            } else if (subclass == (kind == DRW_Section::Manager
                                        ? "AcDbSectionManager"
                                        : "AcDbSectionSettings")) {
                if (!sawObjectSubclass || sawRecordSubclass)
                    return false;
                sawRecordSubclass = true;
                inBody = true;
            } else {
                return false;
            }
            break;
        }
        case 102:
            if (group.type() != DRW_Variant::STRING
                || group.c_str() == nullptr)
                return false;
            if (std::string_view(group.c_str()) != "}"
                && std::string_view(group.c_str()) != "{ACAD_REACTORS"
                && std::string_view(group.c_str())
                    != "{ACAD_XDICTIONARY")
                return false;
            break;
        case 5: case 330: case 360:
            break;
        case 70:
            if (!inBody
                || (kind == DRW_Section::Settings && !inGeometry))
                return false;
            break;
        case 90:
            if (!inBody)
                return false;
            if (kind == DRW_Section::Settings && !inSectionType) {
                if (sawNestedType || flatScalarCount >= 3u)
                    return false;
                ++flatScalarCount;
            }
            break;
        default:
            if (kind != DRW_Section::Settings)
                return false;
            switch (group.code()) {
            case 1:
                if (!inBody || group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr)
                    return false;
                if (std::string_view(group.c_str())
                    == "SectionTypeSettings") {
                    if (inSectionType || inGeometry)
                        return false;
                    sawNestedType = true;
                    inSectionType = true;
                    inGeometry = false;
                } else if (!inSectionType) {
                    return false;
                }
                break;
            case 2:
                if (!inBody || group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr)
                    return false;
                if (std::string_view(group.c_str())
                    == "SectionGeometrySettings") {
                    if (!inSectionType || inGeometry)
                        return false;
                    inGeometry = true;
                } else if (!inGeometry) {
                    return false;
                }
                break;
            case 3:
                if (!inBody || group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr)
                    return false;
                if (std::string_view(group.c_str())
                    == "SectionGeometrySettingsEnd") {
                    if (!inGeometry)
                        return false;
                    inGeometry = false;
                } else if (std::string_view(group.c_str())
                           == "SectionTypeSettingsEnd") {
                    if (!inSectionType || inGeometry)
                        return false;
                    inSectionType = false;
                } else {
                    return false;
                }
                break;
            case 6: case 8: case 40: case 41: case 42: case 43:
            case 62: case 63: case 71: case 72: case 370: case 420:
                if (!inGeometry)
                    return false;
                break;
            case 91:
                if (!inBody)
                    return false;
                if (!inSectionType) {
                    if (sawNestedType || flatScalarCount >= 3u)
                        return false;
                    ++flatScalarCount;
                }
                break;
            case 92:
                if (!inSectionType)
                    return false;
                break;
            case 93:
                if (!inSectionType || inGeometry)
                    return false;
                break;
            case 331:
                if (!inBody || (sawNestedType && !inSectionType))
                    return false;
                break;
            default:
                return false;
            }
            break;
        }
    }
    return sawObjectSubclass && sawRecordSubclass
        && !inGeometry && !inSectionType;
}
}
