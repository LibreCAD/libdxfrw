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

struct dx_data::DxfWideProjection {
    const dx_data* owner{nullptr};
    std::uint64_t generation{0};
    std::string original;
    dx_wide_dictionary_source::Normalized normalized;
};

namespace {
constexpr std::size_t kMaxAc1024LayerSourceRecords = 3u;
struct StrictDxfExportLease {
    dx_data* data;
    bool strict;
    StrictDxfExportLease* previous;
    static thread_local StrictDxfExportLease* active;
    StrictDxfExportLease(dx_data* value, bool enabled) noexcept
        : data(value), strict(enabled), previous(active) { active=this; }
    ~StrictDxfExportLease() { active=previous; }
};
thread_local StrictDxfExportLease* StrictDxfExportLease::active=nullptr;

bool hasStrictDxfExportLease(const dx_data* data) noexcept {
    for (auto* lease=StrictDxfExportLease::active;lease;lease=lease->previous)
        if (lease->strict && lease->data==data) return true;
    return false;
}

bool standardDwgCommonEqual(const DRW_TableEntry&, const DRW_TableEntry&,
                            DRW::Version, bool) noexcept;
bool lineTypeSourceEqual(const DRW_LType&, const DRW_LType&,
                         DRW::Version);
bool sameOpaqueDwgSourceFrame(const DRW_UnsupportedObject&,
                             const DRW_UnsupportedObject&) noexcept;

bool exactModernClassSourceMatches(const dx_data& data, const DRW_UnsupportedObject& raw,
                                   const char* recordName, const char* className,
                                   int count, DRW::Version version) noexcept {
    if (!data.hasCompleteOpaqueDwgSourceCapture() || !data.hasUnchangedDwgClassEvidence()
        || !data.dwgClassCoverage.m_complete
        || data.dwgClassCoverage.m_status != DRW_DwgClassCoverageStatus::FinalizedComplete
        || !raw.m_hasClassDefinition || raw.m_version != version
        || raw.m_recordName != recordName || raw.m_className != className)
        return false;
    const DRW_DwgClassCoverageEntry* match = nullptr;
    for (const auto& row : data.dwgClassCoverage.m_entries) {
        if (row.m_classNumber != raw.m_objectType && row.m_recordName != recordName
            && row.m_className != className) continue;
        if (match != nullptr) return false;
        match = &row;
    }
    return match && match->m_classNumber == raw.m_objectType
        && match->m_recordName == recordName && match->m_className == className
        && match->m_state == DRW_DwgClassCoverageState::Published
        && match->m_reason == DRW_DwgClassCoverageReason::None
        && match->m_instanceCount == count && match->m_wasAProxyFlag == 0
        && match->m_entityFlag == 0 && raw.m_classAppName == match->m_appName
        && raw.m_classProxyFlag == match->m_proxyFlag
        && raw.m_classWasProxy == (match->m_wasAProxyFlag != 0)
        && raw.m_classEntityFlagRaw == match->m_entityFlagRaw
        && raw.m_classDwgVersion == match->m_dwgVersion
        && raw.m_classMaintenanceVersion == match->m_maintenanceVersion
        && raw.m_classUnknown1 == match->m_unknown1
        && raw.m_classUnknown2 == match->m_unknown2;
}

bool exactAc1027ClassSourceMatches(const dx_data& data, const DRW_UnsupportedObject& raw,
                                   const char* recordName, const char* className,
                                   int count) noexcept {
    return exactModernClassSourceMatches(data, raw, recordName, className,
                                         count, DRW::AC1027);
}

bool usesAc1024ReactorPlotStyleProfile(const dx_data& data,
        std::uint32_t dictionary, std::uint32_t placeholder) noexcept {
    return data.sourceVersion == DRW::AC1024
        && data.namedObjectDictionary.handle == DRW::DwgNamedObjectsDictionaryHandle
        && dictionary == 0xEu && placeholder == 0xFu;
}

bool exactAc1021GeneratedDictionaryDefaultClass(
        const dx_data& data, std::uint32_t objectType,
        const char* recordName, const char* className) noexcept {
    if (data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1021
        || objectType != 513u
        || !data.hasUnchangedDwgClassEvidence()
        || !data.dwgClassCoverage.m_complete
        || data.dwgClassCoverage.m_status
            != DRW_DwgClassCoverageStatus::FinalizedComplete)
        return false;
    const DRW_DwgClassCoverageEntry* match = nullptr;
    for (const DRW_DwgClassCoverageEntry& row :
         data.dwgClassCoverage.m_entries) {
        if (row.m_classNumber != objectType
            && row.m_recordName != recordName
            && row.m_className != className)
            continue;
        if (match != nullptr)
            return false;
        match = &row;
    }
    return match != nullptr
        && match->m_classNumber == objectType
        && match->m_recordName == recordName
        && match->m_className == className
        && match->m_appName == "ACAD"
        && match->m_proxyFlag == 0x401
        && match->m_wasAProxyFlag == 0
        && match->m_entityFlagRaw == 0x1F3
        && match->m_entityFlag == 0
        && match->m_instanceCount == 1
        && match->m_dwgVersion == 0
        && match->m_maintenanceVersion == 0
        && match->m_unknown1 == 0
        && match->m_unknown2 == 0
        && match->m_state == DRW_DwgClassCoverageState::Published
        && match->m_reason == DRW_DwgClassCoverageReason::None;
}

template<class SourceFrames>
bool exactAc1027ClassFrameCensus(const SourceFrames& frames, std::uint64_t generation,
                                  const DRW_UnsupportedObject& raw, std::size_t expected) noexcept {
    std::size_t count = 0u;
    for (const auto& item : frames) {
        if (item.first.first != generation) continue;
        const auto& row = item.second;
        if (row.m_objectType != raw.m_objectType && row.m_recordName != raw.m_recordName
            && row.m_className != raw.m_className) continue;
        if (row.m_objectType != raw.m_objectType || row.m_recordName != raw.m_recordName
            || row.m_className != raw.m_className || !row.m_isCustomClass || row.m_isEntity
            || ++count > expected) return false;
    }
    return count == expected;
}

// AC1024 ACSH source frames need only the ordinary OBJECTS prefix decoded;
// the class-specific body remains opaque.  This probe deliberately exposes
// no ACSH parser and therefore cannot turn a failed semantic parse into a
// successful typed record.
class Ac1024AcdsProxyPrefixProbe final : public DRW_TableEntry {
public:
    bool parsePrefix(DRW::Version version, dwgBuffer* buffer,
                     std::uint32_t handleStreamBits) {
        if (buffer == nullptr)
            return false;
        dwgBuffer stringBuffer = *buffer;
        return DRW_TableEntry::parseDwg(version, buffer, &stringBuffer,
                                        handleStreamBits);
    }

    bool parseDwg(DRW::Version version, dwgBuffer* buffer,
                  std::uint32_t handleStreamBits) override {
        return parsePrefix(version, buffer, handleStreamBits);
    }

    std::uint32_t objectDataEndBit() const noexcept { return objSize; }

