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
bool dx_iface::finalizeDwgLineTypeControlOutput() const noexcept {
    if (!m_dwgLtypeControlOutputRequired)
        return true;
    const bool completeControl = cData != nullptr
        && cData->hasCompleteDwgLineTypeControlMembership();
    const bool selectedDependencySubset = cData != nullptr
        && cData->hasBoundedDwgLinetypeDependencySubset();
    if (cData == nullptr || dxfW == nullptr
        || !m_dwgLtypeControlOutputInspected
        || (!completeControl && !selectedDependencySubset)
        || m_dwgLtypeControlOutputBindings.size() != cData->lineTypes.size()
        || m_dwgLtypeControlOutputBindingIndex.size()
            != m_dwgLtypeControlOutputBindings.size()
        || !m_dwgLayerOutputInspected
        || m_dwgLayerOutputBindings.size() != cData->layers.size()
        || m_dwgLayerOutputBindingIndex.size()
            != m_dwgLayerOutputBindings.size())
        return false;
    try {
        std::size_t index = 0u;
        for (const DRW_LType& lineType : cData->lineTypes) {
            const std::size_t bindingPosition = index++;
            const DwgLtypeOutputBinding& binding =
                m_dwgLtypeControlOutputBindings[bindingPosition];
            const auto indexed =
                m_dwgLtypeControlOutputBindingIndex.find(lineType.handle);
            if (binding.sourceHandle != lineType.handle
                || indexed == m_dwgLtypeControlOutputBindingIndex.end()
                || indexed->second != bindingPosition
                || binding.sourceName != lineType.name
                || binding.emittedHandle == 0u
                || binding.emittedHandle == DRW::NoHandle
                || dxfW->dxfWriteSourceLinetypeTargetHandle(lineType.handle)
                    != binding.emittedHandle)
                return false;
            if (sameAsciiName(lineType.name, "BYBLOCK")) {
                if (binding.outputName != "ByBlock") return false;
            } else if (sameAsciiName(lineType.name, "BYLAYER")) {
                if (binding.outputName != "ByLayer") return false;
            } else if (sameAsciiName(lineType.name, "CONTINUOUS")) {
                if (binding.outputName != "Continuous") return false;
            } else if (binding.outputName != lineType.name) {
                return false;
            }
        }
        index = 0u;
        for (const DRW_Layer& layer : cData->layers) {
            const std::size_t bindingPosition = index++;
            const DwgLayerOutputBinding& binding =
                m_dwgLayerOutputBindings[bindingPosition];
            const auto indexed =
                m_dwgLayerOutputBindingIndex.find(layer.handle);
            if (binding.sourceHandle != layer.handle
                || indexed == m_dwgLayerOutputBindingIndex.end()
                || indexed->second != bindingPosition
                || binding.sourceName != layer.name
                || binding.emittedHandle == 0u
                || binding.emittedHandle == DRW::NoHandle
                || !sameAsciiName(binding.outputName, binding.sourceName)
                || dxfW->dxfWriteEmittedSourceTableHandle(layer.handle)
                    != binding.emittedHandle)
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasClosedDwgLinetypeReference(
        std::uint32_t sourceHandle, const std::string& name,
        bool allowImplicit) const noexcept {
    if (!m_dwgLtypeControlOutputRequired)
        return true;
    if (cData == nullptr || dxfW == nullptr
        || cData->sourceFormat != dx_source_format::DWG
        || name.empty())
        return false;

    if (sourceHandle == 0u) {
        if (!allowImplicit)
            return false;
        if (cData->sourceVersion < DRW::AC1015) {
            if (!sameAsciiName(name, "BYLAYER"))
                return false;
        } else if (!sameAsciiName(name, "BYLAYER")
                   && !sameAsciiName(name, "BYBLOCK")
                   && !sameAsciiName(name, "CONTINUOUS")) {
            return false;
        }
        return true;
    }

    if (sourceHandle == DRW::NoHandle)
        return false;
    const auto found =
        m_dwgLtypeControlOutputBindingIndex.find(sourceHandle);
    if (found == m_dwgLtypeControlOutputBindingIndex.end()
        || found->second >= m_dwgLtypeControlOutputBindings.size())
        return false;
    const DwgLtypeOutputBinding& binding =
        m_dwgLtypeControlOutputBindings[found->second];
    if (binding.sourceHandle != sourceHandle
        || binding.sourceName != name
        || binding.emittedHandle == 0u
        || binding.emittedHandle == DRW::NoHandle
        || dxfW->dxfWriteSourceLinetypeTargetHandle(sourceHandle)
            != binding.emittedHandle)
        return false;
    const bool builtin = sameAsciiName(binding.sourceName, "BYBLOCK")
        || sameAsciiName(binding.sourceName, "BYLAYER")
        || sameAsciiName(binding.sourceName, "CONTINUOUS");
    if (builtin)
        return sameAsciiName(binding.outputName, name);
    return binding.outputName == name;
}

bool dx_iface::hasClosedDwgLayerLinetypeReference(
        const DRW_Layer& layer) const noexcept {
    if (m_dwgLtypeControlOutputRequired
        && (layer.lTypeH.ref64 != layer.lTypeH.ref
            || layer.lTypeH.rawCode != DRW::DwgHardPointer))
        return false;
    return hasClosedDwgLinetypeReference(layer.lTypeH.ref, layer.lineType,
                                         false);
}

bool dx_iface::hasClosedDwgEntityLayerReferenceTree(
        const DRW_Entity* entity) const noexcept {
    if (!m_dwgLtypeControlOutputRequired)
        return true;
    if (entity == nullptr || cData == nullptr || dxfW == nullptr
        || cData->sourceFormat != dx_source_format::DWG
        || !m_dwgLayerOutputInspected || entity->layer.empty())
        return false;

    const std::uint32_t sourceHandle = entity->dwgLayerHandle();
    if (sourceHandle == 0u || sourceHandle == DRW::NoHandle
        || entity->dwgLayerHandle64() != sourceHandle
        || entity->dwgLayerHandleRole() != DRW::DwgHardPointer)
        return false;
    const auto found = m_dwgLayerOutputBindingIndex.find(sourceHandle);
    if (found == m_dwgLayerOutputBindingIndex.end()
        || found->second >= m_dwgLayerOutputBindings.size())
        return false;
    const DwgLayerOutputBinding& binding =
        m_dwgLayerOutputBindings[found->second];
    // BLOCKS can be serialized before TABLES have published their source
    // handle bindings. The immutable source binding is sufficient here;
    // finalizeDwgLineTypeControlOutput verifies the actual emitted LAYER and
    // remapped handle after all output sections have been staged.
    if (binding.sourceHandle != sourceHandle
        || binding.sourceName != entity->layer
        || binding.emittedHandle == 0u
        || binding.emittedHandle == DRW::NoHandle
        || !sameAsciiName(binding.outputName, binding.sourceName))
        return false;

    if (const auto* polyline = dynamic_cast<const DRW_Polyline*>(entity)) {
        for (const auto& vertex : polyline->vertlist)
            if (vertex
                && !hasClosedDwgEntityLayerReferenceTree(vertex.get()))
                return false;
        if (polyline->seqEndEntity
            && !hasClosedDwgEntityLayerReferenceTree(
                polyline->seqEndEntity.get()))
            return false;
    }
    if (const auto* insert = dynamic_cast<const DRW_Insert*>(entity)) {
        for (const auto& attribute : insert->attlist)
            if (attribute
                && !hasClosedDwgEntityLayerReferenceTree(attribute.get()))
                return false;
        if (insert->seqEndEntity
            && !hasClosedDwgEntityLayerReferenceTree(
                insert->seqEndEntity.get()))
            return false;
    }
    return true;
}

bool dx_iface::hasClosedDwgEntityLinetypeReferenceTree(
        const DRW_Entity* entity) const noexcept {
    if (!m_dwgLtypeControlOutputRequired)
        return true;
    if (entity == nullptr
        || !hasClosedDwgLinetypeReference(entity->dwgLinetypeHandle(),
                                          entity->lineType, true))
        return false;

    if (const auto* polyline = dynamic_cast<const DRW_Polyline*>(entity)) {
        for (const auto& vertex : polyline->vertlist)
            if (vertex
                && !hasClosedDwgEntityLinetypeReferenceTree(vertex.get()))
                return false;
        if (polyline->seqEndEntity
            && !hasClosedDwgEntityLinetypeReferenceTree(
                polyline->seqEndEntity.get()))
            return false;
    }
    if (const auto* insert = dynamic_cast<const DRW_Insert*>(entity)) {
        for (const auto& attribute : insert->attlist)
            if (attribute
                && !hasClosedDwgEntityLinetypeReferenceTree(
                    attribute.get()))
                return false;
        if (insert->seqEndEntity
            && !hasClosedDwgEntityLinetypeReferenceTree(
                insert->seqEndEntity.get()))
            return false;
    }
    return true;
}

dx_iface::TableSourceReport dx_iface::tableSourceReport(const dx_data& data) noexcept {
    TableSourceReport report;
    const auto& source = data.m_tableDxfSource;
    report.generation = source.generation;
    report.tables = source.tables.size();
    report.contents = source.contents.size();
    report.geometries = source.geometries.size();
    report.dictionaryCandidates = source.dictionaries.size();
    report.tableWrappers = source.xrecords.size();
    report.records = source.records;
    report.groups = source.groups;
    report.retainedBytes = source.bytes;
    report.contentProofSlots = source.contentProofWork;
    if (source.contextFailed) { report.state = TableSourceState::ContextMismatch; return report; }
    if (source.generation == 0u) return report;
    if (!source.closed) { report.state = TableSourceState::Reading; return report; }
    if (source.failed) { report.state = TableSourceState::CaptureFailed; return report; }
    if (source.contentPayloadMismatch) { report.state = TableSourceState::RawTypedMismatch; return report; }
    if (data.sourceFormat != dx_source_format::DXF) return report;
    if (!source.successful) { report.state = TableSourceState::ImportFailed; return report; }
    if (source.generation != data.importGeneration || source.generation != 1u
        || source.reader || source.version != data.sourceVersion
        || source.version != data.dxfReadOutcome.sourceVersion
        || !data.dxfReadOutcome.readReturned || data.dxfReadOutcome.readThrew
        || !data.dxfReadOutcome.operationSucceeded || data.dxfReadOutcome.error != DRW::BAD_NONE) {
        report.state = TableSourceState::ContextMismatch; return report;
    }
    if (source.records == 0u) return report;
    report.state = TableSourceState::InvalidGraph;
    const auto work = [&report, &source](std::size_t count) {
        if (report.examinedSlots > source.maxWork || count > source.maxWork - report.examinedSlots) {
            report.state = TableSourceState::WorkLimit; return false;
        }
        report.examinedSlots += count;
        return true;
    };
    // Precharge every retained raw slot, including the uninspected body. No
    // unbounded scan or graph allocation precedes the structural verdict.
    if (!work(source.groups) || !work(source.records)) return report;
    if (source.contentReferences.size()!=source.contents.size()) return report;
    for (const auto& item : source.contentReferences) {
        if (!work(item.second.size())) return report;
        ++report.contentRawMatches;
        for (const auto& reference : item.second) {
            const auto kind=static_cast<std::size_t>(reference.kind);
            if (kind>=report.contentReferenceSlots.size()) return report;
            ++report.contentReferenceSlots[kind];
            if (reference.kind==dxfTableContent::ReferenceKind::UnknownGeometry && reference.value!=0u)
                ++report.nonnullUnknownContentReferences;
        }
    }
    if (source.version < DRW::AC1021 || source.version > DRW::AC1032) {
        report.state = TableSourceState::UnsupportedProfile; return report;
    }
    const auto uniqueFamily = [&source](std::uint32_t handle) {
        return handle != 0u && source.tables.count(handle) + source.contents.count(handle)
            + source.geometries.count(handle) + source.dictionaries.count(handle)
            + source.xrecords.count(handle) == 1u;
    };
    const auto headerMatches = [&source](const DRW_RawDxfObject& raw,
                                         std::uint32_t handle, std::uint32_t owner) {
        if (raw.m_version != source.version || raw.handle != handle || raw.parentHandle != owner
            || raw.groups.size() != raw.rawValues.size()) return false;
        unsigned selves = 0u, owners = 0u, depth = 0u;
        for (const auto& group : raw.groups) {
            if (group.code() == 100 && depth == 0u) break;
            if (group.code() == 102) {
                if (group.type() != DRW_Variant::STRING || !group.content.s) return false;
                const auto& text = *group.content.s;
                if (!text.empty() && text.front() == '{') ++depth;
                else if (text == "}" && depth != 0u) --depth;
                else return false;
            } else if (depth == 0u && (group.code() == 5 || group.code() == 330)) {
                if (group.type() != DRW_Variant::STRING || !group.content.s) return false;
                const auto& text = *group.content.s;
                std::uint32_t value = 0u;
                const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value, 16);
                if (text.empty() || parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size()) return false;
                if (group.code() == 5) { if (++selves != 1u || value != handle) return false; }
                else if (++owners != 1u || value != owner) return false;
            }
        }
        return selves == 1u && owners == 1u && depth == 0u;
    };
    const auto rawMatches = [&source, &headerMatches](const DRW_TableEntry& typed,
                                                     std::string_view type, std::string_view alias) {
        const auto raw = source.rawObjects.find(typed.handle);
        return raw != source.rawObjects.end()
            && (asciiIdentifierEquals(raw->second.name, type)
                || asciiIdentifierEquals(raw->second.name, alias))
            && headerMatches(raw->second, typed.handle, typed.parentHandle);
    };
    if (source.tables.empty() || source.contents.size() != source.tables.size()
        || source.geometries.size() != source.tables.size()
        || source.dictionaries.size() < source.tables.size()
        || source.xrecords.size() != source.tables.size()
        || source.rawObjects.size() != source.contents.size() + source.geometries.size()
            + source.dictionaries.size() + source.xrecords.size()) return report;
    for (const auto& item : source.tables) {
        if (!work(32u)) return report;
        const auto& table = item.second.typed;
        if (!uniqueFamily(table.handle) || !headerMatches(item.second.raw, table.handle, table.parentHandle)
            || !(asciiIdentifierEquals(item.second.raw.name, "ACAD_TABLE")
                 || asciiIdentifierEquals(item.second.raw.name, "TABLE"))) return report;
        if (table.parentHandle == 0u || source.tables.count(table.parentHandle)
            || source.contents.count(table.parentHandle) || source.geometries.count(table.parentHandle)
            || source.dictionaries.count(table.parentHandle) || source.xrecords.count(table.parentHandle)) return report;
        const auto dictionary = source.dictionaries.find(table.xDictHandle);
        if (dictionary == source.dictionaries.end()) return report;
        const auto& dict = dictionary->second;
        if (!uniqueFamily(dict.handle) || dict.parentHandle != table.handle
            || !rawMatches(dict, "DICTIONARY", "DICTIONARY")
            || !dict.hasCompleteDxfEntries()) return report;
        if (dict.m_entries.size() != 1u) {
            report.state = TableSourceState::UnsupportedProfile; return report;
        }
        const auto& edge = dict.m_entries.front();
        if (edge.m_name != "ACAD_XREC_ROUNDTRIP"
            || edge.m_dxfHandleCode != DRW_Dictionary::Entry::DxfHandleCode::HardOwner) return report;
        const auto wrapper = source.xrecords.find(edge.m_handle);
        if (wrapper == source.xrecords.end()) return report;
        const auto& xrecord = wrapper->second;
        if (!uniqueFamily(xrecord.handle) || xrecord.parentHandle != dict.handle
            || !rawMatches(xrecord, "XRECORD", "XRECORD")
            || !xrecord.hasExactDxfCoordinateTuples()) return report;
        const auto& values = xrecord.m_dataEntries;
        if (!work(values.size())) return report;
        if (values.size() != 8u) {
            report.state = TableSourceState::UnsupportedProfile; return report;
        }
        constexpr int codes[] = {102, 360, 70, 90, 10, 90, 90, 361};
        const DRW_Variant::TYPE types[] = {
            DRW_Variant::STRING, DRW_Variant::INTEGER64, DRW_Variant::INTEGER,
            DRW_Variant::INTEGER, DRW_Variant::COORD, DRW_Variant::INTEGER,
            DRW_Variant::INTEGER, DRW_Variant::INTEGER64};
        for (std::size_t index = 0u; index < values.size(); ++index)
            if (values[index].code() != codes[index] || values[index].type() != types[index]) return report;
        if (!values[0].content.s || *values[0].content.s != "ACAD_ROUNDTRIP_2008_TABLE_ENTITY"
            || values[1].i64_val() <= 0 || values[7].i64_val() <= 0
            || static_cast<std::uint64_t>(values[1].i64_val()) > UINT32_MAX
            || static_cast<std::uint64_t>(values[7].i64_val()) > UINT32_MAX) return report;
        const auto* point = values[4].coord();
        if (!point || !std::isfinite(point->x) || !std::isfinite(point->y) || !std::isfinite(point->z)) return report;
        const auto content = source.contents.find(static_cast<std::uint32_t>(values[1].i64_val()));
        const auto geometry = source.geometries.find(static_cast<std::uint32_t>(values[7].i64_val()));
        if (content == source.contents.end() || geometry == source.geometries.end()) return report;
        const auto& c = content->second;
        const auto& g = geometry->second;
        if (!uniqueFamily(c.handle) || !uniqueFamily(g.handle)
            || c.parentHandle != xrecord.handle || g.parentHandle != xrecord.handle
            || !rawMatches(c, "TABLECONTENT", "ACDBTABLECONTENT")
            || !rawMatches(g, "TABLEGEOMETRY", "ACDBTABLEGEOMETRY")
            || !c.m_parseComplete || !c.m_dxfMetadata) return report;
        if (!table.attlist.empty() || table.seqEndEntity || !table.m_hasSemanticContent) {
            report.state = TableSourceState::UnsupportedProfile; return report;
        }
        const auto rows = c.m_content.m_rows.size(), columns = c.m_content.m_columns.size();
        if (!work(rows) || !work(table.m_content.m_rows.size())) return report;
        if (rows == 0u || columns == 0u || rows > DRW_TableGeometry::kMaxCells / columns
            || table.m_content.m_rows.size() != rows || table.m_content.m_columns.size() != columns
            || g.m_rowCount < 0 || static_cast<std::size_t>(g.m_rowCount) != rows
            || g.m_columnCount < 0 || static_cast<std::size_t>(g.m_columnCount) != columns
            || g.m_cellCount < 0 || static_cast<std::size_t>(g.m_cellCount) != rows * columns
            || g.m_cells.size() != rows * columns) return report;
        for (const auto& row : c.m_content.m_rows) if (row.m_cells.size() != columns) return report;
        for (const auto& row : table.m_content.m_rows) if (row.m_cells.size() != columns) return report;
        ++report.compounds;
    }
    // Other entity families use the same dictionary key with a different
    // XRECORD marker. Their candidates are not table compounds. Conversely,
    // an extra candidate owned by a captured TABLE cannot be ignored.
    for (const auto& item : source.dictionaries) {
        if (!work(1u)) return report;
        const auto owner = source.tables.find(item.second.parentHandle);
        if (owner != source.tables.end() && owner->second.typed.xDictHandle != item.first) return report;
    }
    report.state = TableSourceState::StructurallyComplete;
    return report;
}

namespace {
bool blockDeliveryRawMatches(const DRW_DxfPhysicalEntitySource&,const DRW_RawDxfObject&,bool) noexcept;
}

dx_iface::EntitiesSourceReport dx_iface::entitiesSourceReport(const dx_data& data) noexcept {
    EntitiesSourceReport report;const auto& s=data.m_tableDxfSource;using S=EntitiesSourceState;
    report.sections=s.entitiesSources.size();report.chargedRecords=s.entitiesRecords;
    report.groups=s.entitiesGroups;report.bytes=s.entitiesBytes;report.work=s.entitiesWork;
    if(s.contextFailed) {report.state=S::ContextMismatch;return report;}
    if(!s.generation)return report;
    if(!s.closed) {report.state=S::Reading;return report;}
    if(data.sourceFormat!=dx_source_format::DXF)return report;
    if(!s.successful) {report.state=S::ImportFailed;return report;}
    if(s.generation!=1u||s.generation!=data.importGeneration||s.reader||s.version!=data.sourceVersion
        ||s.version!=data.dxfReadOutcome.sourceVersion||!data.dxfReadOutcome.readReturned||data.dxfReadOutcome.readThrew
        ||!data.dxfReadOutcome.operationSucceeded||data.dxfReadOutcome.error!=DRW::BAD_NONE) {report.state=S::ContextMismatch;return report;}
    if(s.entitiesCaptureFailed) {report.state=S::CaptureFailed;return report;}
    if(s.entitiesSources.empty())return report;
    for(const auto& scope:s.entitiesSources)if(scope.container!=&data||scope.generation!=s.generation||!scope.containerId
        ||scope.containerId!=data.m_entitiesContainerIdentity.value||!scope.physical
        ||!scope.physical->scopeId||scope.physical->version!=s.version
        ||scope.physical->status!=DRW_DxfEntitiesSource::Status::Complete) {report.state=S::ContextMismatch;return report;}
    report.state=S::TransportComplete;return report;
}

dx_iface::EntitiesDeliveryReport dx_iface::entitiesDeliveryReport(const dx_data& data) noexcept {
    using S=EntitiesDeliveryState;EntitiesDeliveryReport r;const auto& s=data.m_tableDxfSource;
    r.sections=s.entitiesDeliveries.size();r.bytes=s.entitiesDeliveryBytes;r.work=s.entitiesDeliveryWork;
    r.models=s.entitiesDeliveryModels;r.rawBodies=s.entitiesDeliveryRaw;
    const auto physical=entitiesSourceReport(data).state;
    if(physical==EntitiesSourceState::Reading){r.state=S::Reading;return r;}
    if(physical==EntitiesSourceState::ImportFailed){r.state=S::ImportFailed;return r;}
    if(physical==EntitiesSourceState::ContextMismatch){r.state=S::ContextMismatch;return r;}
    if(physical==EntitiesSourceState::CaptureFailed||s.entitiesDeliveryCaptureFailed){r.state=S::CaptureFailed;return r;}
    if(s.entitiesDeliveries.empty())return r;
    if(physical!=EntitiesSourceState::TransportComplete||s.entitiesPending.scope
        ||s.entitiesDeliveries.size()!=s.entitiesSources.size()){r.state=S::ReportMissing;return r;}
    const auto sameOwner=[](const auto& a,const auto& b) noexcept {
        return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);
    };
    for(std::size_t i=0;i<s.entitiesDeliveries.size();++i) {
        const auto& row=s.entitiesDeliveries[i];const auto& c=row.certificate;
        if(!c||row.container!=&data||row.generation!=s.generation||row.section!=i||!row.containerId
            ||row.containerId!=data.m_entitiesContainerIdentity.value||c->containerId!=row.containerId
            ||c->container!=&data||c->generation!=s.generation||c->section!=i
            ||!row.physical||!sameOwner(row.physical,s.entitiesSources[i].physical)||!sameOwner(row.physical,c->physical)
            ||!row.delivery||!sameOwner(row.delivery,c->delivery)||!row.observed||!sameOwner(row.observed,c->observed)
            ||!row.context||!sameOwner(row.context,c->context)||!row.context->captured
            ||row.context->sourceVersion!=s.version||row.context->binary!=row.physical->binary
            ||row.delivery->status!=DRW_DxfEntitiesDeliverySource::Status::Complete
            ||row.delivery->scopeId!=row.physical->scopeId||row.delivery->version!=s.version
            ||row.delivery->binary!=row.physical->binary||row.delivery->events.size()!=row.observed->size()
            ||row.delivery->completedEvents!=row.observed->size()){r.state=S::ContextMismatch;return r;}
        r.dispatches+=row.delivery->dispatches.size();r.events+=row.delivery->events.size();r.valuesObserved+=c->values;
    }
    r.state=S::ObservedTransportComplete;return r;
}

dx_iface::EntitiesCompoundReport dx_iface::entitiesCompoundReport(const dx_data& data) noexcept {
    using S=EntitiesCompoundState;using P=EntitiesCompoundProof::State;
    EntitiesCompoundReport r;const auto& source=data.m_tableDxfSource;
    r.records=source.entitiesCompoundRecords;r.bytes=source.entitiesCompoundBytes;r.work=source.entitiesCompoundWork;
    const auto state=entitiesDeliveryReport(data).state;
    if(state==EntitiesDeliveryState::Reading){r.state=S::Reading;return r;}
    if(state==EntitiesDeliveryState::ImportFailed){r.state=S::ImportFailed;return r;}
    if(state==EntitiesDeliveryState::ContextMismatch){r.state=S::ContextMismatch;return r;}
    if(state!=EntitiesDeliveryState::ObservedTransportComplete){r.state=S::SourceNotReady;return r;}
    if(source.entitiesCompoundCaptureFailed){r.state=S::CaptureFailed;return r;}
    if(source.entitiesCompoundAudits.size()!=source.entitiesDeliveries.size()
        ||source.entitiesCompoundOwners.size()!=source.entitiesCompoundAudits.size()){r.state=S::NotCaptured;return r;}
    const auto same=[](const auto& a,const auto& b){return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
    for(std::size_t section=0;section<source.entitiesCompoundAudits.size();++section) {
        const auto& audit=source.entitiesCompoundAudits[section];const auto& row=source.entitiesDeliveries[section];
        if(!audit||!same(audit,source.entitiesCompoundOwners[section])||audit->container!=&data||audit->containerId!=data.m_entitiesContainerIdentity.value||audit->generation!=source.generation
            ||audit->section!=section||!same(audit->physical,row.physical)||!same(audit->delivery,row.delivery)
            ||!same(audit->observed,row.observed)||!same(audit->context,row.context)){r.state=S::ContextMismatch;return r;}
        ++r.sections;r.dispatches+=audit->proofs.size();
        for(const auto& proof:audit->proofs) {
            if(proof.attributeDefinition&&!attdefPinsCurrent(data,proof.attdef)){r.state=S::ContextMismatch;return r;}
            if(proof.table) {
                if(!proof.table->source||!proof.table->source->model){r.state=S::ContextMismatch;return r;}
                const auto table=source.tableBodies.find(proof.table->source->model->handle);
                if(table==source.tableBodies.end()||!same(proof.table,table->second)
                    ||(proof.state==P::Matched&&!hasMatchedTableSource(data,proof.table))){r.state=S::ContextMismatch;return r;}
            }
            if(!proof.compound) {
                if(proof.state==P::Raw)++r.raw;else if(proof.state==P::NoCallback)++r.noCallback;else ++r.otherPrimaries;
                continue;
            }
            ++r.compounds;if(proof.modeledMatched)++r.modeledMatched;if(proof.profilesMatched)++r.profilesMatched;
            if(proof.state==P::Matched)++r.matched;
            else {if(r.compounds-r.matched==1u){r.firstSection=section;r.firstDispatch=proof.dispatch;r.firstRecord=proof.failedRecord;}
                if(proof.state==P::ModelUnavailable)++r.unavailable;}
        }
    }
    r.state=!r.compounds?S::NoCompounds:r.compounds==r.matched?S::ProofsReady:S::Unqualified;return r;
}

dx_iface::EntitiesPrimaryReport dx_iface::entitiesPrimaryReport(const dx_data& data) noexcept {
    using S=EntitiesPrimaryState;using C=EntitiesCompoundState;using P=EntitiesCompoundProof::State;
    EntitiesPrimaryReport r;const auto transport=entitiesCompoundReport(data);
    r.sections=transport.sections;r.dispatches=transport.dispatches;r.records=transport.records;r.bytes=transport.bytes;r.work=transport.work;
    // The compound query validates the same immutable audit/context owners.
    // A compound's body refusal is not a POINT/LINE body refusal, or vice versa.
    switch(transport.state) {
    case C::NotCaptured:return r;
    case C::Reading:r.state=S::Reading;return r;
    case C::ImportFailed:r.state=S::ImportFailed;return r;
    case C::SourceNotReady:r.state=S::SourceNotReady;return r;
    case C::CaptureFailed:r.state=S::CaptureFailed;return r;
    case C::ContextMismatch:r.state=S::ContextMismatch;return r;
    case C::NoCompounds:case C::ProofsReady:case C::Unqualified:break;
    }
    for(std::size_t section=0;section<data.m_tableDxfSource.entitiesCompoundAudits.size();++section) {
        const auto& audit=*data.m_tableDxfSource.entitiesCompoundAudits[section];
        for(const auto& proof:audit.proofs)if(proof.primary) {
            ++r.primaries;if(proof.modeledMatched)++r.modeledMatched;if(proof.profilesMatched)++r.profilesMatched;
            if(proof.state==P::Matched)++r.matched;
            else {
                if(r.primaries-r.matched==1u){r.firstSection=section;r.firstDispatch=proof.dispatch;r.firstRecord=proof.failedRecord;}
                if(proof.state==P::ModelUnavailable)++r.unavailable;
            }
        }
    }
    r.state=!r.primaries?S::NoPrimaries:r.primaries==r.matched?S::ProofsReady:S::Unqualified;return r;
}

dx_iface::LayoutSourceReport dx_iface::layoutSourceReport(const dx_data& data) noexcept {
    using S=LayoutSourceState;using A=dx_data::TableDxfSourceCapture::LayoutAudit;LayoutSourceReport r;const auto& s=data.m_tableDxfSource;
    r.records=s.layoutRecords;r.groups=s.layoutGroups;r.bytes=s.layoutBytes;r.work=s.layoutWork;
    if(!s.generation||data.sourceFormat!=dx_source_format::DXF)return r;
    if(!s.closed){r.state=S::Reading;return r;}
    if(!s.successful){r.state=S::ImportFailed;return r;}
    if(s.contextFailed||s.generation!=1u||s.generation!=data.importGeneration||s.reader||s.entitiesReadInput
        ||data.sourceFormat!=dx_source_format::DXF||data.dxfReadOutcome.readThrew||!data.dxfReadOutcome.operationSucceeded){r.state=S::ContextMismatch;return r;}
    if(s.failed||s.layoutCaptureFailed||s.layoutPendingHandle||s.layoutPendingModel){r.state=S::CaptureFailed;return r;}
    if(s.layoutInputs.empty())return r;
    if(s.layoutAudits.size()!=s.layoutInputs.size()||s.layoutAuditOwners.size()!=s.layoutInputs.size()){r.state=S::CaptureFailed;return r;}
    const auto same=[](const auto& a,const auto& b){return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
    for(const auto& row:s.layoutAudits) {
        const auto& a=row.second;const auto input=s.layoutInputs.find(row.first);
        if(!a||input==s.layoutInputs.end()||a->index>=s.layoutAuditOwners.size()||!same(a,s.layoutAuditOwners[a->index])
            ||!a->input||!same(a->input,input->second.input)||a->input->container!=&data||a->input->generation!=s.generation
            ||!a->input->containerId||a->input->containerId!=data.m_entitiesContainerIdentity.value||!a->input->model||!a->input->raw||!a->input->context
            ||a->input->model->handle!=row.first||a->input->raw->handle!=row.first||a->input->context->sourceVersion!=s.version){r.state=S::ContextMismatch;return r;}
        if(input->second.pair==dx_data::TableDxfSourceCapture::LayoutPair::Matched)++r.paired;
        if (a->modeledMatched)
          ++r.modeledMatched;
        if (a->profilesMatched)
          ++r.profilesMatched;
        if(a->state==A::State::Matched)++r.matched;else if(!r.firstHandle)r.firstHandle=row.first;
    }
    r.state=r.matched==s.layoutInputs.size()?S::ProofsReady:S::Unqualified;return r;
}

dx_iface::BlockRoleReport dx_iface::blockRoleReport(const dx_data& data) noexcept {
    using S=BlockRoleState;using A=dx_data::TableDxfSourceCapture::BlockRoleAudit;using R=A::Reason;
    BlockRoleReport r;const auto& s=data.m_tableDxfSource;r.bytes=s.blockRoleBytes;r.work=s.blockRoleWork;
    if(!s.generation||data.sourceFormat!=dx_source_format::DXF)return r;
    if(!s.closed){r.state=S::Reading;return r;}if(!s.successful){r.state=S::ImportFailed;return r;}
    if(s.contextFailed||s.generation!=1u||s.generation!=data.importGeneration||s.reader||s.entitiesReadInput){r.state=S::ContextMismatch;return r;}
    if(s.blockRoleCaptureFailed){r.state=S::CaptureFailed;return r;}const auto& a=s.blockRoleAudit;if(!a)return r;
    const auto same=[](const auto& x,const auto& y){return x.get()==y.get()&&!x.owner_before(y)&&!y.owner_before(x);};
    const auto graph=layoutRoleReport(data);const auto origins=blockOriginReport(data);const auto identity=identitySourceReport(data);
    if(!same(a,s.blockRoleOwner)||a->container!=&data||a->generation!=s.generation||a->containerId!=data.m_entitiesContainerIdentity.value
        ||!same(a->identity,s.identityInput)||!same(a->identities,s.identityAudit)||!same(a->graph,s.layoutRoleAudit)
        ||graph.state==LayoutRoleState::ContextMismatch||origins.state==BlockOriginState::ContextMismatch||identity.state==IdentitySourceState::ContextMismatch
        ||a->published!=s.blockOriginAudits.size()){r.state=S::ContextMismatch;return r;}
    for(const auto& scope:a->scopes)if(scope.origin) {
        const auto found=s.blockSources.find(scope.handle);const auto origin=s.blockOriginAudits.find(scope.handle);
        if(found==s.blockSources.end()||origin==s.blockOriginAudits.end()||!same(scope.origin,origin->second)||!same(scope.membership,found->second.membership)) {r.state=S::ContextMismatch;return r;}
        if(scope.record){const auto record=s.structuralAudits.find(scope.block);if(record==s.structuralAudits.end()||!same(scope.record,record->second)){r.state=S::ContextMismatch;return r;}}
        for(const auto& body:scope.bodies) {
            const auto p=found->second.compoundBodies.find(body.first),owner=found->second.compoundBodyOwners.find(body.first);
            if(p==found->second.compoundBodies.end()||owner==found->second.compoundBodyOwners.end()||!same(body.second,p->second)||!same(body.second,owner->second)){r.state=S::ContextMismatch;return r;}
            if(body.second->model&&body.second->model->eType==DRW::ATTDEF) {
                if(!attdefPinsCurrent(data,body.second->attdef)){r.state=S::ContextMismatch;return r;}
                if(a->state==S::RolesReady&&!attdefPairReady(data,body.second->attdef,scope.handle)){r.state=S::SourceNotReady;return r;}
            }
        }
        for(const auto& body:scope.tableBodies) {
            const auto at=s.tableBodies.find(body.second->source->model->handle);
            if(at==s.tableBodies.end()||!same(body.second,at->second)||body.second->dispatch!=body.first
                ||!hasMatchedTableSource(data,body.second)){r.state=S::ContextMismatch;return r;}
        }
    }
    r.scopes=a->scopes.size();r.records=a->records;r.published=a->published;r.physicalCensusComplete=a->censusComplete;
    for(const auto& scope:a->scopes)if(scope.reason==R::Matched)++r.qualifiedScopes;
    for(const auto& row:a->rows) {
        if(row.selected){++r.selected;if(row.reason==R::Matched)++r.matched;}
        if(row.endpoint)++r.endpoints;else if(!row.primary)++r.children;
        if (!row.endpoint && row.paper)
          ++r.paper;
        if (!row.endpoint && row.definition)
          ++r.definitions;
        if (row.spacePresent)
          ++r.spacePresent;
        if (row.layoutPresent)
          ++r.layoutPresent;
    }
    if(r.selected>r.records){r.state=S::ContextMismatch;return r;}r.unsupported=r.records-r.selected;
    if(a->state==S::RolesReady&&(identity.state!=IdentitySourceState::NamespaceReady
        ||(!graph.rolesMatched&&graph.state!=LayoutRoleState::NoLayouts)||origins.state==BlockOriginState::CaptureFailed
        ||s.blockMembershipCaptureFailed||s.compoundBodyCaptureFailed)){r.state=S::SourceNotReady;return r;}
    r.state=a->state;r.selectedRolesMatched=r.selected&&r.selected==r.matched&&r.state==S::RolesReady;return r;
}

dx_iface::BlockOriginReport dx_iface::blockOriginReport(const dx_data& data) noexcept {
    using S=BlockOriginState;BlockOriginReport r;const auto& s=data.m_tableDxfSource;
    r.blocks=s.blockSources.size();r.bytes=s.blockOriginBytes;r.work=s.blockOriginWork;
    if(!s.generation||data.sourceFormat!=dx_source_format::DXF)return r;
    if(!s.closed){r.state=S::Reading;return r;}if(!s.successful){r.state=S::ImportFailed;return r;}
    if(s.contextFailed||s.generation!=1u||s.generation!=data.importGeneration||s.reader||s.entitiesReadInput){r.state=S::ContextMismatch;return r;}
    if(s.blockOriginCaptureFailed||s.blockSourceCaptureFailed||s.blockChildrenCaptureFailed||s.blockDeliveryCaptureFailed){r.state=S::CaptureFailed;return r;}
    if(!r.blocks)return r;
    if(s.blockOriginAudits.size()!=r.blocks||s.blockOriginOwners.size()!=r.blocks){r.state=S::CaptureFailed;return r;}
    const auto same=[](const auto& a,const auto& b){return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
    for(const auto& item:s.blockOriginAudits) {
        const auto owner=s.blockOriginOwners.find(item.first);const auto row=s.blockSources.find(item.first);const auto& a=item.second;
        if(!a||owner==s.blockOriginOwners.end()||row==s.blockSources.end()||!same(a,owner->second)||a->container!=&data
            ||a->generation!=s.generation||a->containerId!=data.m_entitiesContainerIdentity.value){r.state=S::ContextMismatch;return r;}
        const auto& b=row->second;
        if(!same(a->original,b.original)||!same(a->effective,b.effective)||!same(a->footer,b.footer)||!same(a->beginRaw,b.beginRaw)||!same(a->endRaw,b.endRaw)
            ||!same(a->children,b.children)||!same(a->delivery,b.delivery)||!same(a->context,b.context)||!same(b.context,b.contextOwner)
            ||!same(a->identity,s.identityInput)||!same(a->identities,s.identityAudit)){r.state=S::ContextMismatch;return r;}
        if (a->publications)
          ++r.publications;
        if (a->bound)
          ++r.bound;
        r.events += a->events;
    }
    const auto identities=identitySourceReport(data).state;
    if(identities==IdentitySourceState::ContextMismatch){r.state=S::ContextMismatch;return r;}
    if(r.bound&&identities!=IdentitySourceState::NamespaceReady){r.state=S::Unqualified;return r;}
    r.state=r.publications!=r.blocks?S::Unqualified:r.bound==r.blocks?S::OriginsBound:S::PublicationsReady;return r;
}

dx_iface::EntitiesRoleReport dx_iface::entitiesRoleReport(const dx_data& data) noexcept {
    using S=EntitiesRoleState;EntitiesRoleReport r;const auto& s=data.m_tableDxfSource;
    r.bytes=s.entitiesRoleBytes;r.work=s.entitiesRoleWork;
    if(!s.generation||data.sourceFormat!=dx_source_format::DXF)return r;
    if(!s.closed){r.state=S::Reading;return r;}if(!s.successful){r.state=S::ImportFailed;return r;}
    if(s.contextFailed||s.generation!=1u||s.generation!=data.importGeneration||s.reader||s.entitiesReadInput){r.state=S::ContextMismatch;return r;}
    if(s.entitiesRoleCaptureFailed){r.state=S::CaptureFailed;return r;}
    const auto& a=s.entitiesRoleAudit;if(!a)return r;
    const auto same=[](const auto& x,const auto& y){return x.get()==y.get()&&!x.owner_before(y)&&!y.owner_before(x);};
    const auto graph=layoutRoleReport(data);const auto bodies=entitiesCompoundReport(data);
    if(!same(a,s.entitiesRoleOwner)||a->container!=&data||a->generation!=s.generation||a->containerId!=data.m_entitiesContainerIdentity.value
        ||!same(a->graph,s.layoutRoleAudit)||graph.state==LayoutRoleState::ContextMismatch||bodies.state==EntitiesCompoundState::ContextMismatch
        ||a->scopes.size()>s.entitiesCompoundAudits.size()){r.state=S::ContextMismatch;return r;}
    for(std::size_t i=0;i<a->scopes.size();++i)if(!same(a->scopes[i],s.entitiesCompoundAudits[i])){r.state=S::ContextMismatch;return r;}
    for(const auto& scope:a->scopes)for(const auto& proof:scope->proofs)if(proof.attributeDefinition) {
        if(!attdefPinsCurrent(data,proof.attdef)){r.state=S::ContextMismatch;return r;}
        if(a->state==S::SelectedRolesReady&&!attdefPairReady(data,proof.attdef,0u)){r.state=S::SourceNotReady;return r;}
    }
    if(a->state!=S::SourceNotReady&&(!graph.rolesMatched||bodies.state==EntitiesCompoundState::CaptureFailed
        ||bodies.state==EntitiesCompoundState::SourceNotReady)){r.state=S::SourceNotReady;return r;}
    r.state=a->state;r.selected=a->selected;r.matched=a->matched;r.unsupported=a->unsupported;
    for(const auto& row:a->rows)if(row.reason==dx_data::TableDxfSourceCapture::EntitiesRoleAudit::Reason::Matched) {
        if(row.primary)++r.primaries;else ++r.children;if(row.paper)++r.paper;else ++r.model;
        if (row.spacePresent)
          ++r.spacePresent;
        if (row.layoutPresent)
          ++r.layoutPresent;
    }
    r.selectedRolesMatched=r.selected&&r.selected==r.matched;return r;
}

dx_iface::LayoutRoleReport dx_iface::layoutRoleReport(const dx_data& data) noexcept {
    using S=LayoutRoleState;LayoutRoleReport r;const auto& s=data.m_tableDxfSource;
    r.bytes=s.layoutRoleBytes;r.work=s.layoutRoleWork;
    if(!s.generation||data.sourceFormat!=dx_source_format::DXF)return r;
    if(!s.closed) {r.state=S::Reading;return r;}
    if(!s.successful) {r.state=S::ImportFailed;return r;}
    if(s.contextFailed||s.generation!=1u||s.generation!=data.importGeneration||s.reader||s.entitiesReadInput) {r.state=S::ContextMismatch;return r;}
    if(s.layoutRoleCaptureFailed) {r.state=S::CaptureFailed;return r;}
    const auto& a=s.layoutRoleAudit;if(!a)return r;
    const auto same=[](const auto& x,const auto& y){return x.get()==y.get()&&!x.owner_before(y)&&!y.owner_before(x);};
    if(!same(a,s.layoutRoleOwner)||a->container!=&data||a->generation!=s.generation||a->containerId!=data.m_entitiesContainerIdentity.value
        ||!same(a->identity,s.identityInput)||!same(a->identities,s.identityAudit)
        ||identitySourceReport(data).state==IdentitySourceState::ContextMismatch
        ||structuralSourceReport(data).state==StructuralSourceState::ContextMismatch
        ||layoutSourceReport(data).state==LayoutSourceState::ContextMismatch) {r.state=S::ContextMismatch;return r;}
    for(const auto& p:a->structural) {
        if(!p||!p->input||!p->input->model) {r.state=S::ContextMismatch;return r;}
        const auto found=s.structuralAudits.find(p->input->model->handle);
        if(found==s.structuralAudits.end()||!same(p,found->second)) {r.state=S::ContextMismatch;return r;}
    }
    for(const auto& p:a->layouts) {
        if(!p||!p->input||!p->input->model) {r.state=S::ContextMismatch;return r;}
        const auto found=s.layoutAudits.find(p->input->model->handle);
        if(found==s.layoutAudits.end()||!same(p,found->second)) {r.state=S::ContextMismatch;return r;}
    }
    if(a->state==S::Matched&&(identitySourceReport(data).state!=IdentitySourceState::NamespaceReady
        ||layoutSourceReport(data).state!=LayoutSourceState::ProofsReady
        ||structuralSourceReport(data).state==StructuralSourceState::CaptureFailed)) {r.state=S::SourceNotReady;return r;}
    r.state=a->state;r.layouts=a->layouts.size();r.blocks=a->blocks;r.dictionaryEntries=a->dictionaryEntries;r.associations=a->associations;
    r.root=a->root;r.layoutDictionary=a->layoutDictionary;r.firstHandle=a->firstHandle;r.rolesMatched=a->state==S::Matched;return r;
}

dx_iface::StructuralSourceReport dx_iface::structuralSourceReport(const dx_data& data) noexcept {
    using S=StructuralSourceState;StructuralSourceReport r;const auto& s=data.m_tableDxfSource;
    r.records=s.structuralRecords;r.bytes=s.structuralBytes;r.work=s.structuralWork;
    if(!s.generation||data.sourceFormat!=dx_source_format::DXF)return r;
    if(!s.closed) {r.state=S::Reading;return r;}
    if(!s.successful) {r.state=S::ImportFailed;return r;}
    if(s.contextFailed||s.generation!=1u||s.generation!=data.importGeneration||s.reader||s.entitiesReadInput
        ||data.dxfReadOutcome.readThrew||!data.dxfReadOutcome.operationSucceeded) {r.state=S::ContextMismatch;return r;}
    // Legacy root capture is reserved for the default-plot source proof. Do
    // not expose it as the general structural census used by other routes.
    if (data.sourceVersion == DRW::AC1015 || s.legacyPlotAc1018Selected) return StructuralSourceReport{};
    if(s.structuralCaptureFailed||!s.structuralPending.empty()
        ||(s.structuralRecords&&(s.resourceCaptureFailed||s.resourceProofCaptureFailed))) {r.state=S::CaptureFailed;return r;}
    if(s.structuralInputs.empty())return r;
    if(s.structuralAudits.size()!=s.structuralInputs.size()||s.structuralInputOwners.size()!=s.structuralInputs.size()
        ||s.structuralAuditOwners.size()!=s.structuralInputs.size()) {r.state=S::CaptureFailed;return r;}
    const auto identity=identitySourceReport(data);
    if(identity.state==IdentitySourceState::ContextMismatch) {r.state=S::ContextMismatch;return r;}
    r.namespaceReady=identity.state==IdentitySourceState::NamespaceReady;
    const auto same=[](const auto& a,const auto& b){return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
    for(const auto& row:s.structuralAudits) {
        const auto input=s.structuralInputs.find(row.first);const auto resource=s.resources.find(row.first);const auto& a=row.second;
        if(!a||input==s.structuralInputs.end()||resource==s.resources.end()||!a->input
            ||a->input->index>=s.structuralInputOwners.size()||!same(input->second,s.structuralInputOwners[a->input->index])
            ||a->index>=s.structuralAuditOwners.size()||!same(a,s.structuralAuditOwners[a->index])||!same(a->input,input->second)
            ||a->input->container!=&data||a->input->generation!=s.generation||!a->input->containerId
            ||a->input->containerId!=data.m_entitiesContainerIdentity.value||!a->input->context||a->input->context->sourceVersion!=s.version
            ||!same(a->input->model,resource->second.model)||!same(a->input->raw,resource->second.raw)
            ||!same(a->identities,s.identityAudit)||(a->bodyMatched&&!resource->second.rawTypedMatched)
            ||resource->second.family!=(a->input->kind==dxfRW::DxfStructuralSourceView::Kind::BlockRecord?
                dx_tableResourceFamily::BlockRecord:dx_tableResourceFamily::Dictionary)) {r.state=S::ContextMismatch;return r;}
        if (a->input->paired)
          ++r.paired;
        if (a->bodyMatched)
          ++r.bodyMatched;
        if (a->stateComplete)
          ++r.stateComplete;
        if(a->originBound&&r.namespaceReady)++r.originsBound;
    }
    r.state=r.paired!=r.records||r.bodyMatched!=r.records||r.stateComplete!=r.records?S::Unqualified:
        r.namespaceReady?(r.originsBound==r.records?S::OriginsBound:S::Unqualified):S::ProducerPairsReady;return r;
}

dx_iface::IdentitySourceReport dx_iface::identitySourceReport(const dx_data& data) noexcept {
    return identitySourceReportInternal(data, false);
}

dx_iface::IdentitySourceReport dx_iface::identitySourceReportInternal(const dx_data& data, bool allowLegacyPlot) noexcept {
    using S=IdentitySourceState;IdentitySourceReport r;const auto& s=data.m_tableDxfSource;
    r.bytes=s.identityBytes;r.work=s.identityWork;
    if(!s.generation||data.sourceFormat!=dx_source_format::DXF)return r;
    if(!s.closed) {r.state=S::Reading;return r;}
    if(!s.successful) {r.state=S::ImportFailed;return r;}
    if(s.contextFailed||s.generation!=1u||s.generation!=data.importGeneration||s.reader||s.entitiesReadInput
        ||data.dxfReadOutcome.readThrew||!data.dxfReadOutcome.operationSucceeded) {r.state=S::ContextMismatch;return r;}
    // Preserve the legacy general-report contract; only the isolated
    // default-plot observer can inspect its legacy identity snapshot.
    if (!allowLegacyPlot && (data.sourceVersion == DRW::AC1015 || s.legacyPlotAc1018Selected)) return IdentitySourceReport{};
    if(s.identityCaptureFailed) {r.state=S::CaptureFailed;return r;}
    if(!s.identityInput)return r;
    const auto same=[](const auto& a,const auto& b){return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
    const auto& input=s.identityInput;const auto& audit=s.identityAudit;
    if(!same(input,s.identityInputOwner)||!audit||!same(audit,s.identityAuditOwner)||!same(audit->input,input)
        ||input->container!=&data||input->generation!=s.generation||!input->containerId||input->containerId!=data.m_entitiesContainerIdentity.value
        ||!input->context||!input->source||input->context->sourceVersion!=s.version||input->source->version!=s.version) {r.state=S::ContextMismatch;return r;}
    r.sections=input->source->sections.size();r.records=input->source->records.size();r.candidates=input->source->candidates.size();
    r.identities=audit->identities.size();r.missing=audit->missing;r.duplicates=audit->duplicates;r.unknown=audit->unknown;
    r.admitted=audit->admitted;r.unobserved=audit->unobserved;r.duplicateAdmissions=audit->duplicateAdmissions;r.opaque=audit->opaque;r.dimstyleNames=audit->dimstyleNames;
    r.state=audit->namespaceReady?S::NamespaceReady:S::Unqualified;return r;
}

bool dx_iface::hasTableContentFieldOutputProfile(
        const dx_data& data, DRW::Version outputVersion) const noexcept {
    try {
        constexpr std::size_t kMaxTableContentFields = 10000u;
        constexpr std::size_t kMaxTableFieldReferences = 10000u;
        const bool adapterAuthored =
            data.sourceFormat == dx_source_format::Unknown
            && data.rawFields.empty() && data.rawFieldLists.empty();
        const bool importedDxf = data.sourceFormat == dx_source_format::DXF
            && data.hasSingleSuccessfulFieldCarrierImport()
            && data.rawFields.size() == data.fields.size()
            && data.rawFieldLists.size() == data.fieldLists.size();
        if ((!adapterAuthored && !importedDxf) || data.fields.empty()
            || data.fields.size() > kMaxTableContentFields
            || (adapterAuthored && data.fieldLists.size() > 1u)
            || (importedDxf && data.fieldLists.size() > 1u)
            || std::any_of(data.tables.begin(), data.tables.end(),
                [](const DRW_Table& table) {
                    return !table.m_content.m_fieldHandles.empty();
                })
            || data.fieldCarrierTypedCaptureFailed
            || data.rawFieldCarrierCaptureFailed
            || data.fieldCarrierImport.captureFailed
            || data.fieldCarrierImport.resourceLimitExceeded
            || data.fieldCarrierImport.typedCaptureFailed
            || data.fieldCarrierImport.typedResourceLimitExceeded)
            return false;
        if (importedDxf
            && (!data.hasNamedObjectDictionary
                || data.namedObjectDictionary.handle
                    != DRW::DwgNamedObjectsDictionaryHandle))
            return false;

        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawByHandle;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*>
            rawFieldListsByHandle;
        if (importedDxf) {
            rawByHandle.reserve(data.rawFields.size());
            for (const DRW_RawDxfObject& raw : data.rawFields) {
                if (!asciiIdentifierEquals(raw.name, "FIELD")
                    || raw.m_version != data.sourceVersion
                    || !rawByHandle.emplace(raw.handle, &raw).second)
                    return false;
            }
            rawFieldListsByHandle.reserve(data.rawFieldLists.size());
            for (const DRW_RawDxfObject& raw : data.rawFieldLists) {
                if (raw.name != "FIELDLIST"
                    || raw.m_version != data.sourceVersion
                    || !rawFieldListsByHandle.emplace(
                        raw.handle, &raw).second)
                    return false;
            }
        }

        std::unordered_set<std::uint32_t> knownObjectHandles;
        const auto addHandle = [&knownObjectHandles](std::uint32_t handle) {
            if (handle != 0u && handle != DRW::NoHandle)
                knownObjectHandles.insert(handle);
        };
        const auto addRecords = [&addHandle](const auto& records) {
            for (const auto& record : records)
                addHandle(record.handle);
        };
        const auto addEntity = [&addHandle](const DRW_Entity *entity) {
            if (entity != nullptr)
                addHandle(entity->handle);
        };
        addRecords(data.lineTypes);
        addRecords(data.layers);
        addRecords(data.dimStyles);
        addRecords(data.VPorts);
        addRecords(data.views);
        addRecords(data.ucsList);
        addRecords(data.textStyles);
        addRecords(data.appIds);
        addRecords(data.blockRecords);
        addRecords(data.layouts);
        addRecords(data.plotSettings);
        addRecords(data.dictionaries);
        addRecords(data.sortEntsTables);
        addRecords(data.groups);
        addRecords(data.fields);
        addRecords(data.fieldLists);
        addRecords(data.dictionaryWithDefaults);
        addRecords(data.placeholders);
        addRecords(data.mLineStyles);
        addRecords(data.mLeaderStyles);
        addRecords(data.tableStyles);
        addRecords(data.detailViewStyles);
        addRecords(data.sectionViewStyles);
        addRecords(data.scales);
        addRecords(data.dictionaryVars);
        addRecords(data.xRecords);
        addRecords(data.materials);
        addRecords(data.renderSettings);
        addRecords(data.backgrounds);
        addRecords(data.suns);
        addRecords(data.visualStyles);
        addRecords(data.proxyObjects);
        addRecords(data.evaluationGraphs);
        addRecords(data.acshHistoryObjects);
        addRecords(data.dynamicBlockObjects);
        for (const DRW_TableContentObject& content : data.tableContents)
            addHandle(content.handle);
        for (const auto& definition : data.imageDefinitions)
            addHandle(definition.second.handle);
        for (const auto& reactor : data.imageDefinitionReactors)
            addHandle(reactor.second.handle);
        addHandle(data.namedObjectDictionary.handle);
        for (const DRW_RawDxfObject& object : data.rawVisualStyleObjects)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : data.rawRenderSettingsObjects)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : data.rawBackgroundObjects)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : data.rawSunObjects)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : data.rawTableStyles)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : data.rawSortEntsTables)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : data.rawFields)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : data.rawFieldLists)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : data.rawNamedResourceObjects)
            addHandle(object.handle);
        for (const DRW_RawDxfObject& object : data.rawProxyObjects)
            addHandle(object.handle);
        addEntity(data.mBlock);
        if (data.mBlock != nullptr) {
            for (const DRW_Entity *entity : data.mBlock->ent)
                addEntity(entity);
            for (const dx_ifaceRawEntityEvent& event :
                    data.mBlock->rawEntities)
                addHandle(event.record.handle);
        }
        for (const dx_ifaceBlock *block : data.blocks) {
            addEntity(block);
            if (block != nullptr) {
                for (const DRW_Entity *entity : block->ent)
                    addEntity(entity);
                for (const dx_ifaceRawEntityEvent& event :
                        block->rawEntities)
                    addHandle(event.record.handle);
            }
        }
        for (const DRW_Table& table : data.tables)
            addEntity(&table);
        for (const dx_ifaceImg *image : data.images)
            addEntity(image);

        const auto resolvedObjectReference = [&knownObjectHandles](
                std::uint32_t handle) {
            return handle != 0u && handle != DRW::NoHandle
                && knownObjectHandles.count(handle) != 0u;
        };
        const auto fieldCadValueObjectId = [&resolvedObjectReference](
                const DRW_CadValue& value) {
            if (value.m_dataType != 64 || value.m_formatFlags != 0
                || value.m_dataSize != 0u || value.m_unitType != 0
                || value.m_value.type() != DRW_Variant::INTEGER
                || !value.m_formatString.empty()
                || !value.m_valueString.empty()
                || !value.m_rawData.empty())
                return false;
            const std::uint32_t valueHandle =
                static_cast<std::uint32_t>(value.m_value.i_val());
            if (value.m_handle != 0u && value.m_handle != valueHandle)
                return false;
            const std::uint32_t handle = value.m_handle != 0u
                ? value.m_handle : valueHandle;
            return resolvedObjectReference(handle);
        };
        const auto fieldStringValue = [](const DRW_CadValue& value) {
            return value.m_dataType == 4 && value.m_formatFlags == 0
                && value.m_dataSize == 0u && value.m_unitType == 0
                && value.m_value.type() == DRW_Variant::STRING
                && value.m_value.c_str() != nullptr
                && value.m_value.code() == 1
                && value.m_formatString.empty()
                && value.m_valueString.empty() && value.m_handle == 0u
                && value.m_rawData.empty();
        };
        const auto fieldCadValue = [&fieldCadValueObjectId,
                                    &fieldStringValue](
                const DRW_CadValue& value,
                bool allowChecksumDoubleFlags2 = false) {
            switch (value.m_dataType) {
            case 0:
            case 1:
                return value.m_formatFlags == 0 && value.m_dataSize == 0u
                    && value.m_unitType == 0
                    && value.m_value.type() == DRW_Variant::INTEGER
                    && value.m_value.code() == 91
                    && value.m_formatString.empty()
                    && value.m_valueString.empty() && value.m_handle == 0u
                    && value.m_rawData.empty();
            case 2:
                return (value.m_formatFlags == 0
                        || (allowChecksumDoubleFlags2
                            && value.m_formatFlags == 2))
                    && value.m_dataSize == 0u
                    && value.m_unitType == 0
                    && value.m_value.type() == DRW_Variant::DOUBLE
                    && value.m_value.code() == 140
                    && std::isfinite(value.m_value.d_val())
                    && value.m_formatString.empty()
                    && value.m_valueString.empty() && value.m_handle == 0u
                    && value.m_rawData.empty();
            case 4:
                return fieldStringValue(value);
            case 8: {
                if (value.m_formatFlags != 0 || value.m_unitType != 0
                    || !value.m_formatString.empty()
                    || !value.m_valueString.empty() || value.m_handle != 0u)
                    return false;
                const std::vector<std::uint8_t> *binary = nullptr;
                if (value.m_value.type() == DRW_Variant::BINARY
                    && value.m_value.code() == 310)
                    binary = value.m_value.binary();
                if (binary == nullptr && !value.m_rawData.empty())
                    binary = &value.m_rawData;
                return binary != nullptr
                    && binary->size() <= DRW::kMaxDxfBinaryPayloadBytes
                    && (value.m_dataSize == 0u
                        || value.m_dataSize == binary->size())
                    && (value.m_rawData.empty()
                        || (value.m_value.type() == DRW_Variant::BINARY
                            && value.m_value.binary() != nullptr
                            && *value.m_value.binary() == value.m_rawData));
            }
            case 16: {
                const DRW_Coord *point = value.m_value.coord();
                return value.m_formatFlags == 0
                    && (value.m_dataSize == 0u || value.m_dataSize == 16u)
                    && value.m_unitType == 0
                    && value.m_value.type() == DRW_Variant::COORD
                    && value.m_value.code() == 11 && point != nullptr
                    && std::isfinite(point->x) && std::isfinite(point->y)
                    && point->z == 0.0 && value.m_handle == 0u
                    && value.m_rawData.empty()
                    && value.m_formatString.empty()
                    && value.m_valueString.empty();
            }
            case 32: {
                const DRW_Coord *point = value.m_value.coord();
                return value.m_formatFlags == 0
                    && (value.m_dataSize == 0u || value.m_dataSize == 24u)
                    && value.m_unitType == 0
                    && value.m_value.type() == DRW_Variant::COORD
                    && value.m_value.code() == 11 && point != nullptr
                    && std::isfinite(point->x) && std::isfinite(point->y)
                    && std::isfinite(point->z) && value.m_handle == 0u
                    && value.m_rawData.empty()
                    && value.m_formatString.empty()
                    && value.m_valueString.empty();
            }
            case 64:
                return fieldCadValueObjectId(value);
            default:
                return false;
            }
        };

        // Autodesk's FIELD schema defines the counted 331 soft-pointer list
        // and group-330 ID, group-91 integer, group-140 real, and group-92/310
        // binary value forms. ACadSharp independently identifies value types
        // 0x10/0x20 as 2D/3D points and maps them to DXF groups 11/21/31.
        // This generated transport profile admits finite points with no
        // unrepresented metadata; it does not claim native FIELD evaluation.

        std::unordered_map<std::uint32_t, std::size_t> referenceCounts;
        referenceCounts.reserve(data.fields.size());
        std::size_t retainedBytes = 0u;
        std::size_t itemCount = 0u;
        for (const DRW_Field& field : data.fields) {
            if (field.handle == 0u || field.handle == DRW::NoHandle
                || (importedDxf
                    && (field.parentHandle == 0u
                        || field.parentHandle == DRW::NoHandle))
                || !field.reactorHandles.empty()
                || field.xDictHandle != 0u || !field.appData.empty()
                || !field.extData.empty()
                || field.m_objectHandles.size() > DRW_Field::kMaxItems
                || field.m_childValues.size() > DRW_Field::kMaxItems
                || !field.m_formatString.empty()
                || field.m_evaluationOptionFlags != 0
                || field.m_filingOptionFlags != 0
                || field.m_fieldStateFlags != 0
                || field.m_evaluationStatusFlags != 0
                || field.m_evaluationErrorCode != 0
                || !field.m_evaluationErrorMessage.empty()
                || !field.m_valueString.empty()
                || field.m_valueStringLength != 0
                || !referenceCounts.emplace(field.handle, 0u).second)
                return false;
            if (!fieldCadValue(field.m_value))
                return false;
            for (const std::uint32_t handle : field.m_objectHandles) {
                if (!resolvedObjectReference(handle))
                    return false;
            }
            for (const DRW_Field::ChildValue& childValue :
                    field.m_childValues) {
                const bool checksumDoubleFlags2 =
                    outputVersion >= DRW::AC1021
                    && childValue.m_key == "ACFD_FIELDTEXT_CHECKSUM"
                    && childValue.m_value.m_formatFlags == 2
                    && childValue.m_value.m_dataType == 2;
                if (childValue.m_key.empty()
                    || !fieldCadValue(childValue.m_value,
                                      checksumDoubleFlags2))
                    return false;
            }
            std::size_t fieldBytes = 0u;
            std::size_t fieldItems = 0u;
            if (!estimateFieldTypedBytes(field, fieldBytes, fieldItems)
                || fieldBytes > kMaxAdapterFieldTypedRetainedBytes
                    - retainedBytes
                || fieldItems > kMaxAdapterFieldTypedItems - itemCount)
                return false;
            retainedBytes += fieldBytes;
            itemCount += fieldItems;

            if (importedDxf) {
                const auto raw = rawByHandle.find(field.handle);
                if (raw == rawByHandle.end()
                    || raw->second->parentHandle != field.parentHandle
                    || !fieldSourceMatchesRawDxf(
                        *raw->second, field, data.sourceVersion))
                    return false;
            }
        }

        // Permit a bounded FIELD child tree rooted by TABLECONTENT references.
        // The exact imported body is checked above; this graph check preserves
        // the 360 child / 330 owner relationship and rejects cycles, aliases,
        // disconnected records, and children referenced as table roots.
        std::unordered_map<std::uint32_t, const DRW_Field*> fieldsByHandle;
        fieldsByHandle.reserve(data.fields.size());
        std::unordered_set<std::uint32_t> roots;
        roots.reserve(data.fields.size());
        std::unordered_set<std::uint32_t> linkedChildren;
        linkedChildren.reserve(data.fields.size());
        for (const DRW_Field& field : data.fields) {
            if (!fieldsByHandle.emplace(field.handle, &field).second)
                return false;
        }
        for (const DRW_Field& field : data.fields) {
            const bool root = adapterAuthored
                ? field.parentHandle == 0u
                : field.parentHandle == data.namedObjectDictionary.handle;
            if (root) {
                roots.insert(field.handle);
            } else {
                const auto parent = fieldsByHandle.find(field.parentHandle);
                if (parent == fieldsByHandle.end())
                    return false;
            }
            std::unordered_set<std::uint32_t> uniqueChildren;
            uniqueChildren.reserve(field.m_childHandles.size());
            for (const std::uint32_t childHandle : field.m_childHandles) {
                const auto child = fieldsByHandle.find(childHandle);
                if (childHandle == 0u || childHandle == DRW::NoHandle
                    || child == fieldsByHandle.end()
                    || child->second->parentHandle != field.handle
                    || !uniqueChildren.insert(childHandle).second
                    || !linkedChildren.insert(childHandle).second)
                    return false;
            }
        }
        for (const DRW_Field& field : data.fields) {
            const bool root = adapterAuthored
                ? field.parentHandle == 0u
                : field.parentHandle == data.namedObjectDictionary.handle;
            if (!root && linkedChildren.count(field.handle) != 1u)
                return false;
        }
        if (linkedChildren.size() + roots.size() != data.fields.size())
            return false;
        if (roots.empty())
            return false;
        std::unordered_set<std::uint32_t> reached;
        reached.reserve(data.fields.size());
        std::unordered_set<std::uint32_t> active;
        active.reserve(data.fields.size());
        struct FieldFrame {
            std::uint32_t handle;
            std::size_t nextChild;
        };
        std::vector<FieldFrame> stack;
        for (const std::uint32_t root : roots) {
            if (reached.count(root) != 0u)
                continue;
            active.insert(root);
            stack.push_back({root, 0u});
            while (!stack.empty()) {
                FieldFrame& frame = stack.back();
                const DRW_Field& field = *fieldsByHandle.at(frame.handle);
                if (frame.nextChild == field.m_childHandles.size()) {
                    active.erase(frame.handle);
                    reached.insert(frame.handle);
                    stack.pop_back();
                    continue;
                }
                const std::uint32_t child =
                    field.m_childHandles[frame.nextChild++];
                if (active.count(child) != 0u)
                    return false;
                if (reached.count(child) != 0u)
                    return false;
                active.insert(child);
                stack.push_back({child, 0u});
            }
        }
        if (reached.size() != data.fields.size())
            return false;
        if (roots.size() != data.fields.size()
            && data.fieldLists.size() != 1u)
            return false;

        // A bounded FIELD tree can carry the standard NOD FIELDLIST
        // membership object. Imported FIELDLIST/FIELD bodies still require
        // exact raw-to-typed equivalence before this graph is output-eligible.
        if (!data.fieldLists.empty()) {
            if (data.fieldLists.size() != 1u
                || (!adapterAuthored && !importedDxf))
                return false;
            const DRW_FieldList& fieldList = data.fieldLists.front();
            if (fieldList.handle == 0u
                || fieldList.handle == DRW::NoHandle
                || (adapterAuthored
                    && (data.hasNamedObjectDictionary
                        || fieldList.parentHandle != 0u))
                || (importedDxf
                    && (!data.hasNamedObjectDictionary
                        || fieldList.parentHandle
                            != data.namedObjectDictionary.handle))
                || fieldList.m_unknown < 0 || fieldList.m_unknown > 1
                || !fieldList.reactorHandles.empty()
                || fieldList.xDictHandle != 0u
                || !fieldList.appData.empty()
                || !fieldList.extData.empty()
                || fieldList.m_fieldHandles.size() != data.fields.size()
                || referenceCounts.count(fieldList.handle) != 0u)
                return false;
            if (importedDxf) {
                const auto raw = rawFieldListsByHandle.find(fieldList.handle);
                if (raw == rawFieldListsByHandle.end()
                    || !fieldListSourceMatchesRawDxf(
                        *raw->second, fieldList, data.sourceVersion))
                    return false;
                std::size_t rootMatches = 0u;
                for (const DRW_Dictionary::Entry& entry :
                        data.namedObjectDictionary.m_entries) {
                    const bool fieldListKey =
                        layoutSymbolKey(entry.m_name) == "ACAD_FIELDLIST";
                    if (entry.m_handle == fieldList.handle && !fieldListKey)
                        return false;
                    if (fieldListKey) {
                        if (entry.m_handle != fieldList.handle)
                            return false;
                        ++rootMatches;
                    }
                }
                if (rootMatches != 1u)
                    return false;
            }
            std::unordered_set<std::uint32_t> members;
            members.reserve(fieldList.m_fieldHandles.size());
            for (const std::uint32_t member : fieldList.m_fieldHandles) {
                if (referenceCounts.find(member) == referenceCounts.end()
                    || !members.insert(member).second)
                    return false;
            }
            if (members.size() != referenceCounts.size())
                return false;
        }

        std::size_t referenceCount = 0u;
        for (const DRW_TableContentObject& table : data.tableContents) {
            for (const DRW_TableRow& row : table.m_content.m_rows) {
                for (const DRW_TableCell& cell : row.m_cells) {
                    const bool hasFieldReference = std::any_of(
                        cell.m_contents.begin(), cell.m_contents.end(),
                        [](const DRW_TableCellContent& content) {
                            return content.m_type == 2;
                        });
                    if (!hasFieldReference)
                        continue;
                    if (cell.m_hasLinkedData || !cell.m_attributes.empty()
                        || cell.m_contents.empty()
                        || cell.m_contents.size() > kMaxTableFieldReferences)
                        return false;
                    for (const DRW_TableCellContent& content : cell.m_contents) {
                        if (content.m_type == 2) {
                            if (referenceCount >= kMaxTableFieldReferences)
                                return false;
                            ++referenceCount;
                            const auto field = referenceCounts.find(
                                content.m_handle);
                            if (content.m_handle == 0u
                                || content.m_handle == DRW::NoHandle
                                || field == referenceCounts.end()
                                || roots.count(content.m_handle) == 0u
                                || field->second == kMaxTableFieldReferences)
                                return false;
                            ++field->second;
                            continue;
                        }
                        if (content.m_type != 1)
                            return false;
                        const DRW_CadValue& value = content.m_value;
                        if (content.m_handle != 0u || value.m_dataType != 4
                            || value.m_formatFlags != 0
                            || value.m_dataSize != 0u
                            || value.m_unitType != 0
                            || value.m_value.type() != DRW_Variant::STRING
                            || value.m_value.c_str() == nullptr
                            || value.m_value.code() != 1
                            || value.m_value.c_str() != content.m_text
                            || !value.m_formatString.empty()
                            || !value.m_valueString.empty()
                            || value.m_handle != 0u
                            || !value.m_rawData.empty())
                            return false;
                    }
                }
            }
        }
        return referenceCount != 0u
            && std::all_of(roots.begin(), roots.end(),
                [&referenceCounts](std::uint32_t root) {
                    const auto found = referenceCounts.find(root);
                    return found != referenceCounts.end()
                        && found->second != 0u;
                });
    } catch (...) {
        return false;
    }
}

