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

bool dx_iface::resolveDxfMLineXdataInsertBlock(
        const dx_data& data,
        const std::map<std::uint32_t,const dx_ifaceBlock*>& liveBlocks,
        std::size_t& work, std::string_view name,
        std::uint32_t& blockRecordHandle) const {
    const auto chargeWork=[&](std::size_t amount) {
        if (work>kMaxAdapterBasicTableItems
            || amount>kMaxAdapterBasicTableItems-work)
            return false;
        work+=amount;return true;
    };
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
}

bool dx_iface::collectDxfMLineXdataEntities(
        const dx_data& data,
        const std::unordered_set<std::uint32_t>& requiredBlockTargets,
        const std::map<std::uint32_t,std::pair<const DRW_Entity*,std::size_t>>& liveTargets,
        const std::map<std::uint32_t,const dx_ifaceBlock*>& liveBlocks,
        const std::unordered_set<std::uint32_t>& rawTargetHandles,
        std::map<std::uint32_t,DxfMLineXdataEntitySource>& result,
        std::size_t& work, std::size_t& retainedBytes) const {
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
    const auto resolveInsertBlock=[&](std::string_view name,
            std::uint32_t& blockRecordHandle) {
        return resolveDxfMLineXdataInsertBlock(
            data,liveBlocks,work,name,blockRecordHandle);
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
    return true;
}

bool dx_iface::collectDxfMLineXdataBlocks(
        const dx_data& data,
        const std::unordered_set<std::uint32_t>& requiredBlockTargets,
        const std::map<std::uint32_t,std::pair<const DRW_Entity*,std::size_t>>& liveTargets,
        const std::map<std::uint32_t,const dx_ifaceBlock*>& liveBlocks,
        const std::unordered_set<std::uint32_t>& rawTargetHandles,
        std::map<std::uint32_t,DxfMLineXdataEntitySource>& result,
        std::size_t& work, std::size_t& retainedBytes) const {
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
    const auto resolveInsertBlock=[&](std::string_view name,
            std::uint32_t& blockRecordHandle) {
        return resolveDxfMLineXdataInsertBlock(
            data,liveBlocks,work,name,blockRecordHandle);
    };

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
}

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

        if (!collectDxfMLineXdataEntities(
                data,requiredBlockTargets,liveTargets,liveBlocks,
                rawTargetHandles,result,work,retainedBytes)) return false;
        if (!collectDxfMLineXdataBlocks(
                data,requiredBlockTargets,liveTargets,liveBlocks,
                rawTargetHandles,result,work,retainedBytes)) return false;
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
