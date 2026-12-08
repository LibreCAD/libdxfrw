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
bool dx_iface::captureEntitiesReadContext() noexcept {
    auto& s=cData->m_tableDxfSource;auto& p=s.entitiesPending;
    if(p.context)return true;
    dxfRW::DxfReadContext live;
    if(!s.entitiesReadInput||!s.entitiesReadInput->getDxfReadContext(live)
        ||!((live.sourceVersion>=DRW::AC1021&&live.sourceVersion<=DRW::AC1032&&live.codecVersion==DRW::AC1021)
            ||(m_legacyIdentityObservationEnabled&&live.sourceVersion==DRW::AC1018&&live.codecVersion==DRW::AC1015))
        ||live.codecCodePage.size()>128u) {
        s.entitiesDeliveryCaptureFailed=true;return false;
    }
    using Context=dx_data::TableDxfSourceCapture::EntitiesReadContext;
    std::size_t bytes=sizeof(Context)+8u*sizeof(void*);
    if(!addAssociativeRetainedBytes(live.codecCodePage.size(),bytes)||!addAssociativeRetainedBytes(live.declaration.size(),bytes)
        ||!chargeEntitiesDelivery(bytes,bytes+64u))return false;
    try {
        Context context;context.sourceVersion=live.sourceVersion;context.codecVersion=live.codecVersion;
        context.codecCodePage=live.codecCodePage;context.declaration=live.declaration;context.hasDeclaration=live.hasDeclaration;
        context.compatibilityProfile=live.compatibilityProfile;context.textEncoding=live.textEncoding;context.codePagePolicy=live.codePagePolicy;
        context.applyExtrusion=live.applyExtrusion;context.binary=live.binary;context.captured=true;
        p.context=std::make_shared<const Context>(std::move(context));return true;
    }catch(...){s.entitiesDeliveryCaptureFailed=true;return false;}
}

void dx_iface::captureEntitiesCompoundStates(EntitiesObservedValue& observed,const DRW_Entity& value) noexcept {
    const auto* pl=value.eType==DRW::POLYLINE?dynamic_cast<const DRW_Polyline*>(&value):nullptr;
    const auto* in=value.eType==DRW::INSERT?dynamic_cast<const DRW_Insert*>(&value):nullptr;
    const bool viewport=value.eType==DRW::VIEWPORT;
    const bool primary=value.eType==DRW::POINT||value.eType==DRW::LINE||value.eType==DRW::ATTDEF||viewport;
    if(!pl&&!in&&!primary)return;
    std::size_t count=1u;
    if(pl) {if(!addAssociativeRetainedBytes(pl->vertlist.size(),count)||!addAssociativeRetainedBytes(pl->seqEndEntity?1u:0u,count))return;}
    else if(in&&(!addAssociativeRetainedBytes(in->attlist.size(),count)||!addAssociativeRetainedBytes(in->seqEndEntity?1u:0u,count)))return;
    std::size_t bytes=0u,work=0u;
    if(!addAssociativeSlotBytes(count,sizeof(dxfCompound::SourceState),bytes)||!addAssociativeSlotBytes(count,64u,work)
        ||!chargeEntitiesDelivery(bytes,work))return;
    try {
        observed.compoundStates.reserve(count);observed.compoundStates.push_back(dxfCompound::Decoder::observe(value));
        if(viewport){dxfRW::DxfViewportSourceView view;
            if(!cData->m_tableDxfSource.entitiesReadInput||!cData->m_tableDxfSource.entitiesReadInput->getDxfViewportSourceView(view)||view.model!=&value||view.inBlock){observed.modelUnavailable=true;return;}
            observed.compoundStates.front().host={view.originalPendingXdata,view.originalCoordinateMask};}
        if(pl) {
            for(const auto& child:pl->vertlist){if(!child)return;observed.compoundStates.push_back(dxfCompound::Decoder::observe(*child));}
            if(pl->seqEndEntity)observed.compoundStates.push_back(dxfCompound::Decoder::observe(*pl->seqEndEntity));
        }else if(in) {
            for(const auto& child:in->attlist){if(!child)return;observed.compoundStates.push_back(dxfCompound::Decoder::observe(*child));}
            if(in->seqEndEntity)observed.compoundStates.push_back(dxfCompound::Decoder::observe(*in->seqEndEntity));
        }
        observed.compoundStatesCaptured=observed.compoundStates.size()==count;
    }catch(...){cData->m_tableDxfSource.entitiesDeliveryCaptureFailed=true;}
}

void dx_iface::beginDxfEntitiesDelivery(std::uint64_t scope,std::size_t index,const DRW_DxfEntitiesDeliveryEvent& event) {
  if (!cData)
    return;
  auto &s = cData->m_tableDxfSource;
  auto &p = s.entitiesPending;
  if (s.entitiesDeliveryCaptureFailed)
    return;
  const auto fail = [&]() { s.entitiesDeliveryCaptureFailed = true; };
  if (!tableSourceCaptureOpen() || currentBlock != cData->mBlock ||
      !entitiesEventValid(event) || !startEntitiesDeliveryScope(scope) ||
      !captureEntitiesReadContext() || p.container != cData ||
      p.generation != s.generation ||
      p.containerId != cData->m_entitiesContainerIdentity.value ||
      p.section != s.entitiesSources.size() || p.pending || index != p.next ||
      index != p.observed.size() ||
      s.entitiesDeliveryEvents >= s.maxEntitiesDeliveryEvents) {
    fail();
    return;
  }
    constexpr auto bytes=2u*sizeof(EntitiesObservedValue)+8u*sizeof(void*);
    if(!chargeEntitiesDelivery(bytes,bytes+64u))return;
    ++s.entitiesDeliveryEvents;
    try {p.observed.emplace_back();p.observed.back().event=event;p.pending=true;}
    catch(...){fail();}
}

dx_iface::EntitiesObservedValue* dx_iface::observeDxfEntitiesValue(std::int32_t type,std::uint32_t handle,std::uint32_t owner,
                                                                   DRW_DxfEntitiesCallback route) noexcept {
    using C=DRW_DxfEntitiesCallback;
    if (!cData)
      return nullptr;
    auto &s = cData->m_tableDxfSource;
    auto &p = s.entitiesPending;
    if(s.entitiesDeliveryCaptureFailed||!p.scope)return nullptr;
    const auto fail=[&]()->EntitiesObservedValue*{s.entitiesDeliveryCaptureFailed=true;return nullptr;};
    if(!tableSourceCaptureOpen()||p.container!=cData||p.generation!=s.generation||p.containerId!=cData->m_entitiesContainerIdentity.value||currentBlock!=cData->mBlock
        ||!p.pending||p.next>=p.observed.size())return fail();
    auto& observed=p.observed[p.next];const auto& e=observed.event;
    // TABLE's established adapter-internal INSERT projection is not a second
    // producer callback or historical source-model owner.
    if(route==C::Count&&e.callback==C::addTable&&observed.valueObserved&&m_entitiesTableProjection)return nullptr;
    if(observed.valueObserved||!e.hasValue||e.entityType!=type||e.handle!=handle||e.owner!=owner
        ||(route!=C::Count&&route!=e.callback)
        ||(route==C::Count&&(e.callback==C::TableSource||e.callback==C::AttdefSource||e.callback==C::addRawDxfEntity||e.callback==C::addTable)))return fail();
    observed.valueObserved=true;return &observed;
}

void dx_iface::observeDxfEntitiesRaw(const DRW_RawDxfObject& raw,DRW_DxfEntitiesCallback route) noexcept {
  if (!cData)
    return;
  auto &s = cData->m_tableDxfSource;
  auto &p = s.entitiesPending;
  if (s.entitiesDeliveryCaptureFailed || !p.scope)
    return;
  EntitiesObservedValue *observed = nullptr;
  if (route == DRW_DxfEntitiesCallback::addRawDxfEntity)
    observed = observeDxfEntitiesValue(0, raw.handle, raw.parentHandle, route);
  else if (p.pending && p.next < p.observed.size() &&
           p.observed[p.next].valueObserved &&
           p.observed[p.next].event.callback == route)
    observed = &p.observed[p.next];
  if (!observed)
    return;
  const auto fail = [&]() { s.entitiesDeliveryCaptureFailed = true; };
  std::size_t bytes = sizeof(raw);
  if (raw.name.empty() ||
      raw.m_version !=
          sourceVersionFromDxfHeader(cData->headerC, DRW::UNKNOWNV) ||
      raw.groups.size() != raw.rawValues.size() ||
      !addAssociativeRetainedBytes(raw.name.size() + 1u, bytes) ||
      !addAssociativeSlotBytes(
          raw.groups.size(), sizeof(DRW_Variant) + sizeof(UTF8STRING), bytes) ||
      bytes > s.maxEntitiesDeliveryBytes ||
      raw.groups.size() > (std::numeric_limits<std::size_t>::max)() / 64u ||
      !chargeEntitiesDelivery(0u, raw.groups.size() * 64u)) {
    fail();
    return;
  }
    for(std::size_t i=0;i<raw.groups.size();++i) {
        const auto& field=raw.groups[i];std::size_t payload=0u;
        if(field.code()==0||field.isLayerRef()||field.rawDwgLayerReference()!=0u||field.dwgCmColorValue()
            ||(field.type()!=DRW_Variant::STRING&&field.type()!=DRW_Variant::INTEGER&&field.type()!=DRW_Variant::INTEGER64&&field.type()!=DRW_Variant::DOUBLE)
            ||(field.type()==DRW_Variant::STRING&&!field.content.s)
            ||!field.estimateRetainedPayloadBytes(s.maxEntitiesDeliveryBytes,payload)
            ||!addAssociativeRetainedBytes(payload,bytes)||!addAssociativeRetainedBytes(raw.rawValues[i].size()+1u,bytes)
            ||bytes>s.maxEntitiesDeliveryBytes){fail();return;}
    }
    // Active scalar kind alone does not describe the owners copied by Variant:
    // include dormant strings/binary/private spelling before cloning.
    if(bytes>((std::numeric_limits<std::size_t>::max)()-64u-8u*sizeof(void*))/2u
        ||!chargeEntitiesDelivery(bytes*2u+8u*sizeof(void*),bytes*2u+64u)) {s.entitiesDeliveryCaptureFailed=true;return;}
    try {observed->raw=std::make_shared<const DRW_RawDxfObject>(raw);++s.entitiesDeliveryRaw;}
    catch(...){s.entitiesDeliveryCaptureFailed=true;}
}

void dx_iface::endDxfEntitiesDelivery(std::uint64_t scope,std::size_t index,const DRW_DxfEntitiesDeliveryEvent& event) {
  if (!cData)
    return;
  auto &s = cData->m_tableDxfSource;
  auto &p = s.entitiesPending;
  if (s.entitiesDeliveryCaptureFailed)
    return;
  if (!tableSourceCaptureOpen() || currentBlock != cData->mBlock ||
      p.container != cData || p.generation != s.generation ||
      p.containerId != cData->m_entitiesContainerIdentity.value ||
      p.scope != scope || p.section != s.entitiesSources.size() || !p.pending ||
      index != p.next || index >= p.observed.size() ||
      !entitiesEventEqual(event, p.observed[index].event)) {
    s.entitiesDeliveryCaptureFailed = true;
    return;
  }
    ++p.next;p.pending=false;
}

void dx_iface::addDxfEntitiesDeliverySource(const DRW_DxfEntitiesDeliverySource& value) {
    using D=dx_data::TableDxfSourceCapture::EntitiesDelivery;
    if (!cData)
      return;
    auto &s = cData->m_tableDxfSource;
    auto &p = s.entitiesPending;
    if(s.entitiesDeliveryCaptureFailed)return;
    const auto fail=[&](){s.entitiesDeliveryCaptureFailed=true;};
    if(!tableSourceCaptureOpen()||currentBlock!=cData->mBlock||s.entitiesCaptureFailed
        ||value.status!=DRW_DxfEntitiesDeliverySource::Status::Complete||!value.scopeId
        ||s.entitiesSources.size()!=s.entitiesDeliveries.size()+1u){fail();return;}
    const auto section=s.entitiesDeliveries.size();const auto physical=s.entitiesSources[section].physical;
    if(value.version==DRW::AC1018&&m_legacyIdentityObservationEnabled) {
        const auto ticket=s.entitiesReadInput?s.entitiesReadInput->dxfEntitiesManifestTicket(value):dxfRW::DxfEntitiesDeliveryTicketPtr{};
        const auto& sourceTicket=s.entitiesSources[section].ticket;
        if(!ticket||ticket.get()!=sourceTicket.get()||ticket.owner_before(sourceTicket)||sourceTicket.owner_before(ticket)) {fail();return;}
    }
    if(!physical||physical->scopeId!=value.scopeId||value.version!=physical->version||value.binary!=physical->binary
        ||!blockDeliverySpanEqual(value.beginMarker,physical->beginMarker)||!blockDeliverySpanEqual(value.endMarker,physical->endMarker)
        ||value.completedEvents!=value.events.size()){fail();return;}
    if(!p.scope) {
        if(!value.events.empty()){fail();return;}
        // Physical publication precedes the final report for empty/no-callback
        // scopes; initialize their pending owner without inventing hook events.
        if(!cData->m_entitiesContainerIdentity.value||s.entitiesDeliveryScopes>=s.maxEntitiesDeliveryScopes){fail();return;}
        const auto bytes=sizeof(p)+sizeof(D)+sizeof(D::Certificate)+32u*sizeof(void*);
        if(!chargeEntitiesDelivery(bytes,bytes+64u))return;
        ++s.entitiesDeliveryScopes;p.container=cData;p.generation=s.generation;p.scope=value.scopeId;p.containerId=cData->m_entitiesContainerIdentity.value;p.section=section;
    }
    if(!captureEntitiesReadContext()||p.context->sourceVersion!=value.version||p.context->binary!=value.binary
        ||p.container!=cData||p.generation!=s.generation||p.containerId!=cData->m_entitiesContainerIdentity.value||p.scope!=value.scopeId||p.section!=section||p.pending
        ||p.next!=p.observed.size()||p.next!=value.events.size()){fail();return;}
    const auto dispatches=value.dispatches.size(),events=value.events.size();
    std::size_t bytes=sizeof(value)+16u*sizeof(void*),allowance=0u,work=0u;
    if(s.entitiesDeliveryDispatches>s.maxEntitiesDeliveryDispatches||dispatches>s.maxEntitiesDeliveryDispatches-s.entitiesDeliveryDispatches
        ||!addAssociativeSlotBytes(dispatches,sizeof(DRW_DxfEntitiesDispatch),bytes)
        ||!addAssociativeSlotBytes(events,sizeof(DRW_DxfEntitiesDeliveryEvent),bytes)||!addAssociativeSlotBytes(bytes,2u,allowance)
        ||!addAssociativeSlotBytes(dispatches,64u,work)||!addAssociativeSlotBytes(events,64u,work)
        ||!addAssociativeSlotBytes(physical->records.size(),64u,work)||!addAssociativeRetainedBytes(allowance,work)
        ||!chargeEntitiesDelivery(allowance,work)){fail();return;}
    s.entitiesDeliveryDispatches+=dispatches;
    std::size_t record=0u,event=0u,values=0u,models=0u,raws=0u;
    for(std::size_t i=0;i<dispatches;++i) {
        const auto& dispatch=value.dispatches[i];const auto first=record;
        if(record>=physical->records.size()||!blockDeliverySpanEqual(dispatch.begin,physical->records[record].marker)
            ||dispatch.firstEvent!=event||dispatch.events>events-event){fail();return;}
        do{++record;}while(record<physical->records.size()&&physical->records[record].marker.ordinal<dispatch.end.ordinal);
        const auto& next=record<physical->records.size()?physical->records[record].marker:physical->endMarker;
        if(!blockDeliverySpanEqual(dispatch.end,next)){fail();return;}
        for(std::size_t j=0;j<dispatch.events;++j,++event) {
            const auto& item=value.events[event];const auto& observed=p.observed[event];
            if(item.dispatch!=i||!entitiesEventValid(item)||!entitiesEventEqual(item,observed.event)){fail();return;}
            if (observed.valueObserved)
              ++values;
            if (observed.model)
              ++models;
            if(observed.raw) {
                const auto count=observed.raw->groups.size();
                if(count>(std::numeric_limits<std::size_t>::max)()/64u||!chargeEntitiesDelivery(0u,count*64u)
                    ||!blockDeliveryRawMatches(physical->records[first],*observed.raw,value.binary)){fail();return;}
                ++raws;
            }
        }
    }
    if(record!=physical->records.size()||event!=events){fail();return;}
    try {
        auto delivery=std::make_shared<const DRW_DxfEntitiesDeliverySource>(value);
        auto observed=std::make_shared<const std::vector<EntitiesObservedValue>>(std::move(p.observed));
        auto certificate=std::make_shared<const D::Certificate>(D::Certificate{cData,s.generation,p.containerId,section,values,models,raws,physical,delivery,observed,p.context});
        s.entitiesDeliveries.push_back({cData,s.generation,p.containerId,section,physical,delivery,observed,std::move(certificate),p.context});p={};
    }catch(...){fail();}
}

void dx_iface::addDxfBlockDeliverySource(const DRW_DxfBlockDeliverySource& value) {
    if(!cData)return;
    auto& source=cData->m_tableDxfSource;
    const auto fail=[&](){source.blockDeliveryCaptureFailed=true;};
    if(!tableSourceCaptureOpen()){fail();return;}
    if(source.blockDeliveryCaptureFailed)return;
    const auto found=source.blockSources.find(value.blockHandle);
    if(found==source.blockSources.end()||source.blockSourceActive!=value.blockHandle
        ||!currentBlock||currentBlock==cData->mBlock||currentBlock->handle!=value.blockHandle){fail();return;}
    auto& row=found->second;
    if(!row.deliveryExpected||row.delivery||row.closed||!row.footerPaired||!row.children||source.blockChildrenCaptureFailed
        ||value.status!=DRW_DxfBlockDeliverySource::Status::Complete||!value.scopeId||value.version!=row.children->version
        ||value.binary!=row.children->binary||value.blockRecord!=row.children->blockRecord
        ||!blockDeliverySpanEqual(value.endMarker,row.children->endMarker)){fail();return;}
    const auto dispatches=value.dispatches.size(),events=value.events.size(),physical=row.children->records.size();
    std::size_t bytes=sizeof(value)+8u*sizeof(void*),work=0u,allowance=0u;
    if(source.blockDeliveryDispatches>source.maxBlockDeliveryDispatches||dispatches>source.maxBlockDeliveryDispatches-source.blockDeliveryDispatches
        ||source.blockDeliveryEvents>source.maxBlockDeliveryEvents||events>source.maxBlockDeliveryEvents-source.blockDeliveryEvents
        ||!addAssociativeSlotBytes(dispatches,sizeof(DRW_DxfBlockDispatch),bytes)
        ||!addAssociativeSlotBytes(events,sizeof(DRW_DxfBlockDeliveryEvent),bytes)
        ||!addAssociativeSlotBytes(bytes,2u,allowance)||!addAssociativeSlotBytes(dispatches,64u,work)
        ||!addAssociativeSlotBytes(events,64u,work)||!addAssociativeSlotBytes(physical,64u,work)
        ||!addAssociativeRetainedBytes(allowance,work)||source.blockDeliveryBytes>source.maxBlockDeliveryBytes
        ||allowance>source.maxBlockDeliveryBytes-source.blockDeliveryBytes||source.blockDeliveryWork>source.maxBlockDeliveryWork
        ||work>source.maxBlockDeliveryWork-source.blockDeliveryWork){fail();return;}
    source.blockDeliveryDispatches+=dispatches;source.blockDeliveryEvents+=events;
    source.blockDeliveryBytes+=allowance;source.blockDeliveryWork+=work;
    std::size_t record=0u,event=0u;
    for(std::size_t i=0;i<dispatches;++i) {
        const auto& dispatch=value.dispatches[i];
        if(record>=physical||!blockDeliverySpanEqual(dispatch.begin,row.children->records[record].marker)
            ||dispatch.firstEvent!=event||dispatch.events>events-event){fail();return;}
        do {++record;}while(record<physical&&row.children->records[record].marker.ordinal<dispatch.end.ordinal);
        const auto& next=record<physical?row.children->records[record].marker:row.children->endMarker;
        if(!blockDeliverySpanEqual(dispatch.end,next)){fail();return;}
        for(std::size_t j=0;j<dispatch.events;++j,++event) {
            const auto& item=value.events[event];
            if(item.dispatch!=i||item.callback>=DRW_DxfBlockCallback::Count
                ||(!item.hasValue&&(item.handle||item.owner||item.entityType))
                ||(item.callback==DRW_DxfBlockCallback::addRawDxfEntity&&item.entityType!=0)
                ||(item.callback==DRW_DxfBlockCallback::AttdefSource&&item.entityType!=static_cast<std::int32_t>(DRW::ATTDEF))
                ||(item.callback==DRW_DxfBlockCallback::TableSource&&item.entityType!=static_cast<std::int32_t>(DRW::TABLE))){fail();return;}
        }
    }
    if(record!=physical||event!=events){fail();return;}
    try {row.delivery=std::make_shared<const DRW_DxfBlockDeliverySource>(value);captureDxfBlockMembership(row);
        observeDxfBlockOrigin(row,dxfRW::DxfBlockSourceView::Phase::Manifest,nullptr,nullptr,nullptr,&value);}
    catch(...){fail();}
}

void dx_iface::beginDxfBlockDelivery(std::uint64_t scope,std::uint32_t block,std::size_t index,const DRW_DxfBlockDeliveryEvent& value) {
    if(!cData)return;
    auto& source=cData->m_tableDxfSource;
    const auto found=source.blockSources.find(block);
    if(!tableSourceCaptureOpen()||source.blockDeliveryCaptureFailed||found==source.blockSources.end()
        ||source.blockSourceActive!=block){source.blockDeliveryCaptureFailed=true;return;}
    auto& row=found->second;
    if(row.closed||!row.delivery||row.delivery->scopeId!=scope||row.deliveryFinished||row.deliveryPending||index!=row.deliveryNext
        ||index>=row.delivery->events.size()||!blockDeliveryEventEqual(value,row.delivery->events[index])){source.blockDeliveryCaptureFailed=true;return;}
    row.deliveryPending=true;row.deliveryObserved=false;
    observeDxfBlockOrigin(row,dxfRW::DxfBlockSourceView::Phase::CallbackBegin,nullptr,nullptr,nullptr,nullptr,&value,scope,index);
}

void dx_iface::endDxfBlockDelivery(std::uint64_t scope,std::uint32_t block,std::size_t index,const DRW_DxfBlockDeliveryEvent& value) {
    if(!cData)return;
    auto& source=cData->m_tableDxfSource;
    const auto found=source.blockSources.find(block);
    if(!tableSourceCaptureOpen()||source.blockDeliveryCaptureFailed||found==source.blockSources.end()
        ||source.blockSourceActive!=block){source.blockDeliveryCaptureFailed=true;return;}
    auto& row=found->second;
    if(!row.delivery||row.delivery->scopeId!=scope||row.closed||row.deliveryFinished||!row.deliveryPending||!row.deliveryObserved||index!=row.deliveryNext
        ||index>=row.delivery->events.size()||!blockDeliveryEventEqual(value,row.delivery->events[index])){source.blockDeliveryCaptureFailed=true;return;}
    observeDxfBlockOrigin(row,dxfRW::DxfBlockSourceView::Phase::CallbackEnd,nullptr,nullptr,nullptr,nullptr,&value,scope,index);
    ++row.deliveryNext;row.deliveryPending=false;row.deliveryObserved=false;
}

void dx_iface::finishDxfBlockDelivery(std::uint64_t scope,std::uint32_t block) {
    if(!cData)return;
    auto& source=cData->m_tableDxfSource;
    const auto found=source.blockSources.find(block);
    if(!tableSourceCaptureOpen()||source.blockDeliveryCaptureFailed||found==source.blockSources.end()
        ||source.blockSourceActive!=block){source.blockDeliveryCaptureFailed=true;return;}
    auto& row=found->second;
    if(!row.delivery||row.delivery->scopeId!=scope||row.closed||row.deliveryFinished||row.deliveryPending
        ||row.deliveryNext!=row.delivery->events.size()||cData->typedEntityCaptureFailed||cData->rawDxfEntityCaptureFailed) {
        source.blockDeliveryCaptureFailed=true;return;
    }
    observeDxfBlockOrigin(row,dxfRW::DxfBlockSourceView::Phase::Finish,nullptr,nullptr,nullptr,nullptr,nullptr,scope);
    row.deliveryFinished=true;
}

