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