bool dx_iface::tableContentDirectReferencesClosed(
        const DRW_TableContentObject& tableContent,
        const std::unordered_set<std::uint32_t>& fieldHandles) const noexcept {
    constexpr std::size_t maxTableCellAttributes = 10000u;
    if (cData == nullptr || dxfW == nullptr)
        return false;
    const DRW_WritingContext* context = dxfW->getWritingContext();
    if (context == nullptr)
        return false;
    struct BlockBinding {
        const DRW_Block_Record* record = nullptr;
        const dx_ifaceBlock* block = nullptr;
        std::size_t recordCount = 0u;
        std::size_t blockCount = 0u;
    };
    std::unordered_map<std::uint32_t, BlockBinding> blockBindings;
    std::size_t totalContents = 0u;
    std::size_t totalAttributes = 0u;
    try {
        for (const DRW_TableRow& row : tableContent.m_content.m_rows) {
            for (const DRW_TableCell& cell : row.m_cells) {
                if (cell.m_contents.size() > 10000u - totalContents
                    || cell.m_attributes.size() > 10000u - totalAttributes)
                    return false;
                totalContents += cell.m_contents.size();
                totalAttributes += cell.m_attributes.size();
                for (const DRW_TableCellContent& content : cell.m_contents) {
                    if (content.m_type != 4)
                        continue;
                    if (content.m_handle == 0u
                        || content.m_handle == DRW::NoHandle)
                        return false;
                    blockBindings.emplace(content.m_handle, BlockBinding{});
                    if (blockBindings.size() > 10000u)
                        return false;
                }
            }
        }
        for (const DRW_Block_Record& record : cData->blockRecords) {
            const auto binding = blockBindings.find(record.handle);
            if (binding == blockBindings.end())
                continue;
            binding->second.record = &record;
            ++binding->second.recordCount;
        }
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (block == nullptr)
                continue;
            const auto binding = blockBindings.find(block->parentHandle);
            if (binding == blockBindings.end()
                || binding->second.record == nullptr
                || block->name != binding->second.record->name)
                continue;
            binding->second.block = block;
            ++binding->second.blockCount;
        }
    } catch (...) {
        return false;
    }
    for (const DRW_TableRow& row : tableContent.m_content.m_rows) {
        for (const DRW_TableCell& cell : row.m_cells) {
            const bool hasFieldReference = std::any_of(
                cell.m_contents.begin(), cell.m_contents.end(),
                [](const DRW_TableCellContent& content) {
                    return content.m_type == 2;
                });
            if (hasFieldReference
                && (cell.m_hasLinkedData || !cell.m_attributes.empty()
                    || cell.m_contents.empty()
                    || cell.m_contents.size() > 10000u
                    || std::any_of(cell.m_contents.begin(),
                        cell.m_contents.end(),
                        [](const DRW_TableCellContent& content) {
                            return content.m_type != 1 && content.m_type != 2;
                        })))
                return false;
            for (const DRW_TableCellContent& content : cell.m_contents) {
                if (content.m_type != 2)
                    continue;
                if (content.m_handle == 0u
                    || content.m_handle == DRW::NoHandle
                    || fieldHandles.count(content.m_handle) != 1u)
                    return false;
                const auto emitted = context->sourceHandleToWrittenObjectMap
                    .find(content.m_handle);
                if (context->ambiguousSourceHandles.count(
                           content.m_handle) != 0u
                    || context->sourceHandleToMintedMap.count(
                           content.m_handle) != 0u
                    || context->sourceHandleToWrittenTableMap.count(
                           content.m_handle) != 0u
                    || emitted
                        == context->sourceHandleToWrittenObjectMap.end()
                    || emitted->second == 0u
                    || emitted->second == DRW::NoHandle)
                    return false;
            }
            const bool hasBlockContent = std::any_of(
                cell.m_contents.begin(), cell.m_contents.end(),
                [](const DRW_TableCellContent& content) {
                    return content.m_type == 4;
                });
            if (cell.m_attributes.empty() && !hasBlockContent)
                continue;
            const bool witnessedRepeatedBlockCell =
                cell.m_attributes.empty() && !cell.m_hasLinkedData
                && cell.m_contents.size() == 3u
                && cell.m_contents[0].m_type == 4
                && cell.m_contents[1].m_type == 4
                && cell.m_contents[2].m_type == 1
                && cell.m_contents[0].m_handle
                    == cell.m_contents[1].m_handle;
            if (witnessedRepeatedBlockCell) {
                for (std::size_t index = 0u; index < 2u; ++index) {
                    const DRW_TableCellContent& content =
                        cell.m_contents[index];
                    const auto binding = blockBindings.find(
                        content.m_handle);
                    if (content.m_handle == 0u
                        || content.m_handle == DRW::NoHandle
                        || binding == blockBindings.end()
                        || binding->second.recordCount != 1u
                        || binding->second.record == nullptr
                        || binding->second.blockCount != 1u
                        || binding->second.block == nullptr)
                        return false;
                }
                continue;
            }
            if (!hasBlockContent || cell.m_hasLinkedData
                || cell.m_contents.empty() || cell.m_contents.size() > 2u
                || cell.m_attributes.size() > maxTableCellAttributes)
                return false;
            if (cell.m_attributes.empty() && cell.m_contents.size() != 1u)
                return false;
            const std::size_t contentIndex = cell.m_contents.size() - 1u;
            if (contentIndex != 0u
                && cell.m_contents.front().m_type != 1)
                return false;
            const DRW_TableCellContent& content =
                cell.m_contents[contentIndex];
            if (content.m_type != 4 || content.m_handle == 0u
                || content.m_handle == DRW::NoHandle)
                return false;
            struct AttdefDefinition {
                const DRW_Attdef* entity = nullptr;
                const dx_ifaceBlock* owner = nullptr;
                std::size_t matches = 0u;
            };
            std::unordered_map<std::uint32_t, AttdefDefinition>
                attdefDefinitions;
            try {
                attdefDefinitions.reserve(cell.m_attributes.size());
                for (std::size_t index = 0;
                     index < cell.m_attributes.size(); ++index) {
                    const DRW_TableCellAttribute& attribute =
                        cell.m_attributes[index];
                    if (attribute.m_contentIndex != contentIndex
                        || attribute.m_index != static_cast<int>(index + 1u)
                        || attribute.m_attdefHandle == 0u
                        || attribute.m_attdefHandle == DRW::NoHandle
                        || !attdefDefinitions.emplace(
                            attribute.m_attdefHandle,
                            AttdefDefinition{}).second)
                        return false;
                }
            } catch (...) {
                return false;
            }

            const auto binding = blockBindings.find(content.m_handle);
            if (binding == blockBindings.end()
                || binding->second.recordCount != 1u
                || binding->second.record == nullptr
                || binding->second.blockCount != 1u
                || binding->second.block == nullptr)
                return false;
            const DRW_Block_Record* blockRecord = binding->second.record;
            const dx_ifaceBlock* owningBlock = binding->second.block;
            if (cell.m_attributes.empty())
                continue;

            const auto inspectDefinitions = [&attdefDefinitions](
                    const dx_ifaceBlock* block) {
                if (block == nullptr)
                    return;
                for (const DRW_Entity* entity : block->ent) {
                    const auto* candidate =
                        dynamic_cast<const DRW_Attdef*>(entity);
                    if (candidate == nullptr)
                        continue;
                    const auto found = attdefDefinitions.find(
                        candidate->handle);
                    if (found == attdefDefinitions.end())
                        continue;
                    if (found->second.matches == 0u) {
                        found->second.entity = candidate;
                        found->second.owner = block;
                    }
                    if (found->second.matches < 2u)
                        ++found->second.matches;
                }
            };
            try {
                for (const dx_ifaceBlock* block : cData->blocks)
                    inspectDefinitions(block);
                inspectDefinitions(cData->mBlock);
            } catch (...) {
                return false;
            }
            for (const DRW_TableCellAttribute& attribute : cell.m_attributes) {
                const auto definition = attdefDefinitions.find(
                    attribute.m_attdefHandle);
                const auto emitted = context->sourceHandleToMintedMap.find(
                    attribute.m_attdefHandle);
                if (definition == attdefDefinitions.end()
                    || definition->second.matches != 1u
                    || definition->second.entity == nullptr
                    || definition->second.owner != owningBlock
                    || definition->second.entity->parentHandle
                        != blockRecord->handle
                    || context->ambiguousSourceHandles.count(
                           attribute.m_attdefHandle) != 0u
                    || context->writtenSourceEntityHandles.count(
                           attribute.m_attdefHandle) != 1u
                    || emitted == context->sourceHandleToMintedMap.end()
                    || emitted->second == 0u
                    || emitted->second == DRW::NoHandle)
                    return false;
            }
        }
    }
    return true;
}