    bool readCommonHandlePrefix(DRW::Version version, dwgBuffer& handles,
                                std::uint32_t& owner,
                                std::vector<std::uint32_t>& reactors,
                                std::uint32_t& xdictionary,
                                std::uint64_t& endBit) const {
        if (!getDwgHandleEndBit(version, handles, endBit))
            return false;
        return readDwgObjectCommonHandles(version, &handles, &owner,
                                          &reactors, &xdictionary);
    }
};

struct RawEntityTableNameReference {
    dx_symbol_output::Kind kind{dx_symbol_output::Kind::Other};
    std::string sourceKey;
    std::string outputKey;
};

bool rawEntitySymbolNameKey(std::string_view text, std::string& key) {
    if (text.empty() || !DRW_TextCodec::isUtf8ScalarText(text))
        return false;
    key.assign(text);
    for (char& value : key) {
        const auto byte = static_cast<unsigned char>(value);
        if (byte >= 'A' && byte <= 'Z')
            value = static_cast<char>(byte + ('a' - 'A'));
    }
    return true;
}

bool collectRawEntityTableNameReferences(
        const dx_data& data, const dxfRW::DxfTablesWriteView& view,
        std::vector<RawEntityTableNameReference>& references) noexcept {
    references.clear();
    try {
        const auto sourceCodePage = [&data](DRW::Version version) {
            if (version >= DRW::AC1021)
                return std::string("UTF-8");
            const auto& outcome = data.dxfReadOutcome;
            if (outcome.finalNormalizedCodePage.length != 0u
                && !outcome.finalNormalizedCodePage.truncated)
                return std::string(outcome.finalNormalizedCodePage.bytes.data(),
                                   outcome.finalNormalizedCodePage.length);
            const auto found = data.headerC.vars.find("$DWGCODEPAGE");
            if (found != data.headerC.vars.end() && found->second != nullptr
                && found->second->type() == DRW_Variant::STRING
                && found->second->content.s != nullptr)
                return *found->second->content.s;
            return std::string{};
        };

        const auto inspectBlock = [&](const dx_ifaceBlock* block) {
            if (block == nullptr)
                return true;
            for (const dx_ifaceRawEntityEvent& event : block->rawEntities) {
                const DRW_RawDxfObject& raw = event.record;
                if (raw.groups.size() > DRW::kMaxDxfRawRecordGroups
                    || (raw.hasRawValues
                        && raw.rawValues.size() != raw.groups.size()))
                    return false;
                DRW::Version sourceVersion = raw.m_version;
                if (sourceVersion == DRW::UNKNOWNV)
                    sourceVersion = data.sourceVersion;
                const bool sourceVersionKnown =
                    sourceVersion != DRW::UNKNOWNV;
                if (sourceVersion == DRW::UNKNOWNV)
                    sourceVersion = view.version;
                if (raw.m_version != DRW::UNKNOWNV
                    && raw.m_version != view.version)
                    return false;
                const std::string codePage = sourceCodePage(sourceVersion);
                DRW_TextCodec sourceCodec;
                sourceCodec.setVersion(sourceVersion, true);
                if (!codePage.empty())
                    sourceCodec.setCodePage(codePage, true);
                DRW_TextCodec outputCodec;
                outputCodec.setVersion(view.version, true);
                if (!view.codePage.empty())
                    outputCodec.setCodePage(std::string(view.codePage), true);

                int applicationDepth = 0;
                bool commonEntityScope = true;
                bool xdata = false;
                unsigned layerFields = 0u;
                unsigned lineTypeFields = 0u;
                std::unordered_set<std::string> entityAppIds;
                const auto addReference = [&](const DRW_Variant& group,
                        std::size_t index, dx_symbol_output::Kind kind) {
                    if (group.type() != DRW_Variant::STRING
                        || group.c_str() == nullptr)
                        return false;
                    const std::string_view wireValue =
                        !view.binary && raw.hasRawValues
                            ? std::string_view(raw.rawValues[index])
                            : std::string_view(group.c_str());
                    if (!sourceVersionKnown
                        && std::any_of(wireValue.begin(), wireValue.end(),
                            [](unsigned char byte) { return byte >= 0x80u; }))
                        return false;
                    const bool sourceAscii = raw.hasRawValues;
                    const std::string sourceText = sourceCodec.toUtf8(
                        wireValue, sourceAscii);
                    if (sourceCodec.lastDecodeObservation().issues != 0u
                        || !DRW_TextCodec::isUtf8ScalarText(sourceText))
                        return false;
                    const std::string outputText = outputCodec.toUtf8(
                        wireValue, !view.binary);
                    if (outputCodec.lastDecodeObservation().issues != 0u
                        || !DRW_TextCodec::isUtf8ScalarText(outputText))
                        return false;
                    std::string sourceKey, outputKey;
                    if (!rawEntitySymbolNameKey(sourceText, sourceKey)
                        || !rawEntitySymbolNameKey(outputText, outputKey)
                        || sourceKey != outputKey)
                        return false;
                    if (kind == dx_symbol_output::Kind::AppId
                        && !entityAppIds.insert(sourceKey).second)
                        return false;
                    references.push_back(
                        {kind, std::move(sourceKey), std::move(outputKey)});
                    return references.size() <= 1000000u;
                };
                for (std::size_t index = 0; index < raw.groups.size(); ++index) {
                    const DRW_Variant& group = raw.groups[index];
                    if (group.code() == 102) {
                        if (group.type() != DRW_Variant::STRING
                            || group.c_str() == nullptr)
                            return false;
                        const std::string_view marker(group.c_str());
                        if (marker == "}") {
                            if (applicationDepth == 0)
                                return false;
                            --applicationDepth;
                        } else if (marker.size() > 1u
                                   && marker.front() == '{') {
                            if (applicationDepth >= 32)
                                return false;
                            ++applicationDepth;
                        } else {
                            return false;
                        }
                        continue;
                    }
                    if (applicationDepth != 0)
                        continue;
                    if (group.code() == 1001) {
                        if (!addReference(group, index,
                                          dx_symbol_output::Kind::AppId))
                            return false;
                        xdata = true;
                        continue;
                    }
                    if (xdata && group.code() >= 1000
                        && group.code() <= 1071) {
                        if (group.code() == 1003
                            && !addReference(group, index,
                                             dx_symbol_output::Kind::Layer))
                            return false;
                        continue;
                    }
                    xdata = false;
                    if (group.code() == 101
                        || (group.code() == 100
                            && (group.type() != DRW_Variant::STRING
                                || group.c_str() == nullptr
                                || std::string_view(group.c_str())
                                    != "AcDbEntity")))
                        commonEntityScope = false;
                    if (!commonEntityScope
                        || (group.code() != DRW::dxfCode::LAYER
                            && group.code() != 6))
                        continue;
                    if (group.type() != DRW_Variant::STRING
                        || group.c_str() == nullptr)
                        return false;
                    const dx_symbol_output::Kind kind =
                        group.code() == DRW::dxfCode::LAYER
                            ? dx_symbol_output::Kind::Layer
                            : dx_symbol_output::Kind::LineType;
                    unsigned& fieldCount = kind == dx_symbol_output::Kind::Layer
                        ? layerFields : lineTypeFields;
                    if (++fieldCount != 1u)
                        return false;
                    if (!addReference(group, index, kind))
                        return false;
                }
                if (applicationDepth != 0)
                    return false;
            }
            return true;
        };

        return inspectBlock(data.mBlock)
            && std::all_of(data.blocks.begin(), data.blocks.end(),
                [&](const dx_ifaceBlock* block) {
                    return inspectBlock(block);
                });
    } catch (...) {
        references.clear();
        return false;
    }
}

bool inspectRawEntityTableNameReferences(
        const dx_data& data, const dxfRW::DxfTablesWriteView& view) noexcept {
    std::vector<RawEntityTableNameReference> references;
    if (!collectRawEntityTableNameReferences(data, view, references))
        return false;
    if (references.empty())
        return true;
    try {
        struct TargetState {
            dx_symbol_output::Kind kind{dx_symbol_output::Kind::Other};
            std::size_t count{0u};
            bool qualified{false};
        };
        std::unordered_map<std::string, TargetState> expected;
        expected.reserve(references.size());
        for (const RawEntityTableNameReference& reference : references) {
            const char kindPrefix = reference.kind == dx_symbol_output::Kind::Layer
                ? 'L' : reference.kind == dx_symbol_output::Kind::LineType
                    ? 'T' : reference.kind == dx_symbol_output::Kind::AppId
                        ? 'A' : '\0';
            if (kindPrefix == '\0' || reference.sourceKey.empty()
                || reference.sourceKey != reference.outputKey)
                return false;
            std::string key(1u, kindPrefix);
            key.append(reference.sourceKey);
            auto inserted = expected.emplace(
                std::move(key), TargetState{reference.kind, 0u, false});
            if (!inserted.second
                && inserted.first->second.kind != reference.kind)
                return false;
        }
        return dx_symbol_output::inspect(view, [&](const auto& row) {
            if (row.type != dx_symbol_output::Kind::Layer
                && row.type != dx_symbol_output::Kind::LineType
                && row.type != dx_symbol_output::Kind::AppId)
                return true;
            std::string nameKey;
            if (!rawEntitySymbolNameKey(row.name, nameKey))
                return false;
            std::string key(1u, row.type == dx_symbol_output::Kind::Layer
                ? 'L' : row.type == dx_symbol_output::Kind::LineType
                    ? 'T' : 'A');
            key.append(nameKey);
            const auto target = expected.find(key);
            if (target == expected.end())
                return true;
            if (++target->second.count != 1u || !row.qualified)
                return false;
            target->second.qualified = true;
            return true;
        }) && std::all_of(expected.begin(), expected.end(), [](const auto& target) {
            return target.second.count == 1u && target.second.qualified;
        });
    } catch (...) {
        return false;
    }
}

bool exactMaterialSourceMatches(const DRW_UnsupportedObject& raw,
                                const DRW_Material& typed,
                                DRW::Version version) noexcept {
    return drwInspectDwgMaterialSourceState(raw, typed, version);
}

bool exactAc1027MaterialSourceMatches(const DRW_UnsupportedObject& raw,
                                      const DRW_Material& typed) noexcept {
    return exactMaterialSourceMatches(raw, typed, DRW::AC1027);
}

template <typename EntityT>
EntityT* exactEntityForDxfWrite(DRW_Entity* entity,
                                DRW::ETYPE expectedType) noexcept {
    if (entity == nullptr || entity->eType != expectedType
        || typeid(*entity) != typeid(EntityT))
        return nullptr;
    return dynamic_cast<EntityT*>(entity);
}

template<class Dimension>
Dimension* exactDwgDimensionForDxfWrite(DRW_Entity* entity,
                                       DRW::ETYPE expected) noexcept {
    if (auto* plain = exactEntityForDxfWrite<Dimension>(entity, expected))
        return plain;
    if (entity && entity->eType == expected
        && typeid(*entity) == typeid(dx_ifaceDwgDimension<Dimension>))
        return dynamic_cast<Dimension*>(entity);
    return nullptr;
}

dx_raster_output::Profile rasterOutputProfile(dxfRW::DxfCompatibilityProfile profile) noexcept {
    switch (profile) {
    case dxfRW::DxfCompatibilityProfile::StandaloneSafe: return dx_raster_output::Profile::StandaloneSafe;
    case dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy: return dx_raster_output::Profile::LibreCadMasterLegacy;
    }
    return dx_raster_output::Profile::Invalid;
}

constexpr std::size_t kMaxAdapterCellStyleMapRecords = 100000u;
constexpr std::size_t kMaxAcdsDxfHistoryRecords = 100000u;
constexpr std::size_t kMaxAcdsDxfHistoryGroups = 4000000u;
constexpr std::size_t kMaxAdapterCellStyleMapItems = 4000000u;
constexpr std::size_t kMaxAdapterCellStyleMapRetainedBytes =
    DRW::kMaxDxfBinaryPayloadBytes;
constexpr std::size_t kMaxAdapterDynamicBlockRecords = 100000u;
constexpr std::size_t kMaxAdapterDynamicBlockRawGroups = 4000000u;
bool asciiIdentifierEquals(std::string_view source,
                           std::string_view expected) noexcept;
bool isDynamicBlockDxfRecordName(std::string_view name) noexcept;
std::string layoutSymbolKey(std::string value);
bool standardDwgModelsEqual(const DRW_TableEntry& left,
                            const DRW_TableEntry& right,
                            DRW::Version version, int objectType) noexcept;
// The existing AC1024 title_block-arch.dwg witness assigns AcDbEvalGraph
// source handle 0x1117 CLASS number 511. This is its observed source oType;
// DRW_EvaluationGraph::kDwgClassNum is the writer's canonical class slot.
constexpr std::int16_t kAc1024TitleBlockEvaluationGraphObjectType = 511;

// This exact predicate identifies the qualified physical AC1024
// Title_Block-ARCH visibility-graph source profile.
bool hasAc1024TitleBlockVisibilityOwnerGraph(
        const dx_data& data, std::uint32_t dictionaryHandle) noexcept {
    if (data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024
        || dictionaryHandle == 0u || dictionaryHandle == DRW::NoHandle)
        return false;
    try {
        if (data.dictionaries.size() > kMaxAdapterDynamicBlockRecords
            || data.blockRecords.size() > kMaxAdapterDynamicBlockRecords
            || data.evaluationGraphs.size()
                > kMaxAdapterDynamicBlockRecords
            || data.dynamicBlockObjects.size()
                > kMaxAdapterDynamicBlockRecords
            || data.sortEntsTables.size()
                > kMaxAdapterDynamicBlockRecords)
            return false;
        const DRW_Dictionary* owner = nullptr;
        std::size_t ownerMatches = 0u;
        for (const DRW_Dictionary& candidate : data.dictionaries) {
            if (candidate.handle == dictionaryHandle) {
                owner = &candidate;
                ++ownerMatches;
            }
        }
        if (ownerMatches != 1u || owner == nullptr
            || owner->m_entries.size() != 3u
            || owner->m_entries[0].m_name != "ACAD_ENHANCEDBLOCK"
            || owner->m_entries[1].m_name != "ACAD_SORTENTS"
            || owner->m_entries[2].m_name
                != "AcDbDynamicBlockRoundTripPurgePreventer"
            || owner->parentHandle == 0u
            || owner->parentHandle == DRW::NoHandle
            || owner->xDictHandle != 0u || owner->hardOwner != 1
            || owner->cloning != 1 || !owner->appData.empty()
            || !owner->extData.empty() || !owner->reactorHandles.empty()
            || !owner->hasCompleteDwgEntries()
            || !owner->hasCompleteDxfEntries())
            return false;

        const DRW_Block_Record* block = nullptr;
        std::size_t blockMatches = 0u;
        for (const DRW_Block_Record& candidate : data.blockRecords) {
            if (candidate.handle == owner->parentHandle) {
                block = &candidate;
                ++blockMatches;
            }
        }
        if (blockMatches != 1u || block == nullptr
            || block->name != "Title_Block-ARCH"
            || block->xDictHandle != owner->handle)
            return false;
        const dx_ifaceBlock* blockDefinition = nullptr;
        std::size_t blockDefinitionMatches = 0u;
        for (const dx_ifaceBlock* candidate : data.blocks) {
            if (candidate != nullptr
                && candidate->parentHandle == block->handle
                && candidate->name == block->name) {
                blockDefinition = candidate;
                ++blockDefinitionMatches;
            }
        }
        if (blockDefinitionMatches != 1u || blockDefinition == nullptr)
            return false;

        const std::uint32_t graphHandle = owner->m_entries[0].m_handle;
        const DRW_EvaluationGraph* graph = nullptr;
        std::size_t graphMatches = 0u;
        for (const DRW_EvaluationGraph& candidate : data.evaluationGraphs) {
            if (candidate.handle == graphHandle) {
                graph = &candidate;
                ++graphMatches;
            }
        }
        if (graphMatches != 1u || graph == nullptr
            || graph->parentHandle != owner->handle
            || graph->xDictHandle != 0u || !graph->appData.empty()
            || !graph->extData.empty()
            || graph->reactorHandles
                != std::vector<std::uint32_t>{owner->handle}
            || graph->m_value96 != 19 || graph->m_value97 != 19
            || graph->m_nodes.size() != 4u || graph->m_edges.size() != 3u)
            return false;

        constexpr std::array<std::int32_t, 4> nextNodeIds{{16, 17, 18, 19}};
        constexpr std::array<std::array<std::int32_t, 4>, 4> nodeData{{
            {{0, 0, 1, 2}}, {{-1, -1, 0, 0}},
            {{1, 1, -1, -1}}, {{2, 2, -1, -1}}}};
        for (std::size_t index = 0u; index < graph->m_nodes.size(); ++index) {
            const DRW_EvaluationGraphNode& node = graph->m_nodes[index];
            if (node.m_index != static_cast<std::int32_t>(index)
                || node.m_flags != 32
                || node.m_nextNodeIndex != nextNodeIds[index]
                || node.m_data1 != nodeData[index][0]
                || node.m_data2 != nodeData[index][1]
                || node.m_data3 != nodeData[index][2]
                || node.m_data4 != nodeData[index][3])
                return false;
        }
        constexpr std::array<std::array<std::int32_t, 10>, 3> edgeData{{
            {{0, 0, 1, 1, 0, -1, -1, -1, -1, -1}},
            {{1, 0, 1, 0, 2, -1, -1, -1, 2, -1}},
            {{2, 0, 1, 0, 3, -1, -1, 1, -1, -1}}}};
        for (std::size_t index = 0u; index < graph->m_edges.size(); ++index) {
            const DRW_EvaluationGraphEdge& edge = graph->m_edges[index];
            const auto& expected = edgeData[index];
            if (edge.m_value92 != expected[0]
                || edge.m_value93 != expected[1]
                || edge.m_value94 != expected[2]
                || edge.m_value91a != expected[3]
                || edge.m_value91b != expected[4]
                || edge.m_value92a != expected[5]
                || edge.m_value92b != expected[6]
                || edge.m_value92c != expected[7]
                || edge.m_value92d != expected[8]
                || edge.m_value92e != expected[9])
                return false;
        }

        const auto findUniqueObject = [&data](std::uint32_t handle)
                -> const DRW_DynamicBlockObject* {
            const DRW_DynamicBlockObject* found = nullptr;
            std::size_t matches = 0u;
            for (const DRW_DynamicBlockObject& object :
                 data.dynamicBlockObjects) {
                if (object.handle == handle) {
                    found = &object;
                    ++matches;
                }
            }
            return matches == 1u ? found : nullptr;
        };
        for (std::size_t index = 0u; index < graph->m_nodes.size(); ++index) {
            const DRW_EvaluationGraphNode& node = graph->m_nodes[index];
            const DRW_DynamicBlockObject* object =
                findUniqueObject(node.m_expressionHandle);
            if (object == nullptr || object->parentHandle != graph->handle
                || object->xDictHandle != 0u || !object->appData.empty()
                || !object->extData.empty() || !object->reactorHandles.empty()
                || !object->m_bodyFullyDecoded
                || !object->m_evalExprParsed
                || object->m_parentId
                    != std::numeric_limits<std::uint32_t>::max()
                || object->m_major != 29u || object->m_minor != 2u
                || object->m_nodeId
                    != static_cast<std::uint32_t>(node.m_nextNodeIndex))
                return false;
            if (index == 0u) {
                if (object->m_kind
                        != DRW_DynamicBlockObject::Kind::VisibilityParameter
                    || object->m_recordName != "BLOCKVISIBILITYPARAMETER"
                    || object->m_valueCode != -9999
                    || object->m_hasValueDouble || object->m_valueHandle != 0u
                    || !object->m_elementParsed
                    || object->m_elementName != "Visibility State"
                    || object->m_elementMajor != 29u
                    || object->m_elementMinor != 2u
                    || object->m_eed1071 != 0
                    || !object->m_showProperties || object->m_chainActions
                    || object->m_defPoint.x != 0.0
                    || object->m_defPoint.y != 0.0
                    || object->m_defPoint.z != 0.0
                    || object->m_propertyInfo1Count != 0
                    || !object->m_propertyInfo1Codes.empty()
                    || !object->m_propertyInfo1Names.empty()
                    || object->m_propertyInfo2Count != 0
                    || !object->m_propertyInfo2Codes.empty()
                    || !object->m_propertyInfo2Names.empty()
                    || object->m_propertyInfoCount != 17
                    || !object->m_isInitialized
                    || object->m_visibilityName != "ARCH Title Block"
                    || !object->m_visibilityDescription.empty()
                    || object->m_unknownBool || object->m_blockCount != 117
                    || object->m_stateCount != 4
                    || object->m_blockHandles.size() != 117u
                    || object->m_stateNames.size() != 4u
                    || object->m_stateBlockHandles.size() != 4u
                    || object->m_stateParameterHandles.size() != 4u)
                    return false;
                static constexpr std::array<std::string_view, 4> stateNames{
                    "ARCH D", "ARCH C", "ARCH B", "ARCH A"};
                std::size_t stateReferences = 0u;
                std::unordered_set<std::uint32_t> flatHandles;
                flatHandles.reserve(object->m_blockHandles.size());
                std::unordered_map<std::uint32_t, std::size_t>
                    sourceEntityReferenceCounts;
                sourceEntityReferenceCounts.reserve(
                    object->m_blockHandles.size());
                for (const std::uint32_t handle : object->m_blockHandles) {
                    if (handle == 0u || handle == DRW::NoHandle
                        || !flatHandles.insert(handle).second)
                        return false;
                    sourceEntityReferenceCounts.emplace(handle, 0u);
                }
                for (const dx_ifaceBlock* candidate : data.blocks) {
                    if (candidate == nullptr)
                        continue;
                    for (const DRW_Entity* entity : candidate->ent) {
                        if (entity == nullptr)
                            return false;
                        const auto reference =
                            sourceEntityReferenceCounts.find(entity->handle);
                        if (reference != sourceEntityReferenceCounts.end()) {
                            if (candidate != blockDefinition)
                                return false;
                            ++reference->second;
                        }
                    }
                }
                for (const auto& reference : sourceEntityReferenceCounts) {
                    if (reference.second != 1u)
                        return false;
                }
                std::unordered_set<std::uint32_t> stateHandles;
                stateHandles.reserve(116u);
                for (std::size_t state = 0u; state < stateNames.size(); ++state) {
                    if (object->m_stateNames[state] != stateNames[state]
                        || object->m_stateBlockHandles[state].size() != 29u
                        || !object->m_stateParameterHandles[state].empty())
                        return false;
                    for (const std::uint32_t handle :
                         object->m_stateBlockHandles[state]) {
                        if (flatHandles.count(handle) != 1u
                            || !stateHandles.insert(handle).second)
                            return false;
                        ++stateReferences;
                    }
                }
                if (stateReferences != 116u || stateHandles.size() != 116u)
                    return false;
            } else if (index == 1u) {
                if (object->m_kind != DRW_DynamicBlockObject::Kind::Grip
                    || object->m_recordName != "BLOCKVISIBILITYGRIP"
                    || object->m_valueCode != -9999
                    || object->m_hasValueDouble || object->m_valueHandle != 0u
                    || !object->m_elementParsed || object->m_elementName != "Grip"
                    || object->m_elementMajor != 29u
                    || object->m_elementMinor != 2u || object->m_eed1071 != 0
                    || object->m_gripValue91 != 18
                    || object->m_gripValue92 != 19
                    || !std::isfinite(object->m_gripLocation.x)
                    || !std::isfinite(object->m_gripLocation.y)
                    || !std::isfinite(object->m_gripLocation.z)
                    || object->m_gripLocation.x != 0.0
                    || object->m_gripLocation.y != 0.0
                    || object->m_gripLocation.z != 0.0
                    || object->m_gripValue280 || object->m_gripValue93 != -1)
                    return false;
            } else {
                const std::string_view expectedExpression = index == 2u
                    ? "UpdatedX" : "UpdatedY";
                if (object->m_kind
                        != DRW_DynamicBlockObject::Kind::GripLocationComponent
                    || object->m_recordName
                        != "BLOCKGRIPLOCATIONCOMPONENT"
                    || object->m_valueCode != 40 || !object->m_hasValueDouble
                    || !std::isfinite(object->m_valueDouble)
                    || object->m_valueDouble != 0.0
                    || object->m_valueHandle != 0u
                    || object->m_gripType != 16
                    || object->m_gripExpr != expectedExpression)
                    return false;
            }
        }

        const std::uint32_t sortHandle = owner->m_entries[1].m_handle;
        const DRW_SortEntsTable* sortTable = nullptr;
        std::size_t sortMatches = 0u;
        for (const DRW_SortEntsTable& candidate : data.sortEntsTables) {
            if (candidate.handle == sortHandle) {
                sortTable = &candidate;
                ++sortMatches;
            }
        }
        if (sortMatches != 1u || sortTable == nullptr
            || sortTable->parentHandle != owner->handle
            || sortTable->m_blockOwnerHandle != block->handle
            || sortTable->xDictHandle != 0u
            || sortTable->reactorHandles
                != std::vector<std::uint32_t>{owner->handle}
            || !sortTable->appData.empty() || !sortTable->extData.empty())
            return false;

        const std::uint32_t purgeHandle = owner->m_entries[2].m_handle;
        const DRW_DynamicBlockObject* purge = findUniqueObject(purgeHandle);
        if (purge == nullptr
            || purge->m_kind
                != DRW_DynamicBlockObject::Kind::PurgePreventer
            || purge->m_recordName
                != "ACDB_DYNAMICBLOCKPURGEPREVENTER_VERSION"
            || !purge->m_bodyFullyDecoded || purge->m_purgeFlag != 1u
            || purge->m_purgeBlockHandle != block->handle
            || purge->parentHandle != owner->handle || purge->xDictHandle != 0u
            || !purge->appData.empty() || !purge->extData.empty()
            || purge->reactorHandles
                != std::vector<std::uint32_t>{owner->handle})
            return false;
        return true;
    } catch (...) {
        return false;
    }
}

bool hasCompleteAc1024TitleBlockVisibilityProfile(
        const dx_data& data) noexcept {
    if (data.dynamicBlockObjects.size() != 5u
        || data.evaluationGraphs.size() != 1u)
        return false;
    for (const DRW_Dictionary& dictionary : data.dictionaries) {
        if (hasAc1024TitleBlockVisibilityOwnerGraph(data, dictionary.handle))
            return true;
    }
    return false;
}

bool isDxfDynamicReplayAssociativeName(
        std::string_view name) noexcept {
    return name == "ACDBASSOCNETWORK"
        || name == "ACDBASSOC2DCONSTRAINTGROUP"
        || name == "ACDBASSOCVARIABLE"
        || name == "ACDBASSOCDEPENDENCY"
        || name == "ACDBASSOCGEOMDEPENDENCY"
        || name == "ACDBASSOCVALUEDEPENDENCY"
        || name == "ASSOCDIMDEPENDENCYBODY"
        || name == "ACDBASSOCDIMDEPENDENCYBODY";
}

bool hasCompleteDxfAssociativeCarrierPairs(const dx_data& data) noexcept {
    const dx_associativeDxfImportReceipt& receipt =
        data.associativeDxfImport;
    if (data.sourceFormat != dx_source_format::DXF
        || data.sourceVersion == DRW::UNKNOWNV
        || receipt.generation != data.importGeneration
        || receipt.sourceFormat != dx_source_format::DXF
        || receipt.sourceVersion != data.sourceVersion
        || !receipt.successful || !receipt.captureComplete
        || !receipt.handleCodeScanComplete
        || !receipt.ownerChainScanComplete
        || receipt.captureFailed || receipt.resourceLimitExceeded
        || data.associativeObjects.size() > kMaxAdapterDynamicBlockRecords
        || data.rawAssociativeObjects.size()
            != data.associativeObjects.size()
        || receipt.typedCallbacks != data.associativeObjects.size()
        || receipt.rawCallbacks != data.rawAssociativeObjects.size()
        || receipt.typedRange.begin != 0u
        || receipt.typedRange.end != data.associativeObjects.size()
        || receipt.rawRange.begin != 0u
        || receipt.rawRange.end != data.rawAssociativeObjects.size())
        return false;
    try {
        std::unordered_set<std::uint32_t> handles;
        handles.reserve(data.associativeObjects.size());
        for (std::size_t index = 0u;
             index < data.associativeObjects.size(); ++index) {
            const DRW_AssociativeObject& typed =
                data.associativeObjects[index];
            const DRW_RawDxfObject& raw =
                data.rawAssociativeObjects[index];
            if (!isDxfDynamicReplayAssociativeName(typed.m_recordName)
                || typed.handle == 0u || typed.handle == DRW::NoHandle
                || !handles.insert(typed.handle).second
                || raw.name != typed.m_recordName
                || raw.handle != typed.handle
                || raw.parentHandle != typed.parentHandle
                || raw.m_version != data.sourceVersion)
                return false;
        }
        return handles.size() == receipt.retainedRecords
            && receipt.rawGroupCount != 0u;
    } catch (...) {
        return false;
    }
}

bool hasCompleteDxfDynamicBlockCarrierPairs(
        const dx_data& data) noexcept {
    if (data.sourceFormat != dx_source_format::DXF
        || data.sourceVersion == DRW::UNKNOWNV
        || data.dynamicBlockCaptureFailed
        || data.rawDynamicBlockCaptureFailed
        || data.blockRepresentationDataCaptureFailed
        || data.dynamicBlockObjects.empty()
        || data.dynamicBlockObjects.size() > kMaxAdapterDynamicBlockRecords
        || data.blockRepresentationData.size()
            > kMaxAdapterDynamicBlockRecords
        || data.rawDynamicBlockObjects.empty()
        || data.rawDynamicBlockObjects.size()
            > kMaxAdapterDynamicBlockRecords)
        return false;
    try {
        std::unordered_map<std::uint32_t, std::size_t> rawByHandle;
        rawByHandle.reserve(data.rawDynamicBlockObjects.size());
        for (std::size_t index = 0u;
             index < data.rawDynamicBlockObjects.size(); ++index) {
            const DRW_RawDxfObject& raw =
                data.rawDynamicBlockObjects[index];
            if (raw.handle == 0u || raw.handle == DRW::NoHandle
                || !isDynamicBlockDxfRecordName(raw.name)
                || raw.m_version != data.sourceVersion
                || !rawByHandle.emplace(raw.handle, index).second)
                return false;
        }
        std::unordered_set<std::uint32_t> typedHandles;
        typedHandles.reserve(data.dynamicBlockObjects.size());
        for (const DRW_DynamicBlockObject& typed :
             data.dynamicBlockObjects) {
            const auto rawPosition = rawByHandle.find(typed.handle);
            if (typed.handle == 0u || typed.handle == DRW::NoHandle
                || !typedHandles.insert(typed.handle).second
                || !isDynamicBlockDxfRecordName(typed.m_recordName)
                || typed.m_kind
                    != DRW_DynamicBlockObject::classify(typed.m_recordName)
                || rawPosition == rawByHandle.end())
                return false;
            const DRW_RawDxfObject& raw =
                data.rawDynamicBlockObjects[rawPosition->second];
            if (!asciiIdentifierEquals(typed.m_recordName, raw.name)
                || raw.parentHandle != typed.parentHandle)
                return false;
        }
        std::unordered_map<std::uint32_t,
            const DRW_BlockRepresentationData*> blockRepresentationByHandle;
        blockRepresentationByHandle.reserve(
            data.blockRepresentationData.size());
        for (const DRW_BlockRepresentationData& object :
             data.blockRepresentationData) {
            const auto rawPosition = rawByHandle.find(object.handle);
            if (object.handle == 0u || object.handle == DRW::NoHandle
                || object.parentHandle == 0
                || object.parentHandle == DRW::NoHandle
                || object.m_blockHandle == 0u
                || object.m_blockHandle == DRW::NoHandle
                || !object.bodyFullyDecoded()
                || data.sourceVersion != DRW::AC1024
                || typedHandles.count(object.handle) != 0u
                || !blockRepresentationByHandle.emplace(
                    object.handle, &object).second
                || rawPosition == rawByHandle.end())
                return false;
            const DRW_RawDxfObject& raw =
                data.rawDynamicBlockObjects[rawPosition->second];
            if (!asciiIdentifierEquals(
                    raw.name, "ACDB_BLOCKREPRESENTATION_DATA")
                || raw.parentHandle
                    != static_cast<std::uint32_t>(object.parentHandle))
                return false;
        }
        for (const DRW_RawDxfObject& raw : data.rawDynamicBlockObjects) {
            if (asciiIdentifierEquals(
                    raw.name, "ACDB_BLOCKREPRESENTATION_DATA")
                && blockRepresentationByHandle.count(raw.handle) != 1u)
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool hasConsistentDxfCommonAppData(const DRW_TableEntry& entry) noexcept {
    try {
        bool sawReactors = false;
        bool sawXDictionary = false;
        const auto parseHandleValue = [](const DRW_Variant& value,
                                         std::uint32_t& handle) {
            if (value.type() != DRW_Variant::STRING || !value.content.s
                || value.content.s->empty())
                return false;
            const std::string& token = *value.content.s;
            const auto parsed = std::from_chars(
                token.data(), token.data() + token.size(), handle, 16);
            return parsed.ec == std::errc{}
                && parsed.ptr == token.data() + token.size()
                && handle != 0u && handle != DRW::NoHandle;
        };
        for (const auto& group : entry.appData) {
            if (group.size() < 2u)
                return false;
            const DRW_Variant& opener = group.front();
            const DRW_Variant& closer = group.back();
            if (opener.code() != 102
                || opener.type() != DRW_Variant::STRING
                || !opener.content.s || closer.code() != 102
                || closer.type() != DRW_Variant::STRING
                || !closer.content.s || *closer.content.s != "}")
                return false;
            const std::string_view marker = *opener.content.s;
            const bool reactors = marker == "ACAD_REACTORS"
                || marker == "{ACAD_REACTORS";
            const bool xDictionary = marker == "ACAD_XDICTIONARY"
                || marker == "{ACAD_XDICTIONARY";
            if ((!reactors && !xDictionary)
                || (reactors && sawReactors)
                || (xDictionary && sawXDictionary))
                return false;
            std::vector<std::uint32_t> handles;
            for (auto value = std::next(group.begin());
                 value != std::prev(group.end()); ++value) {
                const int expectedCode = reactors ? 330 : 360;
                std::uint32_t handle = 0u;
                if (value->code() != expectedCode
                    || !parseHandleValue(*value, handle))
                    return false;
                handles.push_back(handle);
            }
            if (reactors) {
                if (handles.empty() || handles != entry.reactorHandles)
                    return false;
                sawReactors = true;
            } else {
                if (handles.size() != 1u
                    || handles.front() != entry.xDictHandle)
                    return false;
                sawXDictionary = true;
            }
        }
        return sawReactors == !entry.reactorHandles.empty()
            && sawXDictionary == (entry.xDictHandle != 0u);
    } catch (...) {
        return false;
    }
}

// Validates the owner relationships for an AC1024 dynamic-block extension
// dictionary without claiming that its full dynamic-block graph is writable.
// Output eligibility remains the responsibility of
// hasClosedDynamicBlockOutputProfile().
bool hasAc1024DynamicBlockOwnerDictionary(
        const dx_data& data, std::uint32_t dictionaryHandle,
        bool debug = false) noexcept {
    const auto fail = [debug](int line) noexcept {
        if (debug)
            std::cerr << "  AC1024 dynamic owner-dictionary check failed at line "
                      << line << '\n';
        return false;
    };
    const bool supportedSource =
        data.sourceFormat == dx_source_format::DWG
        || (data.sourceFormat == dx_source_format::DXF
            && hasCompleteDxfAssociativeCarrierPairs(data)
            && hasCompleteDxfDynamicBlockCarrierPairs(data));
    if (!supportedSource
        || data.sourceVersion != DRW::AC1024
        || dictionaryHandle == 0u || dictionaryHandle == DRW::NoHandle
        || data.dictionaries.size() > kMaxAdapterDynamicBlockRecords
        || data.blockRecords.size() > kMaxAdapterDynamicBlockRecords
        || data.evaluationGraphs.size() > kMaxAdapterDynamicBlockRecords
        || data.dynamicBlockObjects.size()
            > kMaxAdapterDynamicBlockRecords
        || data.sortEntsTables.size() > kMaxAdapterDynamicBlockRecords)
        return fail(__LINE__);
    try {
        const DRW_Dictionary* owner = nullptr;
        for (const DRW_Dictionary& candidate : data.dictionaries) {
            if (candidate.handle != dictionaryHandle)
                continue;
            if (owner != nullptr)
                return fail(__LINE__);
            owner = &candidate;
        }
        if (owner == nullptr || owner->parentHandle == 0u
            || owner->parentHandle == DRW::NoHandle
            || owner->xDictHandle != 0u || owner->hardOwner != 1
            || owner->cloning < 0
            || owner->cloning > std::numeric_limits<std::int16_t>::max()
            || (data.sourceFormat != dx_source_format::DXF
                && !owner->appData.empty())
            || (data.sourceFormat == dx_source_format::DXF
                && !hasConsistentDxfCommonAppData(*owner))
            || !owner->extData.empty()
            || !owner->reactorHandles.empty()
            || (data.sourceFormat != dx_source_format::DXF
                && !owner->hasCompleteDwgEntries())
            || !owner->hasCompleteDxfEntries()
            || (owner->m_entries.size() != 3u
                && owner->m_entries.size() != 4u))
            return fail(__LINE__);

        const DRW_Block_Record* block = nullptr;
        for (const DRW_Block_Record& candidate : data.blockRecords) {
            if (candidate.handle != owner->parentHandle)
                continue;
            if (block != nullptr)
                return fail(__LINE__);
            block = &candidate;
        }
        if (block == nullptr || block->xDictHandle != owner->handle)
            return fail(__LINE__);

        const DRW_Dictionary::Entry* graphEntry = nullptr;
        const DRW_Dictionary::Entry* sortEntry = nullptr;
        const DRW_Dictionary::Entry* purgeEntry = nullptr;
        const DRW_Dictionary::Entry* networkEntry = nullptr;
        std::unordered_set<std::string> keys;
        keys.reserve(owner->m_entries.size());
        for (const DRW_Dictionary::Entry& entry : owner->m_entries) {
            const std::string key = layoutSymbolKey(entry.m_name);
            if (key.empty() || !keys.insert(key).second
                || entry.m_handle == 0u
                || entry.m_handle == DRW::NoHandle)
                return fail(__LINE__);
            if (key == "ACAD_ENHANCEDBLOCK")
                graphEntry = &entry;
            else if (key == "ACAD_SORTENTS")
                sortEntry = &entry;
            else if (key == "ACDBDYNAMICBLOCKROUNDTRIPPURGEPREVENTER")
                purgeEntry = &entry;
            else if (key == "ACAD_ASSOCNETWORK")
                networkEntry = &entry;
            else
                return fail(__LINE__);
        }
        const bool knownEntryShape =
            (owner->m_entries.size() == 3u
                && ((sortEntry != nullptr) != (networkEntry != nullptr)))
            || (owner->m_entries.size() == 4u
                && sortEntry != nullptr && networkEntry != nullptr);
        if (graphEntry == nullptr || purgeEntry == nullptr
            || !knownEntryShape)
            return fail(__LINE__);

        const DRW_EvaluationGraph* graph = nullptr;
        for (const DRW_EvaluationGraph& candidate : data.evaluationGraphs) {
            if (candidate.handle != graphEntry->m_handle)
                continue;
            if (graph != nullptr)
                return fail(__LINE__);
            graph = &candidate;
        }
        if (graph == nullptr || graph->parentHandle != owner->handle
            || graph->xDictHandle != 0u
            || (data.sourceFormat != dx_source_format::DXF
                && !graph->appData.empty())
            || (data.sourceFormat == dx_source_format::DXF
                && !hasConsistentDxfCommonAppData(*graph))
            || !graph->extData.empty()
            || graph->reactorHandles
                != std::vector<std::uint32_t>{owner->handle}) {
            if (debug) {
                std::cerr << "  owner=" << owner->handle
                          << " graph-entry=" << graphEntry->m_handle;
                if (graph == nullptr) {
                    std::cerr << " graph=missing\n";
                } else {
                    std::cerr << " graph-parent=" << graph->parentHandle
                              << " xdict=" << graph->xDictHandle
                              << " appdata=" << graph->appData.size()
                              << " extdata=" << graph->extData.size()
                              << " reactors=";
                    for (std::uint32_t handle : graph->reactorHandles)
                        std::cerr << handle << ',';
                    std::cerr << '\n';
                }
            }
            return fail(__LINE__);
        }

        const DRW_SortEntsTable* sortTable = nullptr;
        if (sortEntry != nullptr) {
            for (const DRW_SortEntsTable& candidate : data.sortEntsTables) {
                if (candidate.handle != sortEntry->m_handle)
                    continue;
                if (sortTable != nullptr)
                    return fail(__LINE__);
                sortTable = &candidate;
            }
            if (sortTable == nullptr
                || sortTable->parentHandle != owner->handle
                || sortTable->m_blockOwnerHandle != block->handle
                || sortTable->reactorHandles
                    != std::vector<std::uint32_t>{owner->handle})
                return fail(__LINE__);
        } else if (std::any_of(data.sortEntsTables.begin(),
                    data.sortEntsTables.end(), [owner](
                        const DRW_SortEntsTable& candidate) {
                    return candidate.parentHandle == owner->handle;
                })) {
            return fail(__LINE__);
        }

        const DRW_DynamicBlockObject* purge = nullptr;
        for (const DRW_DynamicBlockObject& candidate :
             data.dynamicBlockObjects) {
            if (candidate.handle != purgeEntry->m_handle)
                continue;
            if (purge != nullptr)
                return fail(__LINE__);
            purge = &candidate;
        }
        if (purge == nullptr
            || purge->m_kind
                != DRW_DynamicBlockObject::Kind::PurgePreventer
            || purge->m_recordName
                != "ACDB_DYNAMICBLOCKPURGEPREVENTER_VERSION"
            || !purge->m_bodyFullyDecoded
            || purge->parentHandle != owner->handle
            || (data.sourceFormat != dx_source_format::DXF
                && purge->m_purgeBlockHandle != block->handle)
            || (data.sourceFormat == dx_source_format::DXF
                && purge->m_purgeBlockHandle != 0u)
            || purge->xDictHandle != 0u
            || (data.sourceFormat != dx_source_format::DXF
                && !purge->appData.empty())
            || (data.sourceFormat == dx_source_format::DXF
                && !hasConsistentDxfCommonAppData(*purge))
            || !purge->extData.empty()
            || (data.sourceFormat != dx_source_format::DXF
                && purge->reactorHandles
                    != std::vector<std::uint32_t>{owner->handle})
            || (data.sourceFormat == dx_source_format::DXF
                && !purge->reactorHandles.empty())) {
            if (debug) {
                if (purge == nullptr) {
                    std::cerr << "  purge entry handle=" << purgeEntry->m_handle
                              << " is missing\n";
                } else {
                    std::cerr << "  purge handle=" << purge->handle
                              << " kind=" << static_cast<int>(purge->m_kind)
                              << " name=" << purge->m_recordName
                              << " decoded=" << purge->m_bodyFullyDecoded
                              << " parent=" << purge->parentHandle
                              << " owner=" << owner->handle
                              << " block-handle=" << purge->m_purgeBlockHandle
                              << " xdict=" << purge->xDictHandle
                              << " appdata=" << purge->appData.size()
                              << " appdata-ok="
                              << hasConsistentDxfCommonAppData(*purge)
                              << " extdata=" << purge->extData.size()
                              << " reactors=";
                    for (std::uint32_t handle : purge->reactorHandles)
                        std::cerr << handle << ',';
                    std::cerr << '\n';
                }
            }
            return fail(__LINE__);
        }

        if (networkEntry != nullptr) {
            const DRW_Dictionary* nested = nullptr;
            for (const DRW_Dictionary& candidate : data.dictionaries) {
                if (candidate.handle != networkEntry->m_handle)
                    continue;
                if (nested != nullptr)
                    return fail(__LINE__);
                nested = &candidate;
            }
            if (nested == nullptr || nested->parentHandle != owner->handle
                || nested->xDictHandle != 0u
                || nested->reactorHandles
                    != std::vector<std::uint32_t>{owner->handle}
                || nested->m_entries.size() != 1u
                || layoutSymbolKey(nested->m_entries.front().m_name)
                    != "ACAD_ASSOCNETWORK"
                || (data.sourceFormat != dx_source_format::DXF
                    && !nested->hasCompleteDwgEntries())
                || !nested->hasCompleteDxfEntries())
                return fail(__LINE__);
        }
        return true;
    } catch (...) {
        return fail(__LINE__);
    }
}

bool hasCompleteAc1024DynamicBlockGraphSet(
        const dx_data& data, bool debug = false) noexcept {
    const auto fail = [debug](int line) noexcept {
        if (debug)
            std::cerr << "  AC1024 dynamic graph-set check failed at line "
                      << line << '\n';
        return false;
    };
    const bool dxfSource = data.sourceFormat == dx_source_format::DXF;
    const bool supportedSource =
        data.sourceFormat == dx_source_format::DWG
        || (dxfSource && hasCompleteDxfAssociativeCarrierPairs(data)
            && hasCompleteDxfDynamicBlockCarrierPairs(data));
    if (!supportedSource
        || data.sourceVersion != DRW::AC1024
        || data.dynamicBlockCaptureFailed
        || data.acdsHistoryDwgFrameCaptureFailed
        || data.dynamicBlockObjects.empty()
        || data.dynamicBlockObjects.size() > kMaxAdapterDynamicBlockRecords
        || data.dictionaries.size() > kMaxAdapterDynamicBlockRecords
        || data.blockRecords.size() > kMaxAdapterDynamicBlockRecords
        || data.evaluationGraphs.empty()
        || data.evaluationGraphs.size() > kMaxAdapterDynamicBlockRecords)
        return fail(__LINE__);
    try {
        const std::vector<DRW_AssociativeObject>* associativeSource =
            dxfSource ? &data.associativeObjects
                      : &data.dwgAssociativeObjects;
        std::unordered_map<std::uint32_t, const DRW_DynamicBlockObject*>
            objects;
        std::unordered_map<std::uint32_t, const DRW_AssociativeObject*>
            associative;
        std::unordered_map<std::uint32_t, const DRW_EvaluationGraph*> graphs;
        std::unordered_map<std::uint32_t, std::uint32_t> ownerByGraph;
        std::unordered_map<std::uint32_t,
            std::unordered_set<std::uint32_t>> expressionsByGraph;
        objects.reserve(data.dynamicBlockObjects.size());
        associative.reserve(associativeSource->size());
        graphs.reserve(data.evaluationGraphs.size());
        ownerByGraph.reserve(data.evaluationGraphs.size());
        expressionsByGraph.reserve(data.evaluationGraphs.size());
        for (const DRW_DynamicBlockObject& object :
             data.dynamicBlockObjects) {
            if (object.handle == 0u || object.handle == DRW::NoHandle
                || !objects.emplace(object.handle, &object).second
                || !object.m_bodyFullyDecoded)
                return fail(__LINE__);
        }
        for (const DRW_AssociativeObject& object : *associativeSource)
            if (object.handle == 0u || object.handle == DRW::NoHandle
                || !associative.emplace(object.handle, &object).second)
                return fail(__LINE__);
        for (const DRW_EvaluationGraph& graph : data.evaluationGraphs)
            if (graph.handle == 0u || graph.handle == DRW::NoHandle
                || !graphs.emplace(graph.handle, &graph).second)
                return fail(__LINE__);

        std::size_t ownerCount = 0u;
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            bool hasEnhancedBlock = false;
            for (const DRW_Dictionary::Entry& entry : dictionary.m_entries)
                hasEnhancedBlock = hasEnhancedBlock
                    || layoutSymbolKey(entry.m_name) == "ACAD_ENHANCEDBLOCK";
            if (!hasEnhancedBlock)
                continue;
            if (!hasAc1024DynamicBlockOwnerDictionary(
                    data, dictionary.handle, debug))
                return fail(__LINE__);
            const auto graphEntry = std::find_if(
                dictionary.m_entries.begin(), dictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return layoutSymbolKey(entry.m_name)
                        == "ACAD_ENHANCEDBLOCK";
                });
            if (graphEntry == dictionary.m_entries.end()
                || !ownerByGraph.emplace(
                    graphEntry->m_handle, dictionary.handle).second)
                return fail(__LINE__);
            ++ownerCount;
        }
        if (ownerCount == 0u || ownerCount != graphs.size()
            || ownerByGraph.size() != graphs.size())
            return fail(__LINE__);

        std::size_t graphExpressionCount = 0u;
        for (const auto& item : graphs) {
            const DRW_EvaluationGraph& graph = *item.second;
            const auto owner = ownerByGraph.find(graph.handle);
            if (owner == ownerByGraph.end()
                || graph.parentHandle != owner->second
                || graph.m_nodes.empty())
                return fail(__LINE__);
            auto& expressionHandles = expressionsByGraph[graph.handle];
            expressionHandles.reserve(graph.m_nodes.size());
            for (const DRW_EvaluationGraphNode& node : graph.m_nodes) {
                const auto object = objects.find(node.m_expressionHandle);
                if (node.m_expressionHandle == 0u
                    || node.m_expressionHandle == DRW::NoHandle
                    || node.m_nextNodeIndex < 0
                    || object == objects.end()
                    || object->second->parentHandle != graph.handle
                    || object->second->m_kind
                        == DRW_DynamicBlockObject::Kind::PurgePreventer
                    || object->second->m_kind
                        == DRW_DynamicBlockObject::Kind::ParameterDependencyBody
                    || object->second->m_nodeId
                        != static_cast<std::uint32_t>(node.m_nextNodeIndex)
                    || !expressionHandles.insert(node.m_expressionHandle).second)
                    return fail(__LINE__);
                ++graphExpressionCount;
            }
        }

        std::size_t dependencyBodyCount = 0u;
        std::size_t purgeCount = 0u;
        for (const DRW_DynamicBlockObject& object :
             data.dynamicBlockObjects) {
            if (object.m_kind
                    == DRW_DynamicBlockObject::Kind::PurgePreventer) {
                const bool rooted = std::any_of(
                    data.dictionaries.begin(), data.dictionaries.end(),
                    [&object](const DRW_Dictionary& dictionary) {
                        return dictionary.handle == object.parentHandle
                            && std::any_of(dictionary.m_entries.begin(),
                                dictionary.m_entries.end(),
                                [&object](const DRW_Dictionary::Entry& entry) {
                                    return layoutSymbolKey(entry.m_name)
                                            == "ACDBDYNAMICBLOCKROUNDTRIPPURGEPREVENTER"
                                        && entry.m_handle == object.handle;
                                });
                    });
                if (!rooted
                    || (dxfSource
                        ? object.m_purgeBlockHandle != 0u
                        : (object.m_purgeBlockHandle == 0u
                            || object.m_purgeBlockHandle == DRW::NoHandle))
                    || object.parentHandle == 0u
                    || object.parentHandle == DRW::NoHandle)
                    return fail(__LINE__);
                ++purgeCount;
                continue;
            }
            if (object.m_kind
                    == DRW_DynamicBlockObject::Kind::ParameterDependencyBody) {
                const auto owner = associative.find(object.parentHandle);
                if (owner == associative.end()
                    || owner->second->m_recordName != "ACDBASSOCDEPENDENCY"
                    || owner->second->m_dependencyBodyHandle != object.handle)
                    return fail(__LINE__);
                ++dependencyBodyCount;
                continue;
            }
            const auto graph = graphs.find(object.parentHandle);
            const auto expressions = expressionsByGraph.find(
                object.parentHandle);
            if (graph == graphs.end() || expressions == expressionsByGraph.end()
                || expressions->second.count(object.handle) != 1u)
                return fail(__LINE__);
        }
        return graphExpressionCount + dependencyBodyCount + purgeCount
                == data.dynamicBlockObjects.size()
            && graphExpressionCount > 0u && purgeCount == ownerCount;
    } catch (...) {
        return fail(__LINE__);
    }
}

bool hasClosedDynamicBlockOutputProfile(const dx_data& data,
                                        bool debug = false) noexcept {
    if (data.dynamicBlockObjects.empty())
        return true;
    if ((data.sourceFormat == dx_source_format::DXF
            && !hasCompleteDxfDynamicBlockCarrierPairs(data))
        || (data.sourceFormat != dx_source_format::DXF
            && data.sourceFormat != dx_source_format::DWG)
        || data.dynamicBlockObjects.size() > kMaxAdapterDynamicBlockRecords
        || data.dictionaries.size() > kMaxAdapterDynamicBlockRecords
        || data.blockRecords.size() > kMaxAdapterDynamicBlockRecords)
        return false;
    if (hasCompleteAc1024TitleBlockVisibilityProfile(data))
        return true;
    if (hasCompleteAc1024DynamicBlockGraphSet(data, debug))
        return true;

    try {
        std::unordered_map<std::uint32_t, const DRW_Dictionary*> dictionaries;
        std::unordered_map<std::uint32_t, const DRW_Block_Record*> blocks;
        std::unordered_map<std::uint32_t, const DRW_EvaluationGraph*> graphs;
        std::unordered_map<std::uint32_t,
            const DRW_DynamicBlockObject*> objects;
        std::unordered_set<std::uint32_t> objectHandles;
        std::unordered_set<std::uint32_t> matchedDictionaries;
        std::unordered_map<std::uint32_t, std::size_t> gripCountsByGraph;
        std::unordered_map<std::uint32_t, std::uint32_t>
            graphByOwnerDictionary;
        dictionaries.reserve(data.dictionaries.size());
        blocks.reserve(data.blockRecords.size());
        graphs.reserve(data.evaluationGraphs.size());
        objects.reserve(data.dynamicBlockObjects.size());
        objectHandles.reserve(data.dynamicBlockObjects.size());
        matchedDictionaries.reserve(data.dynamicBlockObjects.size());
        gripCountsByGraph.reserve(data.evaluationGraphs.size());
        graphByOwnerDictionary.reserve(data.evaluationGraphs.size());

        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle == 0
                || dictionary.handle == DRW::NoHandle
                || !dictionaries.emplace(dictionary.handle, &dictionary).second)
                return false;
        }
        for (const DRW_Block_Record& block : data.blockRecords) {
            if (block.handle == 0 || block.handle == DRW::NoHandle
                || !blocks.emplace(block.handle, &block).second)
                return false;
        }
        for (const DRW_EvaluationGraph& graph : data.evaluationGraphs) {
            if (graph.handle == 0 || graph.handle == DRW::NoHandle
                || !graphs.emplace(graph.handle, &graph).second)
                return false;
        }

        for (const DRW_DynamicBlockObject& object : data.dynamicBlockObjects) {
            if (object.handle == 0 || object.handle == DRW::NoHandle
                || !objectHandles.insert(object.handle).second
                || !objects.emplace(object.handle, &object).second)
                return false;

            if (object.m_kind
                    == DRW_DynamicBlockObject::Kind::PurgePreventer) {
                if (object.m_recordName
                        != "ACDB_DYNAMICBLOCKPURGEPREVENTER_VERSION"
                    || !object.m_bodyFullyDecoded
                    || object.m_purgeFlag
                        > static_cast<std::uint16_t>(
                            std::numeric_limits<std::int16_t>::max())
                    || object.parentHandle == 0
                    || object.parentHandle == DRW::NoHandle
                    || object.m_purgeBlockHandle == 0
                    || object.m_purgeBlockHandle == DRW::NoHandle
                    || object.xDictHandle != 0 || !object.appData.empty()
                    || !object.extData.empty()
                    || object.reactorHandles.size() != 1u
                    || object.reactorHandles.front() != object.parentHandle)
                    return false;

                const auto dictionary = dictionaries.find(object.parentHandle);
                const auto block = blocks.find(object.m_purgeBlockHandle);
                if (dictionary == dictionaries.end() || block == blocks.end())
                    return false;
                const DRW_Dictionary& owner = *dictionary->second;
                if (owner.parentHandle != object.m_purgeBlockHandle
                    || owner.xDictHandle != 0 || owner.hardOwner != 1
                    || owner.cloning < 0
                    || owner.cloning > std::numeric_limits<std::int16_t>::max()
                    || !owner.appData.empty() || !owner.extData.empty()
                    || !owner.reactorHandles.empty()
                    || !owner.hasCompleteDwgEntries()
                    || !owner.hasCompleteDxfEntries()
                    || owner.m_entries.size() != 1u
                    || owner.m_entries.front().m_name
                        != "AcDbDynamicBlockRoundTripPurgePreventer"
                    || owner.m_entries.front().m_handle != object.handle
                    || block->second->xDictHandle != owner.handle
                    || !matchedDictionaries.insert(owner.handle).second)
                    return false;
                continue;
            }

            const bool gripLocationNoValue = object.m_valueCode == -9999
                && !object.m_hasValueDouble && object.m_valueDouble == 0.0;
            const bool gripLocationDoubleValue = object.m_valueCode == 40
                && object.m_hasValueDouble
                && std::isfinite(object.m_valueDouble);
            if (object.m_kind
                    != DRW_DynamicBlockObject::Kind::GripLocationComponent
                || object.m_recordName != "BLOCKGRIPLOCATIONCOMPONENT"
                || data.sourceVersion != DRW::AC1024
                || !object.m_bodyFullyDecoded || !object.m_evalExprParsed
                || object.m_major != 29u || object.m_minor != 2u
                || (!gripLocationNoValue && !gripLocationDoubleValue)
                || object.m_valueHandle != 0
                || object.m_gripExpr.empty()
                || object.m_gripExpr.size()
                    > DRW::kMaxDxfBinaryPayloadBytes
                || (object.m_parentId != 0u
                    && object.m_parentId
                        != std::numeric_limits<std::uint32_t>::max())
                || object.parentHandle == 0
                || object.parentHandle == DRW::NoHandle
                || object.xDictHandle != 0 || !object.appData.empty()
                || !object.extData.empty() || !object.reactorHandles.empty())
                return false;

            const auto graph = graphs.find(object.parentHandle);
            if (graph == graphs.end())
                return false;
            const DRW_EvaluationGraph& expressionGraph = *graph->second;
            const auto ownerDictionary =
                dictionaries.find(expressionGraph.parentHandle);
            if (ownerDictionary == dictionaries.end())
                return false;
            const DRW_Dictionary& owner = *ownerDictionary->second;
            const auto block = blocks.find(owner.parentHandle);
            if (owner.parentHandle == 0 || owner.parentHandle == DRW::NoHandle
                || owner.xDictHandle != 0 || owner.hardOwner != 1
                || owner.cloning < 0
                || owner.cloning > std::numeric_limits<std::int16_t>::max()
                || !owner.appData.empty() || !owner.extData.empty()
                || !owner.reactorHandles.empty()
                || !owner.hasCompleteDwgEntries()
                || !owner.hasCompleteDxfEntries()
                || owner.m_entries.size() != 1u
                || owner.m_entries.front().m_name != "ACAD_ENHANCEDBLOCK"
                || owner.m_entries.front().m_handle != expressionGraph.handle
                || block == blocks.end()
                || block->second->xDictHandle != owner.handle)
                return false;
            const auto graphOwner = graphByOwnerDictionary.emplace(
                owner.handle, expressionGraph.handle);
            if (!graphOwner.second
                && graphOwner.first->second != expressionGraph.handle)
                return false;
            ++gripCountsByGraph[expressionGraph.handle];
        }

        if (graphs.size() != gripCountsByGraph.size())
            return false;
        for (const auto& item : gripCountsByGraph) {
            const auto graph = graphs.find(item.first);
            if (graph == graphs.end()
                || graph->second->m_nodes.size() != item.second)
                return false;
            std::unordered_set<std::uint32_t> expressionHandles;
            expressionHandles.reserve(item.second);
            for (const DRW_EvaluationGraphNode& node : graph->second->m_nodes) {
                const auto expression = objects.find(node.m_expressionHandle);
                if (node.m_expressionHandle == 0
                    || node.m_expressionHandle == DRW::NoHandle
                    || node.m_nextNodeIndex < 0
                    || expression == objects.end()
                    || expression->second->m_kind
                        != DRW_DynamicBlockObject::Kind::GripLocationComponent
                    || expression->second->parentHandle != item.first
                    || expression->second->m_nodeId
                        != static_cast<std::uint32_t>(node.m_nextNodeIndex)
                    || !expressionHandles.insert(node.m_expressionHandle).second)
                    return false;
            }
        }

        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
                if (entry.m_name
                        == "AcDbDynamicBlockRoundTripPurgePreventer"
                    && matchedDictionaries.count(dictionary.handle) == 0u)
                    return false;
                if (entry.m_name == "ACAD_ENHANCEDBLOCK"
                    && graphByOwnerDictionary.count(dictionary.handle) == 0u)
                    return false;
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool estimateCellStyleMapTypedBytes(const DRW_CellStyleMap& styleMap,
                                    std::size_t& estimate,
                                    std::size_t& itemCount) noexcept;
bool estimateDictionaryTypedBytes(const DRW_Dictionary& dictionary,
                                  std::size_t& estimate,
                                  std::size_t& itemCount) noexcept;
bool estimateMaterialTypedBytes(const DRW_Material& material,
                                std::size_t& estimate) noexcept;
bool addStringPayloadBytes(const UTF8STRING& value, std::size_t& total) noexcept;
bool addImageDefinitionRetainedBytes(const DRW_ImageDef& definition, std::size_t& estimate) noexcept;

bool retainedDoubleEqual(double lhs, double rhs) noexcept {
    return std::memcmp(&lhs, &rhs, sizeof(double)) == 0;
}

bool visualStyleModelEqual(const DRW_VisualStyle& lhs,
                           const DRW_VisualStyle& rhs,
                           DRW::Version version) noexcept;

bool retainedVariantEqual(const DRW_Variant& lhs,
                          const DRW_Variant& rhs) noexcept {
    const auto* leftColor = lhs.dwgCmColorValue();
    const auto* rightColor = rhs.dwgCmColorValue();
    if (lhs.code() != rhs.code() || lhs.type() != rhs.type()
        || lhs.isLayerRef() != rhs.isLayerRef()
        || (leftColor == nullptr) != (rightColor == nullptr))
        return false;
    if (leftColor != nullptr
        && (leftColor->method != rightColor->method
            || leftColor->flags != rightColor->flags
            || leftColor->index != rightColor->index
            || leftColor->rgb24 != rightColor->rgb24
            || leftColor->hasRgbColor != rightColor->hasRgbColor
            || leftColor->colorName != rightColor->colorName
            || leftColor->bookName != rightColor->bookName
            || leftColor->sourceVersion != rightColor->sourceVersion))
        return false;
    switch (lhs.type()) {
    case DRW_Variant::STRING:
        return lhs.content.s != nullptr && rhs.content.s != nullptr
            && *lhs.content.s == *rhs.content.s;
    case DRW_Variant::INTEGER:
        return lhs.i_val() == rhs.i_val();
    case DRW_Variant::INTEGER64:
        return lhs.i64_val() == rhs.i64_val();
    case DRW_Variant::DOUBLE:
        return retainedDoubleEqual(lhs.d_val(), rhs.d_val());
    case DRW_Variant::COORD: {
        const DRW_Coord* left = lhs.coord();
        const DRW_Coord* right = rhs.coord();
        return left != nullptr && right != nullptr
            && retainedDoubleEqual(left->x, right->x)
            && retainedDoubleEqual(left->y, right->y)
            && retainedDoubleEqual(left->z, right->z);
    }
    case DRW_Variant::BINARY: {
        const std::vector<std::uint8_t>* left = lhs.binary();
        const std::vector<std::uint8_t>* right = rhs.binary();
        return left != nullptr && right != nullptr && *left == *right;
    }
    case DRW_Variant::INVALID:
        return true;
    }
    return false;
}

bool retainedVariantListEqual(const std::list<DRW_Variant>& lhs,
                              const std::list<DRW_Variant>& rhs) noexcept {
    if (lhs.size() != rhs.size())
        return false;
    auto left = lhs.begin();
    auto right = rhs.begin();
    for (; left != lhs.end(); ++left, ++right) {
        if (!retainedVariantEqual(*left, *right))
            return false;
    }
    return true;
}

bool retainedVariantListsEqual(
    const std::list<std::list<DRW_Variant>>& lhs,
    const std::list<std::list<DRW_Variant>>& rhs) noexcept {
    if (lhs.size() != rhs.size())
        return false;
    auto left = lhs.begin();
    auto right = rhs.begin();
    for (; left != lhs.end(); ++left, ++right) {
        if (!retainedVariantListEqual(*left, *right))
            return false;
    }
    return true;
}

bool retainedTableStyleColorEqual(const DRW_TableStyleCmcColor& lhs,
                                  const DRW_TableStyleCmcColor& rhs) noexcept {
    return lhs.m_rgb == rhs.m_rgb && lhs.m_name == rhs.m_name
        && lhs.m_bookName == rhs.m_bookName
        && lhs.m_method == rhs.m_method && lhs.m_flags == rhs.m_flags
        && lhs.m_reservedIndex == rhs.m_reservedIndex;
}

bool retainedTableStyleContentEqual(
    const DRW_TableStyleContentFormat& lhs,
    const DRW_TableStyleContentFormat& rhs) noexcept {
    return lhs.m_propertyOverrideFlags == rhs.m_propertyOverrideFlags
        && lhs.m_propertyFlags == rhs.m_propertyFlags
        && lhs.m_valueDataType == rhs.m_valueDataType
        && lhs.m_valueUnitType == rhs.m_valueUnitType
        && lhs.m_valueFormatString == rhs.m_valueFormatString
        && retainedDoubleEqual(lhs.m_rotation, rhs.m_rotation)
        && retainedDoubleEqual(lhs.m_blockScale, rhs.m_blockScale)
        && lhs.m_cellAlignment == rhs.m_cellAlignment
        && lhs.m_contentColor == rhs.m_contentColor
        && retainedTableStyleColorEqual(lhs.m_contentColorCmc,
                                        rhs.m_contentColorCmc)
        && lhs.m_textStyleHandle == rhs.m_textStyleHandle
        && retainedDoubleEqual(lhs.m_textHeight, rhs.m_textHeight);
}

bool retainedTableStyleBorderEqual(const DRW_TableStyleBorder& lhs,
                                   const DRW_TableStyleBorder& rhs) noexcept {
    return lhs.m_edgeFlags == rhs.m_edgeFlags
        && lhs.m_propertyOverrideFlags == rhs.m_propertyOverrideFlags
        && lhs.m_borderType == rhs.m_borderType
        && lhs.m_color == rhs.m_color
        && lhs.m_lineWeight == rhs.m_lineWeight
        && lhs.m_lineTypeHandle == rhs.m_lineTypeHandle
        && lhs.m_visible == rhs.m_visible
        && retainedDoubleEqual(lhs.m_doubleLineSpacing,
                               rhs.m_doubleLineSpacing)
        && retainedTableStyleColorEqual(lhs.m_colorCmc, rhs.m_colorCmc);
}

bool retainedTableStyleBordersEqual(
    const std::vector<DRW_TableStyleBorder>& lhs,
    const std::vector<DRW_TableStyleBorder>& rhs) noexcept {
    if (lhs.size() != rhs.size())
        return false;
    for (std::size_t index = 0; index < lhs.size(); ++index) {
        if (!retainedTableStyleBorderEqual(lhs[index], rhs[index]))
            return false;
    }
    return true;
}

bool retainedCellStyleEqual(const DRW_TableStyleCellStyle& lhs,
                            const DRW_TableStyleCellStyle& rhs,
                            bool compareName = true,
                            bool compareStyleClass = true) noexcept {
    return lhs.m_type == rhs.m_type && lhs.m_hasData == rhs.m_hasData
        && lhs.m_propertyOverrideFlags == rhs.m_propertyOverrideFlags
        && lhs.m_mergeFlags == rhs.m_mergeFlags
        && lhs.m_backgroundColor == rhs.m_backgroundColor
        && retainedTableStyleColorEqual(lhs.m_backgroundColorCmc,
                                        rhs.m_backgroundColorCmc)
        && lhs.m_contentLayout == rhs.m_contentLayout
        && retainedTableStyleContentEqual(lhs.m_contentFormat,
                                          rhs.m_contentFormat)
        && lhs.m_marginOverrideFlags == rhs.m_marginOverrideFlags
        && retainedDoubleEqual(lhs.m_verticalMargin, rhs.m_verticalMargin)
        && retainedDoubleEqual(lhs.m_horizontalMargin,
                               rhs.m_horizontalMargin)
        && retainedDoubleEqual(lhs.m_bottomMargin, rhs.m_bottomMargin)
        && retainedDoubleEqual(lhs.m_rightMargin, rhs.m_rightMargin)
        && retainedDoubleEqual(lhs.m_marginHorizontalSpacing,
                               rhs.m_marginHorizontalSpacing)
        && retainedDoubleEqual(lhs.m_marginVerticalSpacing,
                               rhs.m_marginVerticalSpacing)
        && lhs.m_id == rhs.m_id
        && (!compareStyleClass || lhs.m_styleClass == rhs.m_styleClass)
        && (!compareName || lhs.m_name == rhs.m_name)
        && retainedTableStyleBordersEqual(lhs.m_borders, rhs.m_borders);
}

bool retainedPendingHandleRefsEqual(
        const std::vector<DRW_TableEntry::PendingHandleRef>& lhs,
        const std::vector<DRW_TableEntry::PendingHandleRef>& rhs) noexcept {
    if (lhs.size() != rhs.size())
        return false;
    for (std::size_t index = 0; index < lhs.size(); ++index) {
        const DRW_TableEntry::PendingHandleRef& left = lhs[index];
        const DRW_TableEntry::PendingHandleRef& right = rhs[index];
        if (left.indexInExtData != right.indexInExtData
            || left.handleRef != right.handleRef
            || left.rawHandleRef != right.rawHandleRef
            || left.useRawHandleRef != right.useRawHandleRef)
            return false;
    }
    return true;
}

bool retainedCellStyleMapsEqual(const DRW_CellStyleMap& lhs,
                                const DRW_CellStyleMap& rhs,
                                bool compareCellStyleNames = true,
                                bool compareCellStyleClasses = true,
                                bool ignoreDwgOnlyMetadata = false) noexcept {
    if (lhs.tType != rhs.tType || lhs.handle != rhs.handle
        || lhs.parentHandle != rhs.parentHandle || lhs.name != rhs.name
        || lhs.flags != rhs.flags || lhs.xDictHandle != rhs.xDictHandle
        || lhs.reactorHandles != rhs.reactorHandles
        || (!ignoreDwgOnlyMetadata
            && lhs.reactorCount() != rhs.reactorCount())
        || (!ignoreDwgOnlyMetadata
            && lhs.extensionDictionaryFlag()
                != rhs.extensionDictionaryFlag())
        || lhs.hasDataStorageBinaryData() != rhs.hasDataStorageBinaryData()
        || lhs.hasDwgCommonLinkTail() != rhs.hasDwgCommonLinkTail()
        || !retainedPendingHandleRefsEqual(lhs.pendingAppIdResolutions,
                                           rhs.pendingAppIdResolutions)
        || !retainedPendingHandleRefsEqual(lhs.pendingLayerRefResolutions,
                                           rhs.pendingLayerRefResolutions)
        || !retainedVariantListsEqual(lhs.appData, rhs.appData)
        || lhs.extData.size() != rhs.extData.size()
        || lhs.m_cellStyles.size() != rhs.m_cellStyles.size()
        || lhs.m_subrecordRanges.size() != rhs.m_subrecordRanges.size())
        return false;
    for (std::size_t index = 0; index < lhs.extData.size(); ++index) {
        const DRW_Variant* left = lhs.extData[index];
        const DRW_Variant* right = rhs.extData[index];
        if ((left == nullptr) != (right == nullptr)
            || (left != nullptr && !retainedVariantEqual(*left, *right)))
            return false;
    }
    for (std::size_t index = 0; index < lhs.m_cellStyles.size(); ++index) {
        if (!retainedCellStyleEqual(lhs.m_cellStyles[index],
                                    rhs.m_cellStyles[index],
                                    compareCellStyleNames,
                                    compareCellStyleClasses))
            return false;
    }
    for (std::size_t index = 0; index < lhs.m_subrecordRanges.size();
         ++index) {
        const DRW_DwgSubrecordRange& left = lhs.m_subrecordRanges[index];
        const DRW_DwgSubrecordRange& right = rhs.m_subrecordRanges[index];
        if (left.m_name != right.m_name
            || left.m_startBit != right.m_startBit
            || left.m_bitSize != right.m_bitSize
            || left.m_version != right.m_version
            || left.m_count != right.m_count
            || left.m_parseComplete != right.m_parseComplete)
            return false;
    }
    return true;
}

bool collectCellStyleOverrides(
        const DRW_RawDxfObject& raw,
        const DRW_CellStyleMap& original,
        const DRW_CellStyleMap& edited,
        std::vector<std::pair<std::size_t, std::string>>& nameOverrides,
        std::vector<std::pair<std::size_t, std::int32_t>>& classOverrides) {
    if (original.m_cellStyles.size() != edited.m_cellStyles.size())
        return false;
    const auto isString = [](const DRW_Variant& group, int code,
                             std::string_view expected) {
        return group.code() == code
            && group.type() == DRW_Variant::STRING
            && group.c_str() != nullptr
            && std::string_view(group.c_str()) == expected;
    };
    const auto isInteger = [](const DRW_Variant& group, int code,
                              std::int32_t expected) {
        if (group.code() != code)
            return false;
        if (group.type() == DRW_Variant::INTEGER)
            return group.i_val() == expected;
        if (group.type() == DRW_Variant::INTEGER64)
            return group.i64_val() == expected;
        return false;
    };

    std::size_t styleIndex = 0u;
    std::size_t overrideTextBytes = 0u;
    for (std::size_t index = 0; index < raw.groups.size(); ++index) {
        if (!isString(raw.groups[index], 1, "CELLSTYLE_BEGIN"))
            continue;
        if (styleIndex >= original.m_cellStyles.size()
            || raw.groups.size() - index < 5u)
            return false;
        const DRW_TableStyleCellStyle& before =
            original.m_cellStyles[styleIndex];
        const DRW_TableStyleCellStyle& after =
            edited.m_cellStyles[styleIndex];
        if (!isInteger(raw.groups[index + 1u], 90, before.m_id)
            || !isInteger(raw.groups[index + 2u], 91, before.m_styleClass)
            || raw.groups[index + 3u].code() != 300
            || raw.groups[index + 3u].type() != DRW_Variant::STRING
            || raw.groups[index + 3u].c_str() == nullptr
            || std::string_view(raw.groups[index + 3u].c_str())
                != before.m_name
            || !isString(raw.groups[index + 4u], 309, "CELLSTYLE_END"))
            return false;
        if (after.m_styleClass < 0 || after.m_styleClass > 2)
            return false;
        if (after.m_styleClass != before.m_styleClass) {
            if (raw.groups[index + 2u].type() != DRW_Variant::INTEGER)
                return false;
            classOverrides.emplace_back(index + 2u, after.m_styleClass);
        }
        if (after.m_name != before.m_name) {
            if (after.m_name.size() > 1024u * 1024u
                || after.m_name.find('\0') != std::string::npos
                || after.m_name.find('\r') != std::string::npos
                || after.m_name.find('\n') != std::string::npos
                || !DRW_TextCodec::isUtf8ScalarText(after.m_name))
                return false;
            const std::size_t retainedTextBytes = after.m_name.size() + 1u;
            if (retainedTextBytes
                > kMaxAdapterCellStyleMapRetainedBytes - overrideTextBytes)
                return false;
            nameOverrides.emplace_back(index + 3u, after.m_name);
            overrideTextBytes += retainedTextBytes;
        }
        ++styleIndex;
        index += 4u;
    }
    return styleIndex == original.m_cellStyles.size();
}

bool retainedRawDxfObjectsEqual(const DRW_RawDxfObject& lhs,
                                const DRW_RawDxfObject& rhs) noexcept {
    if (lhs.name != rhs.name || lhs.handle != rhs.handle
        || lhs.parentHandle != rhs.parentHandle || lhs.hasRawValues != rhs.hasRawValues
        || lhs.m_version != rhs.m_version || lhs.groups.size() != rhs.groups.size()
        || lhs.rawValues != rhs.rawValues)
        return false;
    for (std::size_t index = 0; index < lhs.groups.size(); ++index) {
        if (!retainedVariantEqual(lhs.groups[index], rhs.groups[index]))
            return false;
    }
    return true;
}

// Shared source/live reciprocal association algorithm. Inputs are typed views,
// not reparsed payloads or an editable-container copy. Other graph/space/UCS/
// viewport/name/consumer gates remain with each caller.
template<class Layouts,class Records>
bool reciprocalLayoutAssociations(const Layouts& layouts,const Records& records,std::string& failure) {
    std::map<std::uint32_t, std::uint32_t> associations;
    return dx_layout_associations::resolve(layouts, records,
        dx_layout_associations::Mode::Reciprocal, associations, failure);
}
bool validateNamedObjectRootForExport(const dx_data& data,
                                      const char* rootName,
                                      bool requireRoot = false);

constexpr std::array<std::uint32_t, 22> kFixedDxfHandles{{
    0x1u, 0x2u, 0x3u, 0x5u, 0x6u, 0x7u, 0x8u, 0x9u, 0xAu,
    0xCu, 0xDu, 0x10u, 0x12u, 0x14u, 0x15u, 0x16u,
    0x1Cu, 0x1Du, 0x1Eu, 0x1Fu, 0x20u, 0x21u}};

constexpr bool fixedDxfHandlesAreStrictlySorted() {
    for (std::size_t index = 1; index < kFixedDxfHandles.size(); ++index) {
        if (kFixedDxfHandles[index - 1u] >= kFixedDxfHandles[index])
            return false;
    }
    return true;
}

static_assert(fixedDxfHandlesAreStrictlySorted(),
              "fixed DXF handles must stay unique and sorted");

bool isFixedDxfHandle(std::uint32_t handle) {
    return std::binary_search(kFixedDxfHandles.begin(),
                              kFixedDxfHandles.end(), handle);
}

bool assignRawDxfInteger(DRW_Variant& group, std::int64_t value) {
    if (group.type() != DRW_Variant::INTEGER
        || value < std::numeric_limits<std::int32_t>::min()
        || value > std::numeric_limits<std::int32_t>::max())
        return false;
    group = DRW_Variant(group.code(), static_cast<std::int32_t>(value));
    return true;
}

bool assignRawDxfUnsigned(DRW_Variant& group, std::uint32_t value) {
    const std::int64_t signedValue =
        value <= static_cast<std::uint32_t>(
                     std::numeric_limits<std::int32_t>::max())
            ? static_cast<std::int64_t>(value)
            : static_cast<std::int64_t>(value) - 0x100000000LL;
    return assignRawDxfInteger(group, signedValue);
}

bool assignRawDxfDouble(DRW_Variant& group, double value) {
    if (group.type() != DRW_Variant::DOUBLE || !std::isfinite(value))
        return false;
    group = DRW_Variant(group.code(), value);
    return true;
}

bool assignRawDxfString(DRW_Variant& group, const UTF8STRING& value) {
    if (group.type() != DRW_Variant::STRING)
        return false;
    group = DRW_Variant(group.code(), value);
    return true;
}

bool assignRawDxfHandle(DRW_Variant& group, std::uint32_t value) {
    if (group.type() != DRW_Variant::STRING)
        return false;
    std::array<char, 9> text{};
    const auto encoded = std::to_chars(text.data(), text.data() + text.size(),
                                       value, 16);
    if (encoded.ec != std::errc{})
        return false;
    group = DRW_Variant(group.code(),
        UTF8STRING(text.data(), static_cast<std::size_t>(encoded.ptr - text.data())));
    return true;
}

bool tableStyleCoreValuesValid(const DRW_TableStyle& style) noexcept {
    return (style.m_flowDirection == 0 || style.m_flowDirection == 1)
        && style.m_flags >= 0
        && style.m_flags <= std::numeric_limits<std::uint16_t>::max()
        && std::isfinite(style.m_horizontalCellMargin)
        && style.m_horizontalCellMargin >= 0.0
        && std::isfinite(style.m_verticalCellMargin)
        && style.m_verticalCellMargin >= 0.0;
}

bool tableContentStyleIdValid(DRW::Version version,
                              std::int32_t styleId) noexcept {
    if (styleId == 0)
        return true;
    if (version < DRW::AC1018)
        return false;
    return (styleId >= 1 && styleId <= 3)
        || (styleId == 4 && version >= DRW::AC1024)
        || styleId >= 101;
}

bool tableStyleDescriptionMatchesRaw(const DRW_Variant& group,
                                     const DRW_TableStyle& style,
                                     bool allowEditedDescription) noexcept {
    if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr)
        return false;
    const std::string_view rawDescription(group.c_str());
    if (!style.hasDxfDescriptionBaseline())
        return rawDescription == style.m_name;
    if (rawDescription != style.dxfOriginalDescriptionRaw())
        return false;
    return allowEditedDescription
        || style.m_name == style.dxfOriginalDescription();
}

bool tableStyleValueDataTypeValid(int value, DRW::Version version) noexcept {
    if (version < DRW::AC1021)
        return false;
    switch (value) {
    case 0: case 1: case 2: case 4: case 8: case 16:
    case 32: case 64: case 128: case 256: case 512:
        return true;
    default:
        return false;
    }
}

bool tableStyleValueUnitTypeValid(int value, DRW::Version version) noexcept {
    return version >= DRW::AC1021
        && (value == 0 || value == 1 || value == 2 || value == 4 || value == 8
            || value == 0x10 || value == 0x20 || value == 0x10000);
}

bool tableStyleCoreFieldsCanOverlay(const DRW_RawDxfObject& raw,
                                    const DRW_TableStyle& style) noexcept {
    if (raw.name != "TABLESTYLE" || raw.handle != style.handle
        || raw.parentHandle != style.parentHandle
        || raw.groups.size() > DRW::kMaxDxfRawRecordGroups
        || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size())
        || !tableStyleCoreValuesValid(style))
        return false;