void dx_iface::observeDxfBlockDeliveryValue(std::int32_t type,std::uint32_t handle,std::uint32_t owner,
                                          DRW_DxfBlockCallback route,const DRW_RawDxfObject* raw,const DRW_Entity* entity) noexcept {
    // The established 2D TABLE->INSERT adapter projection is not a second
    // original producer callback. It is observed once above in addTable.
    if(m_entitiesTableProjection)return;
    if(!cData)return;
    auto& source=cData->m_tableDxfSource;
    if(!source.blockSourceActive||source.blockDeliveryCaptureFailed)return;
    const auto found=source.blockSources.find(source.blockSourceActive);
    if(found==source.blockSources.end()||!found->second.delivery)return;
    auto& row=found->second;
    const auto fail=[&](){source.blockDeliveryCaptureFailed=true;};
    if(!tableSourceCaptureOpen()||row.closed||row.deliveryFinished||!row.deliveryPending||row.deliveryObserved
        ||row.deliveryNext>=row.delivery->events.size()){fail();return;}
    const auto& event=row.delivery->events[row.deliveryNext];
    if(!event.hasValue||event.entityType!=type||event.handle!=handle||event.owner!=owner
        ||(route!=DRW_DxfBlockCallback::Count&&event.callback!=route)
        ||(route==DRW_DxfBlockCallback::Count&&(event.callback==DRW_DxfBlockCallback::AttdefSource
            ||event.callback==DRW_DxfBlockCallback::TableSource||event.callback==DRW_DxfBlockCallback::addTable
            ||event.callback==DRW_DxfBlockCallback::addRawDxfEntity))){fail();return;}
    dxfRW::DxfBlockSourceView actual;
    if(source.entitiesReadInput&&source.entitiesReadInput->getDxfBlockSourceView(actual))
        observeDxfBlockOrigin(row,dxfRW::DxfBlockSourceView::Phase::CallbackValue,entity,raw,nullptr,nullptr,actual.event,actual.scope,actual.index);
    else row.originFailed=true;
    if(raw) {
        const auto& dispatch=row.delivery->dispatches[event.dispatch];
        const auto& records=row.children->records;
        const auto at=std::lower_bound(records.begin(),records.end(),dispatch.begin.ordinal,
            [](const DRW_DxfPhysicalEntitySource& item,std::size_t ordinal){return item.marker.ordinal<ordinal;});
        const auto count=raw->groups.size();
        if(count>source.maxBlockDeliveryWork/64u||source.blockDeliveryWork>source.maxBlockDeliveryWork-count*64u){fail();return;}
        source.blockDeliveryWork+=count*64u;
        if(at==records.end()){fail();return;}
        // TABLE source is the parent record only; the dispatch may additionally
        // consume ATTRIB/SEQEND. Membership checks that full linked sequence.
        const auto& expectedEnd=event.callback==DRW_DxfBlockCallback::TableSource
            ?(at+1u==records.end()?row.children->endMarker:(at+1u)->marker):dispatch.end;
        if(at->marker.ordinal!=dispatch.begin.ordinal||at->endOrdinal!=expectedEnd.ordinal||at->endOffset!=expectedEnd.beginOffset
            ||!blockDeliveryRawMatches(*at,*raw,row.delivery->binary)){fail();return;}
    }
    observeDxfBlockMembership(row,event,entity);
    observeDxfBlockReadContext(row);
    captureDxfCompoundBody(row,event,entity);
    if (entity && event.callback == DRW_DxfBlockCallback::addPointCloudEx) {
        const auto* cloud = dynamic_cast<const DRW_PointCloudEx*>(entity);
        const auto failPointCloud = [&]() {
            source.blockDeliveryCaptureFailed = true;
        };
        std::size_t modelBytes = 0u, retainedBytes = 0u, work = 0u;
        bool dispatchValid = false;
        if (event.dispatch < row.delivery->dispatches.size()) {
            const auto& dispatch = row.delivery->dispatches[event.dispatch];
            const auto record = std::lower_bound(
                row.children->records.begin(), row.children->records.end(),
                dispatch.begin.ordinal,
                [](const DRW_DxfPhysicalEntitySource& value,
                   std::size_t ordinal) {
                    return value.marker.ordinal < ordinal;
                });
            dispatchValid = dispatch.events == 1u
                && dispatch.firstEvent == row.deliveryNext
                && record != row.children->records.end()
                && pointCloudExDispatchMatchesRecord(
                    *record, dispatch.begin, dispatch.end)
                && pointCloudExPhysicalRecordValid(
                    *record, row.children->version, row.children->binary);
        }
        if (!cloud || typeid(*entity) != typeid(DRW_PointCloudEx)
            || !dispatchValid
            || row.pointCloudExModels.count(event.dispatch) != 0u
            || row.pointCloudExModelOwners.count(event.dispatch) != 0u
            || !estimateTypedEntityRetainedBytes(
                *cloud, sizeof(DRW_PointCloudEx), modelBytes)
            || !addAssociativeRetainedBytes(
                sizeof(DRW_PointCloudEx) + 8u * sizeof(void*), modelBytes)
            || !addAssociativeSlotBytes(modelBytes, 2u, retainedBytes)
            || !addAssociativeRetainedBytes(
                sizeof(std::pair<const std::size_t,
                    std::shared_ptr<const DRW_PointCloudEx>>) + 8u * sizeof(void*),
                retainedBytes)
            || !addAssociativeRetainedBytes(retainedBytes, work)
            || source.blockDeliveryBytes > source.maxBlockDeliveryBytes
            || retainedBytes
                > source.maxBlockDeliveryBytes - source.blockDeliveryBytes
            || source.blockDeliveryWork > source.maxBlockDeliveryWork
            || work > source.maxBlockDeliveryWork - source.blockDeliveryWork) {
            failPointCloud();
            return;
        }
        source.blockDeliveryBytes += retainedBytes;
        source.blockDeliveryWork += work;
        try {
            auto saved = std::make_shared<const DRW_PointCloudEx>(*cloud);
            if (!row.pointCloudExModels.emplace(event.dispatch, saved).second
                || !row.pointCloudExModelOwners.emplace(event.dispatch,
                                                std::move(saved)).second)
                failPointCloud();
        } catch (...) {
            failPointCloud();
        }
    }
    if (entity && event.callback==DRW_DxfBlockCallback::addMLine && !source.compoundBodyCaptureFailed) {
        const auto* mline=dynamic_cast<const DRW_MLine*>(entity);
        std::size_t bytes=0u;
        if (!mline || typeid(*entity)!=typeid(DRW_MLine)
            || !estimateTypedEntityRetainedBytes(*mline,sizeof(DRW_MLine),bytes)
            || !addAssociativeRetainedBytes(32u*sizeof(void*),bytes)
            || source.compoundBodyRecords>=source.maxCompoundBodyRecords
            || source.compoundBodyBytes>source.maxCompoundBodyBytes
            || bytes>source.maxCompoundBodyBytes-source.compoundBodyBytes
            || source.compoundBodyWork>source.maxCompoundBodyWork
            || bytes>source.maxCompoundBodyWork-source.compoundBodyWork) source.compoundBodyCaptureFailed=true;
        else try {
            ++source.compoundBodyRecords;source.compoundBodyBytes+=bytes;source.compoundBodyWork+=bytes;
            auto saved=std::make_shared<const DRW_MLine>(*mline);
            if (!row.mlineModels.emplace(event.dispatch,saved).second
                || !row.mlineModelOwners.emplace(event.dispatch,std::move(saved)).second) source.compoundBodyCaptureFailed=true;
        } catch (...) {source.compoundBodyCaptureFailed=true;}
    }
    row.deliveryObserved=true;
}

void dx_iface::captureDxfBlockMembership(AttdefOriginBlock& row) noexcept {
    auto& source=cData->m_tableDxfSource;const auto fail=[&](){source.blockMembershipCaptureFailed=true;};
    if(source.blockMembershipCaptureFailed||!row.children||!row.delivery||!row.original||!row.footer){fail();return;}
    const auto n=row.children->records.size();std::size_t bytes=sizeof(dx_block_membership::Audit)+8u*sizeof(void*),work=0u;
    std::size_t levels=0u;for(auto count=n;count;count>>=1u)++levels;
    if(!addAssociativeSlotBytes(n,sizeof(dx_block_membership::Member)+sizeof(std::size_t),bytes)
        ||!addAssociativeSlotBytes(row.delivery->dispatches.size(),sizeof(dx_block_membership::Range),bytes)
        ||!addAssociativeSlotBytes(row.children->groups,128u,work)||!addAssociativeSlotBytes(n,128u+levels*8u,work)
        ||!addAssociativeSlotBytes(bytes,2u,work)||source.blockMembershipRecords>source.maxBlockMembershipRecords
        ||n>source.maxBlockMembershipRecords-source.blockMembershipRecords||source.blockMembershipBytes>source.maxBlockMembershipBytes
        ||bytes>source.maxBlockMembershipBytes-source.blockMembershipBytes||source.blockMembershipWork>source.maxBlockMembershipWork
        ||work>source.maxBlockMembershipWork-source.blockMembershipWork){fail();return;}
    source.blockMembershipRecords+=n;source.blockMembershipBytes+=bytes;source.blockMembershipWork+=work;
    try {row.membership=std::make_shared<const dx_block_membership::Audit>(
        dx_block_membership::audit(cData,source.generation,row.children,row.delivery,row.original,row.footer));}
    catch(...){fail();}
}

void dx_iface::observeDxfBlockMembership(AttdefOriginBlock& row,const DRW_DxfBlockDeliveryEvent& event,const DRW_Entity* entity) noexcept {
    auto& source=cData->m_tableDxfSource;
    if(source.blockMembershipCaptureFailed||!row.membership||!row.membership->complete)return;
    const auto& audit=*row.membership;
    if(event.dispatch>=audit.ranges.size()){source.blockMembershipCaptureFailed=true;return;}
    const auto range=audit.ranges[event.dispatch];const auto n=range.next-range.first;
    if(source.blockMembershipWork>source.maxBlockMembershipWork||n>(source.maxBlockMembershipWork-source.blockMembershipWork)/64u) {
        source.blockMembershipCaptureFailed=true;return;
    }
    source.blockMembershipWork+=n*64u;
    if(audit.container!=cData||audit.children!=row.children||audit.delivery!=row.delivery||audit.generation!=source.generation
        ||!dx_block_membership::compoundValue(audit,event.dispatch,entity)) {source.blockMembershipCaptureFailed=true;return;}
    ++row.membershipObserved;
}

bool dx_iface::hasMatchedBlockMembership(const dx_data& data,std::uint32_t handle) noexcept {
    const auto& source=data.m_tableDxfSource;
    if(!source.closed||!source.successful||source.failed||source.contextFailed||source.reader||source.generation!=1u
        ||source.generation!=data.importGeneration||data.sourceFormat!=dx_source_format::DXF||source.version!=data.sourceVersion
        ||source.version!=data.dxfReadOutcome.sourceVersion||!data.dxfReadOutcome.readReturned||data.dxfReadOutcome.readThrew
        ||!data.dxfReadOutcome.operationSucceeded||data.dxfReadOutcome.error!=DRW::BAD_NONE
        ||source.blockSourceCaptureFailed||source.blockChildrenCaptureFailed||source.blockDeliveryCaptureFailed||source.blockMembershipCaptureFailed
        ||data.typedEntityCaptureFailed||data.rawDxfEntityCaptureFailed)return false;
    const auto found=source.blockSources.find(handle);if(found==source.blockSources.end())return false;
    const auto& row=found->second;
    return row.membership&&row.membership->complete&&row.membership->container==&data&&row.membership->generation==source.generation
        &&row.membership->children==row.children&&row.membership->delivery==row.delivery
        &&row.membership->begin==row.original&&row.membership->end==row.footer
        &&row.closed&&row.beginPaired&&row.footerPaired&&row.delivery&&row.deliveryFinished&&!row.deliveryPending
        &&row.deliveryNext==row.delivery->events.size()&&row.membershipObserved==row.delivery->events.size();
}

void dx_iface::captureDxfCompoundBody(AttdefOriginBlock& row,const DRW_DxfBlockDeliveryEvent& event,const DRW_Entity* entity) noexcept {
    auto& source=cData->m_tableDxfSource;
    if(!entity||source.compoundBodyCaptureFailed||!row.membership||!row.membership->complete
        ||source.blockMembershipCaptureFailed||event.dispatch>=row.membership->ranges.size())return;
    const auto& audit=*row.membership;const auto range=audit.ranges[event.dispatch];
    const auto& name=audit.children->records[range.first].name;
    const bool polyline=dx_block_membership::equal(name,"POLYLINE");
    const bool insert=dx_block_membership::equal(name,"INSERT")||dx_block_membership::equal(name,"MINSERT");
    const bool point=dx_block_membership::equal(name,"POINT"),line=dx_block_membership::equal(name,"LINE");
    const bool viewport=dx_block_membership::equal(name,"VIEWPORT");
    const bool attdef=dx_block_membership::equal(name,"ATTDEF");
    if(attdef&&event.callback!=DRW_DxfBlockCallback::addAttDef)return;
    if(!polyline&&!insert&&!point&&!line&&!attdef&&!viewport)return;
    const auto* pl=dynamic_cast<const DRW_Polyline*>(entity);const auto* in=dynamic_cast<const DRW_Insert*>(entity);
    const auto fail=[&](){source.compoundBodyCaptureFailed=true;};
    if((polyline&&(!pl||typeid(*entity)!=typeid(DRW_Polyline)))||(insert&&(!in||typeid(*entity)!=typeid(DRW_Insert)))
        ||(point&&typeid(*entity)!=typeid(DRW_Point))||(line&&typeid(*entity)!=typeid(DRW_Line))||(attdef&&typeid(*entity)!=typeid(DRW_Attdef))
        ||(viewport&&typeid(*entity)!=typeid(DRW_Viewport))||row.compoundBodies.count(event.dispatch)||row.compoundBodyOwners.count(event.dispatch)){fail();return;}
    // Known concrete copies must not silently slice additional subclass state.
    if(polyline) {
        const auto* footer=pl->seqEndEntity.get();
        if(!footer||typeid(*footer)!=typeid(DRW_SeqEnd)){fail();return;}
        for(const auto& child:pl->vertlist) {
            const auto* pointer=child.get();if(!pointer||typeid(*pointer)!=typeid(DRW_Vertex)){fail();return;}
        }
    } else if(insert) {
        const auto* footer=in->seqEndEntity.get();
        if(footer&&typeid(*footer)!=typeid(DRW_SeqEnd)){fail();return;}
        for(const auto& child:in->attlist) {
            const auto* pointer=child.get();
            if(!pointer||typeid(*pointer)!=typeid(DRW_Attrib)){fail();return;}
            const auto* nested=pointer->mtext.get();if(nested&&typeid(*nested)!=typeid(DRW_MText)){fail();return;}
        }
    } else if(attdef) {
        const auto* nested=static_cast<const DRW_Attdef*>(entity)->mtext.get();if(nested&&typeid(*nested)!=typeid(DRW_MText)){fail();return;}
    }
    const auto count=range.next-range.first;std::size_t modelBytes=0u,rawBytes=0u,groups=0u;
    const auto modelSize=polyline?sizeof(DRW_Polyline):insert?sizeof(DRW_Insert):point?sizeof(DRW_Point):attdef?sizeof(DRW_Attdef):viewport?sizeof(DRW_Viewport):sizeof(DRW_Line);
    if(!estimateTypedEntityRetainedBytes(*entity,modelSize,modelBytes)){fail();return;}
    for(std::size_t i=range.first;i<range.next;++i) {
        const auto& physical=audit.children->records[i];const auto n=physical.groups.size();
        if(!addAssociativeRetainedBytes(physical.name.size()+sizeof(DRW_RawDxfObject),rawBytes)
            ||!addAssociativeSlotBytes(n,sizeof(DRW_Variant)+sizeof(UTF8STRING)+32u,rawBytes)
            ||!addAssociativeRetainedBytes(n,groups)){fail();return;}
        for(std::size_t j=0;j<n;++j) {
            std::size_t payload=0u;
            if(!physical.groups[j].estimateRetainedPayloadBytes(source.maxCompoundBodyBytes,payload)
                ||!addAssociativeRetainedBytes(payload,rawBytes)
                ||!addAssociativeRetainedBytes(physical.rawValues[j].size(),rawBytes)){fail();return;}
        }
    }
    // Frozen tree/state/map/control plus conservative replay/raw/wire/model
    // temporaries. Logical attempt allowance, not allocator capacity or RSS.
    std::size_t bytes=sizeof(CompoundBody)+16u*sizeof(void*),work=0u;
    if(!addAssociativeSlotBytes(count,2u*sizeof(dxfCompound::SourceState),bytes)
        ||!addAssociativeSlotBytes(count,sizeof(dx_attdef_source::Audit),bytes)
        ||!addAssociativeSlotBytes(groups,2u*sizeof(dx_attdef_source::Span),bytes)
        ||!addAssociativeSlotBytes(modelBytes,3u,bytes)||!addAssociativeSlotBytes(rawBytes,6u,bytes)
        ||!addAssociativeSlotBytes(groups,128u,work)||!addAssociativeRetainedBytes(bytes,work)
        ||source.compoundBodyRecords>source.maxCompoundBodyRecords||count>source.maxCompoundBodyRecords-source.compoundBodyRecords
        ||source.compoundBodyBytes>source.maxCompoundBodyBytes||bytes>source.maxCompoundBodyBytes-source.compoundBodyBytes
        ||source.compoundBodyWork>source.maxCompoundBodyWork||work>source.maxCompoundBodyWork-source.compoundBodyWork){fail();return;}
    source.compoundBodyRecords+=count;source.compoundBodyBytes+=bytes;source.compoundBodyWork+=work;
    try {
        CompoundBody body;body.membership=row.membership;body.context=row.context;body.dispatch=event.dispatch;body.sourceStates.reserve(count);body.replayStates.reserve(count);body.profiles.reserve(count);
        body.sourceStates.push_back(dxfCompound::Decoder::observe(*entity));
        if(viewport){dxfRW::DxfViewportSourceView view;
            if(!source.entitiesReadInput||!source.entitiesReadInput->getDxfViewportSourceView(view)||view.model!=entity||!view.inBlock){fail();return;}
            body.sourceStates.front().host={view.originalPendingXdata,view.originalCoordinateMask};}
        if(polyline) {
            for(const auto& child:pl->vertlist)body.sourceStates.push_back(dxfCompound::Decoder::observe(*child));
            body.sourceStates.push_back(dxfCompound::Decoder::observe(*pl->seqEndEntity));
            body.model=std::make_shared<const DRW_Polyline>(*pl);
        } else if(insert) {
            for(const auto& child:in->attlist)body.sourceStates.push_back(dxfCompound::Decoder::observe(*child));
            if(in->seqEndEntity)body.sourceStates.push_back(dxfCompound::Decoder::observe(*in->seqEndEntity));
            body.model=std::make_shared<const DRW_Insert>(*in);
        } else if(attdef) {
            body.model=std::make_shared<const DRW_Attdef>(*static_cast<const DRW_Attdef*>(entity));
            const auto resource=source.resources.find(entity->handle);
            if(resource!=source.resources.end()){const auto& r=resource->second;body.attdef={r.attdefModel,r.raw,r.attdefOrigin,r.attdefReadContext,r.attdefState,r.attdefContext};}
        } else if(viewport)body.model=std::make_shared<const DRW_Viewport>(*static_cast<const DRW_Viewport*>(entity));
        else if(point)body.model=std::make_shared<const DRW_Point>(*static_cast<const DRW_Point*>(entity));
        else body.model=std::make_shared<const DRW_Line>(*static_cast<const DRW_Line*>(entity));
        if(body.sourceStates.size()!=count){fail();return;}
        if(!row.contextMatched)body.state=CompoundBody::State::ContextMismatch;
        else (void)replayDxfCompoundBody(body);
        body.profilesComplete=body.profiles.size()==count&&std::all_of(body.profiles.begin(),body.profiles.end(),[](const auto& p){return p.complete();});
        auto frozen=std::make_shared<const CompoundBody>(std::move(body));
        if(!row.compoundBodyOwners.emplace(event.dispatch,frozen).second||!row.compoundBodies.emplace(event.dispatch,std::move(frozen)).second)fail();
    }catch(...){fail();}
}

bool dx_iface::replayDxfCompoundBody(CompoundBody& body) {
    using State=CompoundBody::State;
    auto& source=cData->m_tableDxfSource;const auto& audit=*body.membership;
    const auto range=audit.ranges[body.dispatch];body.state=State::DecodeFailed;
    if(!body.context||!body.context->captured||body.context->applyExtrusion||body.context->sourceVersion!=audit.delivery->version
        ||body.context->binary!=audit.delivery->binary){body.state=State::ContextMismatch;return false;}
    const auto& context=*body.context;
    const bool point=body.model->eType==DRW::POINT,line=body.model->eType==DRW::LINE,attdef=body.model->eType==DRW::ATTDEF;
    const bool viewport=body.model->eType==DRW::VIEWPORT;
    const auto decode=[&](std::size_t index,dxfCompound::Decoder& decoder,auto& model,bool finalize,const DRW_Polyline* parent) {
        const auto& physical=audit.children->records[index];DRW_RawDxfObject raw;
        raw.name=physical.name;raw.handle=audit.members[index].self;raw.parentHandle=audit.members[index].owner;
        raw.m_version=audit.delivery->version;raw.hasRawValues=!audit.delivery->binary;
        raw.groups.reserve(physical.groups.size());raw.rawValues.reserve(physical.groups.size());
        for(std::size_t j=0;j<physical.groups.size();++j)if(!physical.spans[j].ignoredComment) {
            raw.groups.push_back(physical.groups[j]);raw.rawValues.push_back(physical.rawValues[j]);
        }
        auto profile=dx_compound_source::audit(raw,parent,true,point||line||attdef||viewport);
        if(!dx_compound_source::restorePhysicalIndices(profile,physical)){source.compoundBodyCaptureFailed=true;return false;}
        body.profiles.push_back(std::move(profile));
        std::string wire;if(!tableResourceSourceBody(raw,source.maxCompoundBodyBytes,wire))return false;
        dxfRW::DxfObjectsWriteView view{};view.bytes=wire;view.version=raw.m_version;view.binary=audit.delivery->binary;
        view.codePage=context.codecCodePage;view.compatibilityProfile=context.compatibilityProfile;
        dx_standard_output::InputBuffer buffer(wire);std::istream input(&buffer);
        auto budget=std::make_shared<DxfReadRetainedBudget>(source.maxCompoundBodyBytes);
        auto reader=dx_standard_output::readerFor(input,view,budget);if(!reader)return false;
        reader->setDxfTextEncoding(context.textEncoding);reader->setDxfCodePagePolicy(context.codePagePolicy);
        reader->setSemanticStringMode(true);reader->setRecordBudget(raw.groups.size());
        reader->setDecodeWorkBudget(source.maxCompoundBodyWork-source.compoundBodyWork);
        // Variant visits were already precharged with physical groups. Do not
        // require a second, uncounted reserve from the remaining decode work.
        reader->setTypedVariantNodeBudget(raw.groups.size());
        int code=0;bool parsed=true;
        while(buffer.position()<wire.size())if(!reader->readRec(&code)||code==0||!decoder.parseCode(code,reader)){parsed=false;break;}
        const auto work=reader->decodeWorkCount();
        if(work>source.maxCompoundBodyWork-source.compoundBodyWork){source.compoundBodyCaptureFailed=true;return false;}
        source.compoundBodyWork+=work;
        if(budget->exceeded()||reader->recordBudgetExceeded()||reader->tokenByteBudgetExceeded()||reader->inputByteBudgetExceeded()
            ||reader->decodeWorkBudgetExceeded()||reader->typedVariantNodeBudgetExceeded()){source.compoundBodyCaptureFailed=true;return false;}
        if(!parsed||reader->recordCount()!=raw.groups.size()||(finalize&&!decoder.finish(parent)))return false;
        const auto& original=body.sourceStates[index-range.first];
        const auto replayState=dxfCompound::Decoder::observe(model);body.replayStates.push_back(replayState);
        // Most staged callbacks carry copies. ATTDEF source/typed callbacks
        // share a moved value instead, preserving its original grammar state.
        // Do not project that observation through a state-resetting copy.
        const auto projectedState=[&]() {
            if constexpr(std::is_same<std::decay_t<decltype(model)>,DRW_Attdef>::value||std::is_same<std::decay_t<decltype(model)>,DRW_Viewport>::value)return replayState;
            else {const std::decay_t<decltype(model)> projected(model);return dxfCompound::Decoder::observe(projected);}
        }();
        if(!replayState.hasNoPendingXdata()||!original.hasNoPendingXdata()
            ||!(projectedState==original)) {body.state=State::SourceStateMismatch;return false;}
        return true;
    };
    const auto equal=[&](const DRW_Variant& a,const DRW_Variant& b) noexcept {return standardDwgVariantEqual(a,b,audit.delivery->version);};
    if(attdef) {
        DRW_Attdef parsed;dxfCompound::Decoder decoder(parsed);
        if(!decode(range.first,decoder,parsed,true,nullptr))return false;
        body.state=dxfCompound::Decoder::sameModel(parsed,*body.model,equal)?State::ModeledReplayMatched:State::ModelMismatch;
    } else if(viewport) {
        DRW_Viewport parsed;dxfCompound::Decoder decoder(parsed);
        if(!decode(range.first,decoder,parsed,true,nullptr))return false;
        body.state=dxfCompound::Decoder::sameModel(parsed,*body.model,equal)?State::ModeledReplayMatched:State::ModelMismatch;
    } else if(point) {
        DRW_Point parsed;dxfCompound::Decoder decoder(parsed);
        if(!decode(range.first,decoder,parsed,true,nullptr))return false;
        body.state=dxfCompound::Decoder::sameModel(parsed,*body.model,equal)?State::ModeledReplayMatched:State::ModelMismatch;
    } else if(line) {
        DRW_Line parsed;dxfCompound::Decoder decoder(parsed);
        if(!decode(range.first,decoder,parsed,true,nullptr))return false;
        body.state=dxfCompound::Decoder::sameModel(parsed,*body.model,equal)?State::ModeledReplayMatched:State::ModelMismatch;
    } else if(body.model->eType==DRW::POLYLINE) {
        DRW_Polyline parsed;dxfCompound::Decoder decoder(parsed);
        if(!decode(range.first,decoder,parsed,false,nullptr))return false;
        parsed.vertlist.reserve(range.next-range.first-2u);
        for(auto i=range.first+1u;i+1u<range.next;++i) {
            auto child=std::make_shared<DRW_Vertex>();dxfCompound::Decoder childDecoder(*child);
            if (!decode(i, childDecoder, *child, true, &parsed))
              return false;
            parsed.vertlist.push_back(std::move(child));
        }
        parsed.seqEndEntity=std::make_shared<DRW_SeqEnd>();dxfCompound::Decoder footer(*parsed.seqEndEntity);
        if(!decode(range.next-1u,footer,*parsed.seqEndEntity,true,nullptr)||!decoder.finish())return false;
        body.state=dxfCompound::Decoder::sameModel(parsed,*body.model,equal)?State::ModeledReplayMatched:State::ModelMismatch;
    } else {
        DRW_Insert parsed;dxfCompound::Decoder decoder(parsed);
        if(!decode(range.first,decoder,parsed,true,nullptr))return false;
        if(range.next-range.first>1u) {
            parsed.attlist.reserve(range.next-range.first-2u);
            for(auto i=range.first+1u;i+1u<range.next;++i) {
                auto child=std::make_shared<DRW_Attrib>();dxfCompound::Decoder childDecoder(*child);
                if (!decode(i, childDecoder, *child, true, nullptr))
                  return false;
                parsed.attlist.push_back(std::move(child));
            }
            parsed.seqEndEntity=std::make_shared<DRW_SeqEnd>();dxfCompound::Decoder footer(*parsed.seqEndEntity);
            if(!decode(range.next-1u,footer,*parsed.seqEndEntity,true,nullptr))return false;
        }
        body.state=dxfCompound::Decoder::sameModel(parsed,*body.model,equal)?State::ModeledReplayMatched:State::ModelMismatch;
    }
    return body.state==State::ModeledReplayMatched;
}