dx_iface::TableContentBindingReport dx_iface::tableContentBindingReport(const dx_data& data) noexcept {
    using F=dx_tableResourceFamily;
    using S=TableBindingState;
    using K=dxfTableContent::ReferenceKind;
    TableContentBindingReport report;
    const auto& source=data.m_tableDxfSource;
    report.resourceRecords=source.resourceRecords;
    report.resourceItems=source.resourceItems;
    report.retainedBytes=source.resourceBytes;
    report.resourceProofRecords=source.resourceProofRecords;
    report.resourceProofGroups=source.resourceProofGroups;
    report.resourceProofBytes=source.resourceProofBytes;
    report.resourceProofWork=source.resourceProofWork;
    if (tableSourceReport(data).state!=TableSourceState::StructurallyComplete) return report;
    if (source.resourceCaptureFailed || source.resourceProofCaptureFailed) {report.state=S::CaptureFailed;return report;}
    report.state=S::Bound;
    try {
    std::vector<std::uint32_t> pendingLineTypes;
    std::set<std::uint32_t> queuedLineTypes;
    std::vector<std::uint32_t> pendingBlocks;
    std::map<std::uint32_t,std::size_t> queuedBlocks;
    struct BlockEdge {std::size_t from,to;std::uint32_t block;std::size_t member;};
    std::vector<BlockEdge> blockEdges;
    const auto fail=[&](S state,std::uint32_t handle) {
        if (report.state==S::Bound) {report.state=state;report.firstHandle=handle;}
    };
    const auto work=[&](std::size_t slots) {
        if (report.examinedSlots>source.maxBindingWork || slots>source.maxBindingWork-report.examinedSlots) {
            report.state=S::WorkLimit; return false;
        }
        report.examinedSlots+=slots; return true;
    };
    const auto workspace=[&](std::size_t bytes) {
        if(report.blockSourceWorkspaceBytes>source.maxBlockBindingBytes
            ||bytes>source.maxBlockBindingBytes-report.blockSourceWorkspaceBytes){report.state=S::WorkLimit;return false;}
        report.blockSourceWorkspaceBytes+=bytes;return true;
    };
    const auto queueBlock=[&](std::uint32_t handle) {
        if(!work(1u))return false;
        if(queuedBlocks.count(handle))return true;
        // Set node and conservative vector reallocation allowance. This is
        // logical query workspace, not retained source bytes or allocator RSS.
        if(!workspace(16u*sizeof(void*)+sizeof(handle)+sizeof(std::size_t)))return false;
        queuedBlocks.emplace(handle,pendingBlocks.size());pendingBlocks.push_back(handle);return true;
    };
    const auto coreFamily=[&](std::uint32_t handle,F& family) {
        unsigned count=0u;
        if (source.tables.count(handle)) {family=F::Table;++count;}
        if (source.contents.count(handle)) {family=F::TableContent;++count;}
        if (source.geometries.count(handle)) {family=F::TableGeometry;++count;}
        if (source.dictionaries.count(handle)) {family=F::Dictionary;++count;}
        if (source.xrecords.count(handle)) {family=F::XRecord;++count;}
        return count;
    };
    const auto lookup=[&](std::uint32_t handle,F expected,bool any=false,bool shapeStyle=false,bool blockBody=false)
            ->const dx_data::TableDxfSourceCapture::Resource* {
        const auto found=source.resources.find(handle);
        F core=F::Entity;
        const unsigned count=coreFamily(handle,core);
        if (count>1u || (count==1u && found!=source.resources.end() && found->second.family!=core)) {
            fail(S::AmbiguousIdentity,handle);return nullptr;
        }
        if (found==source.resources.end()) {
            if (!(any && count==1u)) fail(S::MissingTarget,handle);
            return nullptr;
        }
        if (!any && found->second.family!=expected) {fail(S::WrongFamily,handle);return nullptr;}
        if (found->second.invalidName) {fail(S::InvalidNamespace,handle);return nullptr;}
        if (found->second.ambiguousName) {fail(S::AmbiguousIdentity,handle);return nullptr;}
        if(found->second.family==F::TextStyle || found->second.family==F::LineType || found->second.family==F::BlockRecord) {
            if(found->second.awaitingSymbol || !found->second.raw){fail(S::ResourceProofMissing,handle);return nullptr;}
            if(found->second.rawTypedMismatch){fail(S::ResourceRawTypedMismatch,handle);return nullptr;}
            if(!found->second.rawTypedMatched){fail(S::ResourceProofMissing,handle);return nullptr;}
            if(found->second.family==F::TextStyle && !any) {
                const auto* style=dynamic_cast<const DRW_Textstyle*>(found->second.model.get());
                if(!style || ((style->flags&1)!=0)!=shapeStyle){fail(S::WrongSymbolKind,handle);return nullptr;}
            }
            if(found->second.family==F::LineType) {
                if(!work(1u))return nullptr; // bound queue lookup/allocation before touching it
                if(queuedLineTypes.insert(handle).second)pendingLineTypes.push_back(handle);
            }
            if(found->second.family==F::BlockRecord) {
                if(!work(found->second.references.size()))return nullptr;
                for(const auto& ref:found->second.references)if(ref.kind==dx_tableResourceRole::Unknown&&ref.value!=0u) {
                    ++report.unknownResourceReferences;fail(S::UnknownRole,ref.value);return nullptr;
                }
                ++report.blockRecordProofUses;
                if(blockBody&&!queueBlock(handle))return nullptr;
            } else ++report.symbolProofUses;
        }
        if(found->second.family==F::Field || found->second.family==F::DataLink
            || found->second.family==F::Dictionary || found->second.family==F::XRecord) {
            if(!found->second.raw){fail(S::ResourceProofMissing,handle);return nullptr;}
            if(found->second.rawTypedMismatch){fail(S::ResourceRawTypedMismatch,handle);return nullptr;}
            if(!found->second.rawTypedMatched){fail(S::ResourceProofMissing,handle);return nullptr;}
            if(!work(found->second.references.size()))return nullptr;
            for(const auto& ref:found->second.references)if(ref.kind==dx_tableResourceRole::Unknown&&ref.value!=0u) {
                ++report.unknownResourceReferences;fail(S::UnknownRole,ref.value);return nullptr;
            }
            if(found->second.family==F::Field)++report.fieldProofUses;
            else if(found->second.family==F::DataLink)++report.dataLinkProofUses;
            else if(found->second.family==F::Dictionary)++report.dictionaryProofUses;
            else ++report.xRecordProofUses;
        }
        if(found->second.family==F::AttributeDefinition) {
            if(!work(32u))return nullptr;
            if(!hasMatchedAttdefOrigin(data,handle)){fail(S::ResourceProofMissing,handle);return nullptr;}
            if(!queueBlock(found->second.owner))return nullptr;
            // This advisory binding still does not set rawTypedMatched or
            // qualify full compound/dependency/live/output semantics.
        }
        return &found->second;
    };
    const auto resourceSource=[&](const dx_data::TableDxfSourceCapture::Resource& resource,std::uint32_t handle,bool style) {
        if(resource.rawTypedMismatch){fail(S::ResourceRawTypedMismatch,handle);return;}
        if(!resource.rawTypedMatched){fail(S::ResourceProofMissing,handle);return;}
        if(style)++report.sourceStyleMatches;else ++report.sourceMapMatches;
        if(!work(resource.references.size()))return;
        std::size_t name=0u;
        for(const auto& reference:resource.references) {
            using R=dx_tableResourceRole;
            if(reference.kind==R::TextStyleName) {
                if(resource.invalidTextStyleName || name>=resource.referenceNameKeys.size()) {
                    fail(S::InvalidNamespace,handle);continue;
                }
                const auto found=source.resourceNames.find({F::TextStyle,resource.referenceNameKeys[name++]});
                if(found==source.resourceNames.end()){fail(S::MissingTarget,0u);continue;}
                if(lookup(found->second,F::TextStyle))++report.boundResourceReferences;
            } else if(reference.kind==R::TextStyle || reference.kind==R::LineType) {
                if(reference.value==0u){++report.inheritedResourceReferences;continue;}
                if(lookup(reference.value,reference.kind==R::TextStyle?F::TextStyle:F::LineType))++report.boundResourceReferences;
            } else if(reference.kind==R::Unknown && reference.value!=0u) {
                ++report.unknownResourceReferences;fail(S::UnknownRole,reference.value);
            }
        }
    };
    for (const auto& table:source.tables) {
        if (!work(3u)) return report;
        (void)lookup(table.second.typed.parentHandle,F::BlockRecord);
        // The structural report established this exact dictionary/wrapper
        // chain; source payload agreement is an additional binding gate.
        const auto handle=table.second.typed.xDictHandle;
        (void)lookup(handle,F::Dictionary);
        const auto dictionary=source.dictionaries.find(handle);
        if(dictionary!=source.dictionaries.end()&&dictionary->second.m_entries.size()==1u)
            (void)lookup(dictionary->second.m_entries.front().m_handle,F::XRecord);
    }
    for (const auto& item:source.contentReferences) {
        if (!work(item.second.size()+1u)) return report;
        const auto content=source.contents.find(item.first);
        if (content==source.contents.end()) {fail(S::MissingTarget,item.first);continue;}
        const auto styleHandle=content->second.m_content.m_tableStyleHandle;
        const auto* styleResource=lookup(styleHandle,F::TableStyle);
        const auto* style=styleResource?dynamic_cast<const DRW_TableStyle*>(styleResource->model.get()):nullptr;
        if (styleResource && !style) {fail(S::WrongFamily,styleHandle);continue;}
        if(styleResource)resourceSource(*styleResource,styleHandle,true);
        if(report.state==S::WorkLimit)return report;
        const bool usesNamespace=std::any_of(item.second.begin(),item.second.end(),[](const auto& reference) {
            return reference.kind==K::LocalStyleId && reference.value!=0u;
        });
        const dx_data::TableDxfSourceCapture::Resource* namespaceMap=nullptr;
        if (style && usesNamespace) {
            if (!work(2u)) return report;
            const auto* dictionary=lookup(style->xDictHandle,F::Dictionary);
            if (dictionary && (!dictionary->namespaceComplete || dictionary->owner!=styleHandle
                || dictionary->cellMapEntries!=1u || !dictionary->cellMapOwnerEdge
                || dictionary->cellMapTarget==0u)) fail(S::InvalidNamespace,style->xDictHandle);
            else if (dictionary) {
                namespaceMap=lookup(dictionary->cellMapTarget,F::CellStyleMap);
                if (namespaceMap && (!namespaceMap->namespaceComplete || namespaceMap->owner!=style->xDictHandle
                    || namespaceMap->duplicateStyleId || namespaceMap->invalidStyleId
                    || (source.version<DRW::AC1024 && namespaceMap->styleIds.count(4)))) {
                    fail(S::InvalidNamespace,dictionary->cellMapTarget);namespaceMap=nullptr;
                }
                if (namespaceMap) {
                    resourceSource(*namespaceMap,dictionary->cellMapTarget,false);
                    if(report.state==S::WorkLimit)return report;
                }
            }
        }
        for (const auto& reference:item.second) {
            if (reference.kind==K::LocalStyleId) {
                if (reference.value==0u) {++report.absentStyleUses;continue;}
                ++report.localStyleUses;
                if (!namespaceMap || !namespaceMap->styleIds.count(static_cast<int>(reference.value)))
                    fail(S::InvalidNamespace,reference.value);
                continue;
            }
            if (reference.value==0u) {
                ++report.nullReferences;
                // Explicit payload targets and the namespace root cannot be
                // inherited like a null format text style/linetype can.
                if (reference.kind==K::Field || reference.kind==K::BlockRecord
                    || reference.kind==K::DataLink || reference.kind==K::TableStyle)
                    fail(S::MissingTarget,0u);
                continue;
            }
            F expected=F::Entity;
            switch (reference.kind) {
            case K::Self:case K::Owner:++report.boundReferences;continue; // source-chain proof above
            case K::TextStyle:expected=F::TextStyle;break;
            case K::LineType:expected=F::LineType;break;
            case K::TableStyle:expected=F::TableStyle;break;
            case K::Field:expected=F::Field;break;
            case K::BlockRecord:expected=F::BlockRecord;break;
            case K::AttributeDefinition:expected=F::AttributeDefinition;break;
            case K::DataLink:expected=F::DataLink;break;
            case K::ObjectId: {
                const auto* object=lookup(reference.value,F::Entity,true);
                F core=F::Entity;
                if (object || (source.resources.count(reference.value)==0u
                    && coreFamily(reference.value,core)==1u)) ++report.boundReferences;
                continue;
            }
            case K::UnknownGeometry:fail(S::UnknownRole,reference.value);continue;
            default:fail(S::UnknownRole,reference.value);continue;
            }
            if (lookup(reference.value,expected,false,false,reference.kind==K::BlockRecord)) ++report.boundReferences;
        }
        // Only an explicit block-content association establishes this owner
        // role. Do not guess one for FIELD/value contents carrying attributes.
        for (const auto& row:content->second.m_content.m_rows) for (const auto& cell:row.m_cells) {
            if (!work(cell.m_attributes.size()+1u)) return report;
            for (const auto& attribute:cell.m_attributes) {
                if (attribute.m_attdefHandle==0u || attribute.m_contentIndex>=cell.m_contents.size()) continue;
                const auto& value=cell.m_contents[attribute.m_contentIndex];
                if (value.m_type!=4 || value.m_handle==0u) continue;
                const auto* definition=lookup(attribute.m_attdefHandle,F::AttributeDefinition);
                if (definition && definition->owner!=value.m_handle) fail(S::WrongOwner,attribute.m_attdefHandle);
            }
        }
    }
    // Only selected, source-proved LTYPE rows enter this worklist. Repeated
    // direct/map selections process each row once. STYLE target kind breaks
    // self/cross-family cycles without confusing common reactor back-links
    // (whose separate qualification gate remains open) with these dash roles.
    for(const auto handle:pendingLineTypes) {
        const auto& resource=source.resources.at(handle);
        if(!work(resource.references.size()+1u))return report;
        ++report.lineTypeDependencyRows;
        for(const auto& reference:resource.references) {
            using R=dx_tableResourceRole;
            if(reference.kind==R::LTypeTextStyle || reference.kind==R::LTypeShapeStyle) {
                if(reference.value==0u){fail(S::MissingTarget,0u);continue;}
                const bool shape=reference.kind==R::LTypeShapeStyle;
                if(lookup(reference.value,F::TextStyle,false,shape)) {
                    if(shape)++report.complexShapeStyleBindings;else ++report.complexTextStyleBindings;
                }
            } else if(reference.kind==R::Unknown && reference.value!=0u) {
                ++report.unknownResourceReferences;fail(S::UnknownRole,reference.value);
            }
        }
    }
    report.directRolesBound=report.state==S::Bound;
    if(report.state!=S::Bound)return report;
    if(!work(source.entitiesSources.size()+1u))return report;
    const auto transport=entitiesSourceReport(data).state;
    if(transport!=EntitiesSourceState::TransportComplete) {
        report.state=transport==EntitiesSourceState::NotCaptured?S::EntitiesSourceMissing:
            transport==EntitiesSourceState::ContextMismatch?S::EntitiesSourceMismatch:S::EntitiesSourceIncomplete;
        return report;
    }
    if(source.entitiesTableIdentityFailed) {report.state=S::EntitiesSourceMismatch;return report;}
    for(const auto& table:source.tables) {
        const auto origin=source.entitiesTables.find(table.first);
        if(!work(table.second.raw.groups.size()+1u))return report;
        if(origin==source.entitiesTables.end()||origin->second.section>=source.entitiesSources.size()
            ||!origin->second.physical||origin->second.physical!=source.entitiesSources[origin->second.section].physical
            ||origin->second.record>=origin->second.physical->records.size()
            ||!blockDeliveryRawMatches(origin->second.physical->records[origin->second.record],table.second.raw,origin->second.physical->binary)) {
            fail(S::EntitiesSourceMismatch,table.first);return report;
        }
        ++report.entitiesPhysicalTablesMatched;
    }
    if(!work(source.entitiesSources.size()+source.entitiesDeliveries.size()+1u))return report;
    const auto delivered=entitiesDeliveryReport(data).state;
    if(delivered!=EntitiesDeliveryState::ObservedTransportComplete) {
        report.state=delivered==EntitiesDeliveryState::NotCaptured||delivered==EntitiesDeliveryState::ReportMissing?S::EntitiesDeliveryMissing:
            delivered==EntitiesDeliveryState::ContextMismatch?S::EntitiesDeliveryMismatch:S::EntitiesDeliveryIncomplete;
        return report;
    }
    for(const auto& table:source.tables) {
        const auto& origin=source.entitiesTables.at(table.first);const auto& row=source.entitiesDeliveries[origin.section];
        const auto ordinal=origin.physical->records[origin.record].marker.ordinal;
        const auto& dispatches=row.delivery->dispatches;
        std::size_t levels=0u;for(auto n=dispatches.size();n;n>>=1u)++levels;
        if(!work(levels+3u))return report;
        const auto at=std::lower_bound(dispatches.begin(),dispatches.end(),ordinal,
            [](const DRW_DxfEntitiesDispatch& d,std::size_t n){return d.begin.ordinal<n;});
        if(at==dispatches.end()||at->begin.ordinal!=ordinal||at->events!=2u
            ||at->firstEvent>=row.observed->size()||row.observed->size()-at->firstEvent<2u) {
            fail(S::EntitiesDeliveryMismatch,table.first);return report;
        }
        for(std::size_t i=0;i<2u;++i) {
            const auto& observed=(*row.observed)[at->firstEvent+i];const auto& event=observed.event;
            const auto* model=dynamic_cast<const DRW_Table*>(observed.model.get());
            if(!work(1u))return report;
            if(!observed.valueObserved||!model||event.handle!=table.first||model->handle!=table.first
                ||event.owner!=table.second.raw.parentHandle||model->parentHandle!=table.second.raw.parentHandle
                ||event.callback!=(i?DRW_DxfEntitiesCallback::addTable:DRW_DxfEntitiesCallback::TableSource)
                ||event.origin!=(i?DRW_DxfEntitiesDeliveryEvent::Origin::Parser:DRW_DxfEntitiesDeliveryEvent::Origin::SourceObserver)
                ||(!i&&!observed.raw)) {fail(S::EntitiesDeliveryMismatch,table.first);return report;}
        }
        ++report.entitiesDeliveredTablesMatched;
    }
    if(pendingBlocks.empty())return report;
    // One bounded reverse index per report, not a full scan for each selected
    // ATTDEF/block-content use. Duplicate definitions cannot borrow a first hit.
    using BlockIndex=std::pair<std::uint32_t,std::uint32_t>;
    const auto n=source.blockSources.size();std::size_t bytes=0u,indexWork=0u,levels=0u;
    for(auto k=n;k;k>>=1u)++levels;
    if(!addAssociativeSlotBytes(n,sizeof(BlockIndex),bytes)||!workspace(bytes)
        ||!addAssociativeSlotBytes(n,levels+1u,indexWork)||!work(indexWork)) {report.state=S::WorkLimit;return report;}
    std::vector<BlockIndex> index;index.reserve(n);
    for(const auto& block:source.blockSources)if(block.second.original)index.emplace_back(block.second.original->parentHandle,block.first);
    std::sort(index.begin(),index.end());
    for(std::size_t node=0;node<pendingBlocks.size();++node) {
        const auto handle=pendingBlocks[node];
        if(!work(levels+2u))return report;
        const auto at=std::lower_bound(index.begin(),index.end(),BlockIndex{handle,0u});
        if(at==index.end()||at->first!=handle){fail(S::BlockSourceMissing,handle);return report;}
        if(at+1u!=index.end()&&(at+1u)->first==handle){fail(S::AmbiguousBlockDefinition,handle);return report;}
        const auto state=inspectTableBlockSource(data,handle,at->second,report);
        if(state!=S::Bound){fail(state,handle);return report;}
        const auto& row=source.blockSources.at(at->second);
        for(const auto& item:row.compoundBodies) {
            if(!item.second||!item.second->model||item.first>=row.membership->ranges.size()) {
                report.firstSourceBlock=at->second;fail(S::BlockSourceIncomplete,handle);return report;
            }
            const auto* insert=dynamic_cast<const DRW_Insert*>(item.second->model.get());
            if(!insert)continue;
            const auto member=row.membership->ranges[item.first].first;
            const auto diagnose=[&]() {report.firstSourceBlock=at->second;report.firstSourceMember=member;};
            ++report.blockNameReferences;
            // Charge normalization before allocating. The shared Unicode key
            // detects namespace ambiguity, not native collation equivalence.
            std::size_t nameBytes=64u,nameWork=32u;
            if(!addAssociativeSlotBytes(insert->name.size(),6u,nameBytes)
                ||!addAssociativeSlotBytes(insert->name.size(),4u,nameWork)
                ||!workspace(nameBytes)||!work(nameWork)) {report.state=S::WorkLimit;diagnose();return report;}
            std::string key;
            if(insert->name.empty()||insert->name.find('\0')!=std::string::npos
                ||!dx_symbol_output::nameKey(insert->name,key)) {fail(S::InvalidNamespace,0u);diagnose();return report;}
            const auto target=source.resourceNames.find({F::BlockRecord,std::move(key)});
            if(target==source.resourceNames.end()) {fail(S::MissingTarget,0u);diagnose();return report;}
            const auto* resource=lookup(target->second,F::BlockRecord,false,false,true);
            if(!resource) {diagnose();return report;}
            const auto* model=dynamic_cast<const DRW_Block_Record*>(resource->model.get());
            if(!model) {fail(S::ResourceProofMissing,target->second);diagnose();return report;}
            // Exact UTF-8 spelling and ASCII-case variants are admitted. A
            // wider fold-only alias remains explicitly unqualified instead of
            // binding a potentially different block by a low-information key.
            if(!dx_block_membership::equal(insert->name,model->name)) {
                fail(S::BlockNameCollationUnqualified,target->second);diagnose();return report;
            }
            if(!workspace(4u*sizeof(BlockEdge))||!work(1u)) {diagnose();return report;}
            blockEdges.push_back({node,queuedBlocks.at(target->second),at->second,member});
            ++report.blockNameBindings;
        }
    }
    // Edges were appended in source-node order above. A bounded iterative DFS
    // finds a real back edge (including self references), without recursion,
    // repeated target expansion, or an unrelated positive body hiding a cycle.
    struct Frame {std::size_t node,next;};
    const auto nodes=pendingBlocks.size();std::size_t graphBytes=sizeof(std::size_t),graphWork=0u;
    if(!addAssociativeSlotBytes(nodes,sizeof(std::size_t)+sizeof(std::uint8_t)+sizeof(Frame),graphBytes)
        ||!addAssociativeSlotBytes(nodes,8u,graphWork)||!addAssociativeSlotBytes(blockEdges.size(),8u,graphWork)
        ||!workspace(graphBytes)||!work(graphWork)) {report.state=S::WorkLimit;return report;}
    std::vector<std::size_t> offsets(nodes+1u,blockEdges.size());
    std::size_t edge=0u;
    for(std::size_t node=0;node<nodes;++node) {offsets[node]=edge;while(edge<blockEdges.size()&&blockEdges[edge].from==node)++edge;}
    std::vector<std::uint8_t> colors(nodes,0u);std::vector<Frame> stack;stack.reserve(nodes);
    for(std::size_t root=0;root<nodes;++root) {
      if (colors[root])
        continue;
      colors[root] = 1u;
      stack.push_back({root, offsets[root]});
      while (!stack.empty()) {
        auto &frame = stack.back();
        if (frame.next == offsets[frame.node + 1u]) {
          colors[frame.node] = 2u;
          stack.pop_back();
          continue;
        }
        const auto link = blockEdges[frame.next++];
        if (colors[link.to] == 1u) {
          report.firstSourceBlock = link.block;
          report.firstSourceMember = link.member;
          fail(S::BlockReferenceCycle, pendingBlocks[link.to]);
          return report;
        }
        if (!colors[link.to]) {
          colors[link.to] = 1u;
          stack.push_back({link.to, offsets[link.to]});
        }
        }
    }
    report.blockNameGraphAcyclic=true;
    return report;
    } catch (...) {report.state=S::CaptureFailed;return report;}
}

