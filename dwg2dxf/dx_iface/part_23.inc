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
bool dxfMLineXdataEntityTypeMatches(const DRW_Entity* entity,
                                    DRW::ETYPE type) noexcept {
    if (entity==nullptr||entity->eType!=type)return false;
    switch (type) {
    case DRW::POLYLINE: {
        const auto* polyline=dynamic_cast<const DRW_Polyline*>(entity);
        const auto* footer=polyline?polyline->seqEndEntity.get():nullptr;
        return polyline!=nullptr&&typeid(*entity)==typeid(DRW_Polyline)
            &&footer!=nullptr&&typeid(*footer)==typeid(DRW_SeqEnd)
            &&!polyline->vertlist.empty()
            &&std::all_of(polyline->vertlist.cbegin(),
                polyline->vertlist.cend(),[](const auto& vertex) {
                    const auto* value=vertex.get();
                    return value!=nullptr
                        &&typeid(*value)==typeid(DRW_Vertex);
                });
    }
    case DRW::MPOLYGON:
        return dynamic_cast<const DRW_MPolygon*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_MPolygon);
    case DRW::HATCH:
        return dynamic_cast<const DRW_Hatch*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Hatch);
    case DRW::TOLERANCE:
        return dynamic_cast<const DRW_Tolerance*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Tolerance);
    case DRW::LEADER:
        return dynamic_cast<const DRW_Leader*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Leader);
    case DRW::MTEXT:
        return dynamic_cast<const DRW_MText*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_MText);
    case DRW::TEXT:
        return dynamic_cast<const DRW_Text*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Text);
    case DRW::POINT:
        return dynamic_cast<const DRW_Point*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Point);
    case DRW::LWPOLYLINE:
        return dynamic_cast<const DRW_LWPolyline*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_LWPolyline);
    case DRW::E3DFACE:
        return dynamic_cast<const DRW_3Dface*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_3Dface);
    case DRW::LINE:
        return dynamic_cast<const DRW_Line*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Line);
    case DRW::THREEDLINE:
        return dynamic_cast<const DRW_3DLine*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_3DLine);
    case DRW::MESH:
        return dynamic_cast<const DRW_Mesh*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Mesh);
    case DRW::CIRCLE:
        return dynamic_cast<const DRW_Circle*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Circle);
    case DRW::ARC:
        return dynamic_cast<const DRW_Arc*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Arc);
    case DRW::ELLIPSE:
        return dynamic_cast<const DRW_Ellipse*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Ellipse);
    case DRW::SPLINE:
        return dynamic_cast<const DRW_Spline*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Spline);
    case DRW::HELIX:
        return dynamic_cast<const DRW_Helix*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Helix);
    case DRW::INSERT: {
        const auto* insert=dynamic_cast<const DRW_Insert*>(entity);
        // MINSERT is a DXF INSERT with a grid.  Its grid fields are preserved
        // by writeInsert(), but code-1005 source binding must admit it before
        // that writer can prove the target and referenced BLOCK_RECORD.  Keep
        // attribute-bearing INSERT compounds on their separately qualified
        // path.
        return insert!=nullptr&&typeid(*entity)==typeid(DRW_Insert)
            &&insert->colcount>0&&insert->rowcount>0
            &&(insert->isMInsert()
                ||(insert->colspace==0.0&&insert->rowspace==0.0))
            &&insert->attlist.empty()
            &&!insert->seqEndEntity;
    }
    case DRW::VIEWPORT:
        return dynamic_cast<const DRW_Viewport*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Viewport);
    case DRW::ATTDEF:
        return dynamic_cast<const DRW_Attdef*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Attdef);
    case DRW::WIPEOUT: {
        const auto* wipeout=dynamic_cast<const DRW_Wipeout*>(entity);
        return wipeout!=nullptr&&typeid(*entity)==typeid(DRW_Wipeout)
            &&wipeout->hasValidBoundary();
    }
    case DRW::RAY:
        return dynamic_cast<const DRW_Ray*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Ray);
    case DRW::XLINE:
        return dynamic_cast<const DRW_Xline*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Xline);
    case DRW::DXF_TRACE:
        return dynamic_cast<const DRW_Trace*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Trace);
    case DRW::SOLID:
        return dynamic_cast<const DRW_Solid*>(entity)!=nullptr
            &&typeid(*entity)==typeid(DRW_Solid);
    default:return false;
    }
}

} // namespace