bool dx_iface::attdefPinsCurrent(const dx_data& data,const AttdefSourcePins& pins) noexcept {
    if(!pins.model&&!pins.raw&&!pins.origin&&!pins.readContext)return true;
    if (!pins.model || !pins.raw)
      return false;
    const auto &s = data.m_tableDxfSource;
    const auto found=s.resources.find(pins.model->handle);if(found==s.resources.end())return false;const auto& row=found->second;
    const auto same=[](const auto& a,const auto& b){return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
    return row.family==dx_tableResourceFamily::AttributeDefinition&&same(pins.model,row.attdefModel)&&same(pins.raw,row.raw)&&same(pins.origin,row.attdefOrigin)&&same(pins.readContext,row.attdefReadContext)
        &&pins.state==row.attdefState&&pins.context.inBlock==row.attdefContext.inBlock&&pins.context.applyExtrusion==row.attdefContext.applyExtrusion
        &&row.owner==pins.model->parentHandle&&row.owner==pins.raw->parentHandle;
}

bool dx_iface::attdefPairReady(const dx_data& data,const AttdefSourcePins& pins,std::uint32_t block) noexcept {
    if(!pins.model||!pins.raw||!pins.readContext||!pins.readContext->captured||!attdefPinsCurrent(data,pins)||!pins.state.hasNoPendingXdata()||pins.context.applyExtrusion
        ||pins.readContext->applyExtrusion||pins.readContext->sourceVersion!=pins.raw->m_version||pins.readContext->binary==pins.raw->hasRawValues)return false;
    const auto& s=data.m_tableDxfSource;const auto& row=s.resources.at(pins.model->handle);
    if(s.resourceCaptureFailed||s.resourceProofCaptureFailed||row.awaitingAttdef||!row.attdefPairMatched||!row.attdefFieldsMatched||row.attdefFieldMismatch)return false;
    if(!block)return !pins.context.inBlock&&!pins.origin&&row.attdefOriginState==AttdefOriginResource::OriginState::Standalone;
    const auto found=s.blockSources.find(block);
    const auto same=[](const auto& a,const auto& b){return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
    return pins.context.inBlock&&pins.origin&&pins.origin->block==block&&found!=s.blockSources.end()
        &&same(pins.readContext,found->second.context)
        &&(row.attdefOriginState==AttdefOriginResource::OriginState::PairBound||row.attdefOriginState==AttdefOriginResource::OriginState::EnclosingMatched)
        &&hasMatchedBlockMembership(data,block)&&consistentAttdefOrigin(s,row,found->second,*pins.origin);
}

bool dx_iface::hasMatchedCompoundBody(const dx_data& data,std::uint32_t block,std::size_t dispatch) noexcept {
    if(!hasMatchedBlockMembership(data,block)||data.m_tableDxfSource.compoundBodyCaptureFailed)return false;
    const auto& row=data.m_tableDxfSource.blockSources.at(block);const auto at=row.compoundBodies.find(dispatch);
    if (at == row.compoundBodies.end() || !at->second)
      return false;
    const auto &body = *at->second;
    const auto owner=row.compoundBodyOwners.find(dispatch);const auto same=[](const auto& a,const auto& b){return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
    if(owner==row.compoundBodyOwners.end()||!same(at->second,owner->second)||!row.contextMatched||!same(row.context,row.contextOwner)||!same(body.context,row.context)
        ||body.membership!=row.membership||body.dispatch!=dispatch||!body.model||dispatch>=row.membership->ranges.size()
        ||body.state!=CompoundBody::State::ModeledReplayMatched||(body.model->eType==DRW::ATTDEF&&!attdefPinsCurrent(data,body.attdef)))return false;
    const auto range=row.membership->ranges[dispatch];const auto& member=row.membership->members[range.first];
    return body.sourceStates.size()==range.next-range.first&&body.replayStates.size()==body.sourceStates.size()
        &&body.model->handle==member.self&&body.model->parentHandle==member.owner;
}

bool dx_iface::hasMatchedCompoundSource(const dx_data& data,std::uint32_t block,std::size_t dispatch) noexcept {
    if(!hasMatchedCompoundBody(data,block,dispatch))return false;
    const auto& body=*data.m_tableDxfSource.blockSources.at(block).compoundBodies.at(dispatch);
    // Newly classified410 is an original field fact, not a resolved BLOCKS
    // layout target. Keep existing selected-definition gates closed until the
    // separate original enclosing-block role join can qualify it.
    for(const auto& profile:body.profiles)for(const auto& span:profile.spans)if(span.role==dx_attdef_source::Role::LayoutName)return false;
    return body.profilesComplete&&body.profiles.size()==body.replayStates.size();
}

bool dx_iface::chargeEntitiesCompound(std::size_t bytes,std::size_t work,std::size_t records) noexcept {
    auto& s=cData->m_tableDxfSource;
    if(s.entitiesCompoundRecords>s.maxEntitiesCompoundRecords||records>s.maxEntitiesCompoundRecords-s.entitiesCompoundRecords
        ||s.entitiesCompoundBytes>s.maxEntitiesCompoundBytes||bytes>s.maxEntitiesCompoundBytes-s.entitiesCompoundBytes
        ||s.entitiesCompoundWork>s.maxEntitiesCompoundWork||work>s.maxEntitiesCompoundWork-s.entitiesCompoundWork) {
        s.entitiesCompoundCaptureFailed=true;return false;
    }
    s.entitiesCompoundRecords+=records;s.entitiesCompoundBytes+=bytes;s.entitiesCompoundWork+=work;return true;
}

void dx_iface::finishEntitiesCompoundAudits(dx_data& data) noexcept {
    auto& s=data.m_tableDxfSource;using P=EntitiesCompoundProof;using State=P::State;
    if(entitiesDeliveryReport(data).state!=EntitiesDeliveryState::ObservedTransportComplete)return;
    try {
        for(std::size_t section=0;section<s.entitiesDeliveries.size();++section) {
            const auto& row=s.entitiesDeliveries[section];const auto& records=row.physical->records;const auto count=records.size();
            std::size_t bytes=sizeof(EntitiesCompoundAudit)+24u*sizeof(void*),work=0u,levels=0u;
            for(auto n=count;n;n>>=1u)++levels;
            if(!addAssociativeSlotBytes(count,sizeof(dx_block_membership::Member)+sizeof(std::size_t),bytes)
                ||!addAssociativeSlotBytes(row.delivery->dispatches.size(),sizeof(P),bytes)
                ||!addAssociativeSlotBytes(row.physical->groups,128u,work)||!addAssociativeSlotBytes(count,64u+levels*16u,work)
                ||!addAssociativeRetainedBytes(bytes,work)||!chargeEntitiesCompound(bytes,work,count))return;
            auto audit=std::make_shared<EntitiesCompoundAudit>();audit->container=&data;audit->containerId=data.m_entitiesContainerIdentity.value;
            audit->generation=s.generation;audit->section=section;audit->physical=row.physical;audit->delivery=row.delivery;audit->observed=row.observed;audit->context=row.context;
            audit->members.reserve(count);audit->proofs.reserve(row.delivery->dispatches.size());std::vector<std::size_t> ids;ids.reserve(count);
            for(std::size_t i=0;i<count;++i){audit->members.push_back(dx_block_membership::identity(records[i]));ids.push_back(i);}
            std::sort(ids.begin(),ids.end(),[&](auto a,auto b){return audit->members[a].self<audit->members[b].self;});
            for(std::size_t i=0;i<ids.size();++i) {
                auto& m=audit->members[ids[i]];
                if(m.self&&((i&&m.self==audit->members[ids[i-1u]].self)||(i+1u<ids.size()&&m.self==audit->members[ids[i+1u]].self)))
                    m.reason=dx_block_membership::Reason::DuplicateIdentity;
            }
            std::size_t at=0u;
            for(std::size_t d=0;d<row.delivery->dispatches.size();++d) {
                const auto& dispatch=row.delivery->dispatches[d];P proof;proof.dispatch=d;proof.first=at;proof.event=dispatch.firstEvent;
                while(at<count&&records[at].marker.ordinal<dispatch.end.ordinal)++at;
                proof.next=at;proof.failedRecord=proof.first;
                const auto& name=records[proof.first].name;const bool polyline=dx_block_membership::equal(name,"POLYLINE");
                const bool insert=dx_block_membership::equal(name,"INSERT")||dx_block_membership::equal(name,"MINSERT");
                const bool point=dx_block_membership::equal(name,"POINT"),line=dx_block_membership::equal(name,"LINE");
                const bool viewport=dx_block_membership::equal(name,"VIEWPORT");
                const bool wipeout=dx_block_membership::equal(name,"WIPEOUT");
                const bool attdef=dx_block_membership::equal(name,"ATTDEF");proof.attributeDefinition=attdef;
                proof.tablePrimary=dx_block_membership::equal(name,"ACAD_TABLE");
                proof.compound=polyline||insert;
                proof.primary=point||line||viewport||wipeout;
                if(proof.tablePrimary) {
                    const auto body=s.tableBodies.find(audit->members[proof.first].self);
                    proof.state=State::ModelUnavailable;
                    if(body!=s.tableBodies.end()) {
                        proof.table=body->second;const auto& b=*proof.table;
                        proof.modeledMatched=b.state==TableBody::State::Matched&&b.sourceMatched&&b.typedMatched;
                        proof.profilesMatched=b.profilesMatched;
                        const bool bound=!b.source->inBlock&&b.source->section==section&&b.dispatch==d&&b.first==proof.first&&b.next==proof.next
                            &&b.entitiesPhysical==row.physical&&b.entitiesDelivery==row.delivery&&b.source->event==proof.event;
                        proof.state=!bound?State::Callback:!proof.modeledMatched?State::ModelMismatch:
                            !hasMatchedTableSource(data,proof.table)?State::ProfileMismatch:State::Matched;
                    }
                    // Matching each retained field does not prove that the
                    // original linked owners form this compound. Preserve the
                    // wire owner separately from the logical sequence parent.
                    if(proof.state==State::Matched)for(auto i=proof.first;i<proof.next;++i) {
                        auto& member=audit->members[i];const auto& root=audit->members[proof.first];
                        member.dispatch=d;member.parent=proof.first;
                        if(member.reason!=dx_block_membership::Reason::Matched){proof.state=State::Identity;proof.failedRecord=i;break;}
                        if(i==proof.first){if(member.owner==member.self)proof.state=State::Owner;continue;}
                        const bool footer=i+1u==proof.next&&dx_block_membership::equal(records[i].name,"SEQEND");
                        if(!footer&&!dx_block_membership::equal(records[i].name,"ATTRIB")){proof.state=State::Sequence;proof.failedRecord=i;break;}
                        member.role=footer?dx_block_membership::Role::SequenceEnd:dx_block_membership::Role::Attribute;
                        if(member.owner!=root.self&&(!footer||member.owner!=root.owner)){proof.state=State::Owner;proof.failedRecord=i;break;}
                        member.ownerRole=member.owner==root.self?dx_block_membership::Owner::CompoundParent:dx_block_membership::Owner::BlockRecord;
                    }
                    audit->proofs.push_back(std::move(proof));continue;
                }
                if(!proof.compound&&!proof.primary&&!attdef) {
                    if(!dispatch.events)proof.state=State::NoCallback;
                    else {
                        bool raw=false,typed=false;
                        for(std::size_t e=0;e<dispatch.events;++e) {
                            const auto& event=row.delivery->events[dispatch.firstEvent+e];
                            if(event.origin!=DRW_DxfEntitiesDeliveryEvent::Origin::Parser)continue;
                            if(event.callback==DRW_DxfEntitiesCallback::addRawDxfEntity)raw=true;else typed=true;
                        }
                        if(raw&&!typed)proof.state=State::Raw;
                    }
                    audit->proofs.push_back(std::move(proof));continue;
                }
                const auto n=at-proof.first;auto& root=audit->members[proof.first];proof.state=State::Matched;
                if(attdef) {
                    if(dispatch.events!=2u||proof.event>=row.observed->size()||row.observed->size()-proof.event<2u)proof.state=State::Callback;
                    else {
                        const auto& sourceEvent=row.delivery->events[proof.event];const auto& typedEvent=row.delivery->events[proof.event+1u];
                        const auto& original=(*row.observed)[proof.event];const auto& typed=(*row.observed)[proof.event+1u];
                        const auto resource=s.resources.find(root.self);
                        if(resource!=s.resources.end()){const auto& r=resource->second;proof.attdef={r.attdefModel,r.raw,r.attdefOrigin,r.attdefReadContext,r.attdefState,r.attdefContext};}
                        if(sourceEvent.callback!=DRW_DxfEntitiesCallback::AttdefSource||sourceEvent.origin!=DRW_DxfEntitiesDeliveryEvent::Origin::SourceObserver
                            ||typedEvent.callback!=DRW_DxfEntitiesCallback::addAttDef||typedEvent.origin!=DRW_DxfEntitiesDeliveryEvent::Origin::Parser
                            ||sourceEvent.entityType!=static_cast<std::int32_t>(DRW::ATTDEF)||typedEvent.entityType!=sourceEvent.entityType
                            ||sourceEvent.handle!=root.self||typedEvent.handle!=root.self||sourceEvent.owner!=root.owner||typedEvent.owner!=root.owner
                            ||!original.valueObserved||!original.model||!original.raw||!typed.model||original.modelUnavailable||typed.modelUnavailable
                            ||!original.compoundStatesCaptured||original.compoundStates.size()!=1u||!typed.compoundStatesCaptured||typed.compoundStates.size()!=1u
                            ||!(original.compoundStates.front()==typed.compoundStates.front())||!(original.compoundStates.front()==proof.attdef.state)
                            ||!proof.attdef.model||!proof.attdef.raw||proof.attdef.readContext.get()!=row.context.get()
                            ||proof.attdef.readContext.owner_before(row.context)||row.context.owner_before(proof.attdef.readContext)
                            ||!retainedRawDxfObjectsEqual(*original.raw,*proof.attdef.raw)
                            ||!blockDeliveryRawMatches(records[proof.first],*proof.attdef.raw,row.physical->binary))proof.state=State::Callback;
                        else {const auto equal=[&](const DRW_Variant& a,const DRW_Variant& b){return standardDwgVariantEqual(a,b,row.physical->version);};
                            if(!dxfCompound::Decoder::sameModel(*original.model,*proof.attdef.model,equal)||!dxfCompound::Decoder::sameModel(*typed.model,*proof.attdef.model,equal))proof.state=State::ModelMismatch;}
                        ++proof.event;
                    }
                } else if(dispatch.events!=1u||proof.event>=row.observed->size())proof.state=State::Callback;
                else {
                    const auto& event=row.delivery->events[proof.event];
                    const auto callback=polyline?DRW_DxfEntitiesCallback::addPolyline:insert?DRW_DxfEntitiesCallback::addInsert
                        :point?DRW_DxfEntitiesCallback::addPoint:viewport?DRW_DxfEntitiesCallback::addViewport
                        :wipeout?DRW_DxfEntitiesCallback::addWipeout:DRW_DxfEntitiesCallback::addLine;
                    if(event.origin!=DRW_DxfEntitiesDeliveryEvent::Origin::Parser||event.callback!=callback
                        ||event.handle!=root.self||event.owner!=root.owner)proof.state=State::Callback;
                }
                if((polyline&&n<2u)||((proof.primary||attdef)&&n!=1u)
                    ||((polyline||(insert&&n>1u))&&!dx_block_membership::equal(records[at-1u].name,"SEQEND")))proof.state=State::Sequence;
                for(std::size_t i=proof.first;i<at;++i) {
                    auto& member=audit->members[i];member.dispatch=d;member.parent=proof.first;
                    if(member.reason!=dx_block_membership::Reason::Matched) {
                        proof.state=member.reason==dx_block_membership::Reason::DuplicateIdentity?State::DuplicateIdentity:State::Identity;proof.failedRecord=i;break;
                    }
                    if(i==proof.first) {if(member.owner==member.self)proof.state=State::Owner;continue;}
                    const bool footer=i+1u==at&&dx_block_membership::equal(records[i].name,"SEQEND");
                    if(!footer&&!dx_block_membership::equal(records[i].name,polyline?"VERTEX":"ATTRIB")){proof.state=State::Sequence;proof.failedRecord=i;break;}
                    member.role=footer?dx_block_membership::Role::SequenceEnd:polyline?dx_block_membership::Role::Vertex:dx_block_membership::Role::Attribute;
                    if(member.owner!=root.self&&(!footer||member.owner!=root.owner)){proof.state=State::Owner;proof.failedRecord=i;break;}
                    if(member.owner==root.self)member.ownerRole=dx_block_membership::Owner::CompoundParent;
                }
                if(insert&&((n>1u&&root.follow!=1)||(n==1u&&root.follow==1)))proof.state=State::FollowFlag;
                if(proof.state==State::Matched) {
                    const auto& observed=(*row.observed)[proof.event];
                    if(!observed.valueObserved||!observed.model||observed.modelUnavailable||!observed.compoundStatesCaptured||observed.compoundStates.size()!=n)
                        proof.state=State::ModelUnavailable;
                    else (void)replayEntitiesCompound(*audit,proof);
                }
                audit->proofs.push_back(std::move(proof));
                if(s.entitiesCompoundCaptureFailed)return;
            }
            s.entitiesCompoundOwners.push_back(audit);s.entitiesCompoundAudits.push_back(std::move(audit));
        }
    }catch(...){s.entitiesCompoundCaptureFailed=true;}
}

bool dx_iface::replayEntitiesCompound(EntitiesCompoundAudit& audit,EntitiesCompoundProof& proof) {
    using State=EntitiesCompoundProof::State;auto& s=cData->m_tableDxfSource;
    const auto& observed=(*audit.observed)[proof.event];const auto n=proof.next-proof.first;const auto& context=*audit.context;
    proof.state=State::DecodeFailed;
    if(!context.captured||context.applyExtrusion||context.sourceVersion!=audit.physical->version||context.binary!=audit.physical->binary)return false;
    std::size_t bytes=0u,work=0u,groups=0u,rawBytes=0u,modelBytes=0u;
    const bool polyline=dx_block_membership::equal(audit.physical->records[proof.first].name,"POLYLINE");
    const bool point=dx_block_membership::equal(audit.physical->records[proof.first].name,"POINT");
    const bool line=dx_block_membership::equal(audit.physical->records[proof.first].name,"LINE");
    const bool viewport=dx_block_membership::equal(audit.physical->records[proof.first].name,"VIEWPORT");
    const bool attdef=proof.attributeDefinition;
    const auto modelSize=polyline?sizeof(DRW_Polyline):point?sizeof(DRW_Point):line?sizeof(DRW_Line):attdef?sizeof(DRW_Attdef):viewport?sizeof(DRW_Viewport):sizeof(DRW_Insert);
    if(!estimateTypedEntityRetainedBytes(*observed.model,modelSize,modelBytes))return false;
    for(std::size_t i=proof.first;i<proof.next;++i) {
        const auto& record=audit.physical->records[i];
        if(!addAssociativeRetainedBytes(record.groups.size(),groups)||!addAssociativeRetainedBytes(sizeof(DRW_RawDxfObject)+record.name.size(),rawBytes)
            ||!addAssociativeSlotBytes(record.groups.size(),sizeof(DRW_Variant)+sizeof(UTF8STRING)+32u,rawBytes))return false;
        for(std::size_t j=0;j<record.groups.size();++j) {
            std::size_t payload=0u;
            if(!record.groups[j].estimateRetainedPayloadBytes(s.maxEntitiesCompoundBytes,payload)||!addAssociativeRetainedBytes(payload,rawBytes)
                ||!addAssociativeRetainedBytes(record.rawValues[j].size(),rawBytes))return false;
        }
    }
    if(!addAssociativeSlotBytes(n,sizeof(dxfCompound::SourceState)+sizeof(dx_attdef_source::Audit),bytes)
        ||!addAssociativeSlotBytes(groups,2u*sizeof(dx_attdef_source::Span),bytes)||!addAssociativeSlotBytes(rawBytes,6u,bytes)
        ||!addAssociativeSlotBytes(modelBytes,3u,bytes)||!addAssociativeSlotBytes(groups,128u,work)
        ||!addAssociativeRetainedBytes(bytes,work)||!chargeEntitiesCompound(bytes,work))return false;
    proof.profiles.reserve(n);proof.replayStates.reserve(n);
    const auto decode=[&](std::size_t i,dxfCompound::Decoder& decoder,auto& model,bool finalize,const DRW_Polyline* parent) {
        proof.failedRecord=i;const auto& physical=audit.physical->records[i];const auto& member=audit.members[i];
        DRW_RawDxfObject raw;raw.name=physical.name;raw.handle=member.self;raw.parentHandle=member.owner;
        raw.m_version=context.sourceVersion;raw.hasRawValues=!context.binary;
        raw.groups.reserve(physical.groups.size());raw.rawValues.reserve(physical.groups.size());
        for(std::size_t j=0;j<physical.groups.size();++j)if(!physical.spans[j].ignoredComment){raw.groups.push_back(physical.groups[j]);raw.rawValues.push_back(physical.rawValues[j]);}
        auto profile=dx_compound_source::audit(raw,parent,true,proof.primary||attdef);
        if(!dx_compound_source::restorePhysicalIndices(profile,physical)){s.entitiesCompoundCaptureFailed=true;return false;}
        proof.profiles.push_back(std::move(profile));
        std::string wire;if(!tableResourceSourceBody(raw,s.maxEntitiesCompoundBytes,wire))return false;
        dxfRW::DxfObjectsWriteView view{};view.bytes=wire;view.version=context.sourceVersion;view.binary=context.binary;
        view.codePage=context.codecCodePage;view.compatibilityProfile=context.compatibilityProfile;
        dx_standard_output::InputBuffer buffer(wire);std::istream input(&buffer);auto budget=std::make_shared<DxfReadRetainedBudget>(s.maxEntitiesCompoundBytes);
        auto reader=dx_standard_output::readerFor(input,view,budget);if(!reader)return false;
        reader->setDxfCodePagePolicy(context.codePagePolicy);reader->setDxfTextEncoding(context.textEncoding);reader->setSemanticStringMode(true);
        reader->setRecordBudget(raw.groups.size());reader->setTypedVariantNodeBudget(raw.groups.size());
        reader->setDecodeWorkBudget(s.maxEntitiesCompoundWork-s.entitiesCompoundWork);int code=0;bool parsed=true;
        while(buffer.position()<wire.size())if(!reader->readRec(&code)||code==0||!decoder.parseCode(code,reader)){parsed=false;break;}
        if(!chargeEntitiesCompound(0u,reader->decodeWorkCount()))return false;
        if(budget->exceeded()||reader->recordBudgetExceeded()||reader->tokenByteBudgetExceeded()||reader->inputByteBudgetExceeded()
            ||reader->decodeWorkBudgetExceeded()||reader->typedVariantNodeBudgetExceeded()){s.entitiesCompoundCaptureFailed=true;return false;}
        if(!parsed||reader->recordCount()!=raw.groups.size()||(finalize&&!decoder.finish(parent)))return false;
        const auto state=dxfCompound::Decoder::observe(model);proof.replayStates.push_back(state);
        if(!state.hasNoPendingXdata()||!observed.compoundStates[i-proof.first].hasNoPendingXdata()
            ||!(state==observed.compoundStates[i-proof.first])){proof.state=State::SourceStateMismatch;return false;}
        return true;
    };
    const auto equal=[&](const DRW_Variant& a,const DRW_Variant& b){return standardDwgVariantEqual(a,b,context.sourceVersion);};
    if(attdef) {
        DRW_Attdef parsed;dxfCompound::Decoder root(parsed);if(!decode(proof.first,root,parsed,true,nullptr))return false;
        proof.modeledMatched=dxfCompound::Decoder::sameModel(parsed,*observed.model,equal);
    }else if(viewport) {
        DRW_Viewport parsed;dxfCompound::Decoder root(parsed);if(!decode(proof.first,root,parsed,true,nullptr))return false;
        proof.modeledMatched=dxfCompound::Decoder::sameModel(parsed,*observed.model,equal);
    }else if(point) {
        DRW_Point parsed;dxfCompound::Decoder root(parsed);if(!decode(proof.first,root,parsed,true,nullptr))return false;
        proof.modeledMatched=dxfCompound::Decoder::sameModel(parsed,*observed.model,equal);
    }else if(line) {
        DRW_Line parsed;dxfCompound::Decoder root(parsed);if(!decode(proof.first,root,parsed,true,nullptr))return false;
        proof.modeledMatched=dxfCompound::Decoder::sameModel(parsed,*observed.model,equal);
    }else if(polyline) {
        DRW_Polyline parsed;dxfCompound::Decoder root(parsed);if(!decode(proof.first,root,parsed,false,nullptr))return false;
        parsed.vertlist.reserve(n-2u);
        for(auto i=proof.first+1u;i+1u<proof.next;++i) {auto vertex=std::make_shared<DRW_Vertex>();dxfCompound::Decoder child(*vertex);
          if (!decode(i, child, *vertex, true, &parsed))
            return false;
          parsed.vertlist.push_back(std::move(vertex));
        }
        parsed.seqEndEntity=std::make_shared<DRW_SeqEnd>();dxfCompound::Decoder footer(*parsed.seqEndEntity);
        if(!decode(proof.next-1u,footer,*parsed.seqEndEntity,true,nullptr)||!root.finish())return false;
        proof.modeledMatched=dxfCompound::Decoder::sameModel(parsed,*observed.model,equal);
    }else {
        DRW_Insert parsed;dxfCompound::Decoder root(parsed);if(!decode(proof.first,root,parsed,true,nullptr))return false;
        if(n>1u) {
            parsed.attlist.reserve(n-2u);
            for(auto i=proof.first+1u;i+1u<proof.next;++i) {auto attribute=std::make_shared<DRW_Attrib>();dxfCompound::Decoder child(*attribute);
              if (!decode(i, child, *attribute, true, nullptr))
                return false;
              parsed.attlist.push_back(std::move(attribute));
            }
            parsed.seqEndEntity=std::make_shared<DRW_SeqEnd>();dxfCompound::Decoder footer(*parsed.seqEndEntity);
            if(!decode(proof.next-1u,footer,*parsed.seqEndEntity,true,nullptr))return false;
        }
        proof.modeledMatched=dxfCompound::Decoder::sameModel(parsed,*observed.model,equal);
    }
    proof.profilesMatched=proof.profiles.size()==n&&std::all_of(proof.profiles.begin(),proof.profiles.end(),[](const auto& p){return p.complete();});
    if(!proof.modeledMatched){proof.state=State::ModelMismatch;return false;}
    if(!proof.profilesMatched){proof.state=State::ProfileMismatch;return false;}
    // Read the classified original common fields, never application/embedded
    // lookalikes or a reconstructed section-wide model/paper assignment.
    int rootSpace=0;std::string_view rootLayout;bool rootHasLayout=false,layoutUnresolved=false;
    for(std::size_t i=0;i<n;++i) {
        int space=0;bool hasLayout=false;std::string_view layout;
        const auto& physical=audit.physical->records[proof.first+i];
        for(const auto& span:proof.profiles[i].spans)if(span.scope==dx_attdef_source::Scope::Host&&span.field==dx_attdef_source::Field::Common) {
            const auto& value=physical.groups[span.groupIndex];
            if(span.code==67)space=value.i_val();
            if(span.role==dx_attdef_source::Role::LayoutName){layout=dx_block_membership::text(value);hasLayout=true;}
        }
        if(!i){rootSpace=space;rootLayout=layout;rootHasLayout=hasLayout;}
        else {
            if(space!=rootSpace||(hasLayout&&rootHasLayout&&layout!=rootLayout)){proof.state=State::SpaceMismatch;proof.failedRecord=proof.first+i;return false;}
            if(hasLayout!=rootHasLayout)layoutUnresolved=true;
        }
    }
    proof.spaceMatched=!layoutUnresolved;
    proof.state=layoutUnresolved?State::LayoutUnresolved:State::Matched;proof.failedRecord=proof.first;return proof.state==State::Matched;
}

dx_iface::TableBindingState dx_iface::inspectTableBlockSource(const dx_data& data,std::uint32_t record,std::uint32_t block,TableContentBindingReport& report) noexcept {
    using S=TableBindingState;
    const auto& source=data.m_tableDxfSource;
    const auto failed=[&](S state,std::size_t member=(std::numeric_limits<std::size_t>::max)()) {
        report.firstSourceBlock=block;report.firstSourceMember=member;return state;
    };
    const auto work=[&](std::size_t slots) {
        if(report.examinedSlots>source.maxBindingWork||slots>source.maxBindingWork-report.examinedSlots)return false;
        report.examinedSlots+=slots;return true;
    };
    const auto found=source.blockSources.find(block);const auto resource=source.resources.find(record);
    if(found==source.blockSources.end()||resource==source.resources.end())return failed(S::BlockSourceMissing);
    const auto& row=found->second;const auto& owner=resource->second;
    if(!row.original||!row.effective||!row.footer||!row.beginRaw||!row.endRaw||!row.membership
        ||row.original->handle!=block||row.original->parentHandle!=record||row.footer->parentHandle!=record
        ||!row.beginFieldsMatched||!row.footerFieldsMatched||!row.beginProfile.complete()||!row.endProfile.complete()
        ||row.reconciliation!=AttdefOriginBlock::Reconciliation::Matched
        ||owner.family!=dx_tableResourceFamily::BlockRecord||!owner.model||!owner.raw||!owner.rawTypedMatched
        ||owner.rawTypedMismatch||owner.awaitingSymbol||owner.invalidName||owner.ambiguousName
        ||row.recordModel!=owner.model||row.recordRaw!=owner.raw||owner.model->handle!=record||owner.raw->handle!=record)
        return failed(S::BlockSourceIncomplete);
    const auto& audit=*row.membership;
    std::size_t levels=0u;for(auto n=source.resources.size();n;n>>=1u)++levels;
    std::size_t visits=0u;
    if(!addAssociativeSlotBytes(audit.members.size(),levels+64u,visits)||!work(visits)||!work(32u))return failed(S::WorkLimit);
    if(!hasMatchedBlockMembership(data,block)) {
        if(audit.container==&data&&audit.children==row.children&&audit.delivery==row.delivery) {
            for(std::size_t i=0;i<audit.members.size();++i)if(audit.members[i].reason!=dx_block_membership::Reason::Matched)return failed(S::BlockSourceIncomplete,i);
            for(const auto& range:audit.ranges)if(range.reason!=dx_block_membership::Reason::Matched)
                return failed(range.reason==dx_block_membership::Reason::Disposition?S::BlockMemberUnsupported:S::BlockSourceIncomplete,range.first);
        }
        return failed(S::BlockSourceIncomplete);
    }
    for(std::size_t dispatch=0;dispatch<audit.ranges.size();++dispatch) {
        const auto range=audit.ranges[dispatch];
        if(range.first>=range.next||range.next>audit.members.size()||range.next>audit.children->records.size())return failed(S::BlockSourceIncomplete);
        const auto& physical=audit.children->records[range.first];
        if(dx_block_membership::equal(physical.name,"ATTDEF")) {
            const auto handle=audit.members[range.first].self;const auto definition=source.resources.find(handle);
            if(range.next-range.first!=1u||!hasMatchedAttdefOrigin(data,handle)||definition==source.resources.end()
                ||!definition->second.attdefOrigin||definition->second.attdefOrigin->block!=block
                ||definition->second.attdefOrigin->dispatch!=dispatch||definition->second.attdefOrigin->physical!=range.first)
                return failed(S::BlockMemberMismatch,range.first);
        }else if(dx_block_membership::equal(physical.name,"POLYLINE")||dx_block_membership::equal(physical.name,"INSERT")||dx_block_membership::equal(physical.name,"MINSERT")) {
            const auto body=row.compoundBodies.find(dispatch);
            if(!hasMatchedCompoundSource(data,block,dispatch)||body==row.compoundBodies.end()) {
                if(body!=row.compoundBodies.end()&&body->second)for(std::size_t i=0;i<body->second->profiles.size();++i)
                    if(!body->second->profiles[i].complete())return failed(S::BlockMemberMismatch,range.first+i);
                return failed(S::BlockMemberMismatch,range.first);
            }
            const auto& model=*body->second->model;
            // Linked host entities form one complex entity. Embedded MTEXT is
            // not another linked host; its own common fields remain retained.
            if(const auto* pl=dynamic_cast<const DRW_Polyline*>(&model)) {
                for(std::size_t i=0;i<pl->vertlist.size();++i)if(pl->vertlist[i]->space!=pl->space)return failed(S::BlockSpaceMismatch,range.first+1u+i);
                if(pl->seqEndEntity->space!=pl->space)return failed(S::BlockSpaceMismatch,range.next-1u);
            }else if(const auto* in=dynamic_cast<const DRW_Insert*>(&model)) {
                for(std::size_t i=0;i<in->attlist.size();++i)if(in->attlist[i]->space!=in->space)return failed(S::BlockSpaceMismatch,range.first+1u+i);
                if(in->seqEndEntity&&in->seqEndEntity->space!=in->space)return failed(S::BlockSpaceMismatch,range.next-1u);
            }else return failed(S::BlockMemberMismatch,range.first);
        }else return failed(S::BlockMemberUnsupported,range.first);
    }
    ++report.blockSourceDefinitions;report.blockSourceMembers+=audit.members.size();
    return S::Bound;
}

bool dx_iface::chargeAttdefOrigin(std::size_t bytes,std::size_t work,bool record) noexcept {
    auto& source=cData->m_tableDxfSource;
    if(source.attdefOriginCaptureFailed)return false;
    if((record&&source.attdefOriginRecords>=source.maxAttdefOriginRecords)
        ||source.attdefOriginBytes>source.maxAttdefOriginBytes||bytes>source.maxAttdefOriginBytes-source.attdefOriginBytes
        ||source.attdefOriginWork>source.maxAttdefOriginWork||work>source.maxAttdefOriginWork-source.attdefOriginWork) {
        source.attdefOriginCaptureFailed=true;return false;
    }
    if(record)++source.attdefOriginRecords;
    source.attdefOriginBytes+=bytes;source.attdefOriginWork+=work;return true;
}

bool dx_iface::consistentAttdefOrigin(const dx_data::TableDxfSourceCapture& source,const AttdefOriginResource& row,
                                    const AttdefOriginBlock& block,const dx_data::TableDxfSourceCapture::AttdefOrigin& origin) noexcept {
    using C=DRW_DxfBlockCallback;
    if(!origin.generation||origin.generation!=source.generation||!origin.scopeId||!origin.handle
        ||row.family!=dx_tableResourceFamily::AttributeDefinition||!row.attdefContext.inBlock||row.attdefContext.applyExtrusion
        ||!row.attdefModel||!row.raw||row.attdefModel!=origin.model||row.raw!=origin.raw
        ||row.owner!=origin.owner||row.attdefModel->handle!=origin.handle||row.raw->handle!=origin.handle
        ||row.attdefModel->parentHandle!=origin.owner||row.raw->parentHandle!=origin.owner
        ||row.attdefBlockHandle!=origin.block||row.attdefBlockRecord!=origin.blockRecord
        ||!block.original||!block.effective||!block.footer||!block.beginRaw||!block.endRaw
        ||block.original!=origin.original||block.effective!=origin.effective||block.footer!=origin.footer
        ||block.beginRaw!=origin.blockBegin||block.endRaw!=origin.blockEnd
        ||block.original->handle!=origin.block||block.original->parentHandle!=origin.blockRecord
        ||row.attdefBlockName!=block.effective->name||block.delivery!=origin.delivery||block.children!=origin.children
        ||!origin.delivery||!origin.children||!origin.membership||block.membership!=origin.membership
        ||origin.membership->children!=origin.children||origin.membership->delivery!=origin.delivery
        ||origin.membership->begin!=origin.original||origin.membership->end!=origin.footer
        ||origin.membership->generation!=origin.generation||origin.physical>=origin.membership->members.size()
        ||origin.delivery->scopeId!=origin.scopeId
        ||origin.delivery->blockHandle!=origin.block||origin.children->blockHandle!=origin.block
        ||origin.delivery->blockRecord!=origin.blockRecord||origin.children->blockRecord!=origin.blockRecord
        ||origin.delivery->version!=row.raw->m_version||origin.children->version!=row.raw->m_version
        ||origin.delivery->binary==row.raw->hasRawValues||origin.children->binary!=origin.delivery->binary
        ||(row.attdefOrigin&&(origin.index>=block.attdefOrigins.size()||block.attdefOrigins[origin.index]!=origin.handle))
        ||origin.dispatch>=origin.delivery->dispatches.size()||origin.physical>=origin.children->records.size()
        ||origin.sourceEvent>=origin.delivery->events.size()||origin.typedEvent>=origin.delivery->events.size()
        ||origin.typedEvent!=origin.sourceEvent+1u)return false;
    const auto& dispatch=origin.delivery->dispatches[origin.dispatch];
    const auto& physical=origin.children->records[origin.physical];
    const auto& member=origin.membership->members[origin.physical];
    const auto& first=origin.delivery->events[origin.sourceEvent];const auto& second=origin.delivery->events[origin.typedEvent];
    return member.reason==dx_block_membership::Reason::Matched&&member.role==dx_block_membership::Role::Primary
        &&member.dispatch==origin.dispatch&&member.parent==origin.physical&&member.self==origin.handle&&member.owner==origin.owner
        &&member.ownerRole==dx_block_membership::Owner::BlockRecord
        &&dispatch.firstEvent==origin.sourceEvent&&dispatch.events==2u
        &&asciiIdentifierEquals(physical.name,"ATTDEF")&&physical.endOrdinal==origin.end.ordinal
        &&physical.endOffset==origin.end.beginOffset&&blockDeliverySpanEqual(physical.marker,origin.begin)
        &&blockDeliverySpanEqual(dispatch.begin,origin.begin)&&blockDeliverySpanEqual(dispatch.end,origin.end)
        &&first.dispatch==origin.dispatch&&second.dispatch==origin.dispatch&&first.callback==C::AttdefSource&&second.callback==C::addAttDef
        &&first.hasValue&&second.hasValue&&first.entityType==static_cast<std::int32_t>(DRW::ATTDEF)&&first.entityType==second.entityType
        &&first.handle==origin.handle&&second.handle==origin.handle&&first.owner==origin.owner&&second.owner==origin.owner;
}

void dx_iface::captureAttdefOrigin(AttdefOriginResource& row) noexcept {
    using State=AttdefOriginResource::OriginState;
    auto& source=cData->m_tableDxfSource;
    row.attdefOriginState=row.attdefContext.inBlock?State::Unavailable:State::Standalone;
    if(!row.attdefContext.inBlock)return;
    const auto found=source.blockSources.find(source.blockSourceActive);
    if(found==source.blockSources.end()||!found->second.deliveryExpected)return;
    auto& block=found->second;
    const auto fail=[&](){row.attdefOriginState=State::Failed;source.attdefOriginCaptureFailed=true;};
    if(source.blockMembershipCaptureFailed||!block.membership)return;
    if(source.attdefOriginCaptureFailed||source.blockDeliveryCaptureFailed||source.blockChildrenCaptureFailed
        ||!block.delivery||!block.children||block.closed||!block.deliveryPending||!block.deliveryObserved
        ||block.deliveryNext>=block.delivery->events.size()){fail();return;}
    // Descriptor/control owner plus conservative index reallocation allowance.
    constexpr auto bytes=sizeof(dx_data::TableDxfSourceCapture::AttdefOrigin)+8u*sizeof(void*)+4u*sizeof(std::uint32_t);
    if(!chargeAttdefOrigin(bytes,512u,true)){row.attdefOriginState=State::Failed;return;}
    const auto& event=block.delivery->events[block.deliveryNext];
    if(event.dispatch>=block.delivery->dispatches.size()){fail();return;}
    const auto& dispatch=block.delivery->dispatches[event.dispatch];
    const auto& records=block.children->records;
    const auto physical=std::lower_bound(records.begin(),records.end(),dispatch.begin.ordinal,
        [](const DRW_DxfPhysicalEntitySource& item,std::size_t ordinal){return item.marker.ordinal<ordinal;});
    if(physical==records.end()||block.deliveryNext==(std::numeric_limits<std::size_t>::max)()){fail();return;}
    dx_data::TableDxfSourceCapture::AttdefOrigin origin;
    origin.generation=source.generation;origin.scopeId=block.delivery->scopeId;
    origin.block=block.delivery->blockHandle;origin.blockRecord=block.delivery->blockRecord;
    origin.handle=row.attdefModel->handle;origin.owner=row.owner;origin.dispatch=event.dispatch;
    origin.sourceEvent=block.deliveryNext;origin.typedEvent=block.deliveryNext+1u;
    origin.physical=static_cast<std::size_t>(physical-records.begin());origin.begin=dispatch.begin;origin.end=dispatch.end;
    origin.index=block.attdefOrigins.size();
    origin.delivery=block.delivery;origin.children=block.children;origin.model=row.attdefModel;origin.raw=row.raw;
    origin.membership=block.membership;
    origin.original=block.original;origin.effective=block.effective;origin.footer=block.footer;
    origin.blockBegin=block.beginRaw;origin.blockEnd=block.endRaw;
    if(!consistentAttdefOrigin(source,row,block,origin)){fail();return;}
    try {
        row.attdefOrigin=std::make_shared<const dx_data::TableDxfSourceCapture::AttdefOrigin>(std::move(origin));
        block.attdefOrigins.push_back(row.attdefModel->handle);
        row.attdefOriginState=State::SourceBound;
    }catch(...){fail();}
}

void dx_iface::pairAttdefOrigin(AttdefOriginResource& row,const DRW_Attdef& value) noexcept {
    if(!row.attdefOrigin)return;
    using State=AttdefOriginResource::OriginState;
    auto& source=cData->m_tableDxfSource;const auto& origin=*row.attdefOrigin;
    const auto found=source.blockSources.find(source.blockSourceActive);
    const auto fail=[&](){row.attdefOriginState=State::Failed;source.attdefOriginCaptureFailed=true;};
    if(!chargeAttdefOrigin(0u,128u,false)){row.attdefOriginState=State::Failed;return;}
    if(row.attdefOriginState!=State::SourceBound||found==source.blockSources.end()||source.blockSourceActive!=origin.block
        ||source.blockDeliveryCaptureFailed||!found->second.deliveryPending||!found->second.deliveryObserved
        ||found->second.deliveryNext!=origin.typedEvent||!consistentAttdefOrigin(source,row,found->second,origin)
        ||value.handle!=origin.handle||value.parentHandle!=origin.owner||!row.attdefPairMatched||!row.attdefFieldsMatched) {fail();return;}
    row.attdefOriginState=State::PairBound;
}

void dx_iface::closeAttdefOrigins(std::uint32_t handle) noexcept {
    auto& source=cData->m_tableDxfSource;const auto found=source.blockSources.find(handle);
    if(found==source.blockSources.end()||source.attdefOriginCaptureFailed)return;
    auto& block=found->second;
    for(const auto key:block.attdefOrigins) {
        if(!chargeAttdefOrigin(0u,128u,false))return;
        const auto at=source.resources.find(key);
        if(at==source.resources.end()){source.attdefOriginCaptureFailed=true;return;}
        auto& row=at->second;using State=AttdefOriginResource::OriginState;
        if(row.attdefOriginState!=State::PairBound||!row.attdefOrigin
            ||!consistentAttdefOrigin(source,row,block,*row.attdefOrigin)) {
            row.attdefOriginState=State::Failed;source.attdefOriginCaptureFailed=true;return;
        }
        if(source.blockSourceCaptureFailed||source.blockChildrenCaptureFailed||source.blockDeliveryCaptureFailed
            ||source.blockMembershipCaptureFailed||!block.membership||!block.membership->complete
            ||block.membershipObserved!=block.delivery->events.size()
            ||!block.closed||!block.beginPaired||!block.footerPaired||!block.deliveryFinished||block.deliveryPending
            ||!block.beginFieldsMatched||!block.footerFieldsMatched||!block.beginProfile.complete()||!block.endProfile.complete()
            ||block.reconciliation!=AttdefOriginBlock::Reconciliation::Matched||!row.attdefProfile.complete()
            ||row.owner!=row.attdefOrigin->blockRecord)continue;
        row.attdefOriginState=State::EnclosingMatched;
    }
}

bool dx_iface::hasMatchedAttdefOrigin(const dx_data& data,std::uint32_t handle) noexcept {
    const auto& source=data.m_tableDxfSource;
    if(!source.closed||!source.successful||source.failed||source.contextFailed||source.reader||source.generation!=1u
        ||source.generation!=data.importGeneration||data.sourceFormat!=dx_source_format::DXF||source.version!=data.sourceVersion
        ||source.version!=data.dxfReadOutcome.sourceVersion||!data.dxfReadOutcome.readReturned||data.dxfReadOutcome.readThrew
        ||!data.dxfReadOutcome.operationSucceeded||data.dxfReadOutcome.error!=DRW::BAD_NONE
        ||source.resourceCaptureFailed||source.resourceProofCaptureFailed||source.blockSourceCaptureFailed
        ||source.blockChildrenCaptureFailed||source.blockDeliveryCaptureFailed||source.attdefOriginCaptureFailed
        ||data.typedEntityCaptureFailed||data.rawDxfEntityCaptureFailed)return false;
    const auto found=source.resources.find(handle);if(found==source.resources.end())return false;
    const auto& row=found->second;
    if(!row.attdefOrigin||row.attdefOriginState!=AttdefOriginResource::OriginState::EnclosingMatched
        ||row.awaitingAttdef||!row.attdefPairMatched||!row.attdefFieldsMatched||row.attdefFieldMismatch||!row.attdefProfile.complete())return false;
    const auto block=source.blockSources.find(row.attdefOrigin->block);
    if (block == source.blockSources.end())
      return false;
    const auto &owner = block->second;
    return hasMatchedBlockMembership(data,row.attdefOrigin->block)&&consistentAttdefOrigin(source,row,owner,*row.attdefOrigin)
        &&owner.closed&&owner.beginPaired&&owner.footerPaired
        &&owner.beginFieldsMatched&&owner.footerFieldsMatched&&owner.beginProfile.complete()&&owner.endProfile.complete()
        &&owner.reconciliation==AttdefOriginBlock::Reconciliation::Matched&&owner.deliveryFinished&&!owner.deliveryPending
        &&row.owner==row.attdefOrigin->blockRecord;
}

bool dx_iface::wantsDxfAttdefSource() const {
    if(!tableSourceCaptureOpen())return false;
    const auto version=sourceVersionFromDxfHeader(cData->headerC,DRW::UNKNOWNV);
    return version>=DRW::AC1021&&version<=DRW::AC1032;
}

void dx_iface::addDxfAttdefSource(const DRW_Attdef& value,const DRW_RawDxfObject& raw,
                                 const DRW_DxfAttdefSourceContext& context) {
    observeDxfEntitiesTyped<DRW_Attdef>(value,DRW_DxfEntitiesCallback::AttdefSource);
    observeDxfEntitiesRaw(raw,DRW_DxfEntitiesCallback::AttdefSource);
    observeDxfBlockDeliveryValue(static_cast<std::int32_t>(value.eType),value.handle,value.parentHandle,
                                DRW_DxfBlockCallback::AttdefSource,&raw,&value);
    if(!cData)return;
    auto& source=cData->m_tableDxfSource;
    if(!tableSourceCaptureOpen()){source.contextFailed=true;return;}
    if(source.resourceCaptureFailed||source.resourceProofCaptureFailed)return;
    const auto fail=[&](){source.resourceProofCaptureFailed=true;};
    if(value.eType!=DRW::ATTDEF||!asciiIdentifierEquals(raw.name,"ATTDEF")
        ||raw.handle!=value.handle||raw.parentHandle!=value.parentHandle
        ||raw.m_version!=sourceVersionFromDxfHeader(cData->headerC,DRW::UNKNOWNV)
        // AC1018 remains opt-out by default. An explicit derived optional
        // source handler may request bounded capture/replay only; origin
        // graph and output gates remain closed.
        ||(raw.m_version!=DRW::AC1018&&raw.m_version<DRW::AC1021)
        ||raw.m_version>DRW::AC1032||!dxfAttdef::Decoder::hasNoNativeWriteBindings(value)
        // fileImport's actual DXF read option is false, not inferred from
        // TEXT's currently no-op extrusion implementation.
        ||context.applyExtrusion||!currentBlock
        ||context.inBlock!=(currentBlock!=cData->mBlock)) {fail();return;}
    if(!value.handle)return; // No modern resource can select a handle-free row.
    if(source.resources.count(value.handle)){fail();return;}
    const auto groups=raw.groups.size();
    if(raw.rawValues.size()!=groups||source.resourceProofRecords>=source.maxResourceProofRecords
        ||source.resourceProofGroups>source.maxResourceProofGroups
        ||groups>source.maxResourceProofGroups-source.resourceProofGroups
        ||groups>source.maxResourceProofWork/64u) {fail();return;}
    for(const auto& field:raw.groups)
        if((field.type()!=DRW_Variant::STRING&&field.type()!=DRW_Variant::INTEGER
                &&field.type()!=DRW_Variant::INTEGER64&&field.type()!=DRW_Variant::DOUBLE)
            ||(field.type()==DRW_Variant::STRING&&!field.content.s)
            ||field.isLayerRef()||field.rawDwgLayerReference()!=0u||field.dwgCmColorValue()) {fail();return;}
    dxfRW::DxfReadContext live;
    if(!source.entitiesReadInput||!source.entitiesReadInput->getDxfReadContext(live)||live.sourceVersion!=raw.m_version
        ||live.binary==raw.hasRawValues||live.codecCodePage.size()>128u){fail();return;}
    using ReadContext=dx_data::TableDxfSourceCapture::EntitiesReadContext;
    std::shared_ptr<const ReadContext> readContext;
    const auto block=source.blockSources.find(source.blockSourceActive);
    if(context.inBlock&&block!=source.blockSources.end())readContext=block->second.context;
    else if(!context.inBlock)readContext=source.entitiesPending.context;
    const auto matches=[&](const auto& c){return c&&c->captured&&std::tie(c->sourceVersion,c->codecVersion,c->codecCodePage,c->declaration,c->hasDeclaration,c->compatibilityProfile,c->textEncoding,c->codePagePolicy,c->applyExtrusion,c->binary)
        ==std::tie(live.sourceVersion,live.codecVersion,live.codecCodePage,live.declaration,live.hasDeclaration,live.compatibilityProfile,live.textEncoding,live.codePagePolicy,live.applyExtrusion,live.binary);};
    if(readContext&&!matches(readContext)){fail();return;}
    std::size_t modelBytes=0u,rawBytes=0u,proofBytes=0u;
    if(!readContext&&(!addAssociativeRetainedBytes(sizeof(ReadContext)+8u*sizeof(void*),proofBytes)
        ||!addAssociativeRetainedBytes(live.codecCodePage.size(),proofBytes)||!addAssociativeRetainedBytes(live.declaration.size(),proofBytes))){fail();return;}
    const UTF8STRING& blockName=currentBlock->name;
    if(!estimateTypedEntityRetainedBytes(value,sizeof(DRW_Attdef),modelBytes)
        ||!estimateRawDxfObjectBytes(raw,rawBytes)
        ||!addAssociativeRetainedBytes(rawBytes,proofBytes)
        ||!addAssociativeRetainedBytes(8u*sizeof(void*),proofBytes)
        ||!addAssociativeRetainedBytes(blockName.size()+1u,modelBytes)) {fail();return;}
    // Precharge the frozen model plus a conservative complete extra model
    // allowance for copying temporaries (ATTRIB copies XDATA twice). This is
    // a logical bound, not allocator/RSS or exhaustive temporary accounting.
    std::size_t modelAllowance=modelBytes;
    if(!addAssociativeRetainedBytes(modelBytes,modelAllowance)
        ||source.resourceProofWork>source.maxResourceProofWork
        ||groups*64u>source.maxResourceProofWork-source.resourceProofWork
        ||modelBytes>source.maxResourceProofWork-source.resourceProofWork-groups*64u
        ||source.resourceProofBytes>source.maxResourceProofBytes
        ||proofBytes>source.maxResourceProofBytes-source.resourceProofBytes) {fail();return;}
    if(!chargeTableResource(modelAllowance,groups+1u))return;
    source.resourceProofWork+=groups*64u+modelBytes;
    ++source.resourceProofRecords;source.resourceProofGroups+=groups;source.resourceProofBytes+=proofBytes;
    try {
        dx_data::TableDxfSourceCapture::Resource row;
        if(!readContext){ReadContext c;c.sourceVersion=live.sourceVersion;c.codecVersion=live.codecVersion;c.codecCodePage=live.codecCodePage;c.declaration=live.declaration;c.hasDeclaration=live.hasDeclaration;
            c.compatibilityProfile=live.compatibilityProfile;c.textEncoding=live.textEncoding;c.codePagePolicy=live.codePagePolicy;c.applyExtrusion=live.applyExtrusion;c.binary=live.binary;c.captured=true;
            readContext=std::make_shared<const ReadContext>(std::move(c));}
        row.family=dx_tableResourceFamily::AttributeDefinition;row.owner=value.parentHandle;
        row.attdefState=dxfAttdef::Decoder::observe(value); // BEFORE the copy resets state.
        row.attdefContext=context;row.attdefReadContext=std::move(readContext);row.attdefBlockHandle=currentBlock->handle;
        row.attdefBlockRecord=currentBlock->parentHandle;row.attdefBlockName=blockName;
        row.attdefModel=std::make_shared<const DRW_Attdef>(value);
        row.raw=std::make_shared<const DRW_RawDxfObject>(raw);row.awaitingAttdef=true;
        captureAttdefOrigin(row);
        if(!source.resources.emplace(value.handle,std::move(row)).second)fail();
        else ++source.attdefPending;
    } catch (...) {fail();}
}

void dx_iface::addDxfBlockRecordSource(const DRW_Block_Record& row,const DRW_RawDxfObject& raw) {
    if(!cData)return;
    if(!tableSourceCaptureOpen()){cData->m_tableDxfSource.contextFailed=true;return;}
    retainTableResourceSource(raw,&row);
    // Sample the existing explicit block-source opt-in once, outside the
    // noexcept observer. Default legacy consumers do not pay this proof cost.
    bool legacyOptIn=false;
    try {legacyOptIn=raw.m_version==DRW::AC1018&&wantsDxfBlockSource();}
    catch(...) {cData->m_tableDxfSource.structuralCaptureFailed=true;return;}
    observeStructuralSource(row,true,&raw,legacyOptIn);
}

void dx_iface::addDxfRootDictionarySource(const DRW_Dictionary& row,const DRW_RawDxfObject& raw) {
    if(!cData)return;
    if(!tableSourceCaptureOpen()){cData->m_tableDxfSource.contextFailed=true;return;}
    if(row.handle!=raw.handle||row.parentHandle!=raw.parentHandle||row.parentHandle!=0u
        ||!asciiIdentifierEquals(raw.name,"DICTIONARY")) {
        cData->m_tableDxfSource.resourceProofCaptureFailed=true;return;
    }
    retainTableResourceSource(raw);
    observeStructuralSource(row,true,&raw);
}

void dx_iface::addDxfDictionarySource(const DRW_Dictionary& row,const DRW_RawDxfObject& raw) {
  if (!tableSourceCaptureOpen())
    return;
  auto &s = cData->m_tableDxfSource;
  dxfRW::DxfStructuralSourceView view;
  if (!s.entitiesReadInput ||
      !s.entitiesReadInput->getDxfStructuralSourceView(view) ||
      view.kind != dxfRW::DxfStructuralSourceView::Kind::Dictionary ||
      view.phase != dxfRW::DxfStructuralSourceView::Phase::Source ||
      view.model != &row || view.source != &raw) {
    s.structuralCaptureFailed = true;
    return;
  }
    bool rawDelivered=false;
    if(!s.entitiesReadInput->getDxfDictionaryRawDelivery(rawDelivered)) {s.structuralCaptureFailed=true;return;}
    const auto resource=s.resources.find(row.handle);
    // Reuse the existing raw callback's owner. Only actual fixed-handle raw
    // suppression may need an extra bounded evidence owner; do not repair
    // missing retention of a delivered callback or invent raw output.
    if(!rawDelivered&&resource!=s.resources.end()&&!resource->second.raw)retainTableResourceSource(raw);
    observeStructuralSource(row,true,&raw);
}

void dx_iface::addDxfSymbolSource(const DRW_TableEntry& row,const DRW_RawDxfObject& raw) {
    if(!cData)return;
    if(!tableSourceCaptureOpen()){cData->m_tableDxfSource.contextFailed=true;return;}
    retainTableResourceSource(raw,&row);
    observeResourceOrigin(&row,&raw);
}

void dx_iface::addDxfNamespaceSource(const DRW_TableEntry& row,const DRW_RawDxfObject& raw) {
    if(!cData)return;
    if(!tableSourceCaptureOpen()){cData->m_tableDxfSource.contextFailed=true;return;}
    retainTableResourceSource(raw,&row);observeResourceOrigin(&row,&raw);
}

bool dx_iface::addDxfLayerTableControl(std::uint32_t handle,
                                       std::uint32_t xDictHandle) {
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DXF
        || cData->importGeneration == 0u || handle == DRW::NoHandle
        || (handle == 0u && xDictHandle != 0u)
        || cData->m_dxfLayerControlSourceSeen
        || cData->m_dxfLayerControlCaptureFailed) {
        if (cData != nullptr)
            cData->m_dxfLayerControlCaptureFailed = true;
        return false;
    }
    cData->m_dxfLayerControlHandle = handle;
    cData->m_dxfLayerControlXDictHandle = xDictHandle;
    cData->m_dxfLayerControlGeneration = cData->importGeneration;
    cData->m_dxfLayerControlSourceSeen = true;
    return true;
}

bool dx_iface::wantsDxfLayerTableControl() const {
    if (cData == nullptr)
        return false;
    if (cData->sourceFormat == dx_source_format::DWG)
        return cData->m_dwgLayerControlCaptureFailed
            || (cData->m_dwgLayerControlPublicationSeen
                && cData->m_dwgLayerControlPublication.m_xDictHandle != 0u
                && cData->m_dwgLayerControlPublication.m_xDictHandle
                    != DRW::NoHandle);
    if (cData->sourceFormat == dx_source_format::DXF) {
        const bool importing = cData->dxfReadOutcome.attempted
            && !cData->dxfReadOutcome.operationSucceeded
            && !cData->m_dxfLayerControlSourceSeen;
        return importing || cData->m_dxfLayerControlCaptureFailed
            || (cData->m_dxfLayerControlSourceSeen
                && cData->m_dxfLayerControlXDictHandle != 0u);
    }
    return false;
}

bool dx_iface::getDxfLayerTableControl(std::uint32_t& handle,
                                       std::uint32_t& xDictHandle) const {
    handle = 0u;
    xDictHandle = 0u;
    if (cData == nullptr
        || !cData->getLayerTableControlExtensionDictionary(handle,
                                                            xDictHandle)
        || xDictHandle == 0u
        || std::find(m_extensionDictionaryHandles.begin(),
                     m_extensionDictionaryHandles.end(), xDictHandle)
            == m_extensionDictionaryHandles.end()
        || !hasUnchangedExtensionDictionaryOwnerSources())
        return false;
    return true;
}

void dx_iface::retainTableResourceSource(const DRW_RawDxfObject& raw,const DRW_TableEntry* symbol) noexcept {
    const bool style=asciiIdentifierEquals(raw.name,"TABLESTYLE");
    const bool field=asciiIdentifierEquals(raw.name,"FIELD")||asciiIdentifierEquals(raw.name,"ACDBFIELD")||asciiIdentifierEquals(raw.name,"ACAD_FIELD");
    const bool dataLink=asciiIdentifierEquals(raw.name,"DATALINK");
    const bool dictionary=asciiIdentifierEquals(raw.name,"DICTIONARY");
    const bool xrecord=asciiIdentifierEquals(raw.name,"XRECORD");
    const bool text=symbol && asciiIdentifierEquals(raw.name,"STYLE");
    const bool line=symbol && asciiIdentifierEquals(raw.name,"LTYPE");
    const bool block=symbol && asciiIdentifierEquals(raw.name,"BLOCK_RECORD");
    const bool layer=symbol&&asciiIdentifierEquals(raw.name,"LAYER"),appid=symbol&&asciiIdentifierEquals(raw.name,"APPID");
    if (!tableSourceCaptureOpen()) return;
    auto& source=cData->m_tableDxfSource;
    if (source.resourceProofCaptureFailed) return;
    const auto found=source.resources.find(raw.handle);
    if(!symbol&&!style&&!field&&!dataLink&&!dictionary&&!xrecord&&!asciiIdentifierEquals(raw.name,"CELLSTYLEMAP")) {
        // A mismatched-family callback cannot be ignored and then repaired by
        // an original callback for the same actual-import resource identity.
        if(found!=source.resources.end())source.resourceProofCaptureFailed=true;
        return;
    }
    // Unmatched raw-only records retain their ordinary fallback, not partial proof.
    using F=dx_tableResourceFamily;
    const auto family=text?F::TextStyle:line?F::LineType:block?F::BlockRecord:layer?F::Layer:appid?F::AppId:style?F::TableStyle:field?F::Field:dataLink?F::DataLink:
        dictionary?F::Dictionary:xrecord?F::XRecord:F::CellStyleMap;
    if(symbol) {
        if((!text && !line && !block&&!layer&&!appid) || symbol->handle!=raw.handle || symbol->parentHandle!=raw.parentHandle
            || (text && (symbol->tType!=DRW::STYLE || !dynamic_cast<const DRW_Textstyle*>(symbol)))
            || (line && (symbol->tType!=DRW::LTYPE || !dynamic_cast<const DRW_LType*>(symbol)))
            || (block && (symbol->tType!=DRW::BLOCK_RECORD || !dynamic_cast<const DRW_Block_Record*>(symbol)))
            ||(layer&&(symbol->tType!=DRW::LAYER||!dynamic_cast<const DRW_Layer*>(symbol)))
            ||(appid&&(symbol->tType!=DRW::APPID||!dynamic_cast<const DRW_AppId*>(symbol)))
            || found!=source.resources.end()){source.resourceProofCaptureFailed=true;return;}
        if(!raw.handle)return; // legacy handle-free rows cannot be selected by a modern compound
    } else {
        if(found==source.resources.end())return;
        if(found->second.family!=family){source.resourceProofCaptureFailed=true;return;}
        if(found->second.raw || found->second.rawTypedMismatch){source.resourceProofCaptureFailed=true;return;}
        found->second.rawTypedMismatch=true;
    }
    const auto invalid=[&](){if(symbol)source.resourceProofCaptureFailed=true;};
    const auto groups=raw.groups.size();
    if(source.resourceProofRecords>=source.maxResourceProofRecords
        || source.resourceProofGroups>source.maxResourceProofGroups || groups>source.maxResourceProofGroups-source.resourceProofGroups
        || groups>source.maxResourceProofWork/64u
        || source.resourceProofWork>source.maxResourceProofWork-groups*64u) {
        source.resourceProofCaptureFailed=true;return;
    }
    source.resourceProofWork+=groups*64u;
    // Raw DXF capture contains scalar variants, never assembled coordinates,
    // binary owners or native semantic sidecars. Refuse forged carriers before
    // copying payloads that the raw scalar estimator does not account for.
    for(const auto& value:raw.groups)
        if((value.type()!=DRW_Variant::STRING && value.type()!=DRW_Variant::INTEGER
                && value.type()!=DRW_Variant::INTEGER64 && value.type()!=DRW_Variant::DOUBLE)
            || (value.type()==DRW_Variant::STRING && !value.content.s)
            || value.isLayerRef() || value.rawDwgLayerReference()!=0u || value.dwgCmColorValue()){invalid();return;}
    std::size_t bytes=0u;
    bool nameBudget=!symbol || addAssociativeRetainedBytes(sizeof(dx_data::TableDxfSourceCapture::Resource)+8u*sizeof(void*),bytes);
    if(const auto* model=symbol?nullptr:dynamic_cast<const DRW_TableStyle*>(found->second.model.get())) {
        if(model->m_rowStyles.size()>3u)return; // production DXF profile admits at most three rows
        nameBudget=addAssociativeSlotBytes(model->m_rowStyles.size(),sizeof(UTF8STRING),bytes);
        for(const auto& row:model->m_rowStyles)
            nameBudget=nameBudget && addAssociativeSlotBytes(row.m_textStyleName.size(),3u,bytes)
                && addAssociativeRetainedBytes(1u,bytes);
    }
    std::size_t rawBytes=0u;
    if (!nameBudget || !estimateRawDxfObjectBytes(raw,rawBytes) || !addAssociativeRetainedBytes(rawBytes,bytes)
        || !addAssociativeRetainedBytes(sizeof(std::vector<dx_tableResourceReference>)+8u*sizeof(void*),bytes)
        || !addAssociativeSlotBytes(raw.groups.size(),sizeof(dx_tableResourceReference),bytes)
        || source.resourceProofBytes>source.maxResourceProofBytes || bytes>source.maxResourceProofBytes-source.resourceProofBytes) {
        source.resourceProofCaptureFailed=true;return;
    }
    ++source.resourceProofRecords;source.resourceProofGroups+=raw.groups.size();source.resourceProofBytes+=bytes;
    try {
        auto copy=std::make_shared<const DRW_RawDxfObject>(raw);
        if(symbol) {
            dx_data::TableDxfSourceCapture::Resource resource;
            resource.family=family;resource.owner=symbol->parentHandle;resource.raw=std::move(copy);
            resource.awaitingSymbol=true;resource.rawTypedMismatch=true;
            if(!source.resources.emplace(raw.handle,std::move(resource)).second)source.resourceProofCaptureFailed=true;
            return;
        }
        found->second.raw=std::move(copy);
        proveTableResourceSource(raw.handle);
    } catch (...) {source.resourceProofCaptureFailed=true;}
}

void dx_iface::proveAttdefSourceFields(std::uint32_t handle) noexcept {
    if(!tableSourceCaptureOpen())return;
    auto& source=cData->m_tableDxfSource;
    const auto found=source.resources.find(handle);
    if(source.resourceProofCaptureFailed||found==source.resources.end())return;
    auto& row=found->second;
    if(!row.attdefPairMatched||!row.attdefModel||!row.raw)return;
    row.attdefFieldMismatch=true;
    try {
        std::size_t rawBytes=0u,modelBytes=0u,temporary=0u;
        if(!estimateRawDxfObjectBytes(*row.raw,rawBytes)
            ||!estimateTypedEntityRetainedBytes(*row.attdefModel,sizeof(DRW_Attdef),modelBytes)) {
            source.resourceProofCaptureFailed=true;return;
        }
        // Conservative allowances for transport validation/body and decoder
        // token/model temporaries. Not an allocator-capacity or RSS proof.
        for(unsigned i=0;i<3u;++i)if(!addAssociativeRetainedBytes(rawBytes,temporary)) {
            source.resourceProofCaptureFailed=true;return;
        }
        if(!addAssociativeSlotBytes(modelBytes,3u,temporary)){source.resourceProofCaptureFailed=true;return;}
        std::size_t work=temporary;
        if(!addAssociativeRetainedBytes(modelBytes,work)
            ||source.resourceProofBytes>source.maxResourceProofBytes
            ||temporary>source.maxResourceProofBytes-source.resourceProofBytes
            ||source.resourceProofWork>source.maxResourceProofWork
            ||work>source.maxResourceProofWork-source.resourceProofWork) {
            source.resourceProofCaptureFailed=true;return;
        }
        source.resourceProofBytes+=temporary;source.resourceProofWork+=work;
        std::string body;
        if(!tableResourceSourceBody(*row.raw,source.maxResourceProofBytes,body)) {
            source.resourceProofCaptureFailed=true;return;
        }
        if(!row.attdefReadContext||!row.attdefReadContext->captured||row.attdefReadContext->applyExtrusion
            ||row.attdefReadContext->sourceVersion!=row.raw->m_version||row.attdefReadContext->binary==row.raw->hasRawValues)return;
        const auto& context=*row.attdefReadContext;
        dxfRW::DxfObjectsWriteView view{};view.bytes=body;view.version=row.raw->m_version;
        view.binary=!row.raw->hasRawValues;view.codePage=context.codecCodePage;view.compatibilityProfile=context.compatibilityProfile;
        dx_standard_output::InputBuffer buffer(body);std::istream input(&buffer);
        auto budget=std::make_shared<DxfReadRetainedBudget>(source.maxResourceProofBytes);
        auto reader=dx_standard_output::readerFor(input,view,budget);
        if(!reader){source.resourceProofCaptureFailed=true;return;}
        reader->setDxfTextEncoding(context.textEncoding);reader->setDxfCodePagePolicy(context.codePagePolicy);reader->setSemanticStringMode(true);
        reader->setRecordBudget(row.raw->groups.size());
        reader->setTypedVariantNodeBudget(source.maxResourceProofWork-source.resourceProofWork);
        reader->setDecodeWorkBudget(source.maxResourceProofWork-source.resourceProofWork);
        DRW_Attdef parsed;dxfAttdef::Decoder decoder(parsed);int code=0;
        bool decoded=true;
        while(buffer.position()<body.size()) {
            if(!reader->readRec(&code)||code==0
                ||!(code==102?decoder.parseApplication(reader):decoder.parseCode(code,reader))) {decoded=false;break;}
        }
        source.resourceProofWork+=reader->decodeWorkCount();
        if(budget->exceeded()||reader->recordBudgetExceeded()||reader->tokenByteBudgetExceeded()
            ||reader->inputByteBudgetExceeded()||reader->decodeWorkBudgetExceeded()
            ||reader->typedVariantNodeBudgetExceeded()) {source.resourceProofCaptureFailed=true;return;}
        if(!decoded||reader->recordCount()!=row.raw->groups.size()||!decoder.finish(row.attdefContext.applyExtrusion)
            ||!row.attdefState.hasNoPendingXdata()||!dxfAttdef::Decoder::observe(parsed).hasNoPendingXdata())return;
        if(!(dxfAttdef::Decoder::observe(parsed)==row.attdefState))return;
        const auto equal=[&](const DRW_Variant& a,const DRW_Variant& b) noexcept {
            return standardDwgVariantEqual(a,b,row.raw->m_version);
        };
        if(!dxfAttdef::Decoder::sameModel(parsed,*row.attdefModel,equal))return;
        row.attdefFieldMismatch=false;row.attdefFieldsMatched=true;
        std::size_t spanBytes=sizeof(dx_attdef_source::Audit)+8u*sizeof(void*);
        std::size_t profileWork=8192u; // fixed grammar masks plus linear scalar/string inspection
        const auto groups=row.raw->groups.size();
        if(!addAssociativeSlotBytes(groups,sizeof(dx_attdef_source::Span),spanBytes)
            ||!addAssociativeRetainedBytes(rawBytes,profileWork)
            ||!addAssociativeSlotBytes(groups,64u,profileWork)
            ||source.resourceProofWork>source.maxResourceProofWork
            ||profileWork>source.maxResourceProofWork-source.resourceProofWork
            ||source.resourceProofBytes>source.maxResourceProofBytes
            ||spanBytes>source.maxResourceProofBytes-source.resourceProofBytes) {
            source.resourceProofCaptureFailed=true;return;
        }
        source.resourceProofBytes+=spanBytes;source.resourceProofWork+=profileWork;
        row.attdefProfile=dx_attdef_source::audit(*row.raw);
        // Still NOT rawTypedMatched: this exact physical-field profile is a
        // prerequisite, not enclosing-block/dependency/secondary-profile proof.
    } catch (...) {source.resourceProofCaptureFailed=true;}
}

void dx_iface::proveTableResourceSource(std::uint32_t handle) noexcept {
    if(!tableSourceCaptureOpen())return;
    auto& source=cData->m_tableDxfSource;
    const auto found=source.resources.find(handle);
    if(source.resourceProofCaptureFailed || found==source.resources.end() || !found->second.raw || !found->second.model)return;
    auto& resource=found->second;const auto& raw=*resource.raw;
    const bool style=resource.family==dx_tableResourceFamily::TableStyle;
    const bool text=resource.family==dx_tableResourceFamily::TextStyle;
    const bool line=resource.family==dx_tableResourceFamily::LineType;
    const bool layer=resource.family==dx_tableResourceFamily::Layer,appid=resource.family==dx_tableResourceFamily::AppId;
    const bool block=resource.family==dx_tableResourceFamily::BlockRecord;
    const bool field=resource.family==dx_tableResourceFamily::Field;
    const bool dataLink=resource.family==dx_tableResourceFamily::DataLink;
    const bool dictionary=resource.family==dx_tableResourceFamily::Dictionary;
    const bool xrecord=resource.family==dx_tableResourceFamily::XRecord;
    try {
        // fileImport publishes data.sourceVersion only after read() returns.
        // During callbacks use the already delivered declared HEADER context.
        // The generated legacy default-plot profiles use the root C and their
        // LAYER consumers. Decode original bytes under the source codec; no
        // output is admitted by this source-only replay.
        const bool legacyRoot=dictionary&&(raw.m_version==DRW::AC1015 || (raw.m_version==DRW::AC1018 && legacyPlotAc1018Enabled()))&&raw.handle==0xCu&&raw.parentHandle==0u;
        const bool legacyLayer=layer&&(raw.m_version==DRW::AC1015 || (raw.m_version==DRW::AC1018 && legacyPlotAc1018Enabled()))
            &&raw.handle!=0u&&raw.handle!=DRW::NoHandle&&raw.parentHandle==2u&&raw.groups.size()==11u;
        const bool legacyProfile=legacyRoot||legacyLayer;
        dxfRW::DxfReadContext legacyContext;
        if (raw.m_version!=sourceVersionFromDxfHeader(cData->headerC,DRW::UNKNOWNV)
            || (!legacyProfile&&(raw.m_version<DRW::AC1021 || raw.m_version>DRW::AC1032))
            || (legacyProfile&&(!source.entitiesReadInput||!source.entitiesReadInput->getDxfReadContext(legacyContext)
                ||legacyContext.sourceVersion!=raw.m_version||legacyContext.codecVersion!=DRW::AC1015
                ||legacyContext.binary==raw.hasRawValues))) return;
        std::string body;
        if (!tableResourceSourceBody(raw,source.maxResourceProofBytes,body)) {
            // Scalar transport helpers can report allocation/stream refusal as
            // false. It is a capture failure, not an ignorable unselected
            // resource mismatch that could leave the aggregate binding Bound.
            source.resourceProofCaptureFailed=true;return;
        }
        dxfRW::DxfObjectsWriteView view{};view.bytes=body;view.version=raw.m_version;
        view.binary=!raw.hasRawValues;view.codePage=legacyProfile?legacyContext.codecCodePage:"UTF-8";
        if(legacyProfile)view.compatibilityProfile=legacyContext.compatibilityProfile;
        dx_standard_output::InputBuffer buffer(body);std::istream input(&buffer);
        auto budget=std::make_shared<DxfReadRetainedBudget>(source.maxResourceProofBytes);
        auto reader=dx_standard_output::readerFor(input,view,budget);
        if (!reader) return;
        if(legacyProfile){reader->setDxfTextEncoding(legacyContext.textEncoding);reader->setDxfCodePagePolicy(legacyContext.codePagePolicy);}
        reader->setTypedVariantNodeBudget(source.maxResourceProofWork);
        const auto replayBudgetFailure=[&]() {
            if(budget->exceeded()||reader->typedVariantNodeBudgetExceeded())source.resourceProofCaptureFailed=true;
        };
        std::vector<dx_tableResourceReference> references;references.reserve(raw.groups.size());
        if(field||dataLink)references.resize(raw.groups.size(),{dx_tableResourceRole::Unknown,0u,0,0u});
        const auto decode=[&](auto& parsed) {
            int code=0;
            while(buffer.position()<body.size()) {
                if (!reader->readRec(&code) || code==0 || !parsed.parseCode(code,reader)) {
                    if (budget->exceeded() || reader->typedVariantNodeBudgetExceeded()) source.resourceProofCaptureFailed=true;
                    return false;
                }
            }
            if (budget->exceeded() || reader->typedVariantNodeBudgetExceeded()) {source.resourceProofCaptureFailed=true;return false;}
            return raw.handle==parsed.handle && raw.parentHandle==parsed.parentHandle;
        };
        std::vector<UTF8STRING> nameKeys;
        bool invalidName=false;
        if(field) {
            struct Replay:DRW_Field{using DRW_Field::parseCode;};
            Replay parsed;dxfField::Decoder decoder(parsed,raw.m_version);
            const auto* model=dynamic_cast<const DRW_Field*>(resource.model.get());
            if(!model)return;
            int code=0;
            while(buffer.position()<body.size()) {
                if(!reader->readRec(&code)||code==0||!decoder.beforeRecord(code,reader)){replayBudgetFailure();return;}
                const auto index=reader->recordCount()-1u;
                if(index>=references.size())return;
                if(code==102||(code>=1000&&code<=1071)) {
                    if(!parsed.parseCode(code,reader)){replayBudgetFailure();return;}
                } else {
                    dxfField::ReferenceKind kind;
                    if(!decoder.parseCode(code,reader,kind)){replayBudgetFailure();return;}
                    using K=dxfField::ReferenceKind;using R=dx_tableResourceRole;
                    references[index].kind=kind==K::ChildField?R::FieldChild:kind==K::Object?R::FieldObject:
                        kind==K::CadValueObject?R::FieldValueObject:R::Unknown;
                }
            }
            if(budget->exceeded()||reader->typedVariantNodeBudgetExceeded()){source.resourceProofCaptureFailed=true;return;}
            if(reader->recordCount()!=raw.groups.size()||!decoder.finish(reader)||!decoder.sourceCorePresent()
                ||raw.handle!=parsed.handle||raw.parentHandle!=parsed.parentHandle||!fieldSourceEqual(parsed,*model,raw.m_version))return;
        } else if(block) {
            DRW_Block_Record parsed;DRW::internal::DxfBlockRecordDecoder decoder(parsed,reader);
            const auto* model=dynamic_cast<const DRW_Block_Record*>(resource.model.get());int code=0;
            while(buffer.position()<body.size()) {
                if(!reader->readRec(&code)||code==0||!decoder.parseCode(code,reader)){replayBudgetFailure();return;}
            }
            if(!model||!decoder.finish(raw.m_version)||raw.handle!=parsed.handle||raw.parentHandle!=parsed.parentHandle
                ||!blockRecordSourceEqual(parsed,*model,raw.m_version))return;
        } else if(dictionary) {
            struct Replay:DRW_Dictionary{using DRW_Dictionary::parseCode;};
            Replay parsed;const auto* model=dynamic_cast<const DRW_Dictionary*>(resource.model.get());
            // Copying a dictionary intentionally clears its private pending
            // key. Preserve the original callback's completeness verdict;
            // copying must not sanitize an unfinished source into proof.
            if(!model||!resource.namespaceComplete||!decode(parsed)||!parsed.hasCompleteDxfEntries()||!model->hasCompleteDxfEntries()
                ||!standardDwgModelsEqual(parsed,*model,raw.m_version,dwgObjType::DICTIONARY))return;
        } else if(xrecord) {
            struct Replay:DRW_XRecord{using DRW_XRecord::parseCode;};
            Replay parsed;const auto* model=dynamic_cast<const DRW_XRecord*>(resource.model.get());
            if(!model||!decode(parsed)||!parsed.hasExactDxfCoordinateTuples()
                ||!standardDwgModelsEqual(parsed,*model,raw.m_version,dwgObjType::XRECORD))return;
        } else if(dataLink) {
            struct Replay:DRW_DataLink{using DRW_DataLink::parseCode;};
            Replay parsed;const auto* model=dynamic_cast<const DRW_DataLink*>(resource.model.get());
            if(!model||!decode(parsed)||!dataLinkSourceEqual(parsed,*model,raw.m_version))return;
        } else if(layer) {
            struct Replay:DRW_Layer{using DRW_Layer::parseCode;using DRW_Layer::validateDxf;};Replay parsed;
            const auto* model=dynamic_cast<const DRW_Layer*>(resource.model.get());
            if(!model||!decode(parsed)||!parsed.validateDxf()||!layerSourceEqual(parsed,*model,raw.m_version))return;
        } else if(appid) {
            struct Replay:DRW_AppId{using DRW_AppId::parseCode;using DRW_AppId::validateDxf;};Replay parsed;
            const auto* model=dynamic_cast<const DRW_AppId*>(resource.model.get());
            if(!model||!decode(parsed)||!parsed.validateDxf()||parsed.unknown71!=model->unknown71||!standardDwgCommonEqual(parsed,*model,raw.m_version)||!parsed.sameDwgNameSource(*model))return;
        } else if(text) {
            struct Replay:DRW_Textstyle{using DRW_Textstyle::parseCode;using DRW_Textstyle::validateDxf;};
            Replay parsed;const auto* model=dynamic_cast<const DRW_Textstyle*>(resource.model.get());
            if(!model || !decode(parsed) || !parsed.validateDxf() || !textStyleSourceEqual(parsed,*model,raw.m_version))return;
        } else if(line) {
            struct Replay:DRW_LType{using DRW_LType::parseCode;using DRW_LType::update;using DRW_LType::validateDxf;};
            Replay parsed;const auto* model=dynamic_cast<const DRW_LType*>(resource.model.get());
            if(!model || !decode(parsed) || !parsed.update() || !parsed.validateDxf() || !lineTypeSourceEqual(parsed,*model,raw.m_version))return;
        } else if(style) {
            const auto* model=dynamic_cast<const DRW_TableStyle*>(resource.model.get());
            dx_standard_output::Probe<DRW_TableStyle> parsed;
            if(!model || !decode(parsed) || !resource.namespaceComplete || !parsed.finalizeDxfNestedStyles()
                || !tableStyleSourceEqual(parsed,*model,raw.m_version))return;
            nameKeys.reserve(parsed.m_rowStyles.size());
            for(const auto& row:parsed.m_rowStyles) {
                UTF8STRING key;
                if(row.m_textStyleName.empty() || row.m_textStyleName.find('\0')!=UTF8STRING::npos
                    || !dx_symbol_output::nameKey(row.m_textStyleName,key))invalidName=true;
                nameKeys.push_back(std::move(key));
            }
        } else {
            const auto* model=dynamic_cast<const DRW_CellStyleMap*>(resource.model.get());
            dx_standard_output::Probe<DRW_CellStyleMap> parsed;
            if(!model || !decode(parsed) || !parsed.finalizeDxf() || !model->finalizeDxf()
                || !retainedCellStyleMapsEqual(parsed,*model,true,true)
                || !standardDwgCommonEqual(parsed,*model,raw.m_version))return;
        }
        if(block){if(!blockRecordSourceReferences(raw,references))return;}
        else if(dictionary||xrecord){if(!spineSourceReferences(raw,dictionary,references))return;}
        else if(field || dataLink){if(!auxiliarySourceReferences(raw,field,references))return;}
        else if(layer||appid){if(!namespaceSourceReferences(raw,layer,references))return;}
        else if(text || line) {if(!symbolSourceReferences(raw,line,references))return;}
        else if (!tableResourceSourceReferences(raw,style,references)) return;
        // This legacy replay is reserved for the default-plot observer. Do
        // not set the general resource-match or reference flags.
        if(legacyLayer){resource.legacyPlotLayerRawTypedMatched=true;return;}
        if(legacyRoot&&raw.m_version==DRW::AC1018){resource.legacyPlotRootRawTypedMatched=true;return;}
        if(style && std::count_if(references.begin(),references.end(),[](const auto& ref){return ref.kind==dx_tableResourceRole::TextStyleName;})
            !=static_cast<std::ptrdiff_t>(nameKeys.size()))return;
        resource.references=std::move(references);
        resource.referenceNameKeys=std::move(nameKeys);resource.invalidTextStyleName=invalidName;
        resource.rawTypedMismatch=false;resource.rawTypedMatched=true;
    } catch (...) {source.resourceProofCaptureFailed=true;}
}

bool dx_iface::wantsDxfTableSource() const {
    return tableSourceCaptureOpen();
}

void dx_iface::captureTableInput(const DRW_Table& value,const DRW_RawDxfObject* raw,bool typed) noexcept {
    if(!cData||m_tableSourceReadData!=cData||cData->sourceFormat!=dx_source_format::DXF)return;
    auto& s=cData->m_tableDxfSource;using Input=dx_data::TableDxfSourceCapture::TableInput;
    if(s.tableInputCaptureFailed)return;
    const auto incomplete=[&](){s.tableInputIncomplete=true;};
    const auto failed=[&](){s.tableInputCaptureFailed=true;};
    if(!tableSourceCaptureOpen()){incomplete();return;}
    try {
        dxfRW::DxfTableSourceView view;
        const bool published=s.entitiesReadInput&&s.entitiesReadInput->getDxfTableSourceView(view);
        if(typed&&!published) {
            if(s.tableInputUnavailable>=s.maxTableInputRecords)failed();else ++s.tableInputUnavailable;
            return;
        }
        if(!published||view.phase!=(typed?dxfRW::DxfTableSourceView::Phase::Typed:dxfRW::DxfTableSourceView::Phase::Source)
            ||view.model!=&value||!view.source||(!typed&&view.source!=raw)||!value.handle||value.eType!=DRW::TABLE
            ||typeid(value)!=typeid(DRW_Table)||!concreteEntitiesBodyChildren(value)||!currentBlock
            ||view.inBlock!=(currentBlock!=cData->mBlock)||view.source->handle!=value.handle||view.source->parentHandle!=value.parentHandle
            ||!asciiIdentifierEquals(view.source->name,"ACAD_TABLE")){incomplete();return;}
        std::shared_ptr<const Input> original;
        std::shared_ptr<const dx_data::TableDxfSourceCapture::EntitiesReadContext> context;
        if(typed) {
            const auto at=s.tableInputs.find(value.handle);const auto pending=s.tablePendingInputs.find(value.handle);
            if(at==s.tableInputs.end()||pending==s.tablePendingInputs.end()||pending->second.model!=&value||pending->second.raw!=view.source
                ||s.tableTypedInputs.count(value.handle)){incomplete();return;}
            original=at->second;context=original->context;
        } else {
            if(s.tableInputs.count(value.handle)||s.tablePendingInputs.count(value.handle)){incomplete();return;}
            const auto at=s.blockSources.find(s.blockSourceActive);
            if(view.inBlock&&at!=s.blockSources.end())context=at->second.context;
            else if(!view.inBlock)context=s.entitiesPending.context;
        }
        dxfRW::DxfReadContext live;
        if(!s.entitiesReadInput->getDxfReadContext(live)||live.sourceVersion!=view.source->m_version
            ||live.sourceVersion<DRW::AC1021||live.sourceVersion>DRW::AC1032||live.binary==view.source->hasRawValues
            ||live.codecCodePage.size()>128u){incomplete();return;}
        const auto matches=[&](const auto& c){return c&&c->captured&&std::tie(c->sourceVersion,c->codecVersion,c->codecCodePage,c->declaration,c->hasDeclaration,c->compatibilityProfile,c->textEncoding,c->codePagePolicy,c->applyExtrusion,c->binary)
            ==std::tie(live.sourceVersion,live.codecVersion,live.codecCodePage,live.declaration,live.hasDeclaration,live.compatibilityProfile,live.textEncoding,live.codePagePolicy,live.applyExtrusion,live.binary);};
        if(context&&!matches(context)){incomplete();return;}
        std::size_t modelBytes=0u,rawBytes=0u,bytes=sizeof(Input)+64u*sizeof(void*),work=0u;
        std::size_t linked=value.attlist.size();
        if(!addAssociativeRetainedBytes(value.seqEndEntity?1u:0u,linked)
            ||!estimateTypedEntityRetainedBytes(value,sizeof(DRW_Table),modelBytes)
            ||(!typed&&!estimateRawDxfObjectBytes(*view.source,rawBytes))
            ||!addAssociativeSlotBytes(modelBytes,3u,bytes)||!addAssociativeSlotBytes(rawBytes,3u,bytes)
            ||!addAssociativeSlotBytes(linked,sizeof(dxfCompound::SourceState),bytes)){failed();return;}
        using Context=dx_data::TableDxfSourceCapture::EntitiesReadContext;
        if(!context&&(!addAssociativeRetainedBytes(sizeof(Context)+8u*sizeof(void*),bytes)
            ||!addAssociativeRetainedBytes(live.codecCodePage.size(),bytes)||!addAssociativeRetainedBytes(live.declaration.size(),bytes))){failed();return;}
        work=bytes;
        if(!addAssociativeSlotBytes(linked,64u,work)||s.tableInputRecords>=s.maxTableInputRecords
            ||s.tableInputBytes>s.maxTableInputBytes||bytes>s.maxTableInputBytes-s.tableInputBytes
            ||s.tableInputWork>s.maxTableInputWork||work>s.maxTableInputWork-s.tableInputWork){failed();return;}
        ++s.tableInputRecords;s.tableInputBytes+=bytes;s.tableInputWork+=work;
        if(!context){Context c;c.sourceVersion=live.sourceVersion;c.codecVersion=live.codecVersion;c.codecCodePage=live.codecCodePage;c.declaration=live.declaration;
            c.hasDeclaration=live.hasDeclaration;c.compatibilityProfile=live.compatibilityProfile;c.textEncoding=live.textEncoding;c.codePagePolicy=live.codePagePolicy;
            c.applyExtrusion=live.applyExtrusion;c.binary=live.binary;c.captured=true;context=std::make_shared<const Context>(std::move(c));}
        Input input;input.container=cData;input.generation=s.generation;input.containerId=cData->m_entitiesContainerIdentity.value;
        input.inBlock=view.inBlock;input.block=view.inBlock?currentBlock->handle:0u;input.typed=typed;input.context=std::move(context);input.source=original;
        if(view.inBlock) {
            const auto at=s.blockSources.find(input.block);
            if(at!=s.blockSources.end()){const auto& b=at->second;input.blockPhysical=b.children;input.blockDelivery=b.delivery;input.membership=b.membership;
                input.blockBegin=b.original;input.blockEffective=b.effective;input.blockEnd=b.footer;
                input.scope=b.delivery?b.delivery->scopeId:0u;input.event=b.deliveryNext;}
        } else {input.scope=s.entitiesPending.scope;input.event=s.entitiesPending.next;input.section=s.entitiesPending.section;}
        input.state=dxfTable::Decoder::observe(value);input.linked.reserve(linked);
        for(const auto& child:value.attlist){if(!child){incomplete();return;}input.linked.push_back(dxfCompound::Decoder::observe(*child));}
        if(value.seqEndEntity)input.linked.push_back(dxfCompound::Decoder::observe(*value.seqEndEntity));
        input.model=std::make_shared<const DRW_Table>(value);
        input.raw=typed?original->raw:std::make_shared<const DRW_RawDxfObject>(*view.source);
        auto owner=std::make_shared<const Input>(std::move(input));
        if(typed) {
            s.tableTypedOwners.emplace(value.handle,owner);s.tableTypedInputs.emplace(value.handle,std::move(owner));s.tablePendingInputs.erase(value.handle);
        } else {
            s.tableInputOwners.emplace(value.handle,owner);s.tableInputs.emplace(value.handle,std::move(owner));
            s.tablePendingInputs.emplace(value.handle,dx_data::TableDxfSourceCapture::TablePendingInput{&value,view.source});
        }
    }catch(...){failed();}
}

dx_iface::TableInputReport dx_iface::tableInputReport(const dx_data& data) noexcept {
    using S=TableInputState;TableInputReport r;const auto& s=data.m_tableDxfSource;
    r.sources=s.tableInputs.size();r.typed=s.tableTypedInputs.size();r.unavailable=s.tableInputUnavailable;
    r.records=s.tableInputRecords;r.bytes=s.tableInputBytes;r.work=s.tableInputWork;
    if(!s.generation)return r;
    if(!s.closed){r.state=S::Reading;return r;}
    if(!s.successful){r.state=S::ImportFailed;return r;}
    if(s.reader||s.generation!=1u||s.generation!=data.importGeneration||data.sourceFormat!=dx_source_format::DXF||s.version!=data.sourceVersion
        ||s.version!=data.dxfReadOutcome.sourceVersion||!data.dxfReadOutcome.operationSucceeded||data.dxfReadOutcome.readThrew
        ||!data.dxfReadOutcome.readReturned||data.dxfReadOutcome.error!=DRW::BAD_NONE||s.contextFailed){r.state=S::ContextMismatch;return r;}
    if(s.tableInputCaptureFailed||s.failed){r.state=S::CaptureFailed;return r;}
    if(s.tableInputOwners.size()!=s.tableInputs.size()||s.tableTypedOwners.size()!=s.tableTypedInputs.size()){r.state=S::ContextMismatch;return r;}
    const auto same=[](const auto& a,const auto& b){return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
    bool clean=true,matched=!s.tableInputIncomplete&&s.tablePendingInputs.empty()&&!r.unavailable;
    const auto valid=[&](const auto& p,std::uint32_t id,bool typed){return p&&p->container==&data&&p->generation==s.generation&&p->containerId==data.m_entitiesContainerIdentity.value
        &&p->typed==typed&&p->model&&p->raw&&p->context&&p->context->captured&&p->model->handle==id&&p->raw->handle==id
        &&p->model->parentHandle==p->raw->parentHandle&&p->raw->m_version==s.version&&p->context->sourceVersion==s.version
        &&p->context->binary!=p->raw->hasRawValues&&p->linked.size()==p->model->attlist.size()+(p->model->seqEndEntity?1u:0u);};
    for(const auto& item:s.tableInputs) {
        const auto& p=item.second;const auto own=s.tableInputOwners.find(item.first);
        if(own==s.tableInputOwners.end()||!same(p,own->second)||!valid(p,item.first,false)||p->source){r.state=S::ContextMismatch;return r;}
        if(p->inBlock&&p->blockPhysical) {
            const auto at=s.blockSources.find(p->block);
            if(at==s.blockSources.end()||!same(p->blockPhysical,at->second.children)||!same(p->blockDelivery,at->second.delivery)||!same(p->membership,at->second.membership)
                ||!same(p->blockBegin,at->second.original)||!same(p->blockEffective,at->second.effective)||!same(p->blockEnd,at->second.footer)
                ||!same(p->context,at->second.context)) {r.state=S::ContextMismatch;return r;}
        } else if(!p->inBlock&&p->scope) {
            // A failed optional delivery capture is missing enclosure evidence,
            // not a substituted owner. Keep the original observations but do
            // not qualify the incomplete scope or invent a context mismatch.
            if(p->section>=s.entitiesDeliveries.size())matched=false;
            else if(!same(p->context,s.entitiesDeliveries[p->section].context)) {r.state=S::ContextMismatch;return r;}
        }
        clean=clean&&p->state.hasNoPendingXdata();for(const auto& state:p->linked)clean=clean&&state.hasNoPendingXdata();
        const auto typed=s.tableTypedInputs.find(item.first);
        if(typed==s.tableTypedInputs.end()){matched=false;continue;}
        const auto& t=typed->second;const auto o=s.tableTypedOwners.find(item.first);
        if(o==s.tableTypedOwners.end()||!same(t,o->second)||!valid(t,item.first,true)||!same(t->source,p)||!same(t->raw,p->raw)||!same(t->context,p->context)
            ||t->inBlock!=p->inBlock||t->block!=p->block||!same(t->blockPhysical,p->blockPhysical)||!same(t->blockDelivery,p->blockDelivery)||!same(t->membership,p->membership)
            ||!same(t->blockBegin,p->blockBegin)||!same(t->blockEffective,p->blockEffective)||!same(t->blockEnd,p->blockEnd)
            ||t->scope!=p->scope||t->section!=p->section||(p->scope&&t->event!=p->event+1u)){r.state=S::ContextMismatch;return r;}
        if(!(t->state==p->state)||t->linked!=p->linked)matched=false;else ++r.paired;
    }
    if(s.tableTypedInputs.size()!=r.paired)matched=false;
    if(s.tableInputs.empty()){r.state=matched?S::NoInputs:S::Unqualified;return r;}
    r.cleanStates=clean;r.originalPairsMatched=matched&&r.paired==r.sources;
    r.state=r.originalPairsMatched?S::OriginalPairsReady:S::Unqualified;return r;
}

bool dx_iface::chargeTableBody(dx_data& data,std::size_t bytes,std::size_t work,std::size_t records) noexcept {
    auto& s=data.m_tableDxfSource;
    if(s.tableBodyRecords>s.maxTableBodyRecords||records>s.maxTableBodyRecords-s.tableBodyRecords
        ||s.tableBodyBytes>s.maxTableBodyBytes||bytes>s.maxTableBodyBytes-s.tableBodyBytes
        ||s.tableBodyWork>s.maxTableBodyWork||work>s.maxTableBodyWork-s.tableBodyWork){s.tableBodyCaptureFailed=true;return false;}
    s.tableBodyRecords+=records;s.tableBodyBytes+=bytes;s.tableBodyWork+=work;return true;
}

bool dx_iface::sameTableBodyModel(const DRW_Table& a,const DRW_Table& b,DRW::Version version) noexcept {
    const auto equal=[&](const DRW_Variant& x,const DRW_Variant& y){return standardDwgVariantEqual(x,y,version);};
    return dxfTable::Decoder::sameModel(a,b,equal);
}

bool dx_iface::sameDwgTableModel(const DRW_Table& a,const DRW_Table& b) noexcept {
    return DwgTableModelAc1018Candidate::sameModel(a,b);
}

void dx_iface::finishTableBodies(dx_data& data) noexcept {
    auto& s=data.m_tableDxfSource;
    if(tableInputReport(data).state!=TableInputState::OriginalPairsReady)return;
    try {
        const bool entitiesReady=entitiesDeliveryReport(data).state==EntitiesDeliveryState::ObservedTransportComplete;
        for(const auto& item:s.tableInputs) {
            if(!chargeTableBody(data,sizeof(TableBody)+32u*sizeof(void*),64u,1u))return;
            auto body=std::make_shared<TableBody>();body->source=item.second;body->typed=s.tableTypedInputs.at(item.first);
            (void)replayTableBody(data,*body,entitiesReady);
            if(s.tableBodyCaptureFailed)return;
            s.tableBodyOwners.emplace(item.first,body);s.tableBodies.emplace(item.first,std::move(body));
        }
    }catch(...){s.tableBodyCaptureFailed=true;}
}

bool dx_iface::replayTableBody(dx_data& data,TableBody& body,bool entitiesReady) {
    using State=TableBody::State;auto& s=data.m_tableDxfSource;const auto& p=*body.source;const auto& t=*body.typed;const auto& context=*p.context;
    if(context.applyExtrusion||!context.captured||context.sourceVersion!=p.raw->m_version||context.binary==p.raw->hasRawValues){body.state=State::ContextMismatch;return false;}
    const std::vector<DRW_DxfPhysicalEntitySource>* records=nullptr;
    // Only the exact original delivery pair locates the parent/linked interval.
    // The physical scalar/reference classifier remains a separate prerequisite.
    const auto pair=[&](const auto& delivery,auto sourceCallback,auto typedCallback) {
        if(!delivery||delivery->scopeId!=p.scope||p.event>=delivery->events.size()||delivery->events.size()-p.event<2u)return false;
        const auto& a=delivery->events[p.event];const auto& b=delivery->events[p.event+1u];
        if(a.dispatch!=b.dispatch||a.dispatch>=delivery->dispatches.size()||a.callback!=sourceCallback||b.callback!=typedCallback
            ||a.entityType!=static_cast<std::int32_t>(DRW::TABLE)||b.entityType!=a.entityType
            ||!a.hasValue||!b.hasValue||a.handle!=p.model->handle||b.handle!=a.handle||a.owner!=p.model->parentHandle||b.owner!=a.owner)return false;
        const auto& dispatch=delivery->dispatches[a.dispatch];
        if(dispatch.firstEvent!=p.event||dispatch.events!=2u)return false;
        body.dispatch=a.dispatch;return true;
    };
    if(p.inBlock) {
        if(!hasMatchedBlockMembership(data,p.block)||!p.membership||!p.blockPhysical
            ||!pair(p.blockDelivery,DRW_DxfBlockCallback::TableSource,DRW_DxfBlockCallback::addTable))return false;
        if(body.dispatch>=p.membership->ranges.size())return false;
        const auto range=p.membership->ranges[body.dispatch];body.first=range.first;body.next=range.next;records=&p.blockPhysical->records;
    }else {
        if(!entitiesReady||p.section>=s.entitiesDeliveries.size())return false;
        const auto& row=s.entitiesDeliveries[p.section];body.entitiesPhysical=row.physical;body.entitiesDelivery=row.delivery;
        if(!body.entitiesPhysical||!pair(row.delivery,DRW_DxfEntitiesCallback::TableSource,DRW_DxfEntitiesCallback::addTable))return false;
        const auto& a=row.delivery->events[p.event];const auto& b=row.delivery->events[p.event+1u];
        if(a.origin!=DRW_DxfEntitiesDeliveryEvent::Origin::SourceObserver||b.origin!=DRW_DxfEntitiesDeliveryEvent::Origin::Parser)return false;
        records=&row.physical->records;const auto& dispatch=row.delivery->dispatches[body.dispatch];
        const auto at=[&](std::size_t ordinal){return static_cast<std::size_t>(std::lower_bound(records->begin(),records->end(),ordinal,
            [](const auto& record,std::size_t n){return record.marker.ordinal<n;})-records->begin());};
        body.first=at(dispatch.begin.ordinal);body.next=at(dispatch.end.ordinal);
    }
    if(!records||body.first>=body.next||body.next>records->size()){body.state=State::SequenceMismatch;return false;}
    const auto n=body.next-body.first;body.failedRecord=body.first;
    if(!blockDeliveryRawMatches((*records)[body.first],*p.raw,context.binary)){body.state=State::SourceMismatch;return false;}
    if(!p.state.hasNoPendingXdata()||!t.state.hasNoPendingXdata()) {body.state=State::SourceStateMismatch;return false;}
    for(const auto& state:p.linked)if(!state.hasNoPendingXdata()){body.state=State::SourceStateMismatch;return false;}
    if(n!=1u+p.linked.size()||n!=1u+p.model->attlist.size()+(p.model->seqEndEntity?1u:0u)
        ||(n>1u&&!p.model->seqEndEntity)){body.state=State::SequenceMismatch;return false;}
    std::size_t bytes=0u,work=0u,groups=0u,rawBytes=0u,modelBytes=0u,typedBytes=0u;
    if(!estimateTypedEntityRetainedBytes(*p.model,sizeof(DRW_Table),modelBytes)||!estimateTypedEntityRetainedBytes(*t.model,sizeof(DRW_Table),typedBytes)) {
        s.tableBodyCaptureFailed=true;return false;
    }
    for(std::size_t i=body.first;i<body.next;++i) {
        const auto& record=(*records)[i];
        if(record.groups.size()!=record.spans.size()||record.groups.size()!=record.rawValues.size()){body.state=State::SourceMismatch;return false;}
        if(!addAssociativeRetainedBytes(record.groups.size(),groups)||!addAssociativeRetainedBytes(sizeof(DRW_RawDxfObject)+record.name.size(),rawBytes)
            ||!addAssociativeSlotBytes(record.groups.size(),sizeof(DRW_Variant)+sizeof(UTF8STRING)+32u,rawBytes)){s.tableBodyCaptureFailed=true;return false;}
        for(std::size_t j=0;j<record.groups.size();++j) {
            std::size_t payload=0u;
            if(!record.groups[j].estimateRetainedPayloadBytes(s.maxTableBodyBytes,payload)||!addAssociativeRetainedBytes(payload,rawBytes)
                ||!addAssociativeRetainedBytes(record.rawValues[j].size(),rawBytes)){s.tableBodyCaptureFailed=true;return false;}
        }
    }
    // A consumer can clear editable grid/content fields before its callback
    // snapshot. Bound the replay from the separately observed original counts
    // and physical group count too, not just the possibly smaller model copy.
    std::size_t replayBytes=sizeof(DRW_Table);
    if((p.state.rows>=0&&p.state.columns>=0)
        &&(!addAssociativeSlotBytes(static_cast<std::size_t>(p.state.rows),sizeof(DRW_TableRow),replayBytes)
            ||!addAssociativeSlotBytes(static_cast<std::size_t>(p.state.columns),sizeof(DRW_TableColumn),replayBytes)
            ||(p.state.rows&&static_cast<std::size_t>(p.state.columns)>(std::numeric_limits<std::size_t>::max)()/static_cast<std::size_t>(p.state.rows))
            ||!addAssociativeSlotBytes(static_cast<std::size_t>(p.state.rows)*static_cast<std::size_t>(p.state.columns),sizeof(DRW_TableCell),replayBytes))) {
        s.tableBodyCaptureFailed=true;return false;
    }
    if(!addAssociativeSlotBytes(groups,sizeof(DRW_TableCellContent)+sizeof(DRW_TableCellAttribute)+sizeof(DRW_Variant)+128u,replayBytes)
        ||!addAssociativeRetainedBytes(modelBytes,replayBytes)){s.tableBodyCaptureFailed=true;return false;}
    if(!addAssociativeSlotBytes(n,sizeof(dxfCompound::SourceState)+sizeof(dx_attdef_source::Audit),bytes)
        ||!addAssociativeSlotBytes(groups,2u*sizeof(dx_attdef_source::Span),bytes)||!addAssociativeSlotBytes(rawBytes,6u,bytes)
        ||!addAssociativeSlotBytes(replayBytes,3u,bytes)||!addAssociativeRetainedBytes(typedBytes,bytes)
        ||!addAssociativeSlotBytes(groups,128u,work)||!addAssociativeRetainedBytes(bytes,work)) {s.tableBodyCaptureFailed=true;return false;}
    if(!chargeTableBody(data,bytes,work,n))return false;
    body.linked.reserve(n-1u);body.profiles.reserve(n);body.state=State::DecodeFailed;
    const auto decode=[&](std::size_t index,auto& decoder) {
        body.failedRecord=index;const auto& physical=(*records)[index];DRW_RawDxfObject raw;raw.name=physical.name;
        raw.m_version=context.sourceVersion;raw.hasRawValues=!context.binary;
        raw.groups.reserve(physical.groups.size());raw.rawValues.reserve(physical.groups.size());
        for(std::size_t j=0;j<physical.groups.size();++j)if(!physical.spans[j].ignoredComment){raw.groups.push_back(physical.groups[j]);raw.rawValues.push_back(physical.rawValues[j]);}
        const auto member=dx_block_membership::identity(physical);raw.handle=member.self;raw.parentHandle=member.owner;
        auto profile=index==body.first?dx_table_source::audit(raw):dx_compound_source::audit(raw,nullptr,true);
        if(!dx_compound_source::restorePhysicalIndices(profile,physical)){s.tableBodyCaptureFailed=true;return false;}
        body.profiles.push_back(std::move(profile));
        std::string wire;if(!tableResourceSourceBody(raw,s.maxTableBodyBytes,wire))return false;
        dxfRW::DxfObjectsWriteView view{};view.bytes=wire;view.version=context.sourceVersion;view.binary=context.binary;
        view.codePage=context.codecCodePage;view.compatibilityProfile=context.compatibilityProfile;
        dx_standard_output::InputBuffer buffer(wire);std::istream input(&buffer);auto budget=std::make_shared<DxfReadRetainedBudget>(s.maxTableBodyBytes);
        auto reader=dx_standard_output::readerFor(input,view,budget);if(!reader)return false;
        if(reader->getSourceVersion()!=context.sourceVersion||static_cast<DRW::Version>(reader->getVersion())!=context.codecVersion
            ||reader->codePageView()!=context.codecCodePage){body.state=State::ContextMismatch;return false;}
        reader->setDxfCodePagePolicy(context.codePagePolicy);reader->setDxfTextEncoding(context.textEncoding);reader->setSemanticStringMode(true);
        reader->setRecordBudget(raw.groups.size());reader->setTypedVariantNodeBudget(raw.groups.size());
        reader->setDecodeWorkBudget(s.maxTableBodyWork-s.tableBodyWork);int code=0;bool parsed=true;
        while(buffer.position()<wire.size())if(!reader->readRec(&code)||code==0||!decoder.parseCode(code,reader)){parsed=false;break;}
        if(!chargeTableBody(data,0u,reader->decodeWorkCount()))return false;
        if(budget->exceeded()||reader->recordBudgetExceeded()||reader->tokenByteBudgetExceeded()||reader->inputByteBudgetExceeded()
            ||reader->decodeWorkBudgetExceeded()||reader->typedVariantNodeBudgetExceeded()){s.tableBodyCaptureFailed=true;return false;}
        return parsed&&reader->recordCount()==raw.groups.size();
    };
    DRW_Table parsed;dxfTable::Decoder root(parsed);if(!decode(body.first,root))return false;
    for(std::size_t i=body.first+1u;i<body.next;++i) {
        const bool footer=i+1u==body.next;const auto& physical=(*records)[i];
        if(!dx_block_membership::equal(physical.name,footer?"SEQEND":"ATTRIB")){body.state=State::SequenceMismatch;return false;}
        if(footer) {parsed.seqEndEntity=std::make_shared<DRW_SeqEnd>();dxfCompound::Decoder decoder(*parsed.seqEndEntity);
          if (!decode(i, decoder) || !decoder.finish())
            return false;
          body.linked.push_back(
              dxfCompound::Decoder::observe(*parsed.seqEndEntity));
        }else {auto attribute=std::make_shared<DRW_Attrib>();dxfCompound::Decoder decoder(*attribute);
          if (!decode(i, decoder) || !decoder.finish())
            return false;
          body.linked.push_back(dxfCompound::Decoder::observe(*attribute));
          parsed.attlist.push_back(std::move(attribute));
        }
    }
    root.finish();body.replay=dxfTable::Decoder::observe(parsed);
    if(!body.replay.hasNoPendingXdata()||!(body.replay==p.state)||!(body.replay==t.state)||body.linked!=p.linked||body.linked!=t.linked) {
        body.state=State::SourceStateMismatch;return false;
    }
    body.sourceMatched=sameTableBodyModel(parsed,*p.model,context.sourceVersion);body.typedMatched=sameTableBodyModel(parsed,*t.model,context.sourceVersion);
    body.semanticComplete=parsed.m_hasSemanticContent&&parsed.m_semanticContentComplete;
    body.profilesMatched=body.profiles.size()==n&&std::all_of(body.profiles.begin(),body.profiles.end(),[](const auto& a){return a.complete();});
    body.state=body.sourceMatched&&body.typedMatched?State::Matched:State::ModelMismatch;return body.state==State::Matched;
}

dx_iface::TableBodyReport dx_iface::tableBodyReport(const dx_data& data) noexcept {
    using S=TableBodyState;TableBodyReport r;const auto& s=data.m_tableDxfSource;const auto inputs=tableInputReport(data);
    r.selected=s.tableInputs.size();r.records=s.tableBodyRecords;r.bytes=s.tableBodyBytes;r.work=s.tableBodyWork;
    switch(inputs.state) {
    case TableInputState::NotCaptured:return r;
    case TableInputState::Reading:r.state=S::Reading;return r;
    case TableInputState::ImportFailed:r.state=S::ImportFailed;return r;
    case TableInputState::ContextMismatch:r.state=S::ContextMismatch;return r;
    case TableInputState::CaptureFailed:r.state=S::CaptureFailed;return r;
    case TableInputState::NoInputs:r.state=S::NoInputs;return r;
    case TableInputState::Unqualified:r.state=S::Unqualified;return r;
    case TableInputState::OriginalPairsReady:break;
    }
    if(s.tableBodyCaptureFailed){r.state=S::CaptureFailed;return r;}
    if(s.tableBodies.size()!=s.tableBodyOwners.size()){r.state=S::ContextMismatch;return r;}
    const bool entitiesReady=entitiesDeliveryReport(data).state==EntitiesDeliveryState::ObservedTransportComplete;
    const auto same=[](const auto& a,const auto& b){return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
    for(const auto& item:s.tableBodies) {
        const auto own=s.tableBodyOwners.find(item.first);const auto source=s.tableInputs.find(item.first),typed=s.tableTypedInputs.find(item.first);const auto& b=item.second;
        if(!b||own==s.tableBodyOwners.end()||source==s.tableInputs.end()||typed==s.tableTypedInputs.end()||!same(b,own->second)
            ||!same(b->source,source->second)||!same(b->typed,typed->second)){r.state=S::ContextMismatch;return r;}
        if(!b->source->inBlock&&b->entitiesPhysical) {
            const auto section=b->source->section;
            if(section>=s.entitiesDeliveries.size()||!same(b->entitiesPhysical,s.entitiesDeliveries[section].physical)
                ||!same(b->entitiesDelivery,s.entitiesDeliveries[section].delivery)){r.state=S::ContextMismatch;return r;}
        }
        if(b->state==TableBody::State::Matched&&b->sourceMatched&&b->typedMatched) {
            if(b->source->inBlock?!hasMatchedBlockMembership(data,b->source->block)
                :!entitiesReady)continue;
            ++r.matched;if(b->semanticComplete)++r.semanticComplete;
        }
    }
    r.modeledMatched=inputs.cleanStates&&r.selected&&r.matched==r.selected;
    r.profilesMatched=r.modeledMatched&&std::all_of(s.tableBodies.begin(),s.tableBodies.end(),[](const auto& p){return p.second->profilesMatched;});
    r.state=r.modeledMatched?S::ModeledMatched:S::Unqualified;return r;
}

bool dx_iface::hasMatchedTableSource(const dx_data& data,const std::shared_ptr<const TableBody>& body) noexcept {
    const auto& s=data.m_tableDxfSource;
    if(!body||!body->source||!body->typed||body->state!=TableBody::State::Matched||!body->sourceMatched||!body->typedMatched||!body->profilesMatched
        ||!s.closed||!s.successful||s.tableBodyCaptureFailed||s.tableInputCaptureFailed||s.tableInputIncomplete||s.failed||s.contextFailed
        ||s.reader||s.entitiesReadInput||data.sourceFormat!=dx_source_format::DXF||s.generation!=1u||s.generation!=data.importGeneration
        ||s.version!=data.sourceVersion||!data.dxfReadOutcome.operationSucceeded||data.dxfReadOutcome.readThrew||!data.dxfReadOutcome.readReturned
        ||data.dxfReadOutcome.error!=DRW::BAD_NONE)return false;
    const auto same=[](const auto& a,const auto& b){return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
    const auto& p=*body->source;if(p.container!=&data||p.containerId!=data.m_entitiesContainerIdentity.value||p.generation!=s.generation||!p.model)return false;
    const auto id=p.model->handle;const auto b=s.tableBodies.find(id),o=s.tableBodyOwners.find(id);
    const auto input=s.tableInputs.find(id),inputOwner=s.tableInputOwners.find(id),typed=s.tableTypedInputs.find(id),typedOwner=s.tableTypedOwners.find(id);
    if(b==s.tableBodies.end()||o==s.tableBodyOwners.end()||input==s.tableInputs.end()||inputOwner==s.tableInputOwners.end()||typed==s.tableTypedInputs.end()||typedOwner==s.tableTypedOwners.end()
        ||!same(body,b->second)||!same(body,o->second)||!same(body->source,input->second)||!same(body->source,inputOwner->second)
        ||!same(body->typed,typed->second)||!same(body->typed,typedOwner->second)||!same(body->typed->source,body->source))return false;
    if(p.inBlock) {
        const auto block=s.blockSources.find(p.block);
        return block!=s.blockSources.end()&&hasMatchedBlockMembership(data,p.block)&&same(p.blockPhysical,block->second.children)
            &&same(p.blockDelivery,block->second.delivery)&&same(p.membership,block->second.membership)&&same(p.context,block->second.context)
            &&same(p.blockBegin,block->second.original)&&same(p.blockEffective,block->second.effective)&&same(p.blockEnd,block->second.footer);
    }
    return p.section<s.entitiesDeliveries.size()&&same(body->entitiesPhysical,s.entitiesDeliveries[p.section].physical)
        &&same(body->entitiesDelivery,s.entitiesDeliveries[p.section].delivery)&&same(p.context,s.entitiesDeliveries[p.section].context);
}

namespace {
dx_tableResourceFamily resourceOriginFamily(dxfRW::DxfResourceSourceView::Kind kind) {
    using K=dxfRW::DxfResourceSourceView::Kind;using F=dx_tableResourceFamily;
    switch(kind){case K::TableStyle:return F::TableStyle;case K::Field:return F::Field;
    case K::XRecord:return F::XRecord;case K::DataLink:return F::DataLink;
    case K::TextStyle:return F::TextStyle;case K::LineType:return F::LineType;case K::Layer:return F::Layer;case K::AppId:return F::AppId;default:return F::Entity;}
}
bool resourceOriginName(dxfRW::DxfResourceSourceView::Kind kind,std::string_view name) {
    using K=dxfRW::DxfResourceSourceView::Kind;
    switch(kind){case K::TableStyle:return asciiIdentifierEquals(name,"TABLESTYLE");
    case K::Field:return asciiIdentifierEquals(name,"FIELD")||asciiIdentifierEquals(name,"ACDBFIELD")||asciiIdentifierEquals(name,"ACAD_FIELD");
    case K::XRecord:return asciiIdentifierEquals(name,"XRECORD");case K::DataLink:return asciiIdentifierEquals(name,"DATALINK");
    case K::TextStyle:return asciiIdentifierEquals(name,"STYLE");case K::LineType:return asciiIdentifierEquals(name,"LTYPE");
    case K::Layer:return asciiIdentifierEquals(name,"LAYER");case K::AppId:return asciiIdentifierEquals(name,"APPID");default:return false;}
}
bool resourceOriginEqual(const DRW_TableEntry& a,const DRW_TableEntry& b,DRW::Version version,dxfRW::DxfResourceSourceView::Kind kind) {
    using K=dxfRW::DxfResourceSourceView::Kind;
    switch(kind) {
    case K::TableStyle:{const auto* x=dynamic_cast<const DRW_TableStyle*>(&a);const auto* y=dynamic_cast<const DRW_TableStyle*>(&b);return x&&y&&tableStyleSourceEqual(*x,*y,version);}
    case K::Field:{const auto* x=dynamic_cast<const DRW_Field*>(&a);const auto* y=dynamic_cast<const DRW_Field*>(&b);return x&&y&&fieldSourceEqual(*x,*y,version);}
    case K::XRecord:return dynamic_cast<const DRW_XRecord*>(&a)&&dynamic_cast<const DRW_XRecord*>(&b)&&standardDwgModelsEqual(a,b,version,dwgObjType::XRECORD);
    case K::DataLink:{const auto* x=dynamic_cast<const DRW_DataLink*>(&a);const auto* y=dynamic_cast<const DRW_DataLink*>(&b);return x&&y&&dataLinkSourceEqual(*x,*y,version);}
    case K::TextStyle:{const auto* x=dynamic_cast<const DRW_Textstyle*>(&a);const auto* y=dynamic_cast<const DRW_Textstyle*>(&b);return x&&y&&textStyleSourceEqual(*x,*y,version);}
    case K::LineType:{const auto* x=dynamic_cast<const DRW_LType*>(&a);const auto* y=dynamic_cast<const DRW_LType*>(&b);return x&&y&&lineTypeSourceEqual(*x,*y,version);}
    case K::Layer:{const auto* x=dynamic_cast<const DRW_Layer*>(&a);const auto* y=dynamic_cast<const DRW_Layer*>(&b);return x&&y&&layerSourceEqual(*x,*y,version);}
    case K::AppId:{const auto* x=dynamic_cast<const DRW_AppId*>(&a);const auto* y=dynamic_cast<const DRW_AppId*>(&b);return x&&y&&x->unknown71==y->unknown71&&x->sameDwgNameSource(*y)&&standardDwgCommonEqual(a,b,version);}
    default:return false;
    }
}
std::shared_ptr<const DRW_TableEntry> symbolOriginSnapshot(const DRW_TableEntry& value,dxfRW::DxfResourceSourceView::Kind kind) {
    using K=dxfRW::DxfResourceSourceView::Kind;
    switch(kind) {
    case K::TextStyle:{const auto* p=dynamic_cast<const DRW_Textstyle*>(&value);return p?std::make_shared<const DRW_Textstyle>(*p):nullptr;}
    case K::LineType:{const auto* p=dynamic_cast<const DRW_LType*>(&value);return p?std::make_shared<const DRW_LType>(*p):nullptr;}
    case K::Layer:{const auto* p=dynamic_cast<const DRW_Layer*>(&value);return p?std::make_shared<const DRW_Layer>(*p):nullptr;}
    case K::AppId:{const auto* p=dynamic_cast<const DRW_AppId*>(&value);return p?std::make_shared<const DRW_AppId>(*p):nullptr;}
    default:return nullptr;
    }
}
}

void dx_iface::observeResourceOrigin(const DRW_TableEntry* model,const DRW_RawDxfObject* raw) noexcept {
  if (!tableSourceCaptureOpen())
    return;
  auto &s = cData->m_tableDxfSource;
  if (s.resourceOriginCaptureFailed)
    return;
  using V = dxfRW::DxfResourceSourceView;
  using Input = dx_data::TableDxfSourceCapture::ResourceOriginInput;
  using Pending = dx_data::TableDxfSourceCapture::ResourceOriginPending;
  using Context = dx_data::TableDxfSourceCapture::EntitiesReadContext;
  const auto fail = [&]() { s.resourceOriginCaptureFailed = true; };
  V view;
  dxfRW::DxfReadContext live;
  if (!s.entitiesReadInput ||
      !s.entitiesReadInput->getDxfResourceSourceView(view))
    return;
  if (view.kind > dxfRW::DxfResourceSourceView::Kind::AppId)
    return;
  if (!s.entitiesReadInput->getDxfReadContext(live) ||
      (!((live.sourceVersion==DRW::AC1015 || (live.sourceVersion==DRW::AC1018 && legacyPlotAc1018Enabled())) && view.kind==V::Kind::Layer)
       && (live.sourceVersion < DRW::AC1021 || live.sourceVersion > DRW::AC1032)))
    return;
  if((live.sourceVersion==DRW::AC1015 || live.sourceVersion==DRW::AC1018) && (!view.source || !view.source->handle || view.source->handle==DRW::NoHandle
      ||view.source->parentHandle!=2u ||view.source->groups.size()!=11u))return;
  const bool symbol = view.kind >= V::Kind::TextStyle;
  const bool first = symbol ? (model && raw) : (model && !raw);
  const auto phase = model && raw ? V::Phase::Source
                     : model      ? V::Phase::Typed
                                  : V::Phase::Raw;
  if (!view.model || !view.source || !view.model->handle ||
      view.source->handle != view.model->handle ||
      view.source->parentHandle != view.model->parentHandle ||
      view.source->m_version != live.sourceVersion ||
      view.source->hasRawValues == live.binary ||
      !resourceOriginName(view.kind, view.source->name) ||
      view.phase != phase || (model && view.model != model) ||
      (raw && view.source != raw) || (symbol && phase == V::Phase::Raw) ||
      (!symbol && phase == V::Phase::Source)) {
    fail();
    return;
  }
    if(!view.typedAvailable) {
        if(s.resourceOriginRecords>s.maxResourceOriginRecords||s.resourceOriginRawOnly>=s.maxResourceOriginRecords-s.resourceOriginRecords
            ||s.resourceOriginWork>=s.maxResourceOriginWork){fail();return;}
        ++s.resourceOriginRawOnly;++s.resourceOriginWork;return;
    }
    const auto resource=s.resources.find(view.model->handle);
    if(resource==s.resources.end()||resource->second.family!=resourceOriginFamily(view.kind)
        ||(first?(symbol?!resource->second.raw:!resource->second.model):(!resource->second.raw||!resource->second.model))){fail();return;}
    const auto& row=resource->second;const auto same=[](const auto& a,const auto& b){return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
    const auto state=std::make_pair(view.originalPendingXdata,view.originalCoordinateMask);
    try {
        if(first) {
            if(s.resourceOriginInputs.count(model->handle)||s.resourceOriginPending.count(model->handle)||s.resourceOriginRawOnly>s.maxResourceOriginRecords
                ||s.resourceOriginRecords>=s.maxResourceOriginRecords-s.resourceOriginRawOnly
                ||live.codecCodePage.size()>128u){fail();return;}
            std::size_t bytes=sizeof(Input)+sizeof(Pending)+sizeof(dx_data::TableDxfSourceCapture::ResourceOriginAudit)+sizeof(Context)+64u*sizeof(void*);
            std::size_t modelBytes=0u,items=0u;
            if(symbol&&(!estimateTableResourceBytes(row.family,*model,modelBytes,items)||!addAssociativeSlotBytes(modelBytes,3u,bytes))){fail();return;}
            if(!addAssociativeRetainedBytes(live.codecCodePage.size(),bytes)||!addAssociativeRetainedBytes(live.declaration.size(),bytes)
                ||s.resourceOriginBytes>s.maxResourceOriginBytes||bytes>s.maxResourceOriginBytes-s.resourceOriginBytes
                ||s.resourceOriginWork>s.maxResourceOriginWork||bytes>s.maxResourceOriginWork-s.resourceOriginWork){fail();return;}
            s.resourceOriginBytes+=bytes;s.resourceOriginWork+=bytes;++s.resourceOriginRecords;
            auto context=std::make_shared<Context>();context->sourceVersion=live.sourceVersion;context->codecVersion=live.codecVersion;
            context->codecCodePage=live.codecCodePage;context->declaration=live.declaration;context->hasDeclaration=live.hasDeclaration;
            context->compatibilityProfile=live.compatibilityProfile;context->textEncoding=live.textEncoding;context->codePagePolicy=live.codePagePolicy;
            context->binary=live.binary;context->applyExtrusion=live.applyExtrusion;context->captured=true;
            Pending pending;auto& in=pending.input;in.container=cData;in.generation=s.generation;in.containerId=cData->m_entitiesContainerIdentity.value;
            in.kind=view.kind;in.state=state;in.payloadComplete=view.originalPayloadComplete;in.context=std::move(context);in.model=row.model;in.raw=row.raw;
            in.sourceModel=symbol?symbolOriginSnapshot(*model,view.kind):row.model;if(!in.sourceModel){fail();return;}
            in.paired=DRW::internal::DxfBlockRecordDecoder::observeCommonState(*model)==state;
            pending.model=view.model;pending.raw=view.source;s.resourceOriginPending.emplace(model->handle,std::move(pending));return;
        }
        const auto id=view.model->handle;const auto found=s.resourceOriginPending.find(id);if(found==s.resourceOriginPending.end()){fail();return;}
        auto& pending=found->second;auto& in=pending.input;const auto& context=*in.context;
        if(pending.model!=view.model||pending.raw!=view.source||in.kind!=view.kind||in.state!=state||in.payloadComplete!=view.originalPayloadComplete
            ||(in.model&&!same(in.model,row.model))||(in.raw&&!same(in.raw,row.raw))||!row.raw||!row.model||!in.sourceModel||context.sourceVersion!=live.sourceVersion||context.codecVersion!=live.codecVersion
            ||context.codecCodePage!=live.codecCodePage||context.declaration!=live.declaration||context.hasDeclaration!=live.hasDeclaration
            ||context.compatibilityProfile!=live.compatibilityProfile||context.textEncoding!=live.textEncoding||context.codePagePolicy!=live.codePagePolicy
            ||context.binary!=live.binary||context.applyExtrusion!=live.applyExtrusion){fail();return;}
        std::size_t work=0u,items=0u,rawBytes=0u;
        if(!estimateTableResourceBytes(row.family,*view.model,work,items)||!estimateRawDxfObjectBytes(*view.source,rawBytes)
            ||!addAssociativeRetainedBytes(rawBytes,work)||s.resourceOriginWork>s.maxResourceOriginWork||work>s.maxResourceOriginWork-s.resourceOriginWork){fail();return;}
        s.resourceOriginWork+=work;in.raw=row.raw;in.model=row.model;
        in.paired=in.paired&&DRW::internal::DxfBlockRecordDecoder::observeCommonState(*view.model)==state&&retainedRawDxfObjectsEqual(*row.raw,*view.source)
            &&resourceOriginEqual(*view.model,*row.model,live.sourceVersion,view.kind)&&resourceOriginEqual(*in.sourceModel,*row.model,live.sourceVersion,view.kind);
        in.index=s.resourceOriginInputOwners.size();auto input=std::make_shared<const Input>(std::move(in));
        s.resourceOriginInputs.emplace(id,input);s.resourceOriginInputOwners.push_back(std::move(input));s.resourceOriginPending.erase(found);
    }catch(...){fail();}
}

void dx_iface::finishResourceOrigins(dx_data& data) noexcept {
    auto& s=data.m_tableDxfSource;if(s.resourceOriginCaptureFailed)return;
    const bool ready=identitySourceReport(data).state==IdentitySourceState::NamespaceReady;
    const bool legacyReady=(data.sourceVersion==DRW::AC1015 || s.legacyPlotAc1018Selected)
        &&identitySourceReportInternal(data,true).state==IdentitySourceState::NamespaceReady;
    try {for(const auto& item:s.resourceOriginInputs) {
        using A=dx_data::TableDxfSourceCapture::ResourceOriginAudit;A audit;audit.input=item.second;audit.identities=s.identityAudit;audit.index=s.resourceOriginAuditOwners.size();
        audit.stateComplete=!item.second->state.first&&!item.second->state.second&&item.second->payloadComplete;
        const auto resource=s.resources.find(item.first);
        const bool legacyLayer=legacyReady&&item.second->kind==dxfRW::DxfResourceSourceView::Kind::Layer;
        audit.bodyMatched=resource!=s.resources.end()&&resource->second.rawTypedMatched&&!resource->second.rawTypedMismatch;
        audit.legacyPlotLayerBodyMatched=legacyLayer&&resource!=s.resources.end()&&resource->second.legacyPlotLayerRawTypedMatched;
        if(ready||legacyLayer) {
            const auto id=s.identityAudit->identities.find(item.first);const auto& source=*s.identityInput->source;
            if(id!=s.identityAudit->identities.end()&&id->second<source.records.size()) {
                const auto& p=source.records[id->second];
                const bool symbol=item.second->kind>=dxfRW::DxfResourceSourceView::Kind::TextStyle;
                const auto owner=s.identityAudit->identities.find(item.second->raw->parentHandle);
                const bool table=symbol&&p.kind==DRW_DxfIdentitySource::Kind::TableRecord&&p.table<source.records.size()
                    &&source.records[p.table].kind==DRW_DxfIdentitySource::Kind::TableControl&&source.records[p.table].section==p.section
                    &&asciiIdentifierEquals(source.records[p.table].tableName,p.name)&&owner!=s.identityAudit->identities.end()&&owner->second==p.table;
                if(p.section<source.sections.size()&&(symbol?(table&&source.sections[p.section].kind==DRW_DxfIdentitySource::Section::Tables):
                    (p.kind==DRW_DxfIdentitySource::Kind::Object&&source.sections[p.section].kind==DRW_DxfIdentitySource::Section::Objects))&&resourceOriginName(item.second->kind,p.name)
                    &&item.second->paired&&(legacyLayer?audit.legacyPlotLayerBodyMatched:audit.bodyMatched)&&audit.stateComplete){
                        audit.physical=id->second;
                        if(legacyLayer)audit.legacyPlotLayerOriginBound=true;else audit.originBound=true;
                    }
            }
        }
        auto saved=std::make_shared<const A>(std::move(audit));s.resourceOriginAudits.emplace(item.first,saved);s.resourceOriginAuditOwners.push_back(std::move(saved));
    }}catch(...){s.resourceOriginCaptureFailed=true;}
}

dx_iface::ResourceOriginReport dx_iface::resourceOriginReport(const dx_data& data) noexcept {
    using S=ResourceOriginState;ResourceOriginReport r;const auto& s=data.m_tableDxfSource;r.records=s.resourceOriginRecords;r.rawOnly=s.resourceOriginRawOnly;r.bytes=s.resourceOriginBytes;r.work=s.resourceOriginWork;
    if(!s.generation||data.sourceFormat!=dx_source_format::DXF)return r;
    if(!s.closed){r.state=S::Reading;return r;}if(!s.successful){r.state=S::ImportFailed;return r;}
    if(s.contextFailed||s.generation!=1u||s.generation!=data.importGeneration||s.reader||s.entitiesReadInput){r.state=S::ContextMismatch;return r;}
    // Keep the general legacy resource-origin report unchanged. Selected LAYER
    // rows are visible only through the isolated default-plot observer.
    if(data.sourceVersion==DRW::AC1015 || s.legacyPlotAc1018Selected){r=ResourceOriginReport{};r.state=S::NoOrigins;return r;}
    if(s.resourceOriginCaptureFailed||!s.resourceOriginPending.empty()||(r.records&&(s.resourceCaptureFailed||s.resourceProofCaptureFailed))){r.state=S::CaptureFailed;return r;}
    if(s.resourceOriginInputs.size()!=s.resourceOriginAudits.size()||s.resourceOriginInputOwners.size()!=s.resourceOriginInputs.size()
        ||s.resourceOriginAuditOwners.size()!=s.resourceOriginInputs.size()){r.state=S::CaptureFailed;return r;}
    const auto identity=identitySourceReport(data);if(identity.state==IdentitySourceState::ContextMismatch){r.state=S::ContextMismatch;return r;}
    const auto same=[](const auto& a,const auto& b){return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
    for(const auto& item:s.resourceOriginAudits) {
        const auto& a=item.second;const auto input=s.resourceOriginInputs.find(item.first);const auto resource=s.resources.find(item.first);
        if(!a||!a->input||input==s.resourceOriginInputs.end()||resource==s.resources.end()||!same(a->input,input->second)
            ||a->index>=s.resourceOriginAuditOwners.size()||!same(a,s.resourceOriginAuditOwners[a->index])
            ||a->input->index>=s.resourceOriginInputOwners.size()||!same(a->input,s.resourceOriginInputOwners[a->input->index])
            ||a->input->container!=&data||a->input->generation!=s.generation||a->input->containerId!=data.m_entitiesContainerIdentity.value
            ||!a->input->context||a->input->context->sourceVersion!=s.version||!same(a->input->model,resource->second.model)||!same(a->input->raw,resource->second.raw)
            ||!same(a->identities,s.identityAudit)||resource->second.family!=resourceOriginFamily(a->input->kind)
            ||(a->bodyMatched&&(!resource->second.rawTypedMatched||resource->second.rawTypedMismatch))){r.state=S::ContextMismatch;return r;}
        if (a->input->paired)
          ++r.paired;
        if (a->stateComplete)
          ++r.stateComplete;
        if (a->bodyMatched)
          ++r.bodyMatched;
        if(a->originBound&&identity.state==IdentitySourceState::NamespaceReady)++r.originsBound;
    }
    if(!r.records){r.state=S::NoOrigins;return r;}
    r.state=identity.state!=IdentitySourceState::NamespaceReady?S::SourceNotReady:
        r.paired==r.records&&r.stateComplete==r.records&&r.bodyMatched==r.records&&r.originsBound==r.records?S::OriginsBound:S::Unqualified;return r;
}

#include "../dx_plotstyle_source.h"
#include "../dx_viewucs_source.h"
#include "../dx_rendering_inputs.h"
#include "../dx_rendering_sources.h"

void dx_iface::finishTableReferences(dx_data& data) noexcept {
    using A=dx_data::TableDxfSourceCapture::TableReferenceAudit;using S=A::State;using R=A::Reason;
    using Role=dx_attdef_source::Role;using I=DRW_DxfIdentitySource;
    auto& s=data.m_tableDxfSource;if(s.tableReferenceCaptureFailed)return;
    const auto selected=[](Role role){return role==Role::TableStyle||role==Role::TableGeometryBlock||role==Role::TableCellBlock
        ||role==Role::TableCellField||role==Role::TableCellAttributeDefinition||role==Role::TableValueObject;};
    try {
        std::size_t groups=0u,candidates=s.structuralAudits.size(),bytes=sizeof(A)+32u*sizeof(void*),work=256u;
        for(const auto& item:s.tableBodies)if(!item.second||item.second->profiles.empty()
            ||!addAssociativeRetainedBytes(item.second->profiles.front().spans.size(),groups)){s.tableReferenceCaptureFailed=true;return;}
        if(!addAssociativeRetainedBytes(s.layoutAudits.size(),candidates)||!addAssociativeRetainedBytes(s.resourceOriginAudits.size(),candidates)
            ||(s.plotSourceAudit&&!addAssociativeRetainedBytes(s.plotSourceAudit->records.size(),candidates))
            ||(s.viewUcsAudit&&!addAssociativeRetainedBytes(s.viewUcsAudit->records.size(),candidates))
            ||(s.renderingSourceAudit&&!addAssociativeRetainedBytes(s.renderingSourceAudit->records.size(),candidates))
            ||(s.entitiesRoleAudit&&!addAssociativeRetainedBytes(s.entitiesRoleAudit->rows.size(),candidates))
            ||(s.blockRoleAudit&&!addAssociativeRetainedBytes(s.blockRoleAudit->rows.size(),candidates))
            ||!addAssociativeSlotBytes(groups,128u,work)||!addAssociativeSlotBytes(candidates,128u,work)
            ||work>s.maxTableReferenceWork){s.tableReferenceCaptureFailed=true;return;}
        // Charge the linear inventory pass before examining individual spans.
        s.tableReferenceWork=work;std::size_t rows=0u;
        for(const auto& item:s.tableBodies)for(const auto& span:item.second->profiles.front().spans)if(selected(span.role)) {
            if(rows>=s.maxTableReferenceRows){s.tableReferenceCaptureFailed=true;return;}++rows;
        }
        if(!addAssociativeSlotBytes(rows,sizeof(A::Row),bytes)
            ||!addAssociativeSlotBytes(candidates,sizeof(A::Target)+sizeof(std::uint32_t)+8u*sizeof(void*),bytes)
            ||!addAssociativeSlotBytes(s.tableBodies.size(),sizeof(std::shared_ptr<const TableBody>),bytes)
            ||bytes>s.maxTableReferenceBytes||!addAssociativeRetainedBytes(bytes,work)||work>s.maxTableReferenceWork) {
            s.tableReferenceCaptureFailed=true;return;
        }
        s.tableReferenceBytes=bytes;s.tableReferenceWork=work;
        auto audit=std::make_shared<A>();audit->container=&data;audit->generation=s.generation;audit->containerId=data.m_entitiesContainerIdentity.value;
        audit->identity=s.identityInput;audit->identities=s.identityAudit;audit->entities=s.entitiesRoleAudit;audit->blocks=s.blockRoleAudit;audit->plots=s.plotSourceAudit;audit->views=s.viewUcsAudit;audit->renderings=s.renderingSourceAudit;
        audit->tables.reserve(s.tableBodies.size());audit->rows.reserve(rows);
        for(const auto& item:s.tableBodies)audit->tables.push_back(item.second);
        const auto save=[&](S state){audit->state=state;s.tableReferenceAudit=std::move(audit);s.tableReferenceOwner=s.tableReferenceAudit;};
        const auto body=tableBodyReport(data);
        if((!s.tableBodies.empty()&&(!body.modeledMatched||!body.profilesMatched))||identitySourceReport(data).state!=IdentitySourceState::NamespaceReady) {save(S::SourceNotReady);return;}
        const auto structural=structuralSourceReport(data);const auto layout=layoutSourceReport(data);const auto resources=resourceOriginReport(data);
        const auto entities=entitiesRoleReport(data);const auto blocks=blockRoleReport(data);
        if(structural.state==StructuralSourceState::ContextMismatch||layout.state==LayoutSourceState::ContextMismatch
            ||entities.state==EntitiesRoleState::ContextMismatch||blocks.state==BlockRoleState::ContextMismatch||resources.state==ResourceOriginState::ContextMismatch) {save(S::ContextMismatch);return;}
        const auto& source=*audit->identity->source;
        const auto add=[&](std::uint32_t handle,A::Target target) {
            const auto id=audit->identities->identities.find(handle);
            if(!handle||id==audit->identities->identities.end()||id->second>=source.records.size()||id->second!=target.physical)return;
            const auto inserted=audit->targets.emplace(handle,std::move(target));if(!inserted.second)inserted.first->second.ambiguous=true;
        };
        if(structural.state!=StructuralSourceState::CaptureFailed)for(const auto& item:s.structuralAudits) {
            const auto& a=item.second;if(!a||!a->originBound||!a->bodyMatched||!a->stateComplete||!a->input||!a->input->paired)continue;
            A::Target target;target.provider=A::Provider::Structural;target.physical=a->physical;target.structural=a;add(item.first,std::move(target));
        }
        if(layout.state!=LayoutSourceState::CaptureFailed)for(const auto& item:s.layoutAudits) {
            const auto& a=item.second;if(!a||a->state!=dx_data::TableDxfSourceCapture::LayoutAudit::State::Matched)continue;
            const auto id=audit->identities->identities.find(item.first);if(id==audit->identities->identities.end()||id->second>=source.records.size())continue;
            const auto& p=source.records[id->second];if(p.kind!=I::Kind::Object||!asciiIdentifierEquals(p.name,"LAYOUT"))continue;
            A::Target target;target.provider=A::Provider::Layout;target.physical=id->second;target.layout=a;add(item.first,std::move(target));
        }
        if(resources.state!=ResourceOriginState::CaptureFailed)for(const auto& item:s.resourceOriginAudits) {
            const auto& a=item.second;if(!a||!a->originBound||!a->bodyMatched||!a->stateComplete||!a->input||!a->input->paired)continue;
            A::Target target;target.provider=A::Provider::Resource;target.physical=a->physical;target.resource=a;add(item.first,std::move(target));
        }
        const auto plots=plotStyleSourceReport(data);
        if(audit->plots&&plots.state!=PlotSourceState::ContextMismatch&&plots.state!=PlotSourceState::CaptureFailed&&plots.state!=PlotSourceState::SourceNotReady)
            for(const auto& item:audit->plots->records) {
                const auto& row=item.second;if(!row->bodyMatched||!row->originBound)continue;
                A::Target target;target.provider=A::Provider::PlotSource;target.physical=row->physical;target.plot=row;add(item.first,std::move(target));
            }
        const auto views=viewUcsSourceReport(data);
        if(audit->views&&views.state!=ViewUcsState::ContextMismatch&&views.state!=ViewUcsState::CaptureFailed&&views.state!=ViewUcsState::SourceNotReady)
            for(const auto& item:audit->views->records){const auto& row=item.second;if(!row->bodyMatched||!row->originBound||!row->stateComplete)continue;
                A::Target target;target.provider=A::Provider::ViewUcs;target.physical=row->physical;target.viewUcs=row;add(item.first,std::move(target));}
        const auto renderings=renderingSourceReport(data);
        if(audit->renderings&&renderings.state!=RenderingSourceState::ContextMismatch&&renderings.state!=RenderingSourceState::CaptureFailed
            &&renderings.state!=RenderingSourceState::Limited&&renderings.state!=RenderingSourceState::SourceNotReady)
            for(const auto& item:audit->renderings->records){const auto& row=item.second;if(!row->bodyMatched||!row->originBound)continue;
                A::Target target;target.provider=A::Provider::Rendering;target.physical=row->physical;target.rendering=row;add(item.first,std::move(target));}
        if(audit->entities&&entities.state!=EntitiesRoleState::CaptureFailed&&entities.state!=EntitiesRoleState::SourceNotReady)
            for(const auto& row:audit->entities->rows)if(row.reason==dx_data::TableDxfSourceCapture::EntitiesRoleAudit::Reason::Matched) {
                A::Target target;target.provider=A::Provider::Entities;target.physical=row.physical;target.block=row.block;add(row.self,std::move(target));
            }
        if(audit->blocks&&blocks.state!=BlockRoleState::CaptureFailed&&blocks.state!=BlockRoleState::SourceNotReady)
            for(const auto& row:audit->blocks->rows)if(row.reason==dx_data::TableDxfSourceCapture::BlockRoleAudit::Reason::Matched) {
                A::Target target;target.provider=A::Provider::Blocks;target.physical=row.physical;target.block=row.block;add(row.self,std::move(target));
            }
        if(s.tableBodies.empty()){save(s.tableInputs.empty()?S::NoTables:S::SourceNotReady);return;}
        bool complete=true;
        for(const auto& table:audit->tables) {
            const auto& physical=table->source->inBlock?table->source->blockPhysical->records[table->first]:table->entitiesPhysical->records[table->first];
            std::uint32_t cellBlock=0u;
            for(const auto& span:table->profiles.front().spans) {
                if(span.code==171&&span.field==dx_attdef_source::Field::TableCell)cellBlock=0u;
                if(!selected(span.role))continue;
                A::Row row;row.table=table->source->model->handle;row.target=static_cast<std::uint32_t>(span.handle);row.group=span.groupIndex;row.role=span.role;
                if(span.groupIndex>=physical.groups.size()){save(S::ContextMismatch);return;}
                if (span.role == Role::TableCellBlock)
                  cellBlock = row.target;
                row.cellBlock = cellBlock;
                if(!row.target)row.reason=span.role==Role::TableValueObject?R::NullValue:R::NullRequired;
                else {
                    const auto id=audit->identities->identities.find(row.target);
                    if(id==audit->identities->identities.end())row.reason=R::MissingTarget;
                    else {
                        row.physical=id->second;const auto& target=source.records[id->second];
                        const bool block=span.role==Role::TableGeometryBlock||span.role==Role::TableCellBlock;
                        const bool kind=span.role==Role::TableValueObject
                            ||(block&&target.kind==I::Kind::TableRecord&&asciiIdentifierEquals(target.name,"BLOCK_RECORD"))
                            ||(span.role==Role::TableStyle&&target.kind==I::Kind::Object&&asciiIdentifierEquals(target.name,"TABLESTYLE"))
                            ||(span.role==Role::TableCellField&&target.kind==I::Kind::Object&&resourceOriginName(dxfRW::DxfResourceSourceView::Kind::Field,target.name))
                            ||(span.role==Role::TableCellAttributeDefinition&&target.kind==I::Kind::Entity&&asciiIdentifierEquals(target.name,"ATTDEF"));
                        const auto proof=audit->targets.find(row.target);
                        if(!kind)row.reason=R::WrongKind;
                        else if(proof==audit->targets.end())row.reason=R::OriginalTargetUnavailable;
                        else if(proof->second.ambiguous)row.reason=R::AmbiguousOrigin;
                        else if(proof->second.physical!=row.physical)row.reason=R::OriginalTargetUnavailable;
                        else if(span.role==Role::TableCellAttributeDefinition&&(!cellBlock||proof->second.block!=cellBlock))row.reason=R::WrongCellBlock;
                        else row.reason=R::Matched;
                    }
                }
                complete=complete&&(row.reason==R::Matched||row.reason==R::NullValue);audit->rows.push_back(row);
            }
        }
        save(audit->rows.empty()?S::NoReferences:complete?S::ReferencesReady:S::Unqualified);
    }catch(...){s.tableReferenceCaptureFailed=true;}
}

dx_iface::TableReferenceReport dx_iface::tableReferenceReport(const dx_data& data) noexcept {
    using A=dx_data::TableDxfSourceCapture::TableReferenceAudit;using S=A::State;using R=A::Reason;TableReferenceReport r;
    const auto& s=data.m_tableDxfSource;r.bytes=s.tableReferenceBytes;r.work=s.tableReferenceWork;
    if(!s.generation||data.sourceFormat!=dx_source_format::DXF)return r;
    if(!s.closed){r.state=S::Reading;return r;}if(!s.successful){r.state=S::ImportFailed;return r;}
    if(s.contextFailed||s.generation!=1u||s.generation!=data.importGeneration||s.reader||s.entitiesReadInput){r.state=S::ContextMismatch;return r;}
    if(s.tableReferenceCaptureFailed){r.state=S::CaptureFailed;return r;}const auto& a=s.tableReferenceAudit;if(!a)return r;
    const auto same=[](const auto& x,const auto& y){return x.get()==y.get()&&!x.owner_before(y)&&!y.owner_before(x);};
    if(!same(a,s.tableReferenceOwner)||a->container!=&data||a->generation!=s.generation||a->containerId!=data.m_entitiesContainerIdentity.value
        ||!same(a->identity,s.identityInput)||!same(a->identities,s.identityAudit)||!same(a->entities,s.entitiesRoleAudit)||!same(a->blocks,s.blockRoleAudit)||!same(a->plots,s.plotSourceAudit)
        ||!same(a->views,s.viewUcsAudit)||!same(a->renderings,s.renderingSourceAudit)||a->tables.size()!=s.tableBodies.size()){r.state=S::ContextMismatch;return r;}
    std::size_t index=0u;for(const auto& table:s.tableBodies)if(!same(table.second,a->tables[index++])){r.state=S::ContextMismatch;return r;}
    const auto identity=identitySourceReport(data);const auto structural=structuralSourceReport(data);const auto layout=layoutSourceReport(data);const auto resources=resourceOriginReport(data);
    const auto entities=entitiesRoleReport(data);const auto blocks=blockRoleReport(data);const auto body=tableBodyReport(data);
    const auto plots=plotStyleSourceReport(data);
    const auto views=viewUcsSourceReport(data);
    const auto renderings=renderingSourceReport(data);
    if(identity.state==IdentitySourceState::ContextMismatch||structural.state==StructuralSourceState::ContextMismatch||layout.state==LayoutSourceState::ContextMismatch
        ||entities.state==EntitiesRoleState::ContextMismatch||blocks.state==BlockRoleState::ContextMismatch||body.state==TableBodyState::ContextMismatch
        ||resources.state==ResourceOriginState::ContextMismatch||plots.state==PlotSourceState::ContextMismatch||views.state==ViewUcsState::ContextMismatch
        ||renderings.state==RenderingSourceState::ContextMismatch){r.state=S::ContextMismatch;return r;}
    for(const auto& item:a->targets) {
        const auto& target=item.second;
        if(target.structural) {const auto found=s.structuralAudits.find(item.first);
            if(found==s.structuralAudits.end()||!same(target.structural,found->second)){r.state=S::ContextMismatch;return r;}}
        if(target.layout) {const auto found=s.layoutAudits.find(item.first);
            if(found==s.layoutAudits.end()||!same(target.layout,found->second)){r.state=S::ContextMismatch;return r;}}
        if(target.viewUcs){if(!a->views||views.state==ViewUcsState::CaptureFailed||views.state==ViewUcsState::SourceNotReady){r.state=S::SourceNotReady;return r;}
            const auto found=a->views->records.find(item.first);if(found==a->views->records.end()||!same(target.viewUcs,found->second)){r.state=S::ContextMismatch;return r;}}
        if(target.resource) {const auto found=s.resourceOriginAudits.find(item.first);
            if(found==s.resourceOriginAudits.end()||!same(target.resource,found->second)){r.state=S::ContextMismatch;return r;}}
        if(target.plot) {
            if(!a->plots||plots.state==PlotSourceState::CaptureFailed||plots.state==PlotSourceState::SourceNotReady){r.state=S::SourceNotReady;return r;}
            const auto found=a->plots->records.find(item.first);
            if(found==a->plots->records.end()||!same(target.plot,found->second)){r.state=S::ContextMismatch;return r;}}
        if(target.rendering){if(!a->renderings||renderings.state==RenderingSourceState::CaptureFailed||renderings.state==RenderingSourceState::Limited||renderings.state==RenderingSourceState::SourceNotReady){r.state=S::SourceNotReady;return r;}
            const auto found=a->renderings->records.find(item.first);if(found==a->renderings->records.end()||!same(target.rendering,found->second)){r.state=S::ContextMismatch;return r;}}
    }
    if(a->state!=S::NoTables&&a->state!=S::SourceNotReady
        &&(identity.state!=IdentitySourceState::NamespaceReady||!body.modeledMatched||!body.profilesMatched
            ||structural.state==StructuralSourceState::CaptureFailed||layout.state==LayoutSourceState::CaptureFailed
            ||entities.state==EntitiesRoleState::CaptureFailed||blocks.state==BlockRoleState::CaptureFailed
            ||entities.state==EntitiesRoleState::SourceNotReady||blocks.state==BlockRoleState::SourceNotReady
            ||resources.state==ResourceOriginState::CaptureFailed||resources.state==ResourceOriginState::SourceNotReady)){r.state=S::SourceNotReady;return r;}
    r.state=a->state;r.tables=a->tables.size();r.references=a->rows.size();r.targets=a->targets.size();
    for(const auto& row:a->rows) {
        const bool matched=row.reason==R::Matched||row.reason==R::NullValue;
        if(matched)++r.matched;else if(!r.firstTable){r.firstTable=row.table;r.firstTarget=row.target;}
        if(row.role==dx_attdef_source::Role::TableValueObject){++r.values;if(matched)++r.matchedValues;}
        switch(row.reason) {case R::Matched:break;case R::NullValue:++r.nullValues;break;case R::NullRequired:++r.nullRequired;break;
        case R::MissingTarget:++r.missing;break;case R::WrongKind:++r.wrongKind;break;case R::OriginalTargetUnavailable:++r.unavailable;break;
        case R::AmbiguousOrigin:++r.ambiguous;break;case R::WrongCellBlock:++r.wrongCellBlock;break;}
    }
    r.sourceTargetsMatched=r.state==S::ReferencesReady&&r.references&&r.references==r.matched;
    r.valueSourceTargetsMatched=(r.state==S::ReferencesReady||r.state==S::Unqualified)&&r.values&&r.values==r.matchedValues;return r;
}

#include "../dx_dependency_audit.h"

bool dx_iface::chargeTableSource(
        std::size_t bytes, std::size_t groups, std::size_t records) noexcept {
    if (!cData) return false;
    auto& source = cData->m_tableDxfSource;
    if (!tableSourceCaptureOpen()) {
        source.contextFailed = true;
        return false;
    }
    // Conservative map-node/key/alignment overhead for each owned record.
    if (!addAssociativeSlotBytes(records, 8u * sizeof(void*), bytes)
        || source.records > source.maxRecords || records > source.maxRecords - source.records
        || source.groups > source.maxGroups || groups > source.maxGroups - source.groups
        || source.bytes > source.maxBytes || bytes > source.maxBytes - source.bytes) {
        source.failed = true;
        return false;
    }
    source.records += records;
    source.groups += groups;
    source.bytes += bytes;
    return true;
}

namespace {
// Qualify only the observed AC1018 cell spelling. This is physical field
// preservation; it does not establish native semantics of absent values.
enum class LegacyZeroPresence { None, Selected, Invalid };
LegacyZeroPresence legacyTableZeroPresence(const DRW_RawDxfObject& raw,
        const DRW_Table& table, std::vector<std::uint8_t>& presence) noexcept {
    try {
        if (raw.m_version != DRW::AC1018 || raw.groups.size() > 4000000u)
            return LegacyZeroPresence::None;
        // Avoid allocating a cell vector for the common no-zero profile.
        bool candidate = false, scanningTable = false;
        std::size_t applicationDepth = 0u;
        for (const auto& group : raw.groups) {
            if (group.code()==102 && group.type()==DRW_Variant::STRING && group.content.s) {
                const auto& value=*group.content.s;
                if (!value.empty() && value.front()=='{') ++applicationDepth;
                else if (!value.empty() && value.front()=='}' && applicationDepth!=0u) --applicationDepth;
                continue;
            }
            if (applicationDepth!=0u) continue;
            if (group.code()==100 && group.type()==DRW_Variant::STRING && group.content.s)
                scanningTable = *group.content.s == "AcDbTable";
            else if (scanningTable && (group.code()==177 || group.code()==179)
                     && group.type()==DRW_Variant::INTEGER && group.content.i==0) candidate = true;
        }
        if (!candidate) return LegacyZeroPresence::None;
        const std::size_t rows = table.m_content.m_rows.size(), columns = table.m_content.m_columns.size();
        if (!rows || !columns || rows > 10000u || columns > 1000u || rows > 200000u / columns)
            return LegacyZeroPresence::Invalid;
        bool inTable = false, sawZero = false, invalid = false;
        std::size_t qualificationDepth = 0u;
        bool rowCountSeen = false, columnCountSeen = false;
        std::size_t cell = 0u; bool hasCell = false, flagSeen = false, edgeSeen = false, countSeen = false;
        int prior = -1; std::vector<std::uint8_t> found; found.reserve(rows * columns);
        for (const auto& group : raw.groups) {
            const int code = group.code();
            if (code == 102 && group.type() == DRW_Variant::STRING && group.content.s) {
                if (inTable) return LegacyZeroPresence::Invalid;
                const auto& value=*group.content.s;
                if (!value.empty() && value.front()=='{') ++qualificationDepth;
                else if (!value.empty() && value.front()=='}' && qualificationDepth!=0u) --qualificationDepth;
                continue;
            }
            if (qualificationDepth != 0u) continue;
            if (code == 100 && group.type() == DRW_Variant::STRING && group.content.s) {
                inTable = *group.content.s == "AcDbTable";
                if (!inTable) hasCell = false;
                prior = code; continue;
            }
            if (!inTable) continue;
            if (code == 1001) return LegacyZeroPresence::Invalid;
            if ((code == 177 || code == 179) && group.type() == DRW_Variant::INTEGER && group.content.i == 0)
                sawZero = true;
            if (!hasCell && (code == 91 || code == 92)) {
                bool& seen = code == 91 ? rowCountSeen : columnCountSeen;
                const auto expected = code == 91 ? rows : columns;
                if (seen || group.type() != DRW_Variant::INTEGER || group.content.i < 0
                    || static_cast<std::size_t>(group.content.i) != expected) invalid = true;
                seen = true;
            }
            if (code == 171) {
                if (hasCell && flagSeen != edgeSeen) invalid = true;
                if (cell >= rows * columns) return LegacyZeroPresence::Invalid;
                hasCell = true; flagSeen = edgeSeen = countSeen = false; ++cell; found.push_back(0u);
            } else if (code == 177) {
                if (!hasCell || flagSeen || group.type() != DRW_Variant::INTEGER || prior != 176)
                    invalid = true;
                flagSeen = true;
                if (hasCell && group.type() == DRW_Variant::INTEGER && group.content.i == 0)
                    found.back() |= 1u;
            } else if (code == 178) {
                if (!hasCell || !flagSeen || edgeSeen || prior != 177
                    || group.type() != DRW_Variant::INTEGER || group.content.i != 0)
                    invalid = true;
                edgeSeen = true;
            } else if (code == 179) {
                if (!hasCell || countSeen || (prior != 340 && prior != 144)
                    || group.type() != DRW_Variant::INTEGER || group.content.i < 0)
                    invalid = true;
                countSeen = true;
                if (hasCell && group.type() == DRW_Variant::INTEGER && group.content.i == 0)
                    found.back() |= 2u;
            }
            prior = code;
        }
        if (!sawZero) return LegacyZeroPresence::None;
        if (hasCell && flagSeen != edgeSeen) invalid = true;
        if (!rowCountSeen || !columnCountSeen || cell != rows * columns || found.size() != cell) invalid = true;
        if (!invalid) {
            for (std::size_t row = 0u; row < rows; ++row) {
                if (table.m_content.m_rows[row].m_cells.size() != columns) { invalid = true; break; }
                for (std::size_t col = 0u; col < columns; ++col) {
                    const auto& value = table.m_content.m_rows[row].m_cells[col];
                    const auto spelling = found[row * columns + col];
                    if (((spelling & 1u) != 0u && (value.m_overrideFlags != 0u || value.m_virtualEdgeFlags != 0))
                        || ((spelling & 2u) != 0u && (value.m_type != 2 || !value.m_attributes.empty())))
                        invalid = true;
                }
            }
        }
        if (invalid) return LegacyZeroPresence::Invalid;
        presence.swap(found); return LegacyZeroPresence::Selected;
    } catch (...) { return LegacyZeroPresence::Invalid; }
}
}