bool dx_iface::tableSourceCaptureOpen() const noexcept {
    if (!cData || m_tableSourceReadData != cData) return false;
    const auto& source = cData->m_tableDxfSource;
    return source.reader == this && !source.closed && !source.failed
        && !source.contextFailed && source.generation == cData->importGeneration
        && source.generation == 1u && cData->sourceFormat == dx_source_format::DXF;
}

namespace {
bool estimateTableResourceBytes(dx_tableResourceFamily family,const DRW_TableEntry& model,
                                std::size_t& bytes,std::size_t& items) noexcept {
    using F=dx_tableResourceFamily;
    items=0u;
    const auto plain=[&](const auto* value,auto estimate) {
        return value && estimate(*value,bytes,items);
    };
    switch (family) {
    case F::TextStyle:return model.tType==DRW::STYLE
        && plain(dynamic_cast<const DRW_Textstyle*>(&model),estimateTextStyleTypedBytes);
    case F::LineType:return model.tType==DRW::LTYPE
        && plain(dynamic_cast<const DRW_LType*>(&model),estimateLTypeTypedBytes);
    case F::AppId:return model.tType==DRW::APPID
        && plain(dynamic_cast<const DRW_AppId*>(&model),estimateAppIdTypedBytes);
    case F::Layer:return model.tType==DRW::LAYER
        && plain(dynamic_cast<const DRW_Layer*>(&model),estimateLayerTypedBytes);
    case F::BlockRecord:return model.tType==DRW::BLOCK_RECORD
        && plain(dynamic_cast<const DRW_Block_Record*>(&model),estimateBlockRecordTypedBytes);
    default:break;
    }
    switch (family) {
    case F::TableStyle: {
        const auto* value=dynamic_cast<const DRW_TableStyle*>(&model);
        return value && model.tType==DRW::TABLESTYLE && estimateTableStyleTypedBytes(*value,bytes,items);
    }
    case F::CellStyleMap: {
        const auto* value=dynamic_cast<const DRW_CellStyleMap*>(&model);
        return value && model.tType==DRW::CELLSTYLEMAP && estimateCellStyleMapTypedBytes(*value,bytes,items);
    }
    case F::Field: {
        const auto* value=dynamic_cast<const DRW_Field*>(&model);
        return value && model.tType==DRW::FIELD && estimateFieldTypedBytes(*value,bytes,items);
    }
    case F::DataLink: {
        const auto* value=dynamic_cast<const DRW_DataLink*>(&model);
        return value && model.tType==DRW::DATALINK && estimateDataLinkTypedBytes(*value,bytes,items);
    }
    case F::Dictionary: {
        const auto* value=dynamic_cast<const DRW_Dictionary*>(&model);
        return value && model.tType==DRW::DICTIONARY && estimateDictionaryTypedBytes(*value,bytes,items);
    }
    case F::XRecord: {
        const auto* value=dynamic_cast<const DRW_XRecord*>(&model);
        return value && model.tType==DRW::XRECORD && estimateXRecordTypedBytes(*value,bytes,items);
    }
    default:return false;
    }
}
} // namespace