    const auto readInteger = [](const DRW_Variant& group, int& value) {
        if (group.type() != DRW_Variant::INTEGER)
            return false;
        value = group.i_val();
        return true;
    };
    std::size_t descriptionCount = 0u;
    bool sawBody = false;
    bool sawClassVersion = false;
    bool sawFlowDirection = false;
    bool sawFlags = false;
    bool sawHorizontalMargin = false;
    bool sawVerticalMargin = false;
    bool sawTitleSuppressed = false;
    bool sawHeaderSuppressed = false;

    for (const DRW_Variant& group : raw.groups) {
        int integerValue = 0;
        switch (group.code()) {
        case 3:
            if (!tableStyleDescriptionMatchesRaw(group, style,
                                                 /*allowEditedDescription=*/true)
                || ++descriptionCount != 1u)
                return false;
            sawBody = true;
            break;
        case 70:
            if (!readInteger(group, integerValue)
                || sawFlowDirection
                || (integerValue != 0 && integerValue != 1))
                return false;
            sawFlowDirection = true;
            sawBody = true;
            break;
        case 71:
            if (!readInteger(group, integerValue) || sawFlags
                || integerValue < 0
                || integerValue
                    > std::numeric_limits<std::uint16_t>::max())
                return false;
            sawFlags = true;
            sawBody = true;
            break;
        case 40:
        case 41:
            if (group.type() != DRW_Variant::DOUBLE
                || !std::isfinite(group.d_val()) || group.d_val() < 0.0)
                return false;
            if (group.code() == 40) {
                if (sawHorizontalMargin)
                    return false;
                sawHorizontalMargin = true;
            } else {
                if (sawVerticalMargin)
                    return false;
                sawVerticalMargin = true;
            }
            sawBody = true;
            break;
        case 280:
            if (!readInteger(group, integerValue))
                return false;
            if (!sawBody) {
                if (sawClassVersion || integerValue != 0)
                    return false;
                sawClassVersion = true;
            } else {
                if (sawTitleSuppressed
                    || (integerValue != 0 && integerValue != 1))
                    return false;
                sawTitleSuppressed = true;
            }
            break;
        case 281:
            if (!readInteger(group, integerValue) || sawHeaderSuppressed
                || (integerValue != 0 && integerValue != 1))
                return false;
            sawHeaderSuppressed = true;
            sawBody = true;
            break;
        default:
            break;
        }
    }

