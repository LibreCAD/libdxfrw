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