bool dx_iface::chargeTableResource(std::size_t bytes,std::size_t items) noexcept {
    if (!tableSourceCaptureOpen()) return false;
    auto& source=cData->m_tableDxfSource;
    if (source.resourceCaptureFailed) return false;
    if (!addAssociativeRetainedBytes(sizeof(dx_data::TableDxfSourceCapture::Resource)
            +8u*sizeof(void*),bytes)
        || source.resourceRecords>=source.maxResourceRecords
        || source.resourceItems>source.maxResourceItems || items>source.maxResourceItems-source.resourceItems
        || source.resourceBytes>source.maxResourceBytes || bytes>source.maxResourceBytes-source.resourceBytes) {
        source.resourceCaptureFailed=true; return false;
    }
    ++source.resourceRecords; source.resourceItems+=items; source.resourceBytes+=bytes;
    return true;
}

template<class T> void dx_iface::retainTableResource(dx_tableResourceFamily family,const T& data) noexcept {
    if (!tableSourceCaptureOpen() || data.handle==0u) return;
    auto& source=cData->m_tableDxfSource;
    if (source.resourceCaptureFailed) return;
    const auto pending=source.resources.find(data.handle);
    const bool symbol=pending!=source.resources.end() && pending->second.awaitingSymbol
        && pending->second.family==family && !pending->second.model;
    if (pending!=source.resources.end() && !symbol) {source.resourceCaptureFailed=true;return;}
    std::size_t bytes=0u,items=0u;
    const auto* map=dynamic_cast<const DRW_CellStyleMap*>(&data);
    using F=dx_tableResourceFamily;
    const bool named=family==F::TextStyle || family==F::LineType || family==F::BlockRecord
        || family==F::AppId || family==F::Layer;
    if (!estimateTableResourceBytes(family,data,bytes,items)
        || !addTableSourceObjectNodeBytes(data,bytes)
        || (map && !addAssociativeSlotBytes(map->m_cellStyles.size(),sizeof(int)+4u*sizeof(void*),bytes))
        || (named && (!addAssociativeSlotBytes(data.name.size(),3u,bytes)
            || !addAssociativeRetainedBytes(sizeof(std::pair<F,UTF8STRING>)+8u*sizeof(void*)+1u,bytes)))) {
        source.resourceCaptureFailed=true; return;
    }
    if (!chargeTableResource(bytes,items)) return;
    try {
        dx_data::TableDxfSourceCapture::Resource resource;
        resource.family=family;resource.owner=data.parentHandle;
        auto model=std::make_shared<T>(data);
        if(auto* style=dynamic_cast<DRW_TableStyle*>(model.get()))
            resource.namespaceComplete=style->finalizeDxfNestedStyles();
        resource.model=std::move(model);
        if (named) {
            std::string key;
            const auto* textStyle=dynamic_cast<const DRW_Textstyle*>(&data);
            const bool unnamedShape=textStyle && (textStyle->flags&1)!=0 && data.name.empty();
            resource.invalidName=!unnamedShape && (data.name.empty() || data.name.find('\0')!=std::string::npos
                || !dx_symbol_output::nameKey(data.name,key));
            if (!resource.invalidName && !unnamedShape) {
                const auto name=source.resourceNames.emplace(std::make_pair(family,std::move(key)),data.handle);
                if (!name.second) {
                    resource.ambiguousName=true;
                    const auto previous=source.resources.find(name.first->second);
                    if (previous!=source.resources.end()) previous->second.ambiguousName=true;
                    else source.resourceCaptureFailed=true;
                }
            }
        }
        if (map) {
            resource.namespaceComplete=map->finalizeDxf();
            for (const auto& style:map->m_cellStyles) {
                if (!resource.styleIds.insert(style.m_id).second) resource.duplicateStyleId=true;
                if (style.m_id<=0 || (style.m_id>4 && style.m_id<101)) resource.invalidStyleId=true;
            }
        }
        if (const auto* dictionary=dynamic_cast<const DRW_Dictionary*>(&data)) {
            resource.namespaceComplete=dictionary->hasCompleteDxfEntries();
            for (const auto& entry:dictionary->m_entries) {
                if (entry.m_name!="ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP") continue;
                ++resource.cellMapEntries; resource.cellMapTarget=entry.m_handle;
                using Role=DRW_Dictionary::Entry::DxfHandleCode;
                resource.cellMapOwnerEdge=entry.m_dxfHandleCode==Role::SoftOwner
                    || entry.m_dxfHandleCode==Role::HardOwner;
            }
        }
        if(symbol) {
            resource.raw=std::move(pending->second.raw);
            resource.rawTypedMismatch=pending->second.rawTypedMismatch;
            pending->second=std::move(resource);
            proveTableResourceSource(data.handle);
        } else if (!source.resources.emplace(data.handle,std::move(resource)).second) source.resourceCaptureFailed=true;
    } catch (...) {source.resourceCaptureFailed=true;}
}