    return descriptionCount == 1u
        && (sawFlowDirection || style.m_flowDirection == 0)
        && (sawFlags || style.m_flags == 0)
        && (sawHorizontalMargin || style.m_horizontalCellMargin == 0.0)
        && (sawVerticalMargin || style.m_verticalCellMargin == 0.0)
        && (sawTitleSuppressed || !style.m_titleSuppressed)
        && (sawHeaderSuppressed || !style.m_headerSuppressed);
}

bool tableStyleCoreFieldsAreRawOnly(const DRW_RawDxfObject& raw,
                                    const DRW_TableStyle& style) noexcept {
    if (raw.name != "TABLESTYLE" || raw.handle != style.handle
        || raw.parentHandle != style.parentHandle
        || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size())
        || raw.groups.size() > DRW::kMaxDxfRawRecordGroups)
        return false;

    const auto readInteger = [](const DRW_Variant& group, int& value) {
        if (group.type() != DRW_Variant::INTEGER)
            return false;
        value = group.i_val();
        return true;
    };
    std::size_t descriptionCount = 0u;
    bool sawBody = false;
    bool sawClassVersion = false;
    bool sawFlowDirection = false;
    bool sawFlags = false;
    bool sawHorizontalMargin = false;
    bool sawVerticalMargin = false;
    bool sawTitleSuppressed = false;
    bool sawHeaderSuppressed = false;
    bool malformedCore = false;
    int flowDirection = 0;
    int flags = 0;
    double horizontalMargin = 0.0;
    double verticalMargin = 0.0;
    bool titleSuppressed = false;
    bool headerSuppressed = false;

    for (const DRW_Variant& group : raw.groups) {
        int integerValue = 0;
        switch (group.code()) {
        case 3:
            if (!tableStyleDescriptionMatchesRaw(group, style,
                                                 /*allowEditedDescription=*/false)
                || ++descriptionCount != 1u)
                return false;
            sawBody = true;
            break;
        case 70:
            if (!readInteger(group, flowDirection))
                return false;
            malformedCore = malformedCore || sawFlowDirection
                || (flowDirection != 0 && flowDirection != 1);
            sawFlowDirection = true;
            sawBody = true;
            break;
        case 71:
            if (!readInteger(group, flags))
                return false;
            malformedCore = malformedCore || sawFlags || flags < 0
                || flags > std::numeric_limits<std::uint16_t>::max();
            sawFlags = true;
            sawBody = true;
            break;
        case 40:
        case 41:
            if (group.type() != DRW_Variant::DOUBLE
                || !std::isfinite(group.d_val()))
                return false;
            if (group.code() == 40) {
                // DRW_TableStyle::parseCode accepts the first core margin
                // value and marks repeated occurrences as an incomplete
                // typed profile without replacing that value. Match that
                // baseline here; the raw carrier still preserves every
                // repeated group for exact same-version replay.
                malformedCore = malformedCore || sawHorizontalMargin
                    || group.d_val() < 0.0;
                if (!sawHorizontalMargin)
                    horizontalMargin = group.d_val();
                sawHorizontalMargin = true;
            } else {
                malformedCore = malformedCore || sawVerticalMargin
                    || group.d_val() < 0.0;
                if (!sawVerticalMargin)
                    verticalMargin = group.d_val();
                sawVerticalMargin = true;
            }
            sawBody = true;
            break;
        case 280:
            if (!readInteger(group, integerValue))
                return false;
            if (!sawBody) {
                malformedCore = malformedCore || sawClassVersion
                    || integerValue != 0;
                sawClassVersion = true;
            } else {
                malformedCore = malformedCore || sawTitleSuppressed
                    || (integerValue != 0 && integerValue != 1);
                sawTitleSuppressed = true;
                titleSuppressed = integerValue != 0;
            }
            break;
        case 281:
            if (!readInteger(group, integerValue))
                return false;
            malformedCore = malformedCore || sawHeaderSuppressed
                || (integerValue != 0 && integerValue != 1);
            sawHeaderSuppressed = true;
            headerSuppressed = integerValue != 0;
            sawBody = true;
            break;
        default:
            break;
        }
    }
    return malformedCore && descriptionCount == 1u
        && style.m_flowDirection == flowDirection
        && style.m_flags == flags
        && style.m_horizontalCellMargin == horizontalMargin
        && style.m_verticalCellMargin == verticalMargin
        && style.m_titleSuppressed == titleSuppressed
        && style.m_headerSuppressed == headerSuppressed;
}