bool dx_iface::collectDxfMLineXdataEntitySources(
        std::map<std::uint32_t,DxfMLineXdataEntitySource>& result,
        std::size_t& work,std::size_t& retainedBytes) const noexcept {
    result.clear();work=0u;
    if (cData==nullptr) return false;
    const dx_data& data=*cData;
    const auto physicalReport=dx_iface::entitiesSourceReport(data);
    const auto deliveryReport=dx_iface::entitiesDeliveryReport(data);
    if (physicalReport.state!=dx_iface::EntitiesSourceState::TransportComplete
        || deliveryReport.state
            !=dx_iface::EntitiesDeliveryState::ObservedTransportComplete
        || data.m_tableDxfSource.entitiesSources.empty()
        || data.m_tableDxfSource.entitiesSources.size()
            !=data.m_tableDxfSource.entitiesDeliveries.size()
        || data.mBlock==nullptr) return false;
    const auto chargeWork=[&](std::size_t amount) {
        if (work>kMaxAdapterBasicTableItems
            || amount>kMaxAdapterBasicTableItems-work)
            return false;
        work+=amount;return true;
    };
    const auto sameSpan=[](const DRW_DxfPhysicalRecordSpan& a,
                           const DRW_DxfPhysicalRecordSpan& b) {
        return std::tie(a.ordinal,a.beginOffset,a.endOffset,a.ignoredComment)
            ==std::tie(b.ordinal,b.beginOffset,b.endOffset,b.ignoredComment);
    };
    const auto physicalHandle=[](const DRW_DxfPhysicalEntitySource& record,
                                 int code,std::uint32_t& handle) {
        handle=0u;unsigned count=0u;
        for (const DRW_Variant& field:record.groups) {
            if (field.code()!=code) continue;
            std::uint64_t parsed=0u;
            if (++count!=1u || !dx_standard_output::handleValue(field,parsed)
                || parsed==0u || parsed>UINT32_MAX)
                return false;
            handle=static_cast<std::uint32_t>(parsed);
        }
        return count==1u;
    };
    try {
        std::unordered_set<std::uint32_t> requiredBlockTargets;
        for (const auto& item:data.m_tableDxfSource.resources) {
            if (!chargeWork(1u)) return false;
            if (item.second.family!=dx_tableResourceFamily::LineType)
                continue;
            for (const auto& reference:item.second.references) {
                if (!chargeWork(1u)) return false;
                if (reference.code!=1005
                    ||reference.kind!=dx_tableResourceRole::XdataObjectId
                    ||reference.value==0u||reference.value>UINT32_MAX)
                    continue;
                const auto handle=static_cast<std::uint32_t>(reference.value);
                if (requiredBlockTargets.count(handle)==0u) {
                    if (!chargeNamedResourceBytes(retainedBytes,2u))
                        return false;
                    requiredBlockTargets.insert(handle);
                }
            }
        }
        std::map<std::uint32_t,std::pair<const DRW_Entity*,std::size_t>> liveTargets;
        std::map<std::uint32_t,const dx_ifaceBlock*> liveBlocks;
        const auto collectLive=[&](const dx_ifaceBlock* block) {
            if (block==nullptr) return true;
            if (block!=data.mBlock) {
                if (!chargeWork(1u)) return false;
                if (block->handle!=0u&&block->handle!=DRW::NoHandle) {
                    const auto live=liveBlocks.find(block->handle);
                    if (live==liveBlocks.end()) {
                        if (!chargeNamedResourceBytes(retainedBytes,2u)
                            || !liveBlocks.emplace(block->handle,block).second)
                            return false;
                    } else {
                        live->second=nullptr; // Duplicate block identity is unqualified.
                    }
                }
            }
            for (const DRW_Entity* entity:block->ent) {
                if (!chargeWork(1u)) return false;
                if (entity==nullptr || entity->handle==0u
                    || entity->handle==DRW::NoHandle
                    || dxfMLineXdataEntityRecordName(entity->eType)==nullptr)
                    continue;
                auto row=liveTargets.find(entity->handle);
                if (row==liveTargets.end()) {
                    if (!chargeNamedResourceBytes(retainedBytes,2u)) return false;
                    row=liveTargets.emplace(entity->handle,
                        std::make_pair(static_cast<const DRW_Entity*>(nullptr),0u)).first;
                }
                if (row->second.first==nullptr) row->second.first=entity;
                ++row->second.second;
            }
            return true;
        };
        if (!collectLive(data.mBlock)) return false;
        for (const dx_ifaceBlock* block:data.blocks)
            if (!collectLive(block)) return false;

        std::unordered_set<std::uint32_t> rawTargetHandles;
        const auto collectRaw=[&](const dx_ifaceBlock* block) {
            if (block==nullptr) return true;
            for (const dx_ifaceRawEntityEvent& event:block->rawEntities) {
                if (!chargeWork(event.record.groups.size()+1u)) return false;
                const auto rawType=event.record.name=="ATTDEF"?DRW::ATTDEF
                    :event.record.name=="POLYLINE"?DRW::POLYLINE
                    :event.record.name=="MPOLYGON"?DRW::MPOLYGON
                    :event.record.name=="HATCH"?DRW::HATCH
                    :event.record.name=="TOLERANCE"?DRW::TOLERANCE
                    :event.record.name=="LEADER"?DRW::LEADER
                    :event.record.name=="MTEXT"?DRW::MTEXT
                    :event.record.name=="TEXT"?DRW::TEXT
                    :event.record.name=="POINT"?DRW::POINT
                    :event.record.name=="LWPOLYLINE"?DRW::LWPOLYLINE
                    :event.record.name=="3DFACE"?DRW::E3DFACE
                    :event.record.name=="LINE"?DRW::LINE
                    :event.record.name=="3DLINE"?DRW::THREEDLINE
                    :event.record.name=="MESH"?DRW::MESH
                    :event.record.name=="CIRCLE"?DRW::CIRCLE
                    :event.record.name=="ARC"?DRW::ARC
                    :event.record.name=="ELLIPSE"?DRW::ELLIPSE
                    :event.record.name=="SPLINE"?DRW::SPLINE
                    :event.record.name=="HELIX"?DRW::HELIX
                    :event.record.name=="INSERT"?DRW::INSERT
                    :event.record.name=="RAY"?DRW::RAY
                    :event.record.name=="XLINE"?DRW::XLINE
                    :event.record.name=="TRACE"?DRW::DXF_TRACE
                    :event.record.name=="SOLID"?DRW::SOLID:DRW::UNKNOWN;
                if (dxfMLineXdataEntityRecordName(rawType)==nullptr
                    || event.record.handle==0u
                    || event.record.handle==DRW::NoHandle)
                    continue;
                if (rawTargetHandles.count(event.record.handle)==0u) {
                    if (!chargeNamedResourceBytes(retainedBytes,2u)) return false;
                    rawTargetHandles.insert(event.record.handle);
                }
            }
            return true;
        };
        if (!collectRaw(data.mBlock)) return false;
        for (const dx_ifaceBlock* block:data.blocks)
            if (!collectRaw(block)) return false;

        const auto resolveInsertBlock=[&](std::string_view name,
                std::uint32_t& blockRecordHandle) {
            blockRecordHandle=0u;
            std::string key;
            if (name.empty()||name.size()>255u
                ||!dx_symbol_output::nameKey(name,key)
                ||key=="*model_space"||key=="*paper_space"
                ||blockOriginReport(data).state!=BlockOriginState::OriginsBound)
                return false;
            using F=dx_tableResourceFamily;
            const auto named=data.m_tableDxfSource.resourceNames.find(
                {F::BlockRecord,key});
            if (named==data.m_tableDxfSource.resourceNames.end()
                ||named->second==0u||named->second==DRW::NoHandle)
                return false;
            blockRecordHandle=named->second;
            const auto resource=data.m_tableDxfSource.resources.find(
                blockRecordHandle);
            const auto origin=data.m_tableDxfSource.structuralAudits.find(
                blockRecordHandle);
            if (resource==data.m_tableDxfSource.resources.end()
                ||origin==data.m_tableDxfSource.structuralAudits.end()
                ||resource->second.family!=F::BlockRecord
                ||resource->second.awaitingSymbol
                ||resource->second.invalidName||resource->second.ambiguousName
                ||!resource->second.rawTypedMatched
                ||resource->second.rawTypedMismatch
                ||!resource->second.raw||!resource->second.model
                ||!origin->second||!origin->second->input
                ||!origin->second->bodyMatched
                ||!origin->second->stateComplete
                ||!origin->second->originBound
                ||!origin->second->input->paired
                ||origin->second->input->kind
                    !=dxfRW::DxfStructuralSourceView::Kind::BlockRecord
                ||origin->second->input->model.get()
                    !=resource->second.model.get()
                ||origin->second->input->raw.get()
                    !=resource->second.raw.get()
                ||!origin->second->input->context
                ||!origin->second->input->context->captured
                ||origin->second->input->context->sourceVersion
                    !=data.sourceVersion)
                return false;
            const auto* sourceRecord=dynamic_cast<const DRW_Block_Record*>(
                resource->second.model.get());
            if (sourceRecord==nullptr||sourceRecord->handle!=blockRecordHandle
                ||sourceRecord->name.empty()
                ||!dx_block_membership::equal(name,sourceRecord->name))
                return false;
            std::string rawName;unsigned rawNames=0u;
            for (const DRW_Variant& field:resource->second.raw->groups) {
                if (!chargeWork(1u)) return false;
                if (field.code()!=2) continue;
                if (field.type()!=DRW_Variant::STRING||!field.content.s
                    ||++rawNames!=1u) return false;
                rawName=*field.content.s;
            }
            if (rawNames!=1u||rawName!=sourceRecord->name)
                return false;
            const DRW_Block_Record* liveRecord=nullptr;
            std::size_t liveRecordCount=0u;
            for (const DRW_Block_Record& value:data.blockRecords) {
                if (!chargeWork(1u)) return false;
                if (value.handle!=blockRecordHandle) continue;
                ++liveRecordCount;liveRecord=&value;
            }
            if (liveRecordCount!=1u||liveRecord==nullptr
                ||!blockRecordSourceEqual(*liveRecord,*sourceRecord,
                                           data.sourceVersion))
                return false;
            const auto& blockSources=data.m_tableDxfSource.blockSources;
            const dx_data::TableDxfSourceCapture::BlockSource* selected=nullptr;
            std::uint32_t selectedHandle=0u;
            std::size_t blockMatches=0u;
            for (const auto& item:blockSources) {
                if (!chargeWork(1u)) return false;
                const auto& block=item.second;
                if (!block.recordModel
                    ||block.recordModel.get()!=resource->second.model.get()
                    ||block.recordRaw.get()!=resource->second.raw.get())
                    continue;
                ++blockMatches;selected=&block;selectedHandle=item.first;
            }
            if (blockMatches!=1u||selected==nullptr
                ||!selected->original||!selected->effective
                ||!selected->footer||!selected->beginRaw
                ||!selected->endRaw||!selected->children
                ||!selected->delivery||!selected->membership
                ||selected->reconciliation
                    !=dx_data::TableDxfSourceCapture::BlockSource::Reconciliation::Matched
                ||selected->original->handle!=selectedHandle
                ||selected->effective->handle!=selectedHandle
                ||selected->footer->handle==0u
                ||selected->original->parentHandle!=blockRecordHandle
                ||selected->footer->parentHandle!=blockRecordHandle
                ||!dx_block_membership::equal(selected->effective->name,
                                                sourceRecord->name)
                ||!hasMatchedBlockMembership(data,selectedHandle))
                return false;
            const auto live=liveBlocks.find(selectedHandle);
            if (live==liveBlocks.end()||live->second==nullptr
                ||live->second->parentHandle!=blockRecordHandle
                ||!dx_block_membership::equal(live->second->name,
                                               selected->effective->name))
                return false;
            return true;
        };

        for (std::size_t section=0u;
             section<data.m_tableDxfSource.entitiesDeliveries.size();++section) {
            const auto& delivery=data.m_tableDxfSource.entitiesDeliveries[section];
            if (delivery.container!=&data || delivery.generation!=data.importGeneration
                || delivery.section!=section || !delivery.physical || !delivery.delivery
                || !delivery.observed || !delivery.certificate
                || delivery.physical.get()
                    !=data.m_tableDxfSource.entitiesSources[section].physical.get()
                || delivery.physical->status
                    !=DRW_DxfEntitiesSource::Status::Complete
                || delivery.delivery->status
                    !=DRW_DxfEntitiesDeliverySource::Status::Complete
                || delivery.delivery->events.size()!=delivery.observed->size())
                return false;
            const auto& physical=*delivery.physical;
            const auto& manifest=*delivery.delivery;
            std::map<std::size_t,const DRW_DxfPhysicalEntitySource*> recordsByOrdinal;
            for (const auto& record:physical.records) {
                if (!chargeWork(1u)
                    || !chargeNamedResourceBytes(retainedBytes,2u)
                    || !recordsByOrdinal.emplace(record.marker.ordinal,&record).second)
                    return false;
            }
            for (std::size_t index=0u;index<manifest.events.size();++index) {
                if (!chargeWork(1u)) return false;
                const auto& event=manifest.events[index];
                if (event.callback!=DRW_DxfEntitiesCallback::addPolyline
                    &&event.callback!=DRW_DxfEntitiesCallback::addMPolygon
                    &&event.callback!=DRW_DxfEntitiesCallback::addHatch
                    &&event.callback!=DRW_DxfEntitiesCallback::addTolerance
                    &&event.callback!=DRW_DxfEntitiesCallback::addLeader
                    &&event.callback!=DRW_DxfEntitiesCallback::addMText
                    &&event.callback!=DRW_DxfEntitiesCallback::addText
                    &&event.callback!=DRW_DxfEntitiesCallback::addAttDef
                    &&event.callback!=DRW_DxfEntitiesCallback::addPoint
                    &&event.callback!=DRW_DxfEntitiesCallback::addLWPolyline
                    &&event.callback!=DRW_DxfEntitiesCallback::add3dFace
                    &&event.callback!=DRW_DxfEntitiesCallback::addLine
                    &&event.callback!=DRW_DxfEntitiesCallback::add3DLine
                    &&event.callback!=DRW_DxfEntitiesCallback::addMesh
                    &&event.callback!=DRW_DxfEntitiesCallback::addCircle
                    &&event.callback!=DRW_DxfEntitiesCallback::addArc
                    &&event.callback!=DRW_DxfEntitiesCallback::addEllipse
                    &&event.callback!=DRW_DxfEntitiesCallback::addSpline
                    &&event.callback!=DRW_DxfEntitiesCallback::addHelix
                    &&event.callback!=DRW_DxfEntitiesCallback::addInsert
                    &&event.callback!=DRW_DxfEntitiesCallback::addViewport
                    &&event.callback!=DRW_DxfEntitiesCallback::addWipeout
                    &&event.callback!=DRW_DxfEntitiesCallback::addRay
                    &&event.callback!=DRW_DxfEntitiesCallback::addXline
                    &&event.callback!=DRW_DxfEntitiesCallback::addTrace
                    &&event.callback!=DRW_DxfEntitiesCallback::addSolid)
                    continue;
                const auto entityType=static_cast<DRW::ETYPE>(event.entityType);
                const char* recordName=
                    dxfMLineXdataEntityRecordName(entityType);
                if (recordName==nullptr
                    ||event.callback!=dxfMLineXdataEntityCallback(entityType))
                    return false;
                if (!event.hasValue || event.origin!=DRW_DxfEntitiesDeliveryEvent::Origin::Parser
                    || event.dispatch>=manifest.dispatches.size())
                    return false;
                const auto& dispatch=manifest.dispatches[event.dispatch];
                const bool pairedAttdef=entityType==DRW::ATTDEF;
                if (dispatch.events!=(pairedAttdef?2u:1u)
                    ||dispatch.firstEvent>=manifest.events.size()
                    ||(pairedAttdef
                        &&manifest.events.size()-dispatch.firstEvent<2u)
                    ||dispatch.firstEvent+(pairedAttdef?1u:0u)!=index)
                    return false;
                const auto recordIt=recordsByOrdinal.find(dispatch.begin.ordinal);
                const DRW_DxfPhysicalEntitySource* record=
                    recordIt==recordsByOrdinal.end()?nullptr:recordIt->second;
                const bool compoundPolyline=entityType==DRW::POLYLINE;
                if (record==nullptr || !sameSpan(record->marker,dispatch.begin)
                    || record->name!=recordName
                    || (!compoundPolyline
                        &&(record->endOrdinal!=dispatch.end.ordinal
                            ||record->endOffset!=dispatch.end.beginOffset)))
                    return false;
                if (pairedAttdef) {
                    const auto& sourceEvent=
                        manifest.events[dispatch.firstEvent];
                    if (sourceEvent.callback
                            !=DRW_DxfEntitiesCallback::AttdefSource
                        ||sourceEvent.origin
                            !=DRW_DxfEntitiesDeliveryEvent::Origin::SourceObserver
                        ||!sourceEvent.hasValue
                        ||sourceEvent.entityType
                            !=static_cast<std::int32_t>(DRW::ATTDEF)
                        ||sourceEvent.handle!=event.handle
                        ||sourceEvent.owner!=event.owner)
                        return false;
                }
                std::uint32_t sourceHandle=0u,sourceOwner=0u;
                if (!physicalHandle(*record,5,sourceHandle)
                    ||requiredBlockTargets.count(sourceHandle)==0u)
                    continue;
                if (!physicalHandle(*record,330,sourceOwner)
                    || sourceHandle!=event.handle || sourceOwner!=event.owner)
                    return false;
                const auto& observed=(*delivery.observed)[index];
                const auto* sourceModel=observed.model.get();
                if (compoundPolyline) {
                    const auto& source=data.m_tableDxfSource;
                    if (section>=source.entitiesCompoundAudits.size()
                        ||section>=source.entitiesCompoundOwners.size())
                        return false;
                    const auto& audit=source.entitiesCompoundAudits[section];
                    const auto& owner=audit
                        ?source.entitiesCompoundOwners[section]
                        :std::shared_ptr<const dx_data::TableDxfSourceCapture::EntitiesCompoundAudit>{};
                    if (!audit||!owner||audit.get()!=owner.get()
                        ||audit->container!=&data
                        ||audit->generation!=source.generation
                        ||audit->section!=section
                        ||audit->physical.get()!=delivery.physical.get()
                        ||audit->delivery.get()!=delivery.delivery.get()
                        ||audit->observed.get()!=delivery.observed.get()
                        ||event.dispatch>=audit->proofs.size())
                        return false;
                    const auto& proof=audit->proofs[event.dispatch];
                    const auto* polyline=
                        dynamic_cast<const DRW_Polyline*>(sourceModel);
                    if (!polyline||typeid(*polyline)!=typeid(DRW_Polyline)
                        ||!proof.compound
                        ||proof.state!=dx_data::TableDxfSourceCapture::EntitiesCompoundProof::State::Matched
                        ||proof.dispatch!=event.dispatch
                        ||proof.event!=index
                        ||proof.first>=proof.next
                        ||proof.next>physical.records.size()
                        ||&physical.records[proof.first]!=record
                        ||proof.next-proof.first!=polyline->vertlist.size()+2u
                        ||physical.records[proof.next-1u].name!="SEQEND"
                        ||physical.records[proof.next-1u].endOrdinal
                            !=dispatch.end.ordinal
                        ||physical.records[proof.next-1u].endOffset
                            !=dispatch.end.beginOffset)
                        return false;
                    for (std::size_t vertex=0u;
                         vertex<polyline->vertlist.size();++vertex) {
                        const auto& child=polyline->vertlist[vertex];
                        const auto& childSource=
                            physical.records[proof.first+1u+vertex];
                        std::uint32_t childHandle=0u,childOwner=0u;
                        if (!child||childSource.name!="VERTEX"
                            ||!physicalHandle(childSource,5,childHandle)
                            ||!physicalHandle(childSource,330,childOwner)
                            ||child->handle!=childHandle
                            ||child->parentHandle!=sourceModel->handle
                            ||childOwner!=sourceModel->handle)
                            return false;
                    }
                    const auto& footer=physical.records[proof.next-1u];
                    std::uint32_t footerHandle=0u,footerOwner=0u;
                    if (!polyline->seqEndEntity
                        ||!physicalHandle(footer,5,footerHandle)
                        ||!physicalHandle(footer,330,footerOwner)
                        ||polyline->seqEndEntity->handle!=footerHandle
                        ||polyline->seqEndEntity->parentHandle
                            !=sourceModel->handle
                        ||footerOwner!=sourceModel->handle)
                        return false;
                }
                const auto live=liveTargets.find(sourceHandle);
                const auto identity=data.m_tableDxfSource.resources.find(
                    sourceHandle);
                if (pairedAttdef) {
                    if (identity==data.m_tableDxfSource.resources.end()
                        ||identity->second.family
                            !=dx_tableResourceFamily::AttributeDefinition
                        ||identity->second.owner!=sourceOwner
                        ||!identity->second.attdefModel
                        ||!identity->second.raw)
                        return false;
                    const auto equal=[&](const DRW_Variant& a,
                                         const DRW_Variant& b) noexcept {
                        return standardDwgVariantEqual(
                            a,b,identity->second.raw->m_version);
                    };
                    const auto* typed=
                        dynamic_cast<const DRW_Attdef*>(sourceModel);
                    const dx_data::TableDxfSourceCapture::AttdefSourcePins
                        pins{identity->second.attdefModel,
                            identity->second.raw,
                            identity->second.attdefOrigin,
                            identity->second.attdefReadContext,
                            identity->second.attdefState,
                            identity->second.attdefContext};
                    if (!typed
                        ||!dxfAttdef::Decoder::sameModel(
                            *typed,*identity->second.attdefModel,equal)
                        ||!attdefPairReady(data,pins,0u))
                        return false;
                } else if (identity==data.m_tableDxfSource.resources.end()
                    ||identity->second.family
                        !=dx_tableResourceFamily::Entity
                    ||identity->second.owner!=sourceOwner) {
                    return false;
                }
                std::uint32_t referencedBlockRecord=0u;
                if (entityType==DRW::INSERT) {
                    const auto* insert=dynamic_cast<const DRW_Insert*>(sourceModel);
                    std::string_view physicalName;unsigned nameCount=0u;
                    for (const DRW_Variant& field:record->groups) {
                        if (!chargeWork(1u)) return false;
                        if (field.code()!=2) continue;
                        if (field.type()!=DRW_Variant::STRING||!field.content.s
                            ||++nameCount!=1u) return false;
                        physicalName=*field.content.s;
                    }
                    if (!insert||nameCount!=1u
                        ||physicalName!=insert->name
                        ||live==liveTargets.end()
                        ||live->second.first==nullptr
                        ||live->second.second!=1u
                        ||!dxfMLineXdataEntityTypeMatches(
                            live->second.first,entityType)
                        ||dynamic_cast<const DRW_Insert*>(
                            live->second.first)->name!=insert->name
                        ||!resolveInsertBlock(physicalName,
                                               referencedBlockRecord))
                        continue;
                }
                if (!observed.valueObserved || observed.modelUnavailable
                    || !dxfMLineXdataEntityTypeMatches(sourceModel,entityType)
                    || sourceModel->handle!=sourceHandle
                    || sourceModel->parentHandle!=sourceOwner
                    || live==liveTargets.end() || live->second.second!=1u
                    || live->second.first==nullptr
                    || live->second.first->parentHandle!=sourceOwner
                    || rawTargetHandles.count(sourceHandle)!=0u) {
                    return false;
                }
                if (!chargeNamedResourceBytes(retainedBytes,2u)
                    || !result.emplace(sourceHandle,
                        DxfMLineXdataEntitySource{
                            live->second.first,sourceOwner,entityType,
                            referencedBlockRecord,
                            DxfMLineXdataEntitySection::Entities}).second)
                    return false;
            }
        }
        // A code-1005 XDATA reference may target an entity inside a BLOCK.
        // ENTITIES has its own source/delivery facets; BLOCKS uses the
        // separately captured child stream and structural membership audit.
        // Admit single-record targets and explicitly audited POLYLINE
        // compounds only after section, callback, membership and owner
        // identities agree.
        if (blockOriginReport(data).state==BlockOriginState::OriginsBound) {
            const auto& blocks=data.m_tableDxfSource.blockSources;
            for (const auto& item:blocks) {
                if (!chargeWork(1u)) return false;
                const auto& block=item.second;
                if (!block.children || !block.delivery || !block.membership
                    || !hasMatchedBlockMembership(data,item.first))
                    continue;
                if (!block.original || !block.effective || !block.footer
                    || !block.recordModel || !block.recordRaw
                    || block.original->handle!=item.first
                    || block.effective->handle!=item.first
                    || block.recordModel->handle==0u
                    || block.original->parentHandle!=block.recordModel->handle
                    || block.children->blockHandle!=item.first
                    || block.delivery->blockHandle!=item.first
                    || block.children->blockRecord!=block.recordModel->handle
                    || block.delivery->blockRecord!=block.recordModel->handle
                    || block.membership->children!=block.children
                    || block.membership->delivery!=block.delivery
                    || block.membership->container!=&data
                    || !block.membership->complete)
                    return false;
                const auto liveBlockOrigin=liveBlocks.find(
                    block.effective->handle);
                if (liveBlockOrigin==liveBlocks.end()
                    || liveBlockOrigin->second==nullptr
                    || liveBlockOrigin->second->parentHandle
                        !=block.recordModel->handle
                    || liveBlockOrigin->second->name!=block.effective->name)
                    continue;
                const dx_ifaceBlock* liveBlock=liveBlockOrigin->second;
                const auto& physical=*block.children;
                const auto& manifest=*block.delivery;
                for (std::size_t dispatchIndex=0u;
                     dispatchIndex<block.membership->ranges.size();
                     ++dispatchIndex) {
                    if (!chargeWork(1u)) return false;
                    const auto& range=block.membership->ranges[dispatchIndex];
                    if (range.first>=range.next
                        || range.next>physical.records.size()
                        || range.next>block.membership->members.size())
                        return false;
                    const auto& record=physical.records[range.first];
                    const auto entityType=record.name=="ATTDEF"?DRW::ATTDEF
                        :record.name=="WIPEOUT"?DRW::WIPEOUT
                        :record.name=="VIEWPORT"?DRW::VIEWPORT
                        :record.name=="POLYLINE"?DRW::POLYLINE
                        :record.name=="MPOLYGON"?DRW::MPOLYGON
                        :record.name=="HATCH"?DRW::HATCH
                        :record.name=="TOLERANCE"?DRW::TOLERANCE
                        :record.name=="LEADER"?DRW::LEADER
                        :record.name=="MTEXT"?DRW::MTEXT
                        :record.name=="TEXT"?DRW::TEXT
                        :record.name=="POINT"?DRW::POINT
                        :record.name=="LWPOLYLINE"?DRW::LWPOLYLINE
                        :record.name=="3DFACE"?DRW::E3DFACE
                        :record.name=="LINE"?DRW::LINE
                        :record.name=="3DLINE"?DRW::THREEDLINE
                        :record.name=="MESH"?DRW::MESH
                        :record.name=="CIRCLE"?DRW::CIRCLE
                        :record.name=="ARC"?DRW::ARC
                        :record.name=="ELLIPSE"?DRW::ELLIPSE
                        :record.name=="SPLINE"?DRW::SPLINE
                        :record.name=="HELIX"?DRW::HELIX
                        :record.name=="INSERT"?DRW::INSERT
                        :record.name=="RAY"?DRW::RAY
                        :record.name=="XLINE"?DRW::XLINE
                        :record.name=="TRACE"?DRW::DXF_TRACE
                        :record.name=="SOLID"?DRW::SOLID:DRW::UNKNOWN;
                    const char* recordName=
                        dxfMLineXdataEntityRecordName(entityType);
                    if (recordName==nullptr) continue;
                    std::uint32_t candidateHandle=0u;
                    if (!physicalHandle(record,5,candidateHandle)
                        ||requiredBlockTargets.count(candidateHandle)==0u)
                        continue;
                    const bool compoundPolyline=entityType==DRW::POLYLINE;
                    const bool pairedAttdef=entityType==DRW::ATTDEF;
                    if ((!compoundPolyline
                            &&!pairedAttdef
                            &&range.next!=range.first+1u)
                        || range.reason!=dx_block_membership::Reason::Matched
                        || dispatchIndex>=manifest.dispatches.size()) {
                        if (entityType==DRW::INSERT)
                            continue;
                        return false;
                    }
                    const auto& dispatch=manifest.dispatches[dispatchIndex];
                    if (!sameSpan(dispatch.begin,record.marker)
                        ||record.name!=recordName
                        || (!compoundPolyline
                            &&(record.endOrdinal!=dispatch.end.ordinal
                                ||record.endOffset!=dispatch.end.beginOffset))
                        || dispatch.events!=(pairedAttdef?2u:1u)
                        || dispatch.firstEvent>=manifest.events.size()
                        || (pairedAttdef
                            &&dispatch.firstEvent+1u>=manifest.events.size())) {
                        if (entityType==DRW::INSERT)
                            continue;
                        return false;
                    }
                    const auto& event=manifest.events[
                        dispatch.firstEvent+(pairedAttdef?1u:0u)];
                    const auto& member=block.membership->members[range.first];
                    std::uint32_t sourceHandle=0u,sourceOwner=0u;
                    if (!chargeWork(record.groups.size()))
                        return false;
                    if (!physicalHandle(record,5,sourceHandle)
                        || !physicalHandle(record,330,sourceOwner)) {
                        if (entityType==DRW::INSERT)
                            continue;
                        return false;
                    }
                    if (pairedAttdef) {
                        const auto& sourceEvent=
                            manifest.events[dispatch.firstEvent];
                        if (sourceEvent.dispatch!=dispatchIndex
                            ||sourceEvent.callback
                                !=DRW_DxfBlockCallback::AttdefSource
                            ||!sourceEvent.hasValue
                            ||sourceEvent.entityType
                                !=static_cast<std::int32_t>(DRW::ATTDEF)
                            ||sourceEvent.handle!=candidateHandle
                            ||sourceEvent.owner!=block.recordModel->handle)
                            return false;
                    }
                    if (event.dispatch!=dispatchIndex || !event.hasValue
                        || event.callback
                            !=dxfMLineXdataBlockEntityCallback(entityType)
                        || event.entityType!=static_cast<std::int32_t>(entityType)
                        || event.handle!=sourceHandle || event.owner!=sourceOwner
                        || sourceOwner!=block.recordModel->handle
                        || member.reason!=dx_block_membership::Reason::Matched
                        || member.role!=dx_block_membership::Role::Primary
                        || member.ownerRole!=dx_block_membership::Owner::BlockRecord
                        || member.dispatch!=dispatchIndex || member.self!=sourceHandle
                        || member.owner!=sourceOwner) {
                        if (entityType==DRW::INSERT)
                            continue;
                        return false;
                    }
                    const DRW_Entity* model=nullptr;
                    for (const DRW_Entity* entity:liveBlock->ent) {
                        if (!chargeWork(1u)) return false;
                        if (entity==nullptr || entity->handle!=sourceHandle)
                            continue;
                        if (model!=nullptr) {model=nullptr;break;}
                        model=entity;
                        if (!dxfMLineXdataEntityTypeMatches(model,entityType)) {
                            model=nullptr;break;
                        }
                    }
                    // Candidate indexing is permissive: an absent, ambiguous
                    // or unsupported typed child is omitted here. If an XDATA
                    // edge names it, the later source-reference join fails
                    // because no authenticated origin was produced.
                    if (model==nullptr)
                        continue;
                    if (pairedAttdef) {
                        const auto resource=data.m_tableDxfSource.resources.find(
                            sourceHandle);
                        if (resource==data.m_tableDxfSource.resources.end()
                            ||resource->second.family
                                !=dx_tableResourceFamily::AttributeDefinition
                            ||!resource->second.attdefModel
                            ||!resource->second.raw)
                            continue;
                        const auto equal=[&](const DRW_Variant& a,
                                             const DRW_Variant& b) noexcept {
                            return standardDwgVariantEqual(
                                a, b, resource->second.raw->m_version);
                        };
                        const auto* typed=dynamic_cast<const DRW_Attdef*>(model);
                        if (!typed
                            ||!dxfAttdef::Decoder::sameModel(
                                *typed,*resource->second.attdefModel,equal))
                            continue;
                        const dx_data::TableDxfSourceCapture::AttdefSourcePins
                            pins{resource->second.attdefModel,
                                resource->second.raw,
                                resource->second.attdefOrigin,
                                resource->second.attdefReadContext,
                                resource->second.attdefState,
                                resource->second.attdefContext};
                        if (!attdefPairReady(data,pins,item.first))
                            continue;
                    }
                    if (compoundPolyline) {
                        const auto* polyline=
                            dynamic_cast<const DRW_Polyline*>(model);
                        if (!polyline||typeid(*polyline)!=typeid(DRW_Polyline)
                            ||range.next-range.first
                                !=polyline->vertlist.size()+2u
                            ||physical.records[range.next-1u].name!="SEQEND")
                            return false;
                        for (std::size_t vertex=0u;
                             vertex<polyline->vertlist.size();++vertex) {
                            const auto& child=polyline->vertlist[vertex];
                            const auto& childSource=
                                physical.records[range.first+1u+vertex];
                            const auto& childMember=
                                block.membership->members[
                                    range.first+1u+vertex];
                            std::uint32_t childHandle=0u,childOwner=0u;
                            if (!child||childSource.name!="VERTEX"
                                ||!physicalHandle(childSource,5,childHandle)
                                ||!physicalHandle(childSource,330,childOwner)
                                ||child->handle!=childHandle
                                ||child->parentHandle!=sourceHandle
                                ||childOwner!=sourceHandle
                                ||childMember.reason
                                    !=dx_block_membership::Reason::Matched
                                ||childMember.role
                                    !=dx_block_membership::Role::Vertex
                                ||childMember.dispatch!=dispatchIndex
                                ||childMember.parent!=range.first
                                ||childMember.self!=childHandle
                                ||childMember.owner!=sourceHandle)
                                return false;
                        }
                        const auto& footer=physical.records[range.next-1u];
                        const auto& footerMember=
                            block.membership->members[range.next-1u];
                        std::uint32_t footerHandle=0u,footerOwner=0u;
                        if (!polyline->seqEndEntity
                            ||!physicalHandle(footer,5,footerHandle)
                            ||!physicalHandle(footer,330,footerOwner)
                            ||polyline->seqEndEntity->handle!=footerHandle
                            ||polyline->seqEndEntity->parentHandle!=sourceHandle
                            ||footerOwner!=sourceHandle
                            ||footerMember.reason
                                !=dx_block_membership::Reason::Matched
                            ||footerMember.role
                                !=dx_block_membership::Role::SequenceEnd
                            ||footerMember.dispatch!=dispatchIndex
                            ||footerMember.parent!=range.first
                            ||footerMember.self!=footerHandle
                            ||footerMember.owner!=sourceHandle)
                            return false;
                    }
                    const auto live=liveTargets.find(sourceHandle);
                    if (model==nullptr || model->parentHandle!=sourceOwner
                        || live==liveTargets.end() || live->second.second!=1u
                        || live->second.first!=model
                        || live->second.first->parentHandle!=sourceOwner
                        || rawTargetHandles.count(sourceHandle)!=0u)
                        continue;
                    std::uint32_t referencedBlockRecord=0u;
                    if (entityType==DRW::INSERT) {
                        const auto* insert=dynamic_cast<const DRW_Insert*>(model);
                        std::string_view physicalName;unsigned nameCount=0u;
                        bool invalidName=false;
                        for (const DRW_Variant& field:record.groups) {
                            if (field.code()!=2) continue;
                            if (field.type()!=DRW_Variant::STRING
                                ||!field.content.s||++nameCount!=1u) {
                                invalidName=true;
                                break;
                            }
                            physicalName=*field.content.s;
                        }
                        if (invalidName||!insert||nameCount!=1u
                            ||physicalName!=insert->name
                        ||dynamic_cast<const DRW_Insert*>(
                            live->second.first)->name!=insert->name
                            ||!resolveInsertBlock(physicalName,
                                                   referencedBlockRecord))
                            continue;
                    }
                    if (!chargeNamedResourceBytes(retainedBytes,2u)
                        || !result.emplace(sourceHandle,
                            DxfMLineXdataEntitySource{model,sourceOwner,
                                entityType,referencedBlockRecord,
                                DxfMLineXdataEntitySection::Blocks}).second)
                        return false;
                }
            }
        }
        return true;
    } catch (...) {
        result.clear();work=0u;return false;
    }
}
namespace {

bool layerSourceEqual(const DRW_Layer& a,const DRW_Layer& b,DRW::Version version) {
    return standardDwgCommonEqual(a,b,version)&&a.lineType==b.lineType&&a.color==b.color&&a.color24==b.color24&&a.colorName==b.colorName
        &&a.plotF==b.plotF&&a.lWeight==b.lWeight&&a.handlePlotS==b.handlePlotS&&a.handleMaterialS==b.handleMaterialS
        &&symbolHandleEqual(a.lTypeH,b.lTypeH)&&symbolHandleEqual(a.xrefBlockHandle,b.xrefBlockHandle)
        &&symbolHandleEqual(a.plotStyleHandle,b.plotStyleHandle)&&symbolHandleEqual(a.materialHandle,b.materialHandle)&&symbolHandleEqual(a.unknownHandle,b.unknownHandle)
        &&a.hasInvalidDxfLineweightValue()==b.hasInvalidDxfLineweightValue()&&a.invalidDxfLineweightValue()==b.invalidDxfLineweightValue()
        &&a.colorDwgMethod()==b.colorDwgMethod()&&a.hasDwgColorCmcMetadata()==b.hasDwgColorCmcMetadata()&&a.colorDwgFlags()==b.colorDwgFlags()
        &&a.colorDwgRawIndex()==b.colorDwgRawIndex()&&a.colorDwgName()==b.colorDwgName()&&a.colorDwgBookName()==b.colorDwgBookName()&&a.sameDwgNameSource(b);
}

// Independent bounded APPID/LAYER source-role inventory. Unknown fields stay
// unqualified instead of disappearing behind tolerant model replay.
bool namespaceSourceReferences(const DRW_RawDxfObject& raw,bool layer,std::vector<dx_tableResourceReference>& refs) {
    using R=dx_tableResourceRole;std::array<bool,1072> seen{};
    std::array<std::string_view,DRW::kMaxDxfApplicationGroupNesting> applications{};
    unsigned depth=0u,xdepth=0u,stage=0u;int point=0,next=0;bool xdata=false;
    for(std::size_t i=0u;i<raw.groups.size();++i) {
        const auto& v=raw.groups[i];const int code=v.code();const auto text=dx_attdef_source::text(v);
        if (!dx_compound_source::scalarType(v))
          return false;
        R role = R::Unknown;
        bool reference = false;
        std::uint64_t handle = 0u;
        if(code==102) {
            if(xdata)return false;
            if(text=="}"){if(!depth)return false;--depth;}
            else if(text.size()>1u&&text.front()=='{'&&depth<applications.size())applications[depth++]=text;
            else return false;
            continue;
        }
        if(depth) {
            if(isDxfHandleCode(code)) {
              if (!dx_standard_output::handleValue(v, handle) ||
                  handle > UINT32_MAX)
                return false;
              reference = true;
              if (depth == 1u && applications[0] == "{ACAD_REACTORS" &&
                  code == 330)
                role = R::Reactor;
              else if (depth == 1u && applications[0] == "{ACAD_XDICTIONARY" &&
                       code == 360)
                role = R::ExtensionDictionary;
            }
        }else if(code>=1000) {
            if(stage!=2u)return false;
            if(point){if(code!=next)return false;next+=10;if(code==point+20)point=0;}
            else if(code>=1010&&code<=1013){point=code;next=code+10;}
            else if(code>=1020&&code<=1033)return false;
            if(code==1001){if(xdepth||text.empty())return false;xdata=true;role=R::AppIdName;reference=true;}
            else if(!xdata)return false;
            else if(code==1002){if(text=="{"){if(++xdepth>DRW::kMaxDxfApplicationGroupNesting)return false;}
                else if(text=="}"){if(!xdepth)return false;--xdepth;}else return false;}
            else if(code==1003){if(text.empty())return false;role=R::LayerName;reference=true;}
            else if(code==1005){if(!dx_standard_output::handleValue(v,handle)||handle>UINT32_MAX)return false;role=R::XdataObjectId;reference=true;}
            else if(code==1004){if(text.size()>254u||!dx_attdef_source::hexBytes(text))return false;}
            else if(code!=1000&&!(code>=1010&&code<=1013)&&!(code>=1020&&code<=1023)&&!(code>=1030&&code<=1033)
                &&!(code>=1040&&code<=1042)&&code!=1070&&code!=1071)return false;
        }else {
            if(xdata||code<0||code>=static_cast<int>(seen.size()))return false;
            if(code==100) {
                if(stage==0u&&text=="AcDbSymbolTableRecord")stage=1u;
                else if(stage==1u&&text==(layer?"AcDbLayerTableRecord":"AcDbRegAppTableRecord"))stage=2u;
                else return false;
                continue;
            }
            if (seen[code])
              return false;
            seen[code] = true;
            if(code==5||code==330) {
                if(stage||!dx_standard_output::handleValue(v,handle)||handle>UINT32_MAX||handle!=(code==5?raw.handle:raw.parentHandle))return false;
                role=code==5?R::Self:R::Owner;reference=true;
            }else if(code==360){if(!dx_standard_output::handleValue(v,handle)||handle>UINT32_MAX)return false;role=R::ExtensionDictionary;reference=true;}
            else if(stage!=2u)return false;
            else if(code==2){if(text.empty())return false;}
            else if(code==70){}
            else if(layer&&(code==6||code==62||code==290||code==370||code==420||code==430||code==347||code==390)) {
                if(code==6){if(text.empty())return false;role=R::LineTypeName;reference=true;}
                if(code==347||code==390){if(!dx_standard_output::handleValue(v,handle)||handle>UINT32_MAX)return false;role=code==347?R::LayerMaterial:R::LayerPlotStyle;reference=true;}
            }else if(!layer&&code==71){if(v.i_val()!=0)return false;}
            else return false;
        }
        if(reference)refs.push_back({role,i,code,static_cast<std::uint32_t>(handle)});
    }
    return !depth&&!xdepth&&!point&&stage==2u&&seen[5]&&seen[330]&&seen[2]&&seen[70];
}

bool symbolSourceReferences(const DRW_RawDxfObject& raw,bool line,std::vector<dx_tableResourceReference>& refs) {
    using R=dx_tableResourceRole;
    std::string_view application;unsigned self=0u,owner=0u,base=0u,body=0u;bool xdata=false,dash=false;
    std::size_t dashCount=0u,dashReference=SIZE_MAX;int declaredDashes=-1,flags=0,shapeCode=0;
    unsigned dashFields=0u,xdepth=0u,xordinal=0u;int point=0,next=0;bool fontFamilySeen=false;
    bool acad=false,firstFontName=false,acadFontSeen=false;int bodyFont=0,acadFont=0;
    const auto finishDash=[&]() {
        if(!dash)return true;
        if(flags==0)return (dashFields&~1u)==0u; // optional default-0 group 74 only
        const int kind=flags&6;
        if((kind!=2 && kind!=4) || (dashFields&15u)!=15u || dashReference==SIZE_MAX)return false;
        if(kind==2 ? ((dashFields&16u)==0u || shapeCode!=0) : (dashFields&16u)!=0u)return false;
        refs[dashReference].kind=kind==2?R::LTypeTextStyle:R::LTypeShapeStyle;
        return true;
    };
    std::array<bool,74> core{};
    for(std::size_t i=0;i<raw.groups.size();++i) {
        const auto& value=raw.groups[i];const int code=value.code();
        const auto text=value.type()==DRW_Variant::STRING && value.content.s?std::string_view(*value.content.s):std::string_view{};
        if(!dx_compound_source::scalarType(value))return false;
        if(code==999)continue; // explicitly ignored DXF comment, not a dependency
        if(code==102) {
            if(xdata)return false;
            if(text=="}"){if(application.empty())return false;application={};}
            else if(!text.empty() && text.front()=='{' && application.empty())application=text;
            else return false;
            continue;
        }
        if(application.empty()) {
            if(!body&&code!=100&&!isDxfHandleCode(code))return false;
            if(xdata&&code<1000)return false;
            const bool fontFamily=!line&&code==1071&&!xdata;
            if(fontFamily){if(fontFamilySeen)return false;fontFamilySeen=true;bodyFont=value.i_val();}
            if(code>=1000&&!(fontFamily&&!xdata)) {
                if(body!=1u)return false;
                if(point){if(code!=next)return false;next+=10;if(code==point+20)point=0;}
                else if(code>=1010&&code<=1013){point=code;next=code+10;}
                else if(code>=1020&&code<=1033)return false;
                if(code==1001){
                    if(xdepth||text.empty())return false;
                    acad=dxfStyleFont::isAcad(text);xordinal=0u;firstFontName=false;
                    if(!line&&!acad&&text.size()<=64u&&text.find('\\')!=std::string_view::npos) {
                        DRW_TextCodec codec;codec.setVersion(raw.m_version,true);codec.setCodePage("UTF-8",true);
                        const auto decoded=codec.toUtf8(text);if(codec.lastDecodeObservation().issues)return false;
                        acad=dxfStyleFont::isAcad(decoded);
                    }
                }
                else if(!xdata)return false;
                else if(code==1002){if(text=="{"){if(++xdepth>DRW::kMaxDxfApplicationGroupNesting)return false;}
                    else if(text=="}"){if(!xdepth)return false;--xdepth;}else return false;}
                else if(code==1003){if(text.empty())return false;}
                else if(code==1004){if(text.size()>254u||!dx_attdef_source::hexBytes(text))return false;}
                else if(code!=1000&&code!=1005&&!(code>=1010&&code<=1013)&&!(code>=1020&&code<=1023)
                    &&!(code>=1030&&code<=1033)&&!(code>=1040&&code<=1042)&&code!=1070&&code!=1071)return false;
                if(!line&&code!=1001) {
                    if(acad&&code==1071&&(xordinal==0u||(xordinal==1u&&firstFontName))) {
                        // Bare-ACAD compatibility projection has no independently
                        // established font-name profile. Conflicting body/ACAD
                        // metadata and repeated font prefixes also stay opaque.
                        if(xordinal==0u||acadFontSeen)return false;
                        acadFontSeen=true;acadFont=value.i_val();
                    }
                    if(xordinal==0u)firstFontName=code==1000;
                    ++xordinal;
                }
            }
            if(code==100) {
                if(text=="AcDbSymbolTableRecord"){if(++base!=1u || body)return false;}
                else if(text==(line?"AcDbLinetypeTableRecord":"AcDbTextStyleTableRecord")){if(base!=1u || ++body!=1u)return false;}
                else return false;
            }
            if(!xdata && body) {
                const bool field=line?(code==2 || code==70 || code==3 || code==72 || code==73 || code==40)
                    :(code==2 || code==70 || code==40 || code==41 || code==50 || code==71 || code==42 || code==3 || code==4);
                if(field){if(core[static_cast<std::size_t>(code)])return false;core[static_cast<std::size_t>(code)]=true;}
                const bool segment=line&&(code==49||code==74||code==75||code==340||code==50||code==9||code==44||code==45||code==46);
                if(!field&&!segment&&!fontFamily&&code!=100&&code<1000&&!isDxfHandleCode(code))return false;
                if(line && code==73) {
                    if(value.type()!=DRW_Variant::INTEGER || dash)return false;
                    declaredDashes=value.i_val();
                }
                if(line && code==49) {
                    if(!finishDash())return false;
                    dash=true;++dashCount;flags=0;shapeCode=0;dashFields=0u;dashReference=SIZE_MAX;
                } else if(line) {
                    unsigned bit=0u;
                    switch(code) {
                    case 74:bit=1u;break;case 75:bit=2u;break;case 340:bit=4u;break;
                    case 50:bit=8u;break;case 9:bit=16u;break;
                    case 44:bit=32u;break;case 45:bit=64u;break;case 46:bit=128u;break;
                    default:break;
                    }
                    if(bit) {
                        if(!dash || (dashFields&bit)!=0u)return false;
                        dashFields|=bit;
                        if(code==74 || code==75) {
                            if(value.type()!=DRW_Variant::INTEGER)return false;
                            if(code==74)flags=value.i_val();else shapeCode=value.i_val();
                        }
                    }
                }
            }
            if(code==1001){if(!xdata && !finishDash())return false;xdata=true;refs.push_back({R::AppIdName,i,code,0u});}
            if(code==1003)refs.push_back({R::LayerName,i,code,0u});
        }
        if(!isDxfHandleCode(code))continue;
        std::uint64_t handle=0u;if(!dx_standard_output::handleValue(value,handle) || handle>UINT32_MAX)return false;
        R kind=R::Unknown;
        if(application=="{ACAD_REACTORS" && code==330)kind=R::Reactor;
        else if(application=="{ACAD_XDICTIONARY" && code==360)kind=R::ExtensionDictionary;
        else if(application.empty()) {
            if(code==5 && !base){kind=R::Self;if(++self!=1u || !handle || handle!=raw.handle)return false;}
            else if(code==330 && !base){kind=R::Owner;if(++owner!=1u || handle!=raw.parentHandle)return false;}
            else if(code==340 && line && dash && !xdata)dashReference=refs.size();
            else if(code==1005 && xdata)kind=R::XdataObjectId;
        }
        refs.push_back({kind,i,code,static_cast<std::uint32_t>(handle)});
    }
    // Optional payload fields keep their production-parser defaults. Require
    // identity, class and the declared dash-count/flags rather than inferring
    // those from a normalized row. Shape-file STYLE may legitimately omit 2.
    return application.empty() && !xdepth && !point && self==1u && owner==1u && base==1u && body==1u
        && (!fontFamilySeen||!acadFontSeen||bodyFont==acadFont)
        && core[70] && (!line || (core[2] && core[72] && core[73] && core[40]
            && declaredDashes>=0 && dashCount==static_cast<std::size_t>(declaredDashes) && finishDash()));
}

bool tableResourceSourceReferences(const DRW_RawDxfObject& raw,bool tableStyle,std::vector<dx_tableResourceReference>& result) {
    using R=dx_tableResourceRole;
    enum class Section {None,Table,Content,Grid,Identity};
    Section section=Section::None;std::string_view application;
    unsigned selves=0u,owners=0u,subclasses=0u;bool xdata=false,styleBody=false,styleHeader=false;
    unsigned core=0u;
    for(std::size_t i=0;i<raw.groups.size();++i) {
        const auto& value=raw.groups[i];const int code=value.code();
        const auto text=value.type()==DRW_Variant::STRING && value.content.s?std::string_view(*value.content.s):std::string_view{};
        if(code==102) {
            if(text=="}") {if(application.empty())return false;application={};}
            else if(!text.empty() && text.front()=='{' && application.empty())application=text;
            else return false;
        } else if(application.empty()) {
            if(code==100) {
                if(text==(tableStyle?"AcDbTableStyle":"AcDbCellStyleMap")) {if(++subclasses!=1u)return false;}
                else if(subclasses || text!="AcDbObject")return false;
            } else if(tableStyle && subclasses && !xdata) {
                unsigned bit=0u;
                if(code==280)bit=styleBody?64u:1u;
                else if(code==3)bit=2u;
                else if(code==70)bit=4u;
                else if(code==71)bit=8u;
                else if(code==40)bit=16u;
                else if(code==41)bit=32u;
                else if(code==281){bit=128u;styleHeader=true;}
                if(bit) {if(core&bit)return false;core|=bit;}
                if(code==3 || code==70 || code==71 || code==40 || code==41 || code==281)styleBody=true;
                if(code==7) {
                    if(!styleHeader)return false;
                    result.push_back({R::TextStyleName,i,code,0u});
                }
            } else if(!tableStyle && code==1) {
                if(text=="TABLEFORMAT_BEGIN")section=Section::Table;
                else if(text=="CONTENTFORMAT_BEGIN")section=Section::Content;
                else if(text=="GRIDFORMAT_BEGIN")section=Section::Grid;
                else if(text=="CELLSTYLE_BEGIN")section=Section::Identity;
            } else if(!tableStyle && code==309) {
                if(text=="TABLEFORMAT_END" || text=="CELLSTYLE_END")section=Section::None;
                else if(text=="CONTENTFORMAT_END" || text=="GRIDFORMAT_END")section=Section::Table;
            }
        }
        if(code==1001 && application.empty()) {xdata=true;result.push_back({R::AppIdName,i,code,0u});}
        if(code==1003 && application.empty())result.push_back({R::LayerName,i,code,0u});
        if(!tableStyle && code==90 && application.empty() && section==Section::Identity) {
            if(value.type()!=DRW_Variant::INTEGER || value.i_val()<1)return false;
            result.push_back({R::LocalStyleDefinition,i,code,static_cast<std::uint32_t>(value.i_val())});
        }
        if(!isDxfHandleCode(code))continue;
        std::uint64_t handle=0u;if(!dx_standard_output::handleValue(value,handle) || handle>UINT32_MAX)return false;
        R kind=R::Unknown;
        if(application=="{ACAD_REACTORS" && code==330)kind=R::Reactor;
        else if(application=="{ACAD_XDICTIONARY" && code==360)kind=R::ExtensionDictionary;
        else if(application.empty()) {
            if(code==5 && !subclasses) {kind=R::Self;if(++selves!=1u || handle!=raw.handle || !handle)return false;}
            else if(code==330 && !subclasses) {kind=R::Owner;if(++owners!=1u || handle!=raw.parentHandle)return false;}
            else if(code==340 && section==Section::Content)kind=R::TextStyle;
            else if(code==340 && section==Section::Grid)kind=R::LineType;
            else if(code==1005 && xdata)kind=R::XdataObjectId;
        }
        result.push_back({kind,i,code,static_cast<std::uint32_t>(handle)});
    }
    return application.empty() && selves==1u && owners==1u && subclasses==1u && (!tableStyle || core==255u);
}

} // namespace