void dx_iface::retainTableEntityIdentity(const DRW_Entity& data) noexcept {
    if (!tableSourceCaptureOpen() || data.handle==0u || data.eType==DRW::TABLE) return;
    auto& source=cData->m_tableDxfSource;
    if (source.resourceCaptureFailed) return;
    const auto pending=source.resources.find(data.handle);
    if(pending!=source.resources.end()) {
        auto& row=pending->second;
        const auto* definition=dynamic_cast<const DRW_Attdef*>(&data);
        if(!definition||!row.awaitingAttdef||!row.attdefModel||!row.raw
            ||row.family!=dx_tableResourceFamily::AttributeDefinition) {
            source.resourceCaptureFailed=true;return;
        }
        row.awaitingAttdef=false;
        if(!source.attdefPending){source.resourceProofCaptureFailed=true;return;}
        --source.attdefPending;
        std::size_t work=0u;
        if(!dxfAttdef::Decoder::hasNoNativeWriteBindings(*definition)
            ||!estimateTypedEntityRetainedBytes(*definition,sizeof(DRW_Attdef),work)
            ||source.resourceProofWork>source.maxResourceProofWork
            ||work>source.maxResourceProofWork-source.resourceProofWork) {
            source.resourceProofCaptureFailed=true;return;
        }
        source.resourceProofWork+=work;
        const auto equal=[&](const DRW_Variant& a,const DRW_Variant& b) noexcept {
            return standardDwgVariantEqual(a,b,row.raw->m_version);
        };
        row.attdefPairMatched=dxfAttdef::Decoder::observe(*definition)==row.attdefState
            &&dxfAttdef::Decoder::sameModel(*definition,*row.attdefModel,equal);
        if(!row.attdefPairMatched)source.resourceProofCaptureFailed=true;
        else proveAttdefSourceFields(data.handle);
        pairAttdefOrigin(row,*definition);
        return;
    }
    if (!chargeTableResource(0u,0u)) return;
    try {
        dx_data::TableDxfSourceCapture::Resource resource;
        resource.family=dynamic_cast<const DRW_Attdef*>(&data)
            ?dx_tableResourceFamily::AttributeDefinition:dx_tableResourceFamily::Entity;
        resource.owner=data.parentHandle;
        if (!source.resources.emplace(data.handle,std::move(resource)).second) source.resourceCaptureFailed=true;
    } catch (...) {source.resourceCaptureFailed=true;}
}

bool dx_iface::wantsDxfSymbolSource() const {return tableSourceCaptureOpen();}
bool dx_iface::wantsDxfResourceSource() const {return tableSourceCaptureOpen();}
bool dx_iface::wantsDxfNamespaceSource() const {return tableSourceCaptureOpen();}

bool dx_iface::wantsDxfRootDictionarySource() const {return tableSourceCaptureOpen();}
bool dx_iface::wantsDxfDictionarySource() const {return tableSourceCaptureOpen();}
bool dx_iface::wantsDxfPointCloudDefinitionSource() const {
    return tableSourceCaptureOpen();
}

bool dx_iface::wantsDxfBlockRecordSource() const {return tableSourceCaptureOpen();}

namespace {
bool blockSourceModelEqual(const DRW_Block& a,const DRW_Block& b,DRW::Version version,bool reconciled) noexcept {
    const auto real=[](double x,double y){return std::memcmp(&x,&y,sizeof(x))==0;};
    const auto point=[&](const DRW_Coord& x,const DRW_Coord& y){return real(x.x,y.x)&&real(x.y,y.y)&&real(x.z,y.z);};
    const auto variant=[&](const DRW_Variant& x,const DRW_Variant& y){return standardDwgVariantEqual(x,y,version);};
    return dxfAttdef::Decoder::sameEntityModel(a,b,variant)
        &&point(a.basePoint,b.basePoint)&&point(a.extPoint,b.extPoint)
        &&real(a.thickness,b.thickness)&&real(a.xAxisAngle,b.xAxisAngle)
        &&a.flags==b.flags&&a.xrefUnloaded==b.xrefUnloaded&&a.xrefPath==b.xrefPath
        &&a.description==b.description&&a.hasDescription==b.hasDescription&&a.getIsEnd()==b.getIsEnd()
        &&(reconciled||(a.name==b.name&&a.insUnits==b.insUnits&&a.previewData==b.previewData));
}
}