bool overlayTableStyleSupportedFields(DRW_RawDxfObject& raw,
                                      const DRW_TableStyle& style) {
    if (!tableStyleCoreFieldsCanOverlay(raw, style))
        return false;

    const auto setInteger = [&raw](std::size_t index, std::int64_t value) {
        DRW_Variant& group = raw.groups[index];
        const bool changed = group.i_val() != value;
        if (!assignRawDxfInteger(group, value))
            return false;
        if (changed && raw.hasRawValues) {
            std::array<char, 32> text{};
            const auto encoded = std::to_chars(
                text.data(), text.data() + text.size(), value);
            if (encoded.ec != std::errc{})
                return false;
            raw.rawValues[index].assign(
                text.data(), static_cast<std::size_t>(encoded.ptr - text.data()));
        }
        return true;
    };
    const auto setDouble = [&raw](std::size_t index, double value) {
        DRW_Variant& group = raw.groups[index];
        const bool changed = group.d_val() != value;
        if (!assignRawDxfDouble(group, value))
            return false;
        if (changed && raw.hasRawValues) {
            std::array<char, 64> text{};
            const auto encoded = std::to_chars(
                text.data(), text.data() + text.size(), value,
                std::chars_format::general,
                std::numeric_limits<double>::max_digits10);
            if (encoded.ec != std::errc{})
                return false;
            raw.rawValues[index].assign(
                text.data(), static_cast<std::size_t>(encoded.ptr - text.data()));
        }
        return true;
    };

    bool sawBody = false;
    bool sawRowsHeader = false;
    for (std::size_t index = 0; index < raw.groups.size(); ++index) {
        const int code = raw.groups[index].code();
        if (code == 3) {
            sawBody = true;
        } else if (code == 70) {
            sawBody = true;
            if (!setInteger(index, style.m_flowDirection))
                return false;
        } else if (code == 71) {
            sawBody = true;
            if (!setInteger(index, style.m_flags))
                return false;
        } else if (code == 40) {
            sawBody = true;
            if (!setDouble(index, style.m_horizontalCellMargin))
                return false;
        } else if (code == 41) {
            sawBody = true;
            if (!setDouble(index, style.m_verticalCellMargin))
                return false;
        } else if (code == 280 && sawBody) {
            if (!setInteger(index, style.m_titleSuppressed ? 1 : 0))
                return false;
        } else if (code == 281) {
            sawBody = true;
            sawRowsHeader = true;
            if (!setInteger(index, style.m_headerSuppressed ? 1 : 0))
                return false;
        }
    }

    // TABLESTYLE repeats the supported numeric row fields in each cell-style
    // row. Keep identity and CMC metadata on the exact raw/typed equality
    // guard; documented data/unit enum slots may be edited only when present.
    if (!style.m_rowStyles.empty()) {
        if (style.m_rowStyles.size() != 3u || !sawRowsHeader)
            return false;
        if (std::any_of(style.m_rowStyles.begin(), style.m_rowStyles.end(),
                [](const DRW_TableStyleRowStyle& row) {
                    return row.m_borders.size() != 6u;
                }))
            return false;
        std::size_t currentRow = 0u;
        std::array<bool, 3> sawTextHeight{};
        std::array<bool, 3> sawTextAlignment{};
        std::array<bool, 3> sawTextColor{};
        std::array<bool, 3> sawFillColor{};
        std::array<bool, 3> sawBackground{};
        std::array<bool, 3> sawDataType{};
        std::array<bool, 3> sawUnitType{};
        std::array<std::array<bool, 6>, 3> sawLineWeight{};
        std::array<std::array<bool, 6>, 3> sawVisibility{};
        std::array<std::array<bool, 6>, 3> sawBorderColor{};
        for (std::size_t index = 0; index < raw.groups.size(); ++index) {
            const DRW_Variant& group = raw.groups[index];
            if (group.code() == 7 && sawRowsHeader) {
                if (group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr
                    || currentRow >= style.m_rowStyles.size())
                    return false;
                ++currentRow;
            } else if (group.code() == 140 && currentRow != 0u) {
                const std::size_t rowIndex = currentRow - 1u;
                if (rowIndex >= sawTextHeight.size()
                    || sawTextHeight[rowIndex]
                    || group.type() != DRW_Variant::DOUBLE)
                    return false;
                const double typedHeight =
                    style.m_rowStyles[rowIndex].m_textHeight;
                if (!std::isfinite(typedHeight)
                    || (typedHeight != group.d_val() && typedHeight < 0.0)
                    || !setDouble(index, typedHeight))
                    return false;
                sawTextHeight[rowIndex] = true;
            } else if (currentRow != 0u) {
                const std::size_t rowIndex = currentRow - 1u;
                if (rowIndex >= style.m_rowStyles.size())
                    return false;
                const DRW_TableStyleRowStyle& row =
                    style.m_rowStyles[rowIndex];
                if (group.code() == 170) {
                    if (sawTextAlignment[rowIndex]
                        || group.type() != DRW_Variant::INTEGER
                        || (row.m_textAlignment != group.i_val()
                            && (row.m_textAlignment < 0
                                || row.m_textAlignment
                                    > std::numeric_limits<std::uint16_t>::max()))
                        || !setInteger(index, row.m_textAlignment))
                        return false;
                    sawTextAlignment[rowIndex] = true;
                } else if (group.code() == 62 || group.code() == 63) {
                    std::array<bool, 3>& sawColor = group.code() == 62
                        ? sawTextColor : sawFillColor;
                    int value = group.code() == 62
                        ? row.m_textColor : row.m_fillColor;
                    if (sawColor[rowIndex]
                        || group.type() != DRW_Variant::INTEGER
                        || (value != group.i_val()
                            && (value < 0 || value > 255))
                        || !setInteger(index, value))
                        return false;
                    sawColor[rowIndex] = true;
                } else if (group.code() == 283) {
                    if (sawBackground[rowIndex]
                        || group.type() != DRW_Variant::INTEGER
                        || (group.i_val() != 0 && group.i_val() != 1)
                        || !setInteger(index,
                            row.m_hasBackgroundColor ? 1 : 0))
                        return false;
                    sawBackground[rowIndex] = true;
                } else if (group.code() == 90 || group.code() == 91) {
                    const bool isDataType = group.code() == 90;
                    std::array<bool, 3>& seen = isDataType
                        ? sawDataType : sawUnitType;
                    const int value = isDataType
                        ? row.m_valueDataType : row.m_valueUnitType;
                    const DRW::Version sourceVersion = raw.m_version;
                    if (seen[rowIndex]
                        || group.type() != DRW_Variant::INTEGER
                        || (isDataType
                            ? !tableStyleValueDataTypeValid(
                                  value, sourceVersion)
                            : !tableStyleValueUnitTypeValid(
                                  value, sourceVersion))
                        || !setInteger(index, value))
                        return false;
                    seen[rowIndex] = true;
                } else if (group.code() >= 274 && group.code() <= 279) {
                    const std::size_t borderIndex =
                        static_cast<std::size_t>(group.code() - 274);
                    const int value = row.m_borders[borderIndex].m_lineWeight;
                    if (sawLineWeight[rowIndex][borderIndex]
                        || group.type() != DRW_Variant::INTEGER
                        || (value != group.i_val()
                            && (value < std::numeric_limits<std::int16_t>::min()
                                || value > std::numeric_limits<std::int16_t>::max()))
                        || !setInteger(index, value))
                        return false;
                    sawLineWeight[rowIndex][borderIndex] = true;
                } else if (group.code() >= 284 && group.code() <= 289) {
                    const std::size_t borderIndex =
                        static_cast<std::size_t>(group.code() - 284);
                    const int value = row.m_borders[borderIndex].m_visible;
                    if (sawVisibility[rowIndex][borderIndex]
                        || group.type() != DRW_Variant::INTEGER
                        || (value != 0 && value != 1)
                        || !setInteger(index, value))
                        return false;
                    sawVisibility[rowIndex][borderIndex] = true;
                } else if (group.code() >= 64 && group.code() <= 69) {
                    const std::size_t borderIndex =
                        static_cast<std::size_t>(group.code() - 64);
                    const int value = row.m_borders[borderIndex].m_color;
                    if (sawBorderColor[rowIndex][borderIndex]
                        || group.type() != DRW_Variant::INTEGER
                        || (value != group.i_val()
                            && (value < 0 || value > 255))
                        || !setInteger(index, value))
                        return false;
                    sawBorderColor[rowIndex][borderIndex] = true;
                }
            }
        }
        const auto allRowsHave = [](const std::array<bool, 3>& fields) {
            return std::all_of(fields.begin(), fields.end(),
                [](bool seen) { return seen; });
        };
        if (currentRow != style.m_rowStyles.size()
            || !allRowsHave(sawTextHeight)
            || !allRowsHave(sawTextAlignment)
            || !allRowsHave(sawTextColor)
            || !allRowsHave(sawFillColor)
            || !allRowsHave(sawBackground))
            return false;
        for (std::size_t rowIndex = 0;
             rowIndex < style.m_rowStyles.size(); ++rowIndex) {
            const DRW_TableStyleRowStyle& row = style.m_rowStyles[rowIndex];
            for (std::size_t borderIndex = 0;
                 borderIndex < row.m_borders.size(); ++borderIndex) {
                const DRW_TableStyleBorder& border =
                    row.m_borders[borderIndex];
                // Border fields are optional in the DXF row grammar. An
                // absent field projects to the model's zero default; permit
                // edits to present slots only, and refuse an edit that would
                // otherwise be silently dropped for an absent slot.
                if ((!sawLineWeight[rowIndex][borderIndex]
                        && border.m_lineWeight != 0)
                    || (!sawVisibility[rowIndex][borderIndex]
                        && border.m_visible != 0)
                    || (!sawBorderColor[rowIndex][borderIndex]
                        && border.m_color != 0))
                    return false;
            }
            if (sawDataType[rowIndex] != sawUnitType[rowIndex]
                || (!sawDataType[rowIndex]
                    && (row.m_valueDataType != 0
                        || row.m_valueUnitType != 0)))
                return false;
        }
    }
    return true;
}