bool dx_iface::hasCompleteAc1024DefaultMaterialSourceEvidence(const dx_data& data) const noexcept {
    if (data.sourceFormat != dx_source_format::DWG || data.sourceVersion != DRW::AC1024
        || !data.dwgReadOutcome.attempted || !data.dwgReadOutcome.operationSucceeded
        || data.importGeneration == 0u || data.materials.size() != 3u)
        return false;
    try {
        if (!validateNamedObjectRootForExport(data, "ACAD_MATERIAL", true)) return false;
        const auto nodFrame = data.m_standardDwgObjectFrames.find(
            {data.importGeneration, data.namedObjectDictionary.handle});
        if (nodFrame == data.m_standardDwgObjectFrames.end()
            || nodFrame->second.generation != data.importGeneration
            || !nodFrame->second.sourceProfileBound || !nodFrame->second.publicationSeen
            || !nodFrame->second.payloadMatched || !nodFrame->second.typedBaseline
            || !standardDwgModelsEqual(*nodFrame->second.typedBaseline,
                data.namedObjectDictionary, DRW::AC1024, dwgObjType::DICTIONARY))
            return false;
        const DRW_Dictionary::Entry* root = nullptr;
        for (const auto& entry : data.namedObjectDictionary.m_entries) {
            if (entry.m_name == "ACAD_MATERIAL") {
                if (root != nullptr) return false;
                root = &entry;
            }
        }
        if (root == nullptr) return false;
        const DRW_Dictionary* dictionary = nullptr;
        for (const auto& candidate : data.dictionaries) {
            if (candidate.handle != root->m_handle) continue;
            if (dictionary != nullptr) return false;
            dictionary = &candidate;
        }
        if (dictionary == nullptr || !dictionary->hasCompleteDwgEntries()
            || dictionary->parentHandle != data.namedObjectDictionary.handle
            || dictionary->m_entries.size() != 3u) return false;
        const auto frame = data.m_standardDwgObjectFrames.find(
            {data.importGeneration, dictionary->handle});
        if (frame == data.m_standardDwgObjectFrames.end()
            || frame->second.generation != data.importGeneration
            || !frame->second.sourceProfileBound || !frame->second.publicationSeen
            || !frame->second.membershipSeen || !frame->second.payloadMatched
            || !frame->second.typedBaseline
            || !standardDwgModelsEqual(*frame->second.typedBaseline, *dictionary,
                                       DRW::AC1024, dwgObjType::DICTIONARY)
            || !dx_ac1024_material_wire::dictionary(frame->second.raw, *dictionary,
                                                    data.namedObjectDictionary.handle))
            return false;
        std::unordered_set<std::uint32_t> handles;
        std::unordered_set<std::string> names;
        for (const auto& entry : dictionary->m_entries) {
            const DRW_Material* material = nullptr;
            for (const auto& candidate : data.materials) {
                if (candidate.handle != entry.m_handle) continue;
                if (material != nullptr) return false;
                material = &candidate;
            }
            if (material == nullptr || material->parentHandle != dictionary->handle
                || material->m_name != entry.m_name
                || !handles.insert(entry.m_handle).second
                || !names.insert(entry.m_name).second) return false;
            const auto source = data.m_opaqueDwgSourceFrames.find(
                {data.importGeneration, material->handle});
            if (source == data.m_opaqueDwgSourceFrames.end()
                || !exactModernClassSourceMatches(data, source->second,
                    "MATERIAL", "AcDbMaterial", 3, DRW::AC1024)
                || !exactAc1027ClassFrameCensus(data.m_opaqueDwgSourceFrames,
                    data.importGeneration, source->second, 3u)
                || !exactMaterialSourceMatches(source->second, *material, DRW::AC1024))
                return false;
        }
        return names == std::unordered_set<std::string>{"ByBlock", "ByLayer", "Global"};
    } catch (...) { return false; }
}

