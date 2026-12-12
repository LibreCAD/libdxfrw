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
}