// Detail/section view-style DXF groups carry scalar color values only. C0/C1/C3
// and NONE have direct group-62 projections; RGB, optional strings,
// reserved-index data, and other source methods must not be collapsed to ACI.
bool viewStyleCmcProjectsToDxfAci(
        const DRW_DwgCmcColorMetadata& source, int scalar) noexcept {
    if (!source.present) {
        return source.method == 0u && source.flags == 0u
            && source.rawIndex == 0u && source.rgb24 == -1 && !source.hasRgb
            && source.colorName.empty() && source.bookName.empty();
    }
    if (source.rawIndex != 0u || source.flags != 0u || source.hasRgb
        || source.rgb24 != -1 || !source.colorName.empty()
        || !source.bookName.empty())
        return false;
    switch (source.method) {
    case 0xC0u: // ByLayer
        return scalar == 256;
    case 0xC1u: // ByBlock
        return scalar == 0;
    case 0xC3u: // Indexed color
        return scalar >= 1 && scalar <= 255;
    case 0xC8u: // NONE uses DXF's 257 sentinel; DWG's scalar fallback is 256.
        return scalar == 256;
    default:
        return false;
    }
}

int viewStyleDxfAciValue(const DRW_DwgCmcColorMetadata& source,
                         int scalar) noexcept {
    return source.present && source.method == 0xC8u ? 257 : scalar;
}