bool dx_iface::wantsDxfBlockSource() const {
    if(!tableSourceCaptureOpen())return false;
    const auto version=sourceVersionFromDxfHeader(cData->headerC,DRW::UNKNOWNV);
    return version>=DRW::AC1021&&version<=DRW::AC1032;
}

bool dx_iface::chargeDxfBlockSource(const DRW_Block& value,const DRW_RawDxfObject* raw) noexcept {
    auto& source=cData->m_tableDxfSource;
    std::size_t model=0u,bytes=0u,rawBytes=0u,work=0u;
    const auto groups=raw?raw->groups.size():0u;
    if(!dxfAttdef::Decoder::hasNoNativeEntityWriteBindings(value)
        ||!estimateTypedBlockRetainedBytes(value,false,model)
        ||!addAssociativeRetainedBytes(sizeof(DRW_Block)+8u*sizeof(void*),model)
        ||!addAssociativeSlotBytes(model,2u,bytes) // copy temporaries plus owned snapshot
        ||!addAssociativeRetainedBytes(sizeof(dx_data::TableDxfSourceCapture::BlockSource)+8u*sizeof(void*),bytes)
        ||(raw&&!estimateRawDxfObjectBytes(*raw,rawBytes))
        ||!addAssociativeRetainedBytes(rawBytes,bytes)
        ||!addAssociativeRetainedBytes(bytes,work)
        ||source.blockSourceBytes>source.maxBlockSourceBytes||bytes>source.maxBlockSourceBytes-source.blockSourceBytes
        ||source.blockSourceGroups>source.maxBlockSourceGroups||groups>source.maxBlockSourceGroups-source.blockSourceGroups
        ||source.blockSourceWork>source.maxBlockSourceWork||work>source.maxBlockSourceWork-source.blockSourceWork) {
        source.blockSourceCaptureFailed=true;return false;
    }
    source.blockSourceBytes+=bytes;source.blockSourceGroups+=groups;source.blockSourceWork+=work;
    return true;
}

void dx_iface::addDxfBlockBeginSource(const DRW_Block& value,const DRW_RawDxfObject& raw) {
    retainDxfBlockSource(value,raw,false);
}
void dx_iface::addDxfBlockEndSource(const DRW_Block& value,const DRW_RawDxfObject& raw) {
    retainDxfBlockSource(value,raw,true);
}

void dx_iface::captureDxfBlockReadContext(AttdefOriginBlock& row) noexcept {
    auto& s=cData->m_tableDxfSource;dxfRW::DxfReadContext live;
    if(!s.entitiesReadInput||!s.entitiesReadInput->getDxfReadContext(live)
        ||(live.sourceVersion==DRW::AC1018?live.codecVersion!=DRW::AC1015:
            (live.sourceVersion<DRW::AC1021||live.sourceVersion>DRW::AC1032||live.codecVersion!=DRW::AC1021))
        ||live.codecCodePage.size()>128u)return;
    using C=dx_data::TableDxfSourceCapture::EntitiesReadContext;
    std::size_t bytes=sizeof(C)+8u*sizeof(void*);
    if(!addAssociativeRetainedBytes(live.codecCodePage.size(),bytes)||!addAssociativeRetainedBytes(live.declaration.size(),bytes)
        ||s.blockSourceBytes>s.maxBlockSourceBytes||bytes>s.maxBlockSourceBytes-s.blockSourceBytes
        ||s.blockSourceWork>s.maxBlockSourceWork||bytes>s.maxBlockSourceWork-s.blockSourceWork){s.blockSourceCaptureFailed=true;return;}
    s.blockSourceBytes+=bytes;s.blockSourceWork+=bytes;
    try {
        C context;context.sourceVersion=live.sourceVersion;context.codecVersion=live.codecVersion;
        context.codecCodePage=live.codecCodePage;context.declaration=live.declaration;context.hasDeclaration=live.hasDeclaration;
        context.compatibilityProfile=live.compatibilityProfile;context.textEncoding=live.textEncoding;context.codePagePolicy=live.codePagePolicy;
        context.applyExtrusion=live.applyExtrusion;context.binary=live.binary;context.captured=true;
        row.context=std::make_shared<const C>(std::move(context));row.contextOwner=row.context;row.contextMatched=true;
    }catch(...){s.blockSourceCaptureFailed=true;}
}

void dx_iface::observeDxfBlockReadContext(AttdefOriginBlock& row) noexcept {
  if (!row.contextMatched)
    return;
  const auto &c = row.context;
  dxfRW::DxfReadContext live;
  const auto *input = cData->m_tableDxfSource.entitiesReadInput;
  if (!c || c.get() != row.contextOwner.get() ||
      c.owner_before(row.contextOwner) || row.contextOwner.owner_before(c) ||
      !input || !input->getDxfReadContext(live) ||
      std::tie(c->sourceVersion, c->codecVersion, c->codecCodePage,
               c->declaration, c->hasDeclaration, c->compatibilityProfile,
               c->textEncoding, c->codePagePolicy, c->applyExtrusion,
               c->binary) !=
          std::tie(live.sourceVersion, live.codecVersion, live.codecCodePage,
                   live.declaration, live.hasDeclaration,
                   live.compatibilityProfile, live.textEncoding,
                   live.codePagePolicy, live.applyExtrusion, live.binary))
    row.contextMatched = false;
}

void dx_iface::observeDxfBlockOrigin(AttdefOriginBlock& row,dxfRW::DxfBlockSourceView::Phase phase,const DRW_Entity* model,
    const DRW_RawDxfObject* raw,const DRW_DxfBlockChildrenSource* physical,const DRW_DxfBlockDeliverySource* delivery,
    const DRW_DxfBlockDeliveryEvent* event,std::uint64_t scope,std::size_t index) noexcept {
    using P=dxfRW::DxfBlockSourceView::Phase;auto& s=cData->m_tableDxfSource;
    if(row.originFailed||s.blockOriginCaptureFailed)return;
    if(s.blockOriginWork>s.maxBlockOriginWork||128u>s.maxBlockOriginWork-s.blockOriginWork){s.blockOriginCaptureFailed=true;return;}
    s.blockOriginWork+=128u;dxfRW::DxfBlockSourceView view;const auto* input=s.entitiesReadInput;
    const auto fail=[&](){row.originFailed=true;};
    if(!input||!input->getDxfBlockSourceView(view)||view.phase!=phase||!row.original
        ||view.blockHandle!=row.original->handle||view.blockRecord!=row.original->parentHandle){fail();return;}
    const auto current=static_cast<unsigned>(phase);
    if(current<=4u) {
        const auto expected=current==1u?0u:current==2u?1u:current==3u?3u:7u;
        if(row.originPhases!=expected||!view.block||view.block!=model||!view.source){fail();return;}
        const auto state=dxfAttdef::Decoder::entityCursor(*model);
        if(state.present!=view.originalPendingXdata||state.coordinateMask!=view.originalCoordinateMask){fail();return;}
        if(phase==P::BeginSource||phase==P::EndSource) {
            if(raw!=view.source){fail();return;}row.publishedEndpoint=view.block;row.publishedEndpointRaw=view.source;
        } else {
            if(row.publishedEndpoint!=view.block||row.publishedEndpointRaw!=view.source){fail();return;}
            row.publishedEndpoint=nullptr;row.publishedEndpointRaw=nullptr;
        }
        row.originPhases|=static_cast<std::uint16_t>(1u<<(current-1u));return;
    }
    if(phase==P::Children) {
        if(row.originPhases!=15u||!physical||physical!=view.physical){fail();return;}
        row.publishedChildren=physical;row.originPhases|=16u;return;
    }
    if(phase==P::Manifest) {
        if(row.originPhases!=31u||!delivery||delivery!=view.delivery||view.physical!=row.publishedChildren||view.scope!=delivery->scopeId){fail();return;}
        row.publishedDelivery=delivery;row.originPhases|=32u;return;
    }
    if(!row.delivery||view.delivery!=row.publishedDelivery||view.physical!=row.publishedChildren||view.scope!=row.delivery->scopeId){fail();return;}
    if(phase==P::Finish||phase==P::Close) {
        const auto expected=phase==P::Finish?63u:127u;
        if(row.originPhases!=expected||row.originPending||row.originEvents!=row.delivery->events.size()
            ||(phase==P::Finish&&scope!=view.scope)){fail();return;}
        row.originPhases|=phase==P::Finish?64u:128u;
        if(phase==P::Close){row.publishedChildren=nullptr;row.publishedDelivery=nullptr;}return;
    }
    if(row.originPhases!=63u||index!=view.index||index!=row.originEvents||scope!=view.scope
        ||!event||event!=view.event||index>=row.delivery->events.size()){fail();return;}
    if(phase==P::CallbackBegin) {
        if(row.originPending){fail();return;}row.originPending=true;row.originValue=false;
    } else if(phase==P::CallbackValue) {
        if(!row.originPending||row.originValue||model!=view.entity||raw!=view.raw){fail();return;}
        if(model){const auto state=dxfAttdef::Decoder::entityCursor(*model);
            if(state.present!=view.originalPendingXdata||state.coordinateMask!=view.originalCoordinateMask){fail();return;}}
        row.originValue=true;
    } else if(phase==P::CallbackEnd) {
        if(!row.originPending||!row.originValue){fail();return;}row.originPending=false;row.originValue=false;++row.originEvents;
    } else fail();
}

void dx_iface::retainDxfBlockSource(const DRW_Block& value,const DRW_RawDxfObject& raw,bool footer) noexcept {
    if(!cData)return;
    auto& source=cData->m_tableDxfSource;
    const auto fail=[&](){source.blockSourceCaptureFailed=true;};
    if(!tableSourceCaptureOpen()){fail();return;}
    if(source.blockSourceCaptureFailed)return;
    if(value.eType!=DRW::BLOCK||value.getIsEnd()!=footer||!value.handle
        ||!asciiIdentifierEquals(raw.name,footer?"ENDBLK":"BLOCK")
        ||raw.handle!=value.handle||raw.parentHandle!=value.parentHandle
        ||raw.m_version!=sourceVersionFromDxfHeader(cData->headerC,DRW::UNKNOWNV)
        ||(raw.m_version!=DRW::AC1018&&raw.m_version<DRW::AC1021)||raw.m_version>DRW::AC1032
        ||raw.rawValues.size()!=raw.groups.size()) {fail();return;}
    if(!footer&&(source.blockSourceActive||source.blockSources.count(value.handle)
        ||source.blockSources.size()>=source.maxBlockSourceRecords)) {fail();return;}
    auto existing=source.blockSources.find(source.blockSourceActive);
    if(footer&&(existing==source.blockSources.end()||!existing->second.beginPaired||existing->second.footer
        ||!currentBlock||currentBlock==cData->mBlock||currentBlock->handle!=source.blockSourceActive)) {fail();return;}
    const auto groups=raw.groups.size();
    if(source.blockSourceGroups>source.maxBlockSourceGroups||groups>source.maxBlockSourceGroups-source.blockSourceGroups
        ||groups>source.maxBlockSourceWork/64u||source.blockSourceWork>source.maxBlockSourceWork-groups*64u) {fail();return;}
    source.blockSourceWork+=groups*64u; // charge scalar inspection BEFORE visiting it
    for(const auto& field:raw.groups)
        if((field.type()!=DRW_Variant::STRING&&field.type()!=DRW_Variant::INTEGER
                &&field.type()!=DRW_Variant::INTEGER64&&field.type()!=DRW_Variant::DOUBLE)
            ||(field.type()==DRW_Variant::STRING&&!field.content.s)
            ||field.isLayerRef()||field.rawDwgLayerReference()!=0u||field.dwgCmColorValue()) {fail();return;}
    if(!chargeDxfBlockSource(value,&raw))return;
    try {
        const auto cursor=dxfAttdef::Decoder::entityCursor(value); // original, before copying
        auto model=std::make_shared<const DRW_Block>(value);
        auto body=std::make_shared<const DRW_RawDxfObject>(raw);
        if(footer) {
            observeDxfBlockReadContext(existing->second);
            if(existing->second.context&&(raw.m_version!=existing->second.context->sourceVersion||raw.hasRawValues==existing->second.context->binary))existing->second.contextMatched=false;
            existing->second.footerCursor=cursor;existing->second.footer=std::move(model);
            existing->second.endRaw=std::move(body);
            observeDxfBlockOrigin(existing->second,dxfRW::DxfBlockSourceView::Phase::EndSource,&value,&raw);
        } else {
            dx_data::TableDxfSourceCapture::BlockSource row;
            captureDxfBlockReadContext(row);
            if(row.context&&(raw.m_version!=row.context->sourceVersion||raw.hasRawValues==row.context->binary))row.contextMatched=false;
            row.originalCursor=cursor;row.original=std::move(model);row.beginRaw=std::move(body);
            observeDxfBlockOrigin(row,dxfRW::DxfBlockSourceView::Phase::BeginSource,&value,&raw);
            row.deliveryExpected=wantsDxfBlockDeliverySource();
            if(!source.blockSources.emplace(value.handle,std::move(row)).second){fail();return;}
            source.blockSourceActive=value.handle;++source.blockSourcePending;
        }
    } catch(...) {fail();}
}

void dx_iface::pairDxfBlockSource(const DRW_Block& value,bool footer) noexcept {
    if(!tableSourceCaptureOpen())return;
    auto& source=cData->m_tableDxfSource;
    if(source.blockSourceCaptureFailed||!source.blockSourceActive)return;
    const auto found=source.blockSources.find(source.blockSourceActive);
    if(found==source.blockSources.end()){source.blockSourceCaptureFailed=true;return;}
    auto& row=found->second;
    observeDxfBlockReadContext(row);
    observeDxfBlockOrigin(row,footer?dxfRW::DxfBlockSourceView::Phase::EndTyped:dxfRW::DxfBlockSourceView::Phase::BeginTyped,&value);
    const auto* original=footer?row.footer.get():row.original.get();
    const auto cursor=footer?row.footerCursor:row.originalCursor;
    const auto version=row.beginRaw->m_version;
    if(!original||(footer?row.footerPaired:row.beginPaired)
        ||!(cursor==dxfAttdef::Decoder::entityCursor(value))
        ||!blockSourceModelEqual(*original,value,version,!footer)
        ||!chargeDxfBlockSource(value,nullptr)) {source.blockSourceCaptureFailed=true;return;}
    if(footer) {row.footerPaired=true;return;}
    try {row.effective=std::make_shared<const DRW_Block>(value);row.beginPaired=true;}
    catch(...) {source.blockSourceCaptureFailed=true;}
}

void dx_iface::closeDxfBlockSource() noexcept {
    if(!tableSourceCaptureOpen())return;
    auto& source=cData->m_tableDxfSource;
    if(!source.blockSourceActive)return;
    const auto found=source.blockSources.find(source.blockSourceActive);
    if(found==source.blockSources.end()||!currentBlock||currentBlock==cData->mBlock
        ||currentBlock->handle!=source.blockSourceActive)source.blockSourceCaptureFailed=true;
    if(found!=source.blockSources.end()) {
        auto& row=found->second;
        observeDxfBlockOrigin(row,dxfRW::DxfBlockSourceView::Phase::Close);
        row.publishedEndpoint=nullptr;row.publishedEndpointRaw=nullptr;row.publishedChildren=nullptr;row.publishedDelivery=nullptr;
        if(row.closed||!row.beginPaired||!row.footerPaired)source.blockSourceCaptureFailed=true;
        if(row.deliveryExpected&&!row.deliveryFinished)source.blockDeliveryCaptureFailed=true;
        row.closed=true;
        if(source.blockSourcePending)--source.blockSourcePending;else source.blockSourceCaptureFailed=true;
        if(row.beginPaired&&row.footerPaired&&!source.blockSourceCaptureFailed)proveDxfBlockSource(found->first);
        closeAttdefOrigins(found->first);
    }
    source.blockSourceActive=0u;
}

void dx_iface::proveDxfBlockSource(std::uint32_t handle) noexcept {
    auto& source=cData->m_tableDxfSource;
    const auto found=source.blockSources.find(handle);
    if(found==source.blockSources.end()||source.blockSourceCaptureFailed)return;
    auto& row=found->second;
    if(!row.original||!row.effective||!row.footer||!row.beginRaw||!row.endRaw||!row.contextMatched||!row.context)return;
    try {
        for(bool footer:{false,true}) {
            const auto& raw=footer?*row.endRaw:*row.beginRaw;
            const auto& model=footer?*row.footer:*row.original;
            const auto cursor=footer?row.footerCursor:row.originalCursor;
            auto& matched=footer?row.footerFieldsMatched:row.beginFieldsMatched;
            auto& profile=footer?row.endProfile:row.beginProfile;
            std::size_t rawBytes=0u,modelBytes=0u,bytes=0u,work=8192u;
            if(!estimateRawDxfObjectBytes(raw,rawBytes)||!estimateTypedBlockRetainedBytes(model,false,modelBytes)
                ||!addAssociativeRetainedBytes(sizeof(DRW_Block),modelBytes)
                ||!addAssociativeSlotBytes(rawBytes,3u,bytes)
                ||!addAssociativeRetainedBytes(modelBytes,bytes)
                ||!addAssociativeSlotBytes(raw.groups.size(),sizeof(dx_attdef_source::Span),bytes)
                ||!addAssociativeRetainedBytes(bytes,work)||!addAssociativeSlotBytes(raw.groups.size(),64u,work)
                ||source.blockSourceBytes>source.maxBlockSourceBytes||bytes>source.maxBlockSourceBytes-source.blockSourceBytes
                ||source.blockSourceWork>source.maxBlockSourceWork||work>source.maxBlockSourceWork-source.blockSourceWork) {
                source.blockSourceCaptureFailed=true;return;
            }
            source.blockSourceBytes+=bytes;source.blockSourceWork+=work;
            std::string body;
            if(!tableResourceSourceBody(raw,source.maxBlockSourceBytes,body)){source.blockSourceCaptureFailed=true;return;}
            dxfRW::DxfObjectsWriteView view{};view.bytes=body;view.version=raw.m_version;
            const auto& context=*row.context;view.binary=!raw.hasRawValues;
            // Replay the observed active codec, not a legacy declaration that
            // modern DXF may ignore. Preserve that original declaration in the
            // shared context without copying it into every replay decoder.
            view.codePage=context.codecCodePage;view.compatibilityProfile=context.compatibilityProfile;
            dx_standard_output::InputBuffer buffer(body);std::istream input(&buffer);
            auto budget=std::make_shared<DxfReadRetainedBudget>(source.maxBlockSourceBytes);
            auto reader=dx_standard_output::readerFor(input,view,budget);
            if(!reader){source.blockSourceCaptureFailed=true;return;}
            reader->setDxfTextEncoding(context.textEncoding);reader->setDxfCodePagePolicy(context.codePagePolicy);
            reader->setRecordBudget(raw.groups.size());
            // One typed variant per physical group is already covered by the
            // precharged group work. Do not require unpaid work headroom for
            // those nodes again at an otherwise exact aggregate boundary.
            reader->setTypedVariantNodeBudget(raw.groups.size());
            reader->setDecodeWorkBudget(source.maxBlockSourceWork-source.blockSourceWork);
            DRW_Block parsed;dxfBlock::Decoder decoder(parsed,footer);
            bool decoded=true,redundant=true;int code=0;
            while(buffer.position()<body.size()) {
                if(!reader->readRec(&code)||code==0){decoded=false;break;}
                // Opaque application group 3 is consumed inside the shared
                // parser and cannot impersonate the outer redundant name.
                if(!footer&&code==3)redundant=redundant&&reader->getUtf8String()==model.name;
                if(!decoder.parseCode(code,reader)){decoded=false;break;}
            }
            source.blockSourceWork+=reader->decodeWorkCount();
            if(budget->exceeded()||reader->recordBudgetExceeded()||reader->tokenByteBudgetExceeded()
                ||reader->inputByteBudgetExceeded()||reader->decodeWorkBudgetExceeded()
                ||reader->typedVariantNodeBudgetExceeded()){source.blockSourceCaptureFailed=true;return;}
            // Typed parsers can soften allocation failure into false without
            // a budget flag. An undecodable captured carrier is therefore a
            // sticky capture failure, not an ignorable field mismatch.
            if(!decoded||reader->recordCount()!=raw.groups.size()
                ||!decoder.finish(raw.m_version,true,row.original->parentHandle)) {source.blockSourceCaptureFailed=true;return;}
            if(!(cursor==dxfAttdef::Decoder::entityCursor(parsed))
                ||!blockSourceModelEqual(model,parsed,raw.m_version,false))continue;
            matched=true;
            profile=dx_block_source::audit(raw,footer,redundant);
        }
        using R=dx_data::TableDxfSourceCapture::BlockSource::Reconciliation;
        if(!row.beginFieldsMatched||!row.footerFieldsMatched||!row.beginProfile.complete()||!row.endProfile.complete()
            ||row.originalCursor.present||row.originalCursor.coordinateMask||row.footerCursor.present||row.footerCursor.coordinateMask)return;
        if(!row.original->parentHandle||row.original->parentHandle!=row.footer->parentHandle) {row.reconciliation=R::WrongOwner;return;}
        const auto record=source.resources.find(row.original->parentHandle);
        if(record==source.resources.end()||record->second.family!=dx_tableResourceFamily::BlockRecord) {row.reconciliation=R::MissingBlockRecord;return;}
        const auto& resource=record->second;
        const auto* model=dynamic_cast<const DRW_Block_Record*>(resource.model.get());
        if(source.resourceCaptureFailed||source.resourceProofCaptureFailed||!model||!resource.raw
            ||!resource.rawTypedMatched||resource.rawTypedMismatch||resource.awaitingSymbol||resource.invalidName||resource.ambiguousName
            ||resource.raw->m_version!=row.beginRaw->m_version
            ||row.effective->name!=(model->name.empty()?row.original->name:model->name)
            ||row.effective->insUnits!=model->insUnits||row.effective->previewData!=model->previewData) {row.reconciliation=R::SourceMismatch;return;}
        row.recordModel=resource.model;row.recordRaw=resource.raw;
        row.reconciliation=R::Matched;
        // Not whole-block/ATTDEF eligibility: original child order, common
        // targets, live state and exact output proof still remain necessary.
    } catch(...) {source.blockSourceCaptureFailed=true;}
}