bool dx_iface::hasCompleteAc1024MechanicalLayerMaterialSource(const dx_data& data) const noexcept {
    const auto expectedLayerCount = data.layers.size();
    if (data.sourceFormat != dx_source_format::DWG || data.sourceVersion != DRW::AC1024
        || data.importGeneration == 0u || !data.dwgReadOutcome.operationSucceeded
        || data.m_ac1024LayerEvidenceFailed || data.m_ac1024LayerGeneration != data.importGeneration
        || expectedLayerCount == 0u
        || expectedLayerCount > DRW_DwgAc1024LayerSource::kMaxCapturedRecords
        || data.m_ac1024LayerSources.size() != expectedLayerCount
        || data.m_ac1024LayerPublications.size() != expectedLayerCount
        || !hasCurrentDwgLayerControlSourceProof(data)
        || data.m_dwgLayerControlPublication.m_controlHandles.size() != expectedLayerCount)
        return false;
    try {
        const auto& control = data.m_dwgLayerControlPublication;
        std::unordered_set<std::string> names;
        for (const auto& layer : data.layers) {
            const auto name = layoutSymbolKey(layer.name);
            if (layer.parentHandle != control.m_handle
                || name.empty() || !names.insert(name).second
                || std::count(control.m_controlHandles.begin(), control.m_controlHandles.end(), layer.handle) != 1)
                return false;
            const auto source = data.m_ac1024LayerSources.find(layer.handle);
            const auto publication = data.m_ac1024LayerPublications.find(layer.handle);
            const auto snapshot = data.m_standardDwgLayerSources.find({data.importGeneration, layer.handle});
            if (source == data.m_ac1024LayerSources.end()
                || publication == data.m_ac1024LayerPublications.end()
                || snapshot == data.m_standardDwgLayerSources.end() || !snapshot->second
                || !layerSourceEqual(layer, *snapshot->second, DRW::AC1024))
                return false;
            const auto& raw = source->second.m_raw;
            const auto& proof = publication->second;
            if (!proof.valid || proof.generation != data.importGeneration
                || proof.handle != layer.handle || proof.offset != source->second.m_sourceOffset
                || proof.ordinal != source->second.m_sourceMapOrdinal
                || proof.space != source->second.m_sourceOffsetSpace
                || raw.m_objectType != 51 || raw.m_version != DRW::AC1024
                || raw.m_handle != layer.handle || raw.m_parentHandle != layer.parentHandle
                || raw.m_objectOffset != proof.offset || raw.m_objectSize != raw.m_rawBytes.size()
                || raw.m_rawBytes.empty() || raw.m_rawBytes.size() > 1024u)
                return false;
            // Bind this pointer to the CRC-checked body and the original
            // parsed field boundary before trusting the normalized DXF value.
            const auto& spans = snapshot->second->dwgHandleFieldSpans();
            const auto material = std::find_if(spans.begin(), spans.end(),
                [](const auto& span) { return span.m_name == "material"; });
            const auto bits = raw.m_rawBytes.size() * 8u;
            if (material == spans.end() || !material->m_parseComplete
                || material->m_version != DRW::AC1024 || material->m_bitSize != 16u
                || material->m_rawHandleCode != DRW::DwgHardPointer
                || raw.m_bodyBitSize > bits || material->m_startBit < bits - raw.m_bodyBitSize
                || material->m_startBit > bits || material->m_bitSize > bits - material->m_startBit)
                return false;
            DRW_TextCodec codec;
            dwgBuffer buffer(raw.m_rawBytes.data(), raw.m_rawBytes.size(), &codec);
            if (!buffer.setPosition(material->m_startBit / 8u)) return false;
            buffer.setBitPos(static_cast<std::uint8_t>(material->m_startBit % 8u));
            const auto handle = buffer.getHandle();
            std::uint32_t target = 0u;
            bool present = false;
            if (!buffer.isGood()
                || buffer.getPosition() * 8u + buffer.getBitPos() != material->m_startBit + material->m_bitSize
                || handle.rawCode != DRW::DwgHardPointer || handle.size != 1u || !handle.ref
                || handle.ref64 != handle.ref
                || !symbolHandleEqual(handle, layer.materialHandle)
                || !layer.getDxfMaterialHandle(target, present) || !present || target != handle.ref)
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasCompleteAc1024LayerSourceEvidence(const dx_data& data) const noexcept {
    if (data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024
        || !data.dwgReadOutcome.attempted || !data.dwgReadOutcome.operationSucceeded
        || data.importGeneration == 0u
        || data.m_ac1024LayerGeneration != data.importGeneration
        || data.m_ac1024LayerEvidenceFailed || data.layers.empty()
        || data.layers.size() > kMaxAc1024LayerSourceRecords
        || data.m_ac1024LayerSources.size() != data.layers.size()
        || data.m_ac1024LayerPublications.size() != data.layers.size())
        return false;
    try {
        const bool extraLayer = data.layers.size() > 2u;
        const bool needsControl = data.layers.size() != 2u;
        const auto& control = data.m_dwgLayerControlPublication;
        if (needsControl && (!data.m_ac1024NoExtensionLayerControlSource
            || data.m_dwgLayerControlCaptureFailed
            || data.m_ac1024NoExtensionLayerControlCaptureFailed
            || !data.m_dwgLayerControlPublicationSeen
            || data.m_dwgLayerControlGeneration != data.importGeneration
            || control.m_controlHandles.size() != data.layers.size()
            || !dxDwgSourceVerifiers::matchesAc1024LayerControlWithoutDictionaryFrame(
                *data.m_ac1024NoExtensionLayerControlSource, control)))
            return false;
        class LayerDecoder final : public DRW_Layer {
        public:
            using DRW_Layer::parseDwg;
        };
        class LayerCommonShell final : public DRW_TableEntry {
        public:
            bool parseDwg(DRW::Version version, dwgBuffer* buffer,
                          std::uint32_t bits = 0u) override {
                if (buffer == nullptr) return false;
                dwgBuffer strings = buffer->forkIndependent();
                return DRW_TableEntry::parseDwg(version, buffer, &strings, bits)
                    && DRW_TableEntry::parseDwgCommonHandleData(version, buffer);
            }
        };
        bool seenZero = false, seenDefpoints = false;
        std::unordered_set<std::string> names;
        for (const DRW_Layer& layer : data.layers) {
            const auto key = layoutSymbolKey(layer.name);
            if (key.empty() || !names.insert(key).second
                || (needsControl && (layer.parentHandle != control.m_handle
                    || std::count(control.m_controlHandles.begin(),
                                  control.m_controlHandles.end(), layer.handle) != 1)))
                return false;
            if (layer.name == "0") {
                if (seenZero) return false;
                seenZero = true;
            } else if (layer.name == "Defpoints") {
                if (seenDefpoints) return false;
                seenDefpoints = true;
            } else if (!extraLayer) return false;
            const auto source = data.m_ac1024LayerSources.find(layer.handle);
            const auto publication = data.m_ac1024LayerPublications.find(layer.handle);
            const auto snapshot = data.m_standardDwgLayerSources.find(
                {data.importGeneration, layer.handle});
            if (source == data.m_ac1024LayerSources.end()
                || publication == data.m_ac1024LayerPublications.end()
                || snapshot == data.m_standardDwgLayerSources.end() || !snapshot->second
                || !layerSourceEqual(layer, *snapshot->second, DRW::AC1024))
                return false;
            const auto& raw = source->second.m_raw;
            const auto& proof = publication->second;
            if (!proof.valid || proof.generation != data.importGeneration
                || proof.handle != layer.handle || proof.offset != source->second.m_sourceOffset
                || proof.ordinal != source->second.m_sourceMapOrdinal
                || proof.space != source->second.m_sourceOffsetSpace
                || raw.m_objectType != 51 || raw.m_version != DRW::AC1024
                || raw.m_handle != layer.handle || raw.m_parentHandle != layer.parentHandle
                || raw.m_objectOffset != proof.offset || raw.m_objectSize != raw.m_rawBytes.size()
                || raw.m_rawBytes.empty() || raw.m_rawBytes.size() > 1024u)
                return false;
            DRW_TextCodec codec;
            codec.setVersion(DRW::AC1024, false);
            dwgBuffer buffer(raw.m_rawBytes.data(), raw.m_rawBytes.size(), &codec);
            LayerDecoder decoded;
            if (!decoded.parseDwg(DRW::AC1024, &buffer, raw.m_bodyBitSize))
                return false;
            dwgBuffer commonBuffer(raw.m_rawBytes.data(), raw.m_rawBytes.size(), &codec);
            LayerCommonShell common;
            if (!common.parseDwg(DRW::AC1024, &commonBuffer, raw.m_bodyBitSize)
                || !commonBuffer.isGood() || !common.hasDwgCommonLinkTail()
                || common.handle != layer.handle || common.parentHandle != layer.parentHandle
                || common.reactorCount() != layer.reactorCount()
                || common.reactorHandles != layer.reactorHandles
                || common.extensionDictionaryFlag() != layer.extensionDictionaryFlag()
                || common.xDictHandle != layer.xDictHandle
                || common.hasDataStorageBinaryData() != layer.hasDataStorageBinaryData())
                return false;
            decoded.setDwgCommonLinkTailValidated(true);
            const auto& decodedSpans = decoded.dwgHandleFieldSpans();
            const auto& sourceSpans = snapshot->second->dwgHandleFieldSpans();
            const std::array<const char*, 4> expectedNames{{
                "xrefBlock", "plotStyle", "material", "lineType"}};
            if (decodedSpans.size() != expectedNames.size()
                || sourceSpans.size() != expectedNames.size())
                return false;
            for (std::size_t index = 0u; index < expectedNames.size(); ++index) {
                const auto& parsed = decodedSpans[index];
                const auto& original = sourceSpans[index];
                if (parsed.m_name != expectedNames[index]
                    || parsed.m_name != original.m_name
                    || parsed.m_startBit != original.m_startBit
                    || parsed.m_bitSize != original.m_bitSize
                    || parsed.m_version != original.m_version
                    || parsed.m_rawHandleCode != original.m_rawHandleCode
                    || !parsed.m_parseComplete || !original.m_parseComplete)
                    return false;
            }
            // The reader resolves the linetype name from its separate table;
            // this receipt binds the source handle, not that name lookup.
            decoded.lineType = layer.lineType;
            if (!layerSourceEqual(decoded, *snapshot->second, DRW::AC1024))
                return false;
        }
        return seenZero && (data.layers.size() == 1u || seenDefpoints);
    } catch (...) {
        return false;
    }
}

namespace {
static bool sameBoundLineDouble(double a, double b) noexcept {
        return a == b && (a != 0.0 || std::signbit(a) == std::signbit(b));
    }
static bool sameBoundLine(const DRW_Line& a, const DRW_Line& b) noexcept {
        return a.eType == b.eType && a.handle == b.handle && a.parentHandle == b.parentHandle
            && a.space == b.space && a.layer == b.layer && a.lineType == b.lineType
            && a.dwgLinetypeHandle() == b.dwgLinetypeHandle()
            && a.dwgLayerHandle() == b.dwgLayerHandle() && a.dwgLayerHandle64() == b.dwgLayerHandle64()
            && a.dwgLayerHandleRole() == b.dwgLayerHandleRole()
            && a.dwgReactorCount() == b.dwgReactorCount()
            && a.dwgXDictionaryFlag() == b.dwgXDictionaryFlag()
            && a.hasDwgCommonLinkTail() == b.hasDwgCommonLinkTail()
            && a.haveExtrusion == b.haveExtrusion && a.color == b.color && a.lWeight == b.lWeight && a.visible == b.visible
            && sameBoundLineDouble(a.ltypeScale,b.ltypeScale) && sameBoundLineDouble(a.thickness,b.thickness)
            && sameBoundLineDouble(a.basePoint.x,b.basePoint.x) && sameBoundLineDouble(a.basePoint.y,b.basePoint.y)
            && sameBoundLineDouble(a.basePoint.z,b.basePoint.z) && sameBoundLineDouble(a.secPoint.x,b.secPoint.x)
            && sameBoundLineDouble(a.secPoint.y,b.secPoint.y) && sameBoundLineDouble(a.secPoint.z,b.secPoint.z)
            && sameBoundLineDouble(a.extPoint.x,b.extPoint.x) && sameBoundLineDouble(a.extPoint.y,b.extPoint.y)
            && sameBoundLineDouble(a.extPoint.z,b.extPoint.z) && a.material == b.material
            && a.plotStyle == b.plotStyle && a.color24 == b.color24 && a.colorName == b.colorName
            && a.transparency == b.transparency && a.shadow == b.shadow
            && a.shadowHandle == b.shadowHandle && a.fullVisualStyleHandle == b.fullVisualStyleHandle
            && a.faceVisualStyleHandle == b.faceVisualStyleHandle && a.edgeVisualStyleHandle == b.edgeVisualStyleHandle
            && a.extData.empty() && a.appData.empty() && a.reactorHandles.empty()
            && a.pendingAppIdResolutions.empty() && a.pendingLayerRefResolutions.empty()
            && a.xDictHandle == b.xDictHandle && a.numProxyGraph == b.numProxyGraph
            && a.proxyGraphics.empty() && a.hasDataStorageRecord == b.hasDataStorageRecord
            && a.hasDataStorageBinaryData() == b.hasDataStorageBinaryData()
            && a.dataStorageHandle == b.dataStorageHandle && a.dataStorageHandleKey.empty()
            && a.dataStorageData.empty() && a.dataStorageSegmentIndex == b.dataStorageSegmentIndex
            && a.dataStorageSchemaIndex == b.dataStorageSchemaIndex
            && a.hasDataStoragePayloadMarker == b.hasDataStoragePayloadMarker
            && a.dataStoragePayloadMarkerOffset == b.dataStoragePayloadMarkerOffset
            && a.dataStoragePayloadMarkerLength == b.dataStoragePayloadMarkerLength
            && a.dataStoragePayloadMarkerSection.empty()
            && a.hasDwgAcDbColorHandle() == b.hasDwgAcDbColorHandle()
            && a.dwgAcDbColorHandle() == b.dwgAcDbColorHandle();
    }
}

bool dx_iface::hasAc1024LineLayerObservation(const dx_data& data) const noexcept {
    const auto& observation = m_ac1024LineLayerObservation;
    if (!m_ac1024LineLayerSelection || observation.owner != &data
        || observation.generation != data.importGeneration
        || observation.attempt != data.m_classEvidenceAttempt
        || !observation.readToken || observation.readToken != data.m_ac1024LineLayerReadToken
        || observation.selectedLine != m_ac1024LineLayerSelection
        || observation.publications != 1u || observation.sources != 1u
        || observation.failed || !observation.matched || !observation.completed
        || !hasCompleteAc1024LayerSourceEvidence(data)
        || data.m_dwgLayerControlCaptureFailed
        || data.m_ac1024NoExtensionLayerControlCaptureFailed
        || !data.m_dwgLayerControlPublicationSeen
        || data.m_dwgLayerControlGeneration != data.importGeneration
        || !data.m_ac1024NoExtensionLayerControlSource)
        return false;
    const auto& control = data.m_dwgLayerControlPublication;
    if (!dxDwgSourceVerifiers::matchesAc1024LayerControlWithoutDictionaryFrame(
            *data.m_ac1024NoExtensionLayerControlSource, control)
        || control.m_controlHandles.size() != data.layers.size()
        || std::count(control.m_controlHandles.begin(), control.m_controlHandles.end(),
                      observation.layer) != 1)
        return false;
    unsigned matches = 0u;
    for (const auto& layer : data.layers) {
        if (layer.handle == observation.layer) {
            if (++matches != 1u || layer.name != "0" || layer.parentHandle != control.m_handle)
                return false;
        }
    }
    return matches == 1u;
}

bool dx_iface::hasGeneratedLineProfile(const DwgVerifiedLineLayerRead& token) noexcept {
    const auto* line = token.lineSnapshot();
    const auto& sourceRow = token.lineSource();
    const auto& body = token.lineBody();
    const auto& publication = token.linePublication();
    if (!line || body.empty() || !publication.m_hasSourceLocation)
        return false;
    const DRW_DwgAc1024PlanarSource source{
        DRW_DwgAc1024PlanarSource::Kind::Line, sourceRow.m_handle,
        sourceRow.m_sourceOffset, sourceRow.m_sourceMapOrdinal,
        sourceRow.m_sourceOffsetSpace, token.lineBodyBitSize(), &body, line,
        nullptr};
    return dxDwgSourceVerifiers::matchesAc1024PlanarDwgSourceExact(
        *line, source, publication);
}

bool dx_iface::hasAc1024BoundLineSource() const noexcept {
    if (!cData || !cData->m_ac1024LineLayerReadToken
        || !cData->m_ac1024BlockWitnessRequired
        || !cData->hasCompleteDwgBlockRecordControlMembership()
        || cData->m_ac1024BlockWitnessReadToken != cData->m_ac1024LineLayerReadToken
        || cData->m_ac1024BlockWitnessOwner != cData
        || cData->m_ac1024BlockWitnessGeneration != cData->importGeneration
        || !cData->dwgReadOutcome.firstLineLayerSourceVerified
        || !hasCompleteAc1024LayerSourceEvidence(*cData)
        || !cData->m_ac1024NoExtensionLayerControlSource
        || !cData->m_dwgLayerControlPublicationSeen
        || !dxDwgSourceVerifiers::matchesAc1024LayerControlWithoutDictionaryFrame(
             *cData->m_ac1024NoExtensionLayerControlSource,
             cData->m_dwgLayerControlPublication)) return false;
    try {
        const auto& token=*cData->m_ac1024LineLayerReadToken;
        const auto* snapshot=token.lineSnapshot();
        const auto& line=token.lineSource(); const auto& layer=token.layerSource();
        const auto& control=token.layerControlSource();
        const auto& witness=token.blockWitness();
        if (!witness.present || !witness.line.m_hasSourceLocation
            || witness.line.m_handle!=line.m_handle
            || witness.line.m_sourceOffset!=line.m_sourceOffset
            || witness.line.m_sourceMapOrdinal!=line.m_sourceMapOrdinal
            || witness.line.m_sourceOffsetSpace!=line.m_sourceOffsetSpace)
            return false;
        const auto valid=[](const DRW_DwgFrameCoverageEntry& row) {
            return row.m_handle && row.m_disposition==DRW_DwgFrameDisposition::Published
                && row.m_publicationCount==1u && row.m_sourceOffsetSpace!=DRW_DwgFrameOffsetSpace::Unknown;
        };
        if (!snapshot || !hasGeneratedLineProfile(token) || !valid(line) || !valid(layer) || !valid(control)
            || snapshot->handle!=line.m_handle || snapshot->dwgLayerHandle()!=layer.m_handle
            || snapshot->layer!="0" || control.m_handle!=cData->m_dwgLayerControlPublication.m_handle
            || control.m_sourceOffset!=cData->m_dwgLayerControlPublication.m_sourceOffset
            || control.m_sourceMapOrdinal!=cData->m_dwgLayerControlPublication.m_sourceMapOrdinal
            || control.m_sourceOffsetSpace!=cData->m_dwgLayerControlPublication.m_sourceOffsetSpace
            || std::count(cData->m_dwgLayerControlPublication.m_controlHandles.begin(),
                          cData->m_dwgLayerControlPublication.m_controlHandles.end(),layer.m_handle)!=1)
            return false;
        const auto at=cData->m_ac1024LayerSources.find(layer.m_handle);
        if (at==cData->m_ac1024LayerSources.end() || at->second.m_sourceOffset!=layer.m_sourceOffset
            || at->second.m_sourceMapOrdinal!=layer.m_sourceMapOrdinal
            || at->second.m_sourceOffsetSpace!=layer.m_sourceOffsetSpace) return false;
        const DRW_Line* found=nullptr;
        const auto visit=[&](const dx_ifaceBlock* block) {
            if (!block) return true;
            for (const auto* entity:block->ent) if (entity && entity->handle==line.m_handle) {
                const auto* current=dynamic_cast<const DRW_Line*>(entity);
                if (found || !current || block!=cData->mBlock) return false;
                found=current;
            }
            return true;
        };
        if (!visit(cData->mBlock)) return false;
        for (const auto* block:cData->blocks) if (!visit(block)) return false;
        if (!found || !sameBoundLine(*found,*snapshot)) return false;
        const DRW_DwgAc1024PlanarSource original{
            DRW_DwgAc1024PlanarSource::Kind::Line, line.m_handle,
            line.m_sourceOffset, line.m_sourceMapOrdinal, line.m_sourceOffsetSpace,
            token.lineBodyBitSize(), &token.lineBody(), found, nullptr};
        return dxDwgSourceVerifiers::matchesAc1024PlanarDwgSourceExact(
            *found, original, token.linePublication());
    } catch (...) { return false; }
}

bool dx_iface::inspectAc1024BoundLineLayer(const dxfRW::DxfTablesWriteView& view) noexcept {
    if (!m_ac1024BoundLineRequired) return true;
    if (!dxfW || !hasAc1024BoundLineSource() || m_ac1024BoundLineLayerInspected
        || view.version!=DRW::AC1024 || !usesAc1024DefaultLayersProfile()) return false;
    try {
        const auto& token=*cData->m_ac1024LineLayerReadToken;
        const auto target=dxfW->dxfWriteEmittedSourceTableHandle(token.layerSource().m_handle);
        if (!target) return false;
        unsigned matches=0u;
        const bool inspected=dx_standard_output::inspectSelected(view,
            [](std::string_view name,std::uint32_t){return name=="LAYER";},
            [&](const auto& shape,std::string_view body) {
                dx_standard_output::RecordCursor cursor(body,view);
                cursor.setRecordContext(shape.name);
                dx_standard_output::RecordCursor::Token value;
                unsigned names=0u, depth=0u;
                bool selected=false;
                while (!cursor.done()) {
                    if (!cursor.next(value)) return false;
                    if (value.code==102) {
                        if (value.text=="}") { if (!depth) return false; --depth; }
                        else if (!value.text.empty() && value.text.front()=='{') ++depth;
                        else return false;
                    } else if (!depth && value.code==2) {
                        if (++names!=1u) return false;
                        selected=asciiIdentifierEquals(value.text,"0");
                    }
                }
                if (depth || names!=1u) return false;
                if (selected && (++matches!=1u || shape.handle!=target)) return false;
                return shape.handle!=target || selected;
            });
        if (!inspected || matches!=1u) return false;
        m_ac1024BoundLayerEmitted=target;
        m_ac1024BoundLineLayerInspected=true;
        return true;
    } catch (...) { return false; }
}

bool dx_iface::inspectAc1024BoundLineEntity(const dxfRW::DxfObjectsWriteView& view,
                                             std::string_view section) noexcept {
    if (!m_ac1024BoundLineRequired) return true;
    if (section=="BLOCKS") return hasAc1024BoundLineSource();
    if (section!="ENTITIES" || !dxfW || !m_ac1024BoundLineLayerInspected
        || m_ac1024BoundLineEntitiesInspected || !hasAc1024BoundLineSource()) return false;
    const auto& token=*cData->m_ac1024LineLayerReadToken;
    const auto* context=dxfW->getWritingContext();
    if (!context) return false;
    const auto at=context->sourceHandleToMintedMap.find(token.lineSource().m_handle);
    if (at==context->sourceHandleToMintedMap.end() || !at->second
        || !dxfW->inspectDxfPlainLineOutput(view,at->second,
                 DRW::DxfModelSpaceBlockRecordHandle,*token.lineSnapshot())) return false;
    m_ac1024BoundLineEmitted=at->second;
    m_ac1024BoundLineEntitiesInspected=true;
    return true;
}

bool dx_iface::finalizeAc1024BoundLine() const noexcept {
    if (!m_ac1024BoundLineRequired) return true;
    if (!dxfW || !m_ac1024BoundLineLayerInspected || !m_ac1024BoundLineEntitiesInspected
        || !hasAc1024BoundLineSource()) return false;
    const auto& token=*cData->m_ac1024LineLayerReadToken;
    return dxfW->dxfWriteEmittedSourceTableHandle(token.layerSource().m_handle)==m_ac1024BoundLayerEmitted
        && dxfW->dxfWriteSourceEntityHasIdentity(token.lineSource().m_handle,m_ac1024BoundLineEmitted,
              "LINE","ENTITIES",DRW::DxfModelSpaceBlockRecordHandle);
}

bool dx_iface::prepareDxfMLineLinetypes(std::size_t bytes) noexcept {
    m_dxfMLineLinetypes.clear();m_dxfMLineAppIds.clear();m_dxfMLineLayers.clear();
    m_dxfMLineLinetypesInspected=false;m_dxfMLineLinetypeCount=0u;m_dxfMLineLayerCount=0u;
    if (!cData) return false;
    if (m_dxfMLineStyles.empty() || cData->sourceFormat!=dx_source_format::DXF
        || cData->sourceVersion<DRW::AC1021) return true;
    try {
        const auto report=resourceOriginReport(*cData);
        // This is additional provider evidence for selected original profiles.
        // Existing unchanged transport remains advisory outside those profiles.
        if (report.state!=ResourceOriginState::OriginsBound && report.state!=ResourceOriginState::Unqualified) return true;
        using F=dx_tableResourceFamily;using K=dxfRW::DxfResourceSourceView::Kind;
        const auto& source=cData->m_tableDxfSource;
        std::map<std::uint32_t,const DRW_LType*> candidates;
        std::map<std::uint32_t,std::vector<std::uint32_t>> candidateAppIds;
        std::map<std::uint32_t,std::vector<std::uint32_t>> candidateLayers;
        std::map<std::uint32_t,std::vector<std::uint32_t>> candidateEntityHandles;
        std::map<std::uint32_t,std::vector<const DRW_Entity*>> candidateEntityModels;
        std::map<std::uint32_t,std::vector<std::uint32_t>> candidateEntityOwners;
        std::map<std::uint32_t,std::vector<DRW::ETYPE>> candidateEntityTypes;
        std::map<std::uint32_t,
            std::vector<DxfMLineXdataEntitySection>> candidateEntitySections;
        std::map<std::uint32_t,std::vector<std::uint32_t>>
            candidateEntityBlockRecords;
        bool entityOriginsReady=false;
        std::map<std::uint32_t,DxfMLineXdataEntitySource> entityOrigins;
        std::size_t entityOriginWork=0u;
        std::size_t work=0u;
        const auto visit=[&](std::size_t amount) {
            if (work>kMaxAdapterBasicTableItems || amount>kMaxAdapterBasicTableItems-work) return false;
            work+=amount;return true;
        };
        enum class AppIdResult {Bound,Unqualified,LimitFailure};
        enum class LayerResult {Bound,Unqualified,LimitFailure};
        const auto resolveAppId=[&](std::string_view name,std::uint32_t& handle) {
            handle=0u;
            std::string key;
            if (!dx_symbol_output::nameKey(name,key)) return AppIdResult::Unqualified;
            const auto named=source.resourceNames.find({F::AppId,key});
            if (named==source.resourceNames.end() || !named->second)
                return AppIdResult::Unqualified;
            handle=named->second;
            const auto resource=source.resources.find(handle);
            const auto origin=source.resourceOriginAudits.find(handle);
            if (resource==source.resources.end() || origin==source.resourceOriginAudits.end())
                return AppIdResult::Unqualified;
            const auto& app=resource->second;const auto& audit=origin->second;
            if (app.family!=F::AppId || app.awaitingSymbol || app.invalidName || app.ambiguousName
                || !app.rawTypedMatched || app.rawTypedMismatch || !app.raw || !app.model
                || !audit || !audit->input || !audit->bodyMatched || !audit->stateComplete
                || !audit->originBound || !audit->input->paired || audit->input->kind!=K::AppId
                || !audit->input->context || !audit->input->context->captured
                || audit->input->context->sourceVersion!=cData->sourceVersion)
                return AppIdResult::Unqualified;
            const auto* model=dynamic_cast<const DRW_AppId*>(app.model.get());
            if (!model) return AppIdResult::Unqualified;
            std::size_t typedBytes=0u,items=0u,rawBytes=0u;
            if (!estimateAppIdTypedBytes(*model,typedBytes,items)
                || !estimateRawDxfObjectBytes(*app.raw,rawBytes)
                || !visit(items) || !visit(app.raw->groups.size())
                || !chargeNamedResourceBytes(bytes,typedBytes)
                || !chargeNamedResourceBytes(bytes,rawBytes))
                return AppIdResult::LimitFailure;
            std::string modelKey;
            if (!model->handle || model->handle!=handle || !simpleMlineAppId(*model)
                || !dx_symbol_output::nameKey(model->name,modelKey) || modelKey!=key)
                return AppIdResult::Unqualified;
            if (!chargeNamedResourceBytes(bytes,sizeof(DxfMLineAppIdSource)+16u*sizeof(void*)))
                return AppIdResult::LimitFailure;
            return AppIdResult::Bound;
        };
        const auto resolveLayer=[&](std::string_view name,std::uint32_t& handle) {
            handle=0u;
            std::string key;
            if (!dx_symbol_output::nameKey(name,key)) return LayerResult::Unqualified;
            const auto named=source.resourceNames.find({F::Layer,key});
            if (named==source.resourceNames.end() || !named->second)
                return LayerResult::Unqualified;
            handle=named->second;
            const auto resource=source.resources.find(handle);
            const auto origin=source.resourceOriginAudits.find(handle);
            if (resource==source.resources.end() || origin==source.resourceOriginAudits.end())
                return LayerResult::Unqualified;
            const auto& layer=resource->second;const auto& audit=origin->second;
            if (layer.family!=F::Layer || layer.awaitingSymbol || layer.invalidName || layer.ambiguousName
                || !layer.rawTypedMatched || layer.rawTypedMismatch || !layer.raw || !layer.model
                || !audit || !audit->input || !audit->bodyMatched || !audit->stateComplete
                || !audit->originBound || !audit->input->paired || audit->input->kind!=K::Layer
                || !audit->input->context || !audit->input->context->captured
                || audit->input->context->sourceVersion!=cData->sourceVersion)
                return LayerResult::Unqualified;
            const auto* model=dynamic_cast<const DRW_Layer*>(layer.model.get());
            if (!model) return LayerResult::Unqualified;
            std::size_t typedBytes=0u,items=0u,rawBytes=0u;
            if (!estimateLayerTypedBytes(*model,typedBytes,items)
                || !estimateRawDxfObjectBytes(*layer.raw,rawBytes)
                || !visit(items) || !visit(layer.raw->groups.size())
                || !chargeNamedResourceBytes(bytes,typedBytes)
                || !chargeNamedResourceBytes(bytes,rawBytes))
                return LayerResult::LimitFailure;
            std::string modelKey;
            if (!model->handle || model->handle!=handle
                || !dx_symbol_output::nameKey(model->name,modelKey) || modelKey!=key)
                return LayerResult::Unqualified;
            if (!chargeNamedResourceBytes(bytes,sizeof(DxfMLineLayerSource)+16u*sizeof(void*)))
                return LayerResult::LimitFailure;
            return LayerResult::Bound;
        };
        const auto prepareEntityOrigins=[&]() {
            if (entityOriginsReady) return true;
            if (!collectDxfMLineXdataEntitySources(entityOrigins,
                                                  entityOriginWork,bytes)
                || !visit(entityOriginWork)) return false;
            entityOriginsReady=true;
            return true;
        };
        for (auto& style:m_dxfMLineStyles) {
            style.second.linetypesBound=false;
            if (!style.second.dictionaryOrigin) continue;
            const auto& elements=style.second.projection.elements;
            // A selected removal must prove every original linetype target,
            // including removed references, not only the survivors.
            // The frozen baseline is the original source, independent of
            // the caller's edited projection.
            DRW_MLineStyle original;
            if (style.second.countChanged) {
                const auto& baseline=style.second.baseline;
                const auto saved=cData->m_mlineStyleBodyBaselines.find(style.first);
                std::size_t rawBytes=0u;
                MlineSlots slots;std::size_t insertion=0u;
                if (!baseline || saved==cData->m_mlineStyleBodyBaselines.end() || !saved->second
                    || baseline.get()!=saved->second.get() || baseline.owner_before(saved->second)
                    || saved->second.owner_before(baseline) || baseline->handle!=style.first
                    || baseline->m_version!=cData->sourceVersion
                    || !estimateRawDxfObjectBytes(*baseline,rawBytes)
                    || !visit(baseline->groups.size()) || !chargeNamedResourceBytes(bytes,rawBytes)
                    || !decodeMlineBody(*baseline,*saved->second,original,slots,insertion)) return false;
            }
            const bool removed=style.second.countChanged && original.elements.size()>elements.size();
            if (removed && (original.elements.size()>UINT8_MAX || elements.empty())) return false;
            const std::size_t references=elements.size()+(removed?original.elements.size():0u);
            if (!visit(references) || !chargeNamedResourceBytes(bytes,references*sizeof(std::uint32_t))) return false;
            std::vector<std::uint32_t> selected;selected.reserve(references);bool complete=true;
            for (std::size_t index=0u;index<references;++index) {
                const auto& element=index<elements.size()?elements[index]:original.elements[index-elements.size()];
                std::string key;
                if (!dx_symbol_output::nameKey(element.linetype,key)) {complete=false;break;}
                const auto named=source.resourceNames.find({F::LineType,key});
                if (named==source.resourceNames.end()) {complete=false;break;}
                const auto handle=named->second;
                auto candidate=candidates.find(handle);
                if (candidate==candidates.end()) {
                    if (!chargeNamedResourceBytes(bytes,sizeof(DxfMLineLinetypeSource)+16u*sizeof(void*))) return false;
                    const auto resource=source.resources.find(handle);const auto origin=source.resourceOriginAudits.find(handle);
                    const DRW_LType* model=nullptr;
                    if (resource!=source.resources.end() && origin!=source.resourceOriginAudits.end()) {
                        const auto& r=resource->second;const auto& a=origin->second;
                        if (r.family==F::LineType && !r.awaitingSymbol && !r.invalidName && !r.ambiguousName
                            && r.rawTypedMatched && !r.rawTypedMismatch && r.raw && r.model
                            && a && a->input && a->bodyMatched && a->stateComplete && a->originBound
                            && a->input->paired && a->input->kind==K::LineType
                            && a->input->context && a->input->context->captured
                            && a->input->context->sourceVersion==cData->sourceVersion)
                            model=dynamic_cast<const DRW_LType*>(r.model.get());
                        if (model) {
                            std::size_t typed=0u,items=0u,raw=0u;
                            if (!estimateLTypeTypedBytes(*model,typed,items) || !estimateRawDxfObjectBytes(*r.raw,raw)
                                || !visit(items) || !visit(r.raw->groups.size())
                                || !chargeNamedResourceBytes(bytes,typed) || !chargeNamedResourceBytes(bytes,raw)) return false;
                            std::vector<std::string_view> appIdNames,layerNames;
                            std::vector<std::uint32_t> entityHandles;
                            if (!model->handle || model->handle!=handle
                                || !simpleMlineLinetype(
                                    *model,*r.raw,appIdNames,layerNames,
                                    entityHandles)) {
                                const bool hasXdataHandle=std::any_of(
                                    r.references.begin(),r.references.end(),
                                    [](const auto& reference) {
                                        return reference.code==1005
                                            && reference.kind
                                                ==dx_tableResourceRole::XdataObjectId;
                                    });
                                if (hasXdataHandle) return false;
                                model=nullptr;
                            }
                            if (model) {
                                std::vector<std::uint32_t> appIdHandles,layerHandles;
                                std::vector<const DRW_Entity*> entityModels;
                                std::vector<std::uint32_t> entityOwners;
                                std::vector<DRW::ETYPE> entityTypes;
                                std::vector<DxfMLineXdataEntitySection> entitySections;
                                std::vector<std::uint32_t> entityBlockRecords;
                                if (!appIdNames.empty()) {
                                    if (appIdNames.size()>kMaxAdapterBasicTableItems
                                        || !visit(appIdNames.size())
                                        || !chargeNamedResourceBytes(bytes,
                                            appIdNames.size()*(sizeof(std::uint32_t)
                                                +sizeof(std::string_view)+512u)))
                                        return false;
                                    std::vector<std::size_t> referenceSlots(
                                        appIdNames.size());
                                    std::size_t referenceCount=0u;
                                    for (const auto& reference:r.references) {
                                        if (reference.kind!=dx_tableResourceRole::AppIdName
                                            || reference.code!=1001) continue;
                                        if (referenceCount>=referenceSlots.size()) {
                                            model=nullptr;break;
                                        }
                                        referenceSlots[referenceCount++]=reference.groupIndex;
                                    }
                                    std::set<std::string> distinctAppIds;
                                    if (referenceCount!=appIdNames.size()) model=nullptr;
                                    for (std::size_t i=0u;model && i<appIdNames.size();++i) {
                                        const auto slot=referenceSlots[i];
                                        std::string appIdKey;
                                        if (slot>=r.raw->groups.size()
                                            || r.raw->groups[slot].code()!=1001
                                            || r.raw->groups[slot].type()!=DRW_Variant::STRING
                                            || !r.raw->groups[slot].content.s
                                            || *r.raw->groups[slot].content.s!=appIdNames[i]
                                            || !dx_symbol_output::nameKey(appIdNames[i],appIdKey)
                                            || !distinctAppIds.insert(appIdKey).second) {
                                            model=nullptr;break;
                                        }
                                        std::uint32_t appIdHandle=0u;
                                        const auto resolved=resolveAppId(appIdNames[i],appIdHandle);
                                        if (resolved==AppIdResult::LimitFailure) return false;
                                        if (resolved!=AppIdResult::Bound) {
                                            model=nullptr;break;
                                        }
                                        appIdHandles.push_back(appIdHandle);
                                    }
                                }
                                if (model && !layerNames.empty()) {
                                    if (layerNames.size()>2u || !visit(layerNames.size())
                                        || !chargeNamedResourceBytes(bytes,
                                            layerNames.size()*(sizeof(std::uint32_t)
                                                +sizeof(std::string_view)+512u)))
                                        return false;
                                    std::array<std::size_t,2> referenceSlots{};
                                    std::size_t referenceCount=0u;
                                    for (const auto& reference:r.references) {
                                        if (reference.kind!=dx_tableResourceRole::LayerName
                                            || reference.code!=1003) continue;
                                        if (referenceCount==referenceSlots.size()) {model=nullptr;break;}
                                        referenceSlots[referenceCount++]=reference.groupIndex;
                                    }
                                    if (referenceCount!=layerNames.size()) model=nullptr;
                                    for (std::size_t i=0u;model && i<layerNames.size();++i) {
                                        const auto referenceSlot=referenceSlots[i];
                                        if (referenceSlot>=r.raw->groups.size()
                                            || r.raw->groups[referenceSlot].code()!=1003
                                            || r.raw->groups[referenceSlot].type()!=DRW_Variant::STRING
                                            || !r.raw->groups[referenceSlot].content.s
                                            || *r.raw->groups[referenceSlot].content.s!=layerNames[i]) {
                                            model=nullptr;break;
                                        }
                                        std::uint32_t layerHandle=0u;
                                        const auto resolved=resolveLayer(layerNames[i],layerHandle);
                                        if (resolved==LayerResult::LimitFailure) return false;
                                        if (resolved!=LayerResult::Bound) {
                                            model=nullptr;break;
                                        }
                                        layerHandles.push_back(layerHandle);
                                    }
                                }
                                if (model && !entityHandles.empty()) {
                                    if (!visit(entityHandles.size())
                                        || !chargeNamedResourceBytes(bytes,
                                            entityHandles.size()
                                                * (sizeof(std::uint32_t)
                                                    +sizeof(const DRW_Entity*)
                                                    +sizeof(std::uint32_t)
                                                    +sizeof(DxfMLineXdataEntitySection))))
                                        return false;
                                    std::size_t referenceCount=0u;
                                    std::size_t previousReferenceSlot=0u;
                                    bool havePreviousReferenceSlot=false;
                                    if (!prepareEntityOrigins()) return false;
                                    for (const auto& reference:r.references) {
                                        if (reference.kind
                                                !=dx_tableResourceRole::XdataObjectId
                                            || reference.code!=1005) continue;
                                        if (referenceCount>=entityHandles.size())
                                            return false;
                                        const auto slot=reference.groupIndex;
                                        if (havePreviousReferenceSlot
                                            && slot<=previousReferenceSlot)
                                            return false;
                                        previousReferenceSlot=slot;
                                        havePreviousReferenceSlot=true;
                                        const auto sourceHandle
                                            =entityHandles[referenceCount];
                                        const auto origin=entityOrigins.find(
                                            sourceHandle);
                                        if (slot>=r.raw->groups.size()
                                            || r.raw->groups[slot].code()!=1005
                                            || reference.value!=sourceHandle
                                            || origin==entityOrigins.end()
                                            || origin->second.live==nullptr
                                            || origin->second.owner==0u)
                                            return false;
                                        std::uint64_t rawHandle=0u;
                                        if (!dx_standard_output::handleValue(
                                                r.raw->groups[slot],rawHandle)
                                            || rawHandle!=sourceHandle)
                                            return false;
                                        entityModels.push_back(origin->second.live);
                                        entityOwners.push_back(origin->second.owner);
                                        entityTypes.push_back(origin->second.entityType);
                                        entitySections.push_back(origin->second.sourceSection);
                                        entityBlockRecords.push_back(
                                            origin->second.referencedBlockRecord);
                                        ++referenceCount;
                                    }
                                    if (referenceCount!=entityHandles.size())
                                        return false;
                                }
                                if (model) {
                                    if (!chargeNamedResourceBytes(bytes,
                                            appIdHandles.size()*sizeof(std::uint32_t))
                                        || !chargeNamedResourceBytes(bytes,
                                            layerHandles.size()*sizeof(std::uint32_t))) return false;
                                    candidateAppIds.emplace(handle,std::move(appIdHandles));
                                    candidateLayers.emplace(handle,std::move(layerHandles));
                                    candidateEntityHandles.emplace(
                                        handle,entityHandles);
                                    candidateEntityModels.emplace(
                                        handle,std::move(entityModels));
                                    candidateEntityOwners.emplace(
                                        handle,std::move(entityOwners));
                                    candidateEntityTypes.emplace(
                                        handle,std::move(entityTypes));
                                    candidateEntitySections.emplace(
                                        handle,std::move(entitySections));
                                    candidateEntityBlockRecords.emplace(
                                        handle,std::move(entityBlockRecords));
                                }
                            }
                        }
                    }
                    candidate=candidates.emplace(handle,model).first;
                }
                if (!candidate->second) {complete=false;break;}
                std::string modelKey;
                if (!dx_symbol_output::nameKey(candidate->second->name,modelKey) || modelKey!=key) return false;
                selected.push_back(handle);
            }
            if (!complete) continue;
            for (const auto handle:selected) if (!m_dxfMLineLinetypes.count(handle)) {
                DxfMLineLinetypeSource row;row.model=*candidates.at(handle);row.origin=source.resourceOriginAudits.at(handle);
                const auto appId=candidateAppIds.find(handle);
                if (appId==candidateAppIds.end()) return false;
                if (!chargeNamedResourceBytes(bytes,
                        appId->second.size()*sizeof(std::uint32_t))) return false;
                row.appIdHandles=appId->second;
                const auto layer=candidateLayers.find(handle);
                if (layer==candidateLayers.end()
                    || !chargeNamedResourceBytes(bytes,layer->second.size()*sizeof(std::uint32_t))) return false;
                row.layerHandles=layer->second;
                const auto entityHandles=candidateEntityHandles.find(handle);
                const auto entityModels=candidateEntityModels.find(handle);
                const auto entityOwners=candidateEntityOwners.find(handle);
                const auto entityTypes=candidateEntityTypes.find(handle);
                const auto entitySections=candidateEntitySections.find(handle);
                const auto entityBlockRecords=
                    candidateEntityBlockRecords.find(handle);
                if (entityHandles==candidateEntityHandles.end()
                    || entityModels==candidateEntityModels.end()
                    || entityOwners==candidateEntityOwners.end()
                    || entityTypes==candidateEntityTypes.end()
                    || entitySections==candidateEntitySections.end()
                    || entityBlockRecords==candidateEntityBlockRecords.end()
                    || entityHandles->second.size()!=entityModels->second.size()
                    || entityHandles->second.size()!=entityOwners->second.size()
                    || entityHandles->second.size()!=entityTypes->second.size()
                    || entityHandles->second.size()!=entitySections->second.size()
                    || entityHandles->second.size()
                        !=entityBlockRecords->second.size()
                    || !chargeNamedResourceBytes(bytes,
                        entityHandles->second.size()*sizeof(std::uint32_t))
                    || !chargeNamedResourceBytes(bytes,
                        entityModels->second.size()*sizeof(const DRW_Entity*))
                    || !chargeNamedResourceBytes(bytes,
                        entityOwners->second.size()*sizeof(std::uint32_t))
                    || !chargeNamedResourceBytes(bytes,
                        entityTypes->second.size()*sizeof(DRW::ETYPE))
                    || !chargeNamedResourceBytes(bytes,
                        entitySections->second.size()
                            *sizeof(DxfMLineXdataEntitySection)))
                    return false;
                if (!chargeNamedResourceBytes(bytes,
                        entityBlockRecords->second.size()
                            *sizeof(std::uint32_t))) return false;
                row.xdataEntityHandles=entityHandles->second;
                row.xdataEntityModels=entityModels->second;
                row.xdataEntityOwners=entityOwners->second;
                row.xdataEntityTypes=entityTypes->second;
                row.xdataEntitySourceSections=entitySections->second;
                row.xdataEntityBlockRecords=entityBlockRecords->second;
                for (const auto appIdHandle:row.appIdHandles) {
                    const auto app=source.resources.find(appIdHandle);
                    const auto origin=source.resourceOriginAudits.find(appIdHandle);
                    if (app==source.resources.end() || origin==source.resourceOriginAudits.end() || !origin->second
                        || !app->second.model) return false;
                    if (!m_dxfMLineAppIds.count(appIdHandle)) {
                        const auto* appModel=dynamic_cast<const DRW_AppId*>(app->second.model.get());
                        if (!appModel) return false;
                        DxfMLineAppIdSource appRow;appRow.model=*appModel;
                        appRow.origin=origin->second;
                        m_dxfMLineAppIds.emplace(appIdHandle,std::move(appRow));
                    }
                }
                for (const auto layerHandle:row.layerHandles) {
                    const auto resource=source.resources.find(layerHandle);
                    const auto origin=source.resourceOriginAudits.find(layerHandle);
                    if (resource==source.resources.end() || origin==source.resourceOriginAudits.end()
                        || !origin->second || !resource->second.model) return false;
                    if (!m_dxfMLineLayers.count(layerHandle)) {
                        const auto* model=dynamic_cast<const DRW_Layer*>(resource->second.model.get());
                        if (!model) return false;
                        DxfMLineLayerSource layerRow;layerRow.model=*model;
                        layerRow.origin=origin->second;
                        m_dxfMLineLayers.emplace(layerHandle,std::move(layerRow));
                    }
                }
                m_dxfMLineLinetypes.emplace(handle,std::move(row));
            }
            style.second.linetypesBound=true;
        }
        if (m_dxfMLineLinetypes.empty()) return true;
        if (cData->lineTypes.size()>kMaxAdapterBasicTableRecords || !visit(cData->lineTypes.size())) return false;
        m_dxfMLineLinetypeCount=cData->lineTypes.size();
        for (const auto& value:cData->lineTypes) {
            const auto found=m_dxfMLineLinetypes.find(value.handle);if (found==m_dxfMLineLinetypes.end()) continue;
            if (found->second.live || !lineTypeSourceEqual(value,found->second.model,cData->sourceVersion)) return false;
            found->second.live=&value;
        }
        for (const auto& row:m_dxfMLineLinetypes) if (!row.second.live) return false;
        if (cData->appIds.size()>kMaxAdapterBasicTableRecords || !visit(cData->appIds.size())) return false;
        for (const auto& value:cData->appIds) {
            const auto found=m_dxfMLineAppIds.find(value.handle);if (found==m_dxfMLineAppIds.end()) continue;
            if (found->second.live || !appIdSourceEqual(value,found->second.model,cData->sourceVersion)) return false;
            found->second.live=&value;
        }
        for (const auto& row:m_dxfMLineAppIds) if (!row.second.live) return false;
        if (cData->layers.size()>kMaxAdapterBasicTableRecords || !visit(cData->layers.size())) return false;
        m_dxfMLineLayerCount=cData->layers.size();
        for (const auto& value:cData->layers) {
            const auto found=m_dxfMLineLayers.find(value.handle);if (found==m_dxfMLineLayers.end()) continue;
            if (found->second.live || !layerSourceEqual(value,found->second.model,cData->sourceVersion)) return false;
            found->second.live=&value;
        }
        for (const auto& row:m_dxfMLineLayers) if (!row.second.live) return false;
        return hasUnchangedDxfMLineLinetypes();
    } catch (...) {return false;}
}

bool dx_iface::hasUnchangedDxfMLineLinetypes() const noexcept {
    if (m_dxfMLineLinetypes.empty()) return m_dxfMLineAppIds.empty() && m_dxfMLineLayers.empty();
    if (!cData || cData->lineTypes.size()!=m_dxfMLineLinetypeCount
        || cData->layers.size()!=m_dxfMLineLayerCount
        || !hasUnchangedDxfNamedResourceState(m_dxfMLineStyleState)) return false;
    try {
        const auto report=resourceOriginReport(*cData);
        if (report.state!=ResourceOriginState::OriginsBound && report.state!=ResourceOriginState::Unqualified) return false;
        const auto& origins=cData->m_tableDxfSource.resourceOriginAudits;
        std::size_t appReferenceCount=0u,layerReferenceCount=0u;
        std::size_t entityReferenceCount=0u;
        bool entityOriginsReady=false;
        std::map<std::uint32_t,DxfMLineXdataEntitySource> entityOrigins;
        std::size_t entityOriginWork=0u,entityOriginBytes=0u;
        for (const auto& row:m_dxfMLineLinetypes) {
            if (row.second.appIdHandles.size()>kMaxAdapterBasicTableItems
                || appReferenceCount>kMaxAdapterBasicTableItems-row.second.appIdHandles.size()
                || row.second.layerHandles.size()>2u
                || layerReferenceCount>kMaxAdapterBasicTableItems-row.second.layerHandles.size()
                || row.second.xdataEntityHandles.size()>kMaxAdapterBasicTableItems
                || row.second.xdataEntityHandles.size()!=row.second.xdataEntityModels.size()
                || row.second.xdataEntityHandles.size()!=row.second.xdataEntityOwners.size()
                || row.second.xdataEntityHandles.size()!=row.second.xdataEntityTypes.size()
                || row.second.xdataEntityHandles.size()!=row.second.xdataEntitySourceSections.size()
                || row.second.xdataEntityHandles.size()
                    !=row.second.xdataEntityBlockRecords.size()
                || entityReferenceCount>kMaxAdapterBasicTableItems
                    -row.second.xdataEntityHandles.size()) return false;
            appReferenceCount+=row.second.appIdHandles.size();
            layerReferenceCount+=row.second.layerHandles.size();
            entityReferenceCount+=row.second.xdataEntityHandles.size();
        }
        std::vector<std::uint32_t> referencedAppIds,referencedLayers;
        referencedAppIds.reserve(appReferenceCount);referencedLayers.reserve(layerReferenceCount);
        for (const auto& row:m_dxfMLineLinetypes) {
            const auto origin=origins.find(row.first);
            if (origin==origins.end() || origin->second!=row.second.origin
                || origin->second.owner_before(row.second.origin) || row.second.origin.owner_before(origin->second)) return false;
            std::string key;if (!dx_symbol_output::nameKey(row.second.model.name,key)) return false;
            const auto named=cData->m_tableDxfSource.resourceNames.find({dx_tableResourceFamily::LineType,key});
            if (named==cData->m_tableDxfSource.resourceNames.end() || named->second!=row.first) return false;
            if (row.second.model.extData.empty()) {
                if (!row.second.appIdHandles.empty() || !row.second.layerHandles.empty()
                    || !row.second.xdataEntityHandles.empty()) return false;
            } else {
                std::vector<std::string_view> appIdNames,layerNames;
                std::vector<std::uint32_t> entityHandles;
                if (!simpleMlineLinetypeXdata(row.second.model,appIdNames,
                                               layerNames,entityHandles)
                    || appIdNames.empty()
                    || appIdNames.size()!=row.second.appIdHandles.size()
                    || entityHandles!=row.second.xdataEntityHandles) return false;
                std::set<std::string> appKeys;
                for (std::size_t i=0u;i<row.second.appIdHandles.size();++i) {
                    std::string appKey;
                    if (!dx_symbol_output::nameKey(appIdNames[i],appKey)
                        || !appKeys.insert(appKey).second) return false;
                    const auto appName=cData->m_tableDxfSource.resourceNames.find(
                        {dx_tableResourceFamily::AppId,appKey});
                    if (appName==cData->m_tableDxfSource.resourceNames.end()
                        || appName->second!=row.second.appIdHandles[i]) return false;
                    referencedAppIds.push_back(row.second.appIdHandles[i]);
                }
                if (layerNames.size()!=row.second.layerHandles.size()) return false;
                for (std::size_t i=0u;i<row.second.layerHandles.size();++i) {
                    std::string layerKey;
                    if (!dx_symbol_output::nameKey(layerNames[i],layerKey)) return false;
                    const auto namedLayer=cData->m_tableDxfSource.resourceNames.find(
                        {dx_tableResourceFamily::Layer,layerKey});
                    if (namedLayer==cData->m_tableDxfSource.resourceNames.end()
                        || namedLayer->second!=row.second.layerHandles[i]) return false;
                    referencedLayers.push_back(row.second.layerHandles[i]);
                }
            }
        }
        std::size_t found=0u;
        for (const auto& value:cData->lineTypes) {
            const auto row=m_dxfMLineLinetypes.find(value.handle);if (row==m_dxfMLineLinetypes.end()) continue;
            if (&value!=row->second.live
                || !lineTypeSourceEqual(value,row->second.model,cData->sourceVersion)
                || !retainedMlineXdataEqual(value.extData,
                                             row->second.model.extData)) return false;
            ++found;
        }
        if (found!=m_dxfMLineLinetypes.size()) return false;
        if (entityReferenceCount!=0u) {
            if (!collectDxfMLineXdataEntitySources(entityOrigins,
                                                  entityOriginWork,
                                                  entityOriginBytes)) return false;
            entityOriginsReady=true;
        }
        for (const auto& row:m_dxfMLineLinetypes) {
            for (std::size_t i=0u;i<row.second.xdataEntityHandles.size();++i) {
                if (!entityOriginsReady) return false;
                const auto source=row.second.xdataEntityHandles[i];
                const auto origin=entityOrigins.find(source);
                if (origin==entityOrigins.end()
                    || origin->second.live!=row.second.xdataEntityModels[i]
                    || origin->second.owner!=row.second.xdataEntityOwners[i]
                    || origin->second.entityType!=row.second.xdataEntityTypes[i]
                    || origin->second.sourceSection!=row.second.xdataEntitySourceSections[i]
                    || origin->second.referencedBlockRecord
                        !=row.second.xdataEntityBlockRecords[i])
                    return false;
            }
        }
        std::sort(referencedAppIds.begin(),referencedAppIds.end());
        referencedAppIds.erase(std::unique(referencedAppIds.begin(),referencedAppIds.end()),referencedAppIds.end());
        std::sort(referencedLayers.begin(),referencedLayers.end());
        referencedLayers.erase(std::unique(referencedLayers.begin(),referencedLayers.end()),referencedLayers.end());
        if (referencedAppIds.size()!=m_dxfMLineAppIds.size()) return false;
        if (referencedLayers.size()!=m_dxfMLineLayers.size()) return false;
        for (const auto& row:m_dxfMLineAppIds) {
            if (!std::binary_search(referencedAppIds.begin(),referencedAppIds.end(),row.first)) return false;
            const auto origin=origins.find(row.first);
            if (origin==origins.end() || origin->second!=row.second.origin
                || origin->second.owner_before(row.second.origin) || row.second.origin.owner_before(origin->second)) return false;
            const auto resource=cData->m_tableDxfSource.resources.find(row.first);
            if (resource==cData->m_tableDxfSource.resources.end() || resource->second.family!=dx_tableResourceFamily::AppId
                || !resource->second.rawTypedMatched || resource->second.rawTypedMismatch || !resource->second.raw
                || !resource->second.model) return false;
            const auto* model=dynamic_cast<const DRW_AppId*>(resource->second.model.get());
            std::string key,modelKey;
            if (!dx_symbol_output::nameKey(row.second.model.name,key) || !simpleMlineAppId(row.second.model)
                || !model || !dx_symbol_output::nameKey(model->name,modelKey) || modelKey!=key) return false;
            const auto named=cData->m_tableDxfSource.resourceNames.find({dx_tableResourceFamily::AppId,key});
            if (named==cData->m_tableDxfSource.resourceNames.end() || named->second!=row.first) return false;
            if (!appIdSourceEqual(*model,row.second.model,cData->sourceVersion)) return false;
        }
        std::size_t foundAppIds=0u;
        for (const auto& value:cData->appIds) {
            const auto row=m_dxfMLineAppIds.find(value.handle);
            if (row==m_dxfMLineAppIds.end()) continue;
            if (&value!=row->second.live || !appIdSourceEqual(value,row->second.model,cData->sourceVersion)) return false;
            ++foundAppIds;
        }
        if (foundAppIds!=m_dxfMLineAppIds.size()) return false;
        for (const auto& row:m_dxfMLineLayers) {
            if (!std::binary_search(referencedLayers.begin(),referencedLayers.end(),row.first)) return false;
            const auto origin=origins.find(row.first);
            if (origin==origins.end() || origin->second!=row.second.origin
                || origin->second.owner_before(row.second.origin) || row.second.origin.owner_before(origin->second)) return false;
            const auto resource=cData->m_tableDxfSource.resources.find(row.first);
            if (resource==cData->m_tableDxfSource.resources.end() || resource->second.family!=dx_tableResourceFamily::Layer
                || !resource->second.rawTypedMatched || resource->second.rawTypedMismatch || !resource->second.raw
                || !resource->second.model) return false;
            const auto* model=dynamic_cast<const DRW_Layer*>(resource->second.model.get());
            std::string key,modelKey;
            if (!dx_symbol_output::nameKey(row.second.model.name,key)
                || !model || !dx_symbol_output::nameKey(model->name,modelKey) || modelKey!=key
                || !layerSourceEqual(*model,row.second.model,cData->sourceVersion)) return false;
            const auto named=cData->m_tableDxfSource.resourceNames.find({dx_tableResourceFamily::Layer,key});
            if (named==cData->m_tableDxfSource.resourceNames.end() || named->second!=row.first) return false;
        }
        std::size_t foundLayers=0u;
        for (const auto& value:cData->layers) {
            const auto row=m_dxfMLineLayers.find(value.handle);
            if (row==m_dxfMLineLayers.end()) continue;
            if (&value!=row->second.live || !layerSourceEqual(value,row->second.model,cData->sourceVersion)) return false;
            ++foundLayers;
        }
        return foundLayers==m_dxfMLineLayers.size();
    } catch (...) {return false;}
}

bool dx_iface::inspectDxfMLineLinetypes(const dxfRW::DxfTablesWriteView& view) noexcept {
    if (m_dxfMLineLinetypes.empty()) return m_dxfMLineAppIds.empty() && m_dxfMLineLayers.empty();
    if (!dxfW || m_dxfMLineLinetypesInspected || !hasUnchangedDxfMLineLinetypes()
        || view.version!=m_dxfMLineStyleState.version || view.binary!=m_dxfMLineStyleState.binary
        || (view.version>=DRW::AC1021?std::string_view("UTF-8"):view.codePage)!=m_dxfMLineStyleState.codePage) {
        return false;
    }
    try {
        std::map<std::uint32_t,DxfMLineLinetypeSource*> emitted;
        std::map<std::string,DxfMLineLinetypeSource*> names;
        std::map<std::string,DxfMLineAppIdSource*> appIdNames;
        std::map<std::uint32_t,DxfMLineAppIdSource*> appIdHandles;
        std::map<std::string,DxfMLineLayerSource*> layerNames;
        std::map<std::uint32_t,DxfMLineLayerSource*> layerHandles;
        std::map<std::uint32_t,unsigned> nameRows,handleRows,bodyRows;
        std::map<std::uint32_t,unsigned> appIdNameRows,appIdHandleRows,appIdBodyRows;
        std::map<std::uint32_t,unsigned> layerNameRows,layerHandleRows;
        for (auto& item:m_dxfMLineLinetypes) {
            auto& row=item.second;row.emitted=dxfW->dxfWriteSourceLinetypeTargetHandle(item.first);row.table=0u;
            std::string key;
            if (!row.emitted || !dx_symbol_output::nameKey(row.model.name,key)
                || !emitted.emplace(row.emitted,&row).second || !names.emplace(key,&row).second) return false;
        }
        for (auto& item:m_dxfMLineAppIds) {
            auto& row=item.second;row.emitted=0u;row.table=0u;
            std::string key;
            if (!dx_symbol_output::nameKey(row.model.name,key)
                || !appIdNames.emplace(key,&row).second) return false;
        }
        for (auto& item:m_dxfMLineLayers) {
            auto& row=item.second;row.emitted=dxfW->dxfWriteEmittedSourceTableHandle(item.first);row.table=0u;
            std::string key;
            if (!row.emitted || !dx_symbol_output::nameKey(row.model.name,key)
                || !layerNames.emplace(key,&row).second) return false;
        }
        if (!dx_symbol_output::inspect(view,[&](const auto& actual) {
            if (actual.type==dx_symbol_output::Kind::AppId) {
                std::string key;if (!dx_symbol_output::nameKey(actual.name,key)) return false;
                const auto named=appIdNames.find(key);
                if (named==appIdNames.end()) return true;
                auto& row=*named->second;++appIdNameRows[row.model.handle];
                if (!actual.qualified || actual.tableHandle!=0x9u || actual.owner!=0x9u
                    || actual.name!=row.model.name || row.emitted
                    || !appIdHandles.emplace(actual.handle,&row).second || emitted.count(actual.handle)) return false;
                ++appIdHandleRows[row.model.handle];row.emitted=actual.handle;row.table=actual.tableHandle;
                return true;
            }
            if (actual.type==dx_symbol_output::Kind::Layer) {
                std::string key;if (!dx_symbol_output::nameKey(actual.name,key)) return false;
                const auto named=layerNames.find(key);
                if (named==layerNames.end()) return true;
                auto& row=*named->second;++layerNameRows[row.model.handle];
                if (!actual.qualified || actual.name!=row.model.name || actual.owner!=0x2u
                    || actual.tableHandle!=0x2u || actual.handle!=row.emitted
                    || !layerHandles.emplace(actual.handle,&row).second) return false;
                ++layerHandleRows[row.model.handle];row.table=actual.tableHandle;
                return true;
            }
            if (actual.type!=dx_symbol_output::Kind::LineType) return true;
            std::string key;if (!dx_symbol_output::nameKey(actual.name,key)) return false;
            const auto named=names.find(key);const auto handled=emitted.find(actual.handle);
            if (named!=names.end()) ++nameRows[named->second->model.handle];
            if (handled==emitted.end()) return true;
            auto& row=*handled->second;++handleRows[row.model.handle];
            if (named==names.end() || named->second!=&row || !actual.qualified
                || actual.tableHandle!=0x5u || actual.owner!=0x5u) return false;
            const auto canonical=layoutSymbolKey(row.model.name);
            const auto expected=canonical=="BYBLOCK"?std::string("ByBlock"):canonical=="BYLAYER"?std::string("ByLayer"):
                canonical=="CONTINUOUS"?std::string("Continuous"):row.model.name;
            if (actual.name!=expected) return false;
            row.table=actual.tableHandle;return true;
        })) return false;
        for (const auto& row:m_dxfMLineAppIds) if (!row.second.emitted || row.second.table!=0x9u
            || appIdNameRows[row.first]!=1u || appIdHandleRows[row.first]!=1u) return false;
        for (const auto& row:m_dxfMLineLayers) if (!row.second.emitted || row.second.table!=0x2u
            || layerNameRows[row.first]!=1u || layerHandleRows[row.first]!=1u) return false;
        const auto inspectAppId = [&](const auto& shape,std::string_view body) {
                const auto found=appIdHandles.find(shape.handle);if (found==appIdHandles.end()) return false;
                auto& row=*found->second;++appIdBodyRows[row.model.handle];
                constexpr std::array<int,6> codes{{5,330,100,100,2,70}};
                dx_standard_output::RecordCursor cursor(body,view);
                dx_standard_output::RecordCursor::Token token;
                for (const int code:codes) if (!cursor.next(token) || token.code!=code) return false;
                if (!cursor.done()) return false;
                auto expected=row.model;expected.handle=row.emitted;expected.parentHandle=row.table;
                dx_standard_output::Decoder decoder(view);
                return decoder.decodeRecord<DRW_AppId>(body,[&](const auto& actual) {
                    return appIdSourceEqual(actual,expected,view.version);
                });
            };
        const auto inspectLtype = [&](const auto& shape,std::string_view body) {
                const auto found=emitted.find(shape.handle);if (found==emitted.end()) return false;
                auto& row=*found->second;++bodyRows[row.model.handle];
                MlineLinetypeShape physical;dx_standard_output::RecordCursor cursor(body,view);
                dx_standard_output::RecordCursor::Token token;
                while (!cursor.done()) if (!cursor.next(token) || !physical.field(token.code,token.text)) return false;
                if (!physical.complete(row.model.path.size(),row.model.extData.size())) return false;
                auto expected=row.model;expected.handle=row.emitted;expected.parentHandle=row.table;
                if (!row.xdataEntityHandles.empty()) {
                    expected.extData.clear();
                    expected.extData.reserve(row.model.extData.size());
                    std::size_t rewritten=0u;
                    for (const auto& sourceValue:row.model.extData) {
                        if (!sourceValue) return false;
                        auto* value=new DRW_Variant(*sourceValue);
                        expected.extData.push_back(value);
                        if (value->code()==1005) {
                            if (++rewritten>row.xdataEntityHandles.size()
                                || value->type()!=DRW_Variant::STRING
                                || !value->content.s) return false;
                            std::uint64_t sourceHandle=0u;
                            const auto& text=*value->content.s;
                            const auto parsed=std::from_chars(
                                text.data(),text.data()+text.size(),sourceHandle,16);
                            if (parsed.ec!=std::errc{}
                                || parsed.ptr!=text.data()+text.size()
                                || sourceHandle
                                    !=row.xdataEntityHandles[rewritten-1u])
                                return false;
                            const auto emittedEntity=dxfW->remapEntityHandle(
                                static_cast<std::uint32_t>(sourceHandle));
                            if (!emittedEntity || emittedEntity==DRW::NoHandle)
                                return false;
                            *value=DRW_Variant(1005,
                                dxfW->toHexStrHandle(emittedEntity));
                        }
                    }
                    if (rewritten!=row.xdataEntityHandles.size()) return false;
                }
                const auto canonical=layoutSymbolKey(expected.name);
                if (canonical=="BYBLOCK") {expected.name="ByBlock";expected.flags=0;}
                else if (canonical=="BYLAYER") {expected.name="ByLayer";expected.flags=0;}
                // The mandatory row uses the predeclared source description,
                // including an explicitly empty group 3.
                else if (canonical=="CONTINUOUS") {expected.name="Continuous";expected.flags=0;}
                dx_standard_output::Decoder decoder(view);
                return decoder.decodeRecord<DRW_LType>(body,[&](const auto& actual) {
                    if (!lineTypeSourceEqual(actual,expected,view.version)) return false;
                    const bool xdataMatches=row.xdataEntityHandles.empty()
                        || retainedMlineXdataEqual(actual.extData,expected.extData);
                    return xdataMatches;
                });
            };
        // Use one bounded index for the two consumers. Preserve the previous
        // streaming behavior for exceptionally large selections rather than
        // introducing a new refusal based on the optional index quota.
        const auto limit = dx_standard_output::SelectedRecordIndex::maxRecords;
        if (appIdHandles.size() <= limit && emitted.size() <= limit - appIdHandles.size()
            && dx_standard_output::family("APPID") == dx_standard_output::Family::Other
            && dx_standard_output::family("LTYPE") == dx_standard_output::Family::Other) {
            std::vector<dx_standard_output::SelectedRecordIndex::Key> keys;
            keys.reserve(appIdHandles.size() + emitted.size());
            for (const auto& row : appIdHandles) keys.emplace_back("APPID", row.first);
            for (const auto& row : emitted) keys.emplace_back("LTYPE", row.first);
            dx_standard_output::SelectedRecordIndex index;
            if (!index.build(view, keys)) return false;
            for (const auto& row : appIdHandles)
                if (!index.visit("APPID", row.first, inspectAppId)) return false;
            for (const auto& row : emitted)
                if (!index.visit("LTYPE", row.first, inspectLtype)) return false;
        } else {
            if (!dx_standard_output::inspectSelected(view,
                    [&](std::string_view name,std::uint32_t handle) {
                        return name=="APPID" && appIdHandles.count(handle);
                    }, inspectAppId)
                || !dx_standard_output::inspectSelected(view,
                    [&](std::string_view name,std::uint32_t handle) {
                        return name=="LTYPE" && emitted.count(handle);
                    }, inspectLtype)) return false;
        }
        for (const auto& row:m_dxfMLineLinetypes) if (row.second.table!=0x5u
            || nameRows[row.first]!=1u || handleRows[row.first]!=1u || bodyRows[row.first]!=1u) return false;
        for (const auto& row:m_dxfMLineAppIds) if (appIdBodyRows[row.first]!=1u) {
            return false;
        }
        m_dxfMLineLinetypesInspected=true;return true;
    } catch (...) {return false;}
}

bool dx_iface::inspectDwgLineTypeControlOutput(
        const dxfRW::DxfTablesWriteView& view) noexcept {
    if (m_dwgLtypeControlOutputRequired
        && m_dwgLtypeControlOutputInspected)
        return true;
    const bool completeControl = cData != nullptr
        && cData->hasCompleteDwgLineTypeControlMembership();
    const bool selectedDependencySubset = cData != nullptr
        && cData->hasBoundedDwgLinetypeDependencySubset();
    if (!m_dwgLtypeControlOutputRequired
        || cData == nullptr || dxfW == nullptr
        || cData->sourceFormat != dx_source_format::DWG
        || (!completeControl && !selectedDependencySubset)
        || view.version != dxfW->getVersion()
        || cData->lineTypes.empty()
        || cData->lineTypes.size() > kMaxAdapterBasicTableRecords)
        return false;

    try {
        std::vector<dx_symbol_output::LineTypeTargetBinding> targets;
        std::vector<DwgLtypeOutputBinding> retained;
        std::unordered_map<std::uint32_t, std::size_t> bindingIndex;
        std::vector<DwgLayerOutputBinding> layerBindings;
        std::unordered_map<std::uint32_t, std::size_t> layerBindingIndex;
        std::unordered_map<std::uint32_t, std::size_t> layerEmittedIndex;
        std::unordered_set<std::string> layerNameKeys;
        bool sourceHasLayerZero = false;
        bool sourceHasLegacyConstraintLayer = false;
        bool sourceHasCanonicalConstraintLayer = false;
        targets.reserve(cData->lineTypes.size());
        retained.reserve(cData->lineTypes.size());
        bindingIndex.reserve(cData->lineTypes.size());
        for (const DRW_LType& lineType : cData->lineTypes) {
            const std::uint32_t emitted =
                dxfW->dxfWriteSourceLinetypeTargetHandle(lineType.handle);
            if (emitted == 0u || emitted == DRW::NoHandle)
                return false;
            std::string outputName = lineType.name;
            if (sameAsciiName(lineType.name, "BYBLOCK"))
                outputName = "ByBlock";
            else if (sameAsciiName(lineType.name, "BYLAYER"))
                outputName = "ByLayer";
            else if (sameAsciiName(lineType.name, "CONTINUOUS"))
                outputName = "Continuous";
            targets.push_back({lineType.handle, emitted, outputName});
            const std::size_t index = retained.size();
            retained.push_back({lineType.handle, emitted, lineType.name,
                                std::move(outputName)});
            if (!bindingIndex.emplace(lineType.handle, index).second)
                return false;
        }
        if (selectedDependencySubset) {
            std::unordered_map<std::uint32_t, const std::string*> expected;
            std::unordered_set<std::uint32_t> observedTargets;
            std::unordered_set<std::string> observedNames;
            expected.reserve(targets.size());
            observedTargets.reserve(targets.size());
            observedNames.reserve(targets.size() + 2u);
            for (const auto& target : targets)
                if (!expected.emplace(target.emittedHandle,
                                      &target.outputName).second)
                    return false;
            std::size_t observedRows = 0u;
            bool observedByLayer = false;
            bool observedContinuous = false;
            const bool scanned = dx_symbol_output::inspect(
                view, [&](const auto& actual) {
                    if (actual.type != dx_symbol_output::Kind::LineType)
                        return true;
                    ++observedRows;
                    std::string nameKey;
                    if (!actual.qualified || actual.tableHandle != 0x5u
                        || actual.owner
                            != (view.version >= DRW::AC1014 ? 0x5u : 0u)
                        || !dx_symbol_output::nameKey(
                            actual.name, nameKey)
                        || !observedNames.insert(std::move(nameKey)).second)
                        return false;
                    const auto sourceTarget = expected.find(actual.handle);
                    if (sourceTarget != expected.end())
                        return actual.name == *sourceTarget->second
                            && observedTargets.insert(actual.handle).second;
                    if (actual.name == "ByLayer" && !observedByLayer) {
                        observedByLayer = true;
                        return true;
                    }
                    if (actual.name == "Continuous"
                        && !observedContinuous) {
                        observedContinuous = true;
                        return true;
                    }
                    return false;
                });
            if (!scanned || observedRows != targets.size() + 2u
                || observedTargets.size() != targets.size()
                || !observedByLayer || !observedContinuous)
                return false;
        } else if (!dx_symbol_output::inspectLineTypeTargetBindings(
                       view, targets)) {
            return false;
        }

        if (cData->layers.size() > kMaxAdapterBasicTableRecords)
            return false;
        layerBindings.reserve(cData->layers.size());
        layerBindingIndex.reserve(cData->layers.size());
        layerEmittedIndex.reserve(cData->layers.size());
        layerNameKeys.reserve(cData->layers.size());
        for (const DRW_Layer& layer : cData->layers) {
            const std::uint32_t emitted =
                dxfW->dxfWriteEmittedSourceTableHandle(layer.handle);
            std::string nameKey;
            if (layer.handle == 0u || layer.handle == DRW::NoHandle
                || layer.name.empty() || emitted == 0u
                || emitted == DRW::NoHandle
                || !dx_symbol_output::nameKey(layer.name, nameKey)
                || !layerNameKeys.insert(std::move(nameKey)).second)
                return false;
            const std::size_t index = layerBindings.size();
            layerBindings.push_back(
                {layer.handle, emitted, layer.name, {}});
            if (!layerBindingIndex.emplace(layer.handle, index).second
                || !layerEmittedIndex.emplace(emitted, index).second)
                return false;
            sourceHasLayerZero = sourceHasLayerZero
                || sameAsciiName(layer.name, "0");
            sourceHasLegacyConstraintLayer = sourceHasLegacyConstraintLayer
                || sameAsciiName(
                    layer.name, "*LayerNameForDynamicConstraint");
            sourceHasCanonicalConstraintLayer = sourceHasCanonicalConstraintLayer
                || sameAsciiName(layer.name, "*ADSK_CONSTRAINTS");
        }
        const bool expectConstraintLayerAlias =
            sourceHasLegacyConstraintLayer
            && !sourceHasCanonicalConstraintLayer;
        std::size_t observedLayerRows = 0u;
        std::size_t observedBoundLayerRows = 0u;
        bool observedSyntheticLayerZero = false;
        bool observedConstraintLayerAlias = false;
        if (!dx_symbol_output::inspect(view, [&](const auto& actual) {
                if (actual.type != dx_symbol_output::Kind::Layer)
                    return true;
                ++observedLayerRows;
                if (!actual.qualified || actual.tableHandle != 0x2u
                    || actual.owner != (view.version >= DRW::AC1014
                                            ? 0x2u : 0u))
                    return false;
                const auto found = layerEmittedIndex.find(actual.handle);
                if (found == layerEmittedIndex.end()) {
                    if (expectConstraintLayerAlias
                        && !observedConstraintLayerAlias
                        && actual.name == "*ADSK_CONSTRAINTS") {
                        observedConstraintLayerAlias = true;
                        return true;
                    }
                    if (sourceHasLayerZero || observedSyntheticLayerZero
                        || actual.handle != 0x10u || actual.name != "0")
                        return false;
                    observedSyntheticLayerZero = true;
                    return true;
                }
                if (found->second >= layerBindings.size()) return false;
                DwgLayerOutputBinding& binding =
                    layerBindings[found->second];
                if (!binding.outputName.empty() || !actual.qualified
                    || !sameAsciiName(actual.name, binding.sourceName))
                    return false;
                binding.outputName = actual.name;
                ++observedBoundLayerRows;
                return true;
            })
            || observedBoundLayerRows != layerBindings.size()
            || observedLayerRows != layerBindings.size()
                + (sourceHasLayerZero ? 0u : 1u)
                + (expectConstraintLayerAlias ? 1u : 0u)
            || observedSyntheticLayerZero != !sourceHasLayerZero
            || observedConstraintLayerAlias != expectConstraintLayerAlias)
            return false;

        m_dwgLtypeControlOutputBindings.swap(retained);
        m_dwgLtypeControlOutputBindingIndex.swap(bindingIndex);
        m_dwgLayerOutputBindings.swap(layerBindings);
        m_dwgLayerOutputBindingIndex.swap(layerBindingIndex);
        for (const DRW_Layer& layer : cData->layers) {
            if (!hasClosedDwgLayerLinetypeReference(layer)) {
                m_dwgLtypeControlOutputBindings.clear();
                m_dwgLtypeControlOutputBindingIndex.clear();
                m_dwgLayerOutputBindings.clear();
                m_dwgLayerOutputBindingIndex.clear();
                return false;
            }
        }
        m_dwgLayerOutputInspected = true;
        m_dwgLtypeControlOutputInspected = true;
        return true;
    } catch (...) {
        return false;
    }
}