bool insertRawDxfGroup(DRW_RawDxfObject& raw,
                       const std::string& subclassName,
                       int styleGroup, const DRW_Variant& value,
                       const UTF8STRING& rawLexeme) {
    if (value.code() < 1 || value.code() > 1071
        || value.code() == 71 || value.code() == 100
        || styleGroup < 1 || styleGroup > 4
        || raw.groups.size() > DRW::kMaxDxfApplicationGroupPairs - 2u
        || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size()))
        return false;

    std::size_t classBegin = raw.groups.size();
    std::size_t classEnd = raw.groups.size();
    for (std::size_t index = 0; index < raw.groups.size(); ++index) {
        const DRW_Variant& group = raw.groups[index];
        if (group.code() != 100 || group.type() != DRW_Variant::STRING
            || group.c_str() == nullptr)
            continue;
        if (classBegin != raw.groups.size()) {
            classEnd = index;
            break;
        }
        if (group.c_str() == subclassName)
            classBegin = index + 1u;
    }
    if (classBegin == raw.groups.size())
        return false;

    std::size_t lastTargetMarker = raw.groups.size();
    std::size_t nextHigherMarker = classEnd;
    for (std::size_t index = classBegin; index < classEnd; ++index) {
        const DRW_Variant& group = raw.groups[index];
        if (group.code() != 71)
            continue;
        if (group.type() != DRW_Variant::INTEGER)
            return false;
        const int current = group.i_val();
        if (current == styleGroup)
            lastTargetMarker = index;
        else if (current > styleGroup && nextHigherMarker == classEnd)
            nextHigherMarker = index;
    }

    std::size_t insertAt = nextHigherMarker;
    std::vector<DRW_Variant> inserted;
    std::vector<UTF8STRING> insertedRawValues;
    const bool hasAsciiLexemes = raw.hasRawValues
        && std::any_of(raw.rawValues.begin(), raw.rawValues.end(),
            [](const UTF8STRING& text) { return !text.empty(); });
    if (lastTargetMarker != raw.groups.size()) {
        insertAt = classEnd;
        for (std::size_t index = lastTargetMarker + 1u; index < classEnd;
             ++index) {
            if (raw.groups[index].code() == 71) {
                insertAt = index;
                break;
            }
        }
        inserted.push_back(value);
        if (raw.hasRawValues)
            insertedRawValues.emplace_back(
                hasAsciiLexemes ? rawLexeme : UTF8STRING());
    } else {
        inserted.emplace_back(71, static_cast<std::int32_t>(styleGroup));
        inserted.push_back(value);
        if (raw.hasRawValues) {
            insertedRawValues.emplace_back(hasAsciiLexemes
                ? std::to_string(styleGroup) : UTF8STRING());
            insertedRawValues.emplace_back(
                hasAsciiLexemes ? rawLexeme : UTF8STRING());
        }
    }
    const auto position = raw.groups.begin()
        + static_cast<std::ptrdiff_t>(insertAt);
    raw.groups.insert(position, inserted.begin(), inserted.end());
    if (raw.hasRawValues) {
        const auto rawPosition = raw.rawValues.begin()
            + static_cast<std::ptrdiff_t>(insertAt);
        raw.rawValues.insert(rawPosition, insertedRawValues.begin(),
                             insertedRawValues.end());
        if (raw.rawValues.size() != raw.groups.size())
            return false;
    }
    return raw.groups.size() <= DRW::kMaxDxfApplicationGroupPairs;
}
}