bool dx_iface::wantsDxfBlockChildrenSource() const {
    if(!tableSourceCaptureOpen())return false;
    const auto version=sourceVersionFromDxfHeader(cData->headerC,DRW::UNKNOWNV);
    return version>=DRW::AC1021&&version<=DRW::AC1032;
}

namespace {
struct PhysicalCopyBudget {
    std::size_t &records,&groups,&bytes,&work;
    std::size_t maxRecords,maxGroups,maxBytes,maxWork;
};
// Validate/charge original physical carriers before cloning, independently of
// their BLOCK or ENTITIES scope. Scope/owner/phase checks remain with callers.
template<class Source> bool chargePhysicalSourceCopy(const Source& value,PhysicalCopyBudget budget) {
    const auto count=value.records.size();
    if(count>=budget.maxRecords||budget.records>budget.maxRecords-count-1u
        ||budget.work>budget.maxWork
        ||count+1u>(budget.maxWork-budget.work)/64u) return false;
    budget.records+=count+1u;budget.work+=(count+1u)*64u;
    std::size_t bytes=sizeof(value)+8u*sizeof(void*),groups=0u,comments=0u;
    for(std::size_t i=0;i<count;++i) {
        const auto& record=value.records[i];const auto n=record.groups.size();
        const auto next=i+1u<count?value.records[i+1u].marker:value.endMarker;
        if(record.name.empty()||record.marker.ignoredComment||record.marker.ordinal==0u
            ||record.marker.beginOffset>=record.marker.endOffset||record.endOrdinal!=next.ordinal||record.endOffset!=next.beginOffset
            ||n!=record.rawValues.size()||n!=record.spans.size()
            ||record.marker.ordinal>=record.endOrdinal||record.marker.endOffset>record.endOffset
            ||budget.groups>budget.maxGroups||n>budget.maxGroups-budget.groups
            ||budget.work>budget.maxWork||n>(budget.maxWork-budget.work)/64u
            ||!addAssociativeRetainedBytes(sizeof(record),bytes)||!addAssociativeRetainedBytes(record.name.size(),bytes)
            ||!addAssociativeSlotBytes(n,sizeof(DRW_Variant)+sizeof(UTF8STRING)+sizeof(DRW_DxfPhysicalRecordSpan),bytes)) return false;
        budget.groups+=n;budget.work+=n*64u;groups+=n;
        auto ordinal=record.marker.ordinal;auto offset=record.marker.endOffset;
        for(std::size_t j=0;j<n;++j) {
            const auto& field=record.groups[j];const auto& span=record.spans[j];
            if(ordinal==(std::numeric_limits<std::size_t>::max)()||span.ordinal!=ordinal+1u
                ||span.beginOffset<offset||span.beginOffset>=span.endOffset
                ||(span.ignoredComment&&field.code()!=999)||field.code()==0
                ||(value.binary&&!record.rawValues[j].empty())
                ||field.isLayerRef()||field.rawDwgLayerReference()!=0u||field.dwgCmColorValue()) return false;
            ordinal=span.ordinal;offset=span.endOffset;if(span.ignoredComment)++comments;
            if(field.type()==DRW_Variant::STRING) {
                if(!field.content.s)return false;
            } else if(field.type()!=DRW_Variant::INTEGER&&field.type()!=DRW_Variant::INTEGER64&&field.type()!=DRW_Variant::DOUBLE) return false;
            // The variant copy also owns dormant string/binary buffers
            // and private source spelling, not just its active scalar.
            std::size_t payload=0u;
            if(!field.estimateRetainedPayloadBytes(budget.maxBytes,payload)
                ||!addAssociativeRetainedBytes(payload,bytes)
                ||!addAssociativeRetainedBytes(record.rawValues[j].size(),bytes)) return false;
        }
        if(ordinal==(std::numeric_limits<std::size_t>::max)()||ordinal+1u!=record.endOrdinal||offset>record.endOffset) return false;
    }
    std::size_t allowance=0u;
    if(groups!=value.groups||comments!=value.ignoredComments||!addAssociativeSlotBytes(bytes,2u,allowance)
        ||budget.bytes>budget.maxBytes||allowance>budget.maxBytes-budget.bytes
        ||budget.work>budget.maxWork||allowance>budget.maxWork-budget.work) return false;
    budget.bytes+=allowance;budget.work+=allowance;
    return true;
}
}

void dx_iface::addDxfBlockChildrenSource(const DRW_DxfBlockChildrenSource& value) {
    if(!cData)return;
    auto& source=cData->m_tableDxfSource;
    const auto fail=[&](){source.blockChildrenCaptureFailed=true;};
    if(!tableSourceCaptureOpen()){fail();return;}
    if(source.blockChildrenCaptureFailed)return;
    const auto found=source.blockSources.find(value.blockHandle);
    if(value.status!=DRW_DxfBlockChildrenSource::Status::Complete||found==source.blockSources.end()
        ||source.blockSourceActive!=value.blockHandle||!currentBlock||currentBlock==cData->mBlock
        ||currentBlock->handle!=value.blockHandle||!found->second.original||!found->second.footerPaired
        ||found->second.closed||found->second.children||!found->second.beginRaw
        ||value.binary==found->second.beginRaw->hasRawValues||value.blockRecord!=found->second.original->parentHandle
        ||value.version!=sourceVersionFromDxfHeader(cData->headerC,DRW::UNKNOWNV)
        ||!value.endMarker.ordinal||value.endMarker.ignoredComment||value.endMarker.beginOffset>=value.endMarker.endOffset) {fail();return;}
    try {
        PhysicalCopyBudget budget{source.blockChildrenRecords,source.blockChildrenGroups,source.blockChildrenBytes,source.blockChildrenWork,
            source.maxBlockChildrenRecords,source.maxBlockChildrenGroups,source.maxBlockChildrenBytes,source.maxBlockChildrenWork};
        if(!chargePhysicalSourceCopy(value,budget)) {fail();return;}
        found->second.children=std::make_shared<const DRW_DxfBlockChildrenSource>(value);
        observeDxfBlockOrigin(found->second,dxfRW::DxfBlockSourceView::Phase::Children,nullptr,nullptr,&value);
        // Transport only; callback/member/body/target/output proof is separate.
    }catch(...){fail();}
}

namespace {
bool blockDeliverySpanEqual(const DRW_DxfPhysicalRecordSpan& a,const DRW_DxfPhysicalRecordSpan& b) noexcept {
    return a.ordinal==b.ordinal&&a.beginOffset==b.beginOffset&&a.endOffset==b.endOffset&&a.ignoredComment==b.ignoredComment;
}
bool blockDeliveryEventEqual(const DRW_DxfBlockDeliveryEvent& a,const DRW_DxfBlockDeliveryEvent& b) noexcept {
    return a.dispatch==b.dispatch&&a.callback==b.callback&&a.entityType==b.entityType
        &&a.handle==b.handle&&a.owner==b.owner&&a.hasValue==b.hasValue;
}
bool blockDeliveryRawMatches(const DRW_DxfPhysicalEntitySource& physical,const DRW_RawDxfObject& raw,bool binary) noexcept {
    if(raw.name!=physical.name||raw.hasRawValues==binary||raw.groups.size()!=raw.rawValues.size())return false;
    std::size_t at=0;
    for(std::size_t i=0;i<physical.groups.size();++i) {
        if(physical.spans[i].ignoredComment)continue;
        if(at>=raw.groups.size())return false;
        const auto& a=physical.groups[i];const auto& b=raw.groups[at];
        if(a.code()!=b.code()||a.type()!=b.type()||raw.rawValues[at]!=physical.rawValues[i])return false;
        switch(a.type()) {
        case DRW_Variant::STRING:if(!a.content.s||!b.content.s||*a.content.s!=*b.content.s)return false;break;
        case DRW_Variant::INTEGER:if(a.i_val()!=b.i_val())return false;break;
        case DRW_Variant::INTEGER64:if(a.i64_val()!=b.i64_val())return false;break;
        case DRW_Variant::DOUBLE:if(a.d_val()!=b.d_val()||std::signbit(a.d_val())!=std::signbit(b.d_val()))return false;break;
        default:return false;
        }
        ++at;
    }
    return at==raw.groups.size();
}
}

bool dx_iface::wantsDxfEntitiesSource() const {
    if(!tableSourceCaptureOpen())return false;
    const auto version=sourceVersionFromDxfHeader(cData->headerC,DRW::UNKNOWNV);
    return version>=DRW::AC1021&&version<=DRW::AC1032;
}

void dx_iface::addDxfEntitiesSource(const DRW_DxfEntitiesSource& value) {
  if (!cData)
    return;
  auto &s = cData->m_tableDxfSource;
  const auto fail = [&]() { s.entitiesCaptureFailed = true; };
  if (!tableSourceCaptureOpen()) {
    fail();
    return;
  }
    if(s.entitiesCaptureFailed)return;
    if(value.status!=DRW_DxfEntitiesSource::Status::Complete||!value.scopeId||!cData->m_entitiesContainerIdentity.value
        ||s.entitiesSources.size()>=s.maxEntitiesSections||currentBlock!=cData->mBlock
        ||value.version!=sourceVersionFromDxfHeader(cData->headerC,DRW::UNKNOWNV)
        ||!value.beginMarker.ordinal||value.beginMarker.ignoredComment||value.endMarker.ignoredComment
        ||value.beginMarker.beginOffset>=value.beginMarker.endOffset||value.endMarker.beginOffset>=value.endMarker.endOffset) {fail();return;}
    dxfRW::DxfEntitiesDeliveryTicketPtr ticket;
    if(value.version==DRW::AC1018&&m_legacyIdentityObservationEnabled) {
        if(!s.entitiesReadInput||!(ticket=s.entitiesReadInput->dxfEntitiesSourceTicket(value))) {fail();return;}
    }
    const auto first=value.records.empty()?value.endMarker:value.records.front().marker;
    if(!blockDeliverySpanEqual(first,value.beginMarker)) {fail();return;}
    if(!s.entitiesSources.empty()) {
        const auto& last=*s.entitiesSources.back().physical;
        if(value.scopeId<=last.scopeId||value.binary!=last.binary||value.beginMarker.ordinal<=last.endMarker.ordinal
            ||value.beginMarker.beginOffset<last.endMarker.endOffset) {fail();return;}
    }
    try {
        PhysicalCopyBudget budget{s.entitiesRecords,s.entitiesGroups,s.entitiesBytes,s.entitiesWork,
            s.maxEntitiesRecords,s.maxEntitiesGroups,s.maxEntitiesBytes,s.maxEntitiesWork};
        if(!chargePhysicalSourceCopy(value,budget)) {fail();return;}
        std::size_t extra=sizeof(dx_data::TableDxfSourceCapture::EntitiesSource)+16u*sizeof(void*),names=0u;
        for(const auto& record:value.records)if(dx_block_membership::equal(record.name,"ACAD_TABLE"))++names;
        if(!addAssociativeSlotBytes(names,sizeof(dx_data::TableDxfSourceCapture::EntitiesTableOrigin)+8u*sizeof(void*),extra)
            ||s.entitiesBytes>s.maxEntitiesBytes||extra>s.maxEntitiesBytes-s.entitiesBytes
            ||s.entitiesWork>s.maxEntitiesWork||extra>s.maxEntitiesWork-s.entitiesWork) {fail();return;}
        s.entitiesBytes+=extra;s.entitiesWork+=extra;
        auto physical=std::make_shared<const DRW_DxfEntitiesSource>(value);const auto section=s.entitiesSources.size();
        s.entitiesSources.push_back({cData,s.generation,cData->m_entitiesContainerIdentity.value,physical,ticket});
        for(std::size_t i=0;i<physical->records.size();++i) {
            const auto& record=physical->records[i];if(!dx_block_membership::equal(record.name,"ACAD_TABLE"))continue;
            const auto id=dx_block_membership::identity(record);
            if(id.reason!=dx_block_membership::Reason::Matched
                ||!s.entitiesTables.emplace(id.self,dx_data::TableDxfSourceCapture::EntitiesTableOrigin{section,i,physical}).second)
                s.entitiesTableIdentityFailed=true;
        }
    }catch(...){fail();}
}

bool dx_iface::wantsDxfBlockDeliverySource() const {return wantsDxfBlockChildrenSource();}

namespace {
bool entitiesEventEqual(const DRW_DxfEntitiesDeliveryEvent& a,const DRW_DxfEntitiesDeliveryEvent& b) noexcept {
    return a.dispatch==b.dispatch&&a.callback==b.callback&&a.origin==b.origin&&a.entityType==b.entityType
        &&a.handle==b.handle&&a.owner==b.owner&&a.hasValue==b.hasValue;
}
bool entitiesEventValid(const DRW_DxfEntitiesDeliveryEvent& e) noexcept {
    using C=DRW_DxfEntitiesCallback;using O=DRW_DxfEntitiesDeliveryEvent::Origin;
    const bool source=e.callback==C::TableSource||e.callback==C::AttdefSource;
    return e.callback<C::Count&&e.origin<=O::ProxyRendering
        &&(e.hasValue||(!e.entityType&&!e.handle&&!e.owner))
        &&(source?(e.origin==O::SourceObserver):(e.origin!=O::SourceObserver))
        &&(e.callback!=C::addRawDxfEntity||(e.entityType==0&&e.origin==O::Parser));
}
}

bool dx_iface::wantsDxfEntitiesDeliverySource() const {return wantsDxfEntitiesSource();}

bool dx_iface::concreteEntitiesBodyChildren(const DRW_Entity& value) noexcept {
    if(const auto* pl=dynamic_cast<const DRW_Polyline*>(&value)) {
        const auto* footer=pl->seqEndEntity.get();if(footer&&typeid(*footer)!=typeid(DRW_SeqEnd))return false;
        for(const auto& vertex:pl->vertlist) {const auto* v=vertex.get();if(v&&typeid(*v)!=typeid(DRW_Vertex))return false;}
    }
    if(const auto* insert=dynamic_cast<const DRW_Insert*>(&value)) {
        const auto* footer=insert->seqEndEntity.get();if(footer&&typeid(*footer)!=typeid(DRW_SeqEnd))return false;
        for(const auto& attribute:insert->attlist)if(attribute) {
            const auto* a=attribute.get();if(typeid(*a)!=typeid(DRW_Attrib))return false;
            const auto* nested=a->mtext.get();if(nested&&typeid(*nested)!=typeid(DRW_MText))return false;
        }
    }
    if(const auto* definition=dynamic_cast<const DRW_Attdef*>(&value)) {const auto* nested=definition->mtext.get();if(nested&&typeid(*nested)!=typeid(DRW_MText))return false;}
    return true;
}

bool dx_iface::chargeEntitiesDelivery(std::size_t bytes,std::size_t work) noexcept {
    auto& s=cData->m_tableDxfSource;
    if(s.entitiesDeliveryBytes>s.maxEntitiesDeliveryBytes||bytes>s.maxEntitiesDeliveryBytes-s.entitiesDeliveryBytes
        ||s.entitiesDeliveryWork>s.maxEntitiesDeliveryWork||work>s.maxEntitiesDeliveryWork-s.entitiesDeliveryWork) {
        s.entitiesDeliveryCaptureFailed=true;return false;
    }
    s.entitiesDeliveryBytes+=bytes;s.entitiesDeliveryWork+=work;return true;
}

bool dx_iface::startEntitiesDeliveryScope(std::uint64_t scope) noexcept {
    auto& s=cData->m_tableDxfSource;auto& p=s.entitiesPending;
    if(p.scope)return p.scope==scope;
    if(!scope||!cData->m_entitiesContainerIdentity.value||s.entitiesDeliveryScopes>=s.maxEntitiesDeliveryScopes
        ||s.entitiesDeliveries.size()!=s.entitiesSources.size()
        ||(!s.entitiesDeliveries.empty()&&scope<=s.entitiesDeliveries.back().physical->scopeId)) {
        s.entitiesDeliveryCaptureFailed=true;return false;
    }
    constexpr auto bytes=sizeof(p)+sizeof(dx_data::TableDxfSourceCapture::EntitiesDelivery)
        +sizeof(dx_data::TableDxfSourceCapture::EntitiesDelivery::Certificate)+32u*sizeof(void*);
    if(!chargeEntitiesDelivery(bytes,bytes+64u))return false;
    ++s.entitiesDeliveryScopes;p.container=cData;p.generation=s.generation;p.scope=scope;p.containerId=cData->m_entitiesContainerIdentity.value;p.section=s.entitiesSources.size();return true;
}
