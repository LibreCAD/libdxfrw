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
void dx_iface::finishLegacyAttdefScopeJoins(dx_data& data) noexcept {
    using Join=dx_data::TableDxfSourceCapture::LegacyAttdefScopeJoin;
    using Source=DRW_DxfIdentitySource;auto& s=data.m_tableDxfSource;
    if(s.version!=DRW::AC1018||!s.legacyIdentityObservation||s.legacyIdentityCaptureFailed)return;
    const auto fail=[&]() noexcept {s.legacyAttdefScopeFailed=true;s.legacyAttdefScopeJoins.clear();
        s.legacyAttdefScopeBytes=s.legacyAttdefScopeWork=0u;};
    const auto& identity=s.legacyIdentityObservation;
    const auto same=[](const auto& a,const auto& b) noexcept {return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
    const auto sameContext=[](const auto& a,const auto& b) noexcept {
        return a.captured&&b.captured&&std::tie(a.sourceVersion,a.codecVersion,a.codecCodePage,a.declaration,
            a.hasDeclaration,a.compatibilityProfile,a.textEncoding,a.codePagePolicy,a.binary,a.applyExtrusion)
            ==std::tie(b.sourceVersion,b.codecVersion,b.codecCodePage,b.declaration,
            b.hasDeclaration,b.compatibilityProfile,b.textEncoding,b.codePagePolicy,b.binary,b.applyExtrusion);
    };
    if(!same(identity,s.legacyIdentityObservationOwner)||!identity->source||!identity->context
        ||!same(identity->source,s.legacyIdentitySourceOwner)||!identity->deliveryTicket||!s.legacyIdentityContextSnapshot
        ||identity->container!=&data||identity->generation!=s.generation||s.generation!=data.importGeneration
        ||!identity->containerId||identity->containerId!=data.m_entitiesContainerIdentity.value
        ||s.contextFailed||!s.successful||!s.closed||s.reader||s.entitiesReadInput
        ||s.resourceCaptureFailed||s.resourceProofCaptureFailed||s.structuralCaptureFailed
        ||data.dictionaryCaptureFailed
        ||s.blockSourceCaptureFailed||s.blockChildrenCaptureFailed||s.blockDeliveryCaptureFailed
        ||s.blockMembershipCaptureFailed||s.blockOriginCaptureFailed||s.attdefOriginCaptureFailed) {fail();return;}
    const auto& physical=*identity->source;
    std::size_t bytes=0u,work=0u,depth=1u;
    for(auto n=physical.candidates.size();n;n>>=1u)++depth;
    depth+=8u; // selected-record rechecks, bounded independently of document size
    if(!addAssociativeSlotBytes(physical.candidates.size(),sizeof(std::pair<const std::uint64_t,dx_legacy_identity_join::Hit>)+12u*sizeof(void*),bytes)
        ||!addAssociativeSlotBytes(physical.records.size(),sizeof(std::uint8_t),bytes)
        ||!addAssociativeSlotBytes(physical.records.size(),128u,work)
        ||!addAssociativeSlotBytes(s.resources.size(),sizeof(Join)+16u*sizeof(void*),bytes)
        ||!addAssociativeSlotBytes(data.dictionaries.size(),sizeof(std::pair<const std::uint32_t,const DRW_Dictionary*>)+6u*sizeof(void*),bytes)
        ||!addAssociativeSlotBytes(physical.candidates.size(),128u,work)
        ||!addAssociativeSlotBytes(s.resources.size(),1024u,work)
        ||work>s.maxLegacyAttdefScopeWork/depth||bytes>s.maxLegacyAttdefScopeBytes) {fail();return;}
    work*=depth;
    if(!addAssociativeSlotBytes(data.dictionaries.size(),128u,work)
        ||work>s.maxLegacyAttdefScopeWork) {fail();return;}
    // Precharge every producer-controlled lexeme before the indexer scans it;
    // long leading-zero aliases must be considered, not silently skipped.
    for(const auto& candidate:physical.candidates) {
        if(!addAssociativeSlotBytes(candidate.lexeme.size(),4u,work)
            ||!addAssociativeSlotBytes(candidate.rawValue.size(),2u,work)||work>s.maxLegacyAttdefScopeWork) {fail();return;}
    }
    try {
        dx_legacy_identity_join::Index index;
        if(!dx_legacy_identity_join::buildIndex(physical,index)){fail();return;}
        std::map<std::uint32_t,const DRW_Dictionary*> liveDictionaries;
        for(const auto& dictionary:data.dictionaries) {
            const auto inserted=liveDictionaries.emplace(dictionary.handle,&dictionary);
            if(!inserted.second)inserted.first->second=nullptr;
        }
        for(const auto& item:s.resources){
            const auto& attr=item.second;if(attr.family!=dx_tableResourceFamily::AttributeDefinition||!attr.attdefOrigin)continue;
            const auto& origin=*attr.attdefOrigin;
            const auto block=s.blockSources.find(origin.block);const auto record=s.resources.find(origin.blockRecord);
            const auto structural=s.structuralInputs.find(origin.blockRecord);
            if(block==s.blockSources.end()||record==s.resources.end()||structural==s.structuralInputs.end()||!structural->second)continue;
            const auto& enclosure=block->second;const auto& symbol=record->second;const auto& input=*structural->second;
            const auto* typed=dynamic_cast<const DRW_Block_Record*>(symbol.model.get());
            // Charge string comparisons before touching producer-controlled
            // payload; context copies may be much larger than the codec name.
            std::size_t textWork=0u;
            if((input.context&&(!addAssociativeSlotBytes(input.context->codecCodePage.size(),2u,textWork)
                    ||!addAssociativeSlotBytes(input.context->declaration.size(),2u,textWork)))
                ||(identity->context&&(!addAssociativeSlotBytes(identity->context->codecCodePage.size(),4u,textWork)
                    ||!addAssociativeSlotBytes(identity->context->declaration.size(),4u,textWork)))
                ||(enclosure.context&&(!addAssociativeSlotBytes(enclosure.context->codecCodePage.size(),2u,textWork)
                    ||!addAssociativeSlotBytes(enclosure.context->declaration.size(),2u,textWork)))
                ||!addAssociativeSlotBytes(s.legacyIdentityContextSnapshot->codecCodePage.size(),2u,textWork)
                ||!addAssociativeSlotBytes(s.legacyIdentityContextSnapshot->declaration.size(),2u,textWork)
                ||!addAssociativeSlotBytes(attr.attdefBlockName.size(),2u,textWork)
                ||(typed&&!addAssociativeSlotBytes(typed->name.size(),2u,textWork))
                ||(enclosure.original&&!addAssociativeSlotBytes(enclosure.original->name.size(),2u,textWork))
                ||(enclosure.effective&&(!addAssociativeSlotBytes(enclosure.effective->name.size(),2u,textWork)
                    ||!addAssociativeSlotBytes(enclosure.effective->previewData.size(),2u,textWork)))
                ||(typed&&!addAssociativeSlotBytes(typed->previewData.size(),2u,textWork))
                ||work>s.maxLegacyAttdefScopeWork||textWork>s.maxLegacyAttdefScopeWork-work) {fail();return;}
            work+=textWork;
            if(attr.attdefOriginState!=AttdefOriginResource::OriginState::PairBound||!consistentAttdefOrigin(s,attr,enclosure,origin)
                ||!attr.attdefPairMatched||!attr.attdefFieldsMatched||attr.attdefFieldMismatch||!attr.attdefProfile.complete()
                ||!enclosure.closed||!enclosure.beginPaired||!enclosure.footerPaired||!enclosure.deliveryFinished||enclosure.deliveryPending
                ||!enclosure.beginFieldsMatched||!enclosure.footerFieldsMatched||!enclosure.beginProfile.complete()||!enclosure.endProfile.complete()
                ||!enclosure.membership||!enclosure.membership->complete||!enclosure.delivery||!enclosure.children
                ||enclosure.originFailed||enclosure.originPending||enclosure.originPhases!=255u
                ||enclosure.originEvents!=enclosure.delivery->events.size()||!enclosure.contextMatched||!enclosure.context
                ||!same(enclosure.context,attr.attdefReadContext)||enclosure.publishedEndpoint||enclosure.publishedEndpointRaw
                ||enclosure.publishedChildren||enclosure.publishedDelivery
                ||enclosure.membershipObserved!=enclosure.delivery->events.size()||!typed||!symbol.raw
                ||symbol.family!=dx_tableResourceFamily::BlockRecord||symbol.awaitingSymbol||symbol.invalidName||symbol.ambiguousName
                ||!input.paired||!input.legacyBlockRecordReplayMatched||!input.legacyBlockRecordProfile.complete()
                ||input.originalState.first||input.originalState.second
                ||input.index>=s.structuralInputOwners.size()||!same(structural->second,s.structuralInputOwners[input.index])
                ||!same(input.model,symbol.model)||!same(input.raw,symbol.raw)||input.container!=&data||input.generation!=s.generation
                ||input.containerId!=data.m_entitiesContainerIdentity.value||!input.context||!identity->context
                ||!sameContext(*input.context,*identity->context)||!sameContext(*enclosure.context,*identity->context)
                ||!sameContext(*s.legacyIdentityContextSnapshot,*identity->context)
                ||typed->handle!=origin.blockRecord||symbol.raw->handle!=typed->handle||symbol.raw->parentHandle!=typed->parentHandle
                ||!typed->parentHandle||origin.owner!=origin.blockRecord||!enclosure.original||!enclosure.effective||!enclosure.footer
                ||enclosure.original->parentHandle!=origin.blockRecord||enclosure.footer->parentHandle!=origin.blockRecord
                ||enclosure.effective->name!=(typed->name.empty()?enclosure.original->name:typed->name)
                ||enclosure.effective->insUnits!=typed->insUnits||enclosure.effective->previewData!=typed->previewData)continue;
            const auto* a=dx_legacy_identity_join::record(physical,index,origin.handle,Source::Kind::Entity,Source::Section::Blocks,"ATTDEF",1u);
            const auto* b=dx_legacy_identity_join::record(physical,index,origin.block,Source::Kind::Entity,Source::Section::Blocks,"BLOCK",1u);
            const auto* e=dx_legacy_identity_join::record(physical,index,enclosure.footer->handle,Source::Kind::Entity,Source::Section::Blocks,"ENDBLK",1u);
            const auto* r=dx_legacy_identity_join::record(physical,index,origin.blockRecord,Source::Kind::TableRecord,Source::Section::Tables,"BLOCK_RECORD",0u);
            const auto* t=dx_legacy_identity_join::record(physical,index,typed->parentHandle,Source::Kind::TableControl,Source::Section::Tables,"TABLE",0u);
            if(!a||!b||!e||!r||!t||r->table!=static_cast<std::size_t>(t-physical.records.data())
                ||!dx_legacy_identity_join::sameName(t->tableName,"BLOCK_RECORD")||a->section!=b->section||a->section!=e->section
                ||b->marker.ordinal>=a->marker.ordinal||a->endMarker.ordinal>e->marker.ordinal
                ||!blockDeliverySpanEqual(a->marker,origin.begin)||!blockDeliverySpanEqual(a->endMarker,origin.end)
                ||!blockDeliverySpanEqual(e->marker,enclosure.children->endMarker))continue;
            const auto& originalChild=enclosure.children->records[origin.physical];
            const auto self=index.ids.find(origin.handle);
            if(self==index.ids.end()||self->second.candidate>=physical.candidates.size()
                ||originalChild.groups.size()!=originalChild.spans.size())continue;
            const auto extensionSpan=std::find_if(input.legacyBlockRecordProfile.spans.begin(),input.legacyBlockRecordProfile.spans.end(),
                [](const auto& span){return span.role==dx_legacy_block_record_source::Role::ExtensionDictionary;});
            if(extensionSpan==input.legacyBlockRecordProfile.spans.end()||!extensionSpan->handle) {fail();return;}
            const auto extensionHandle=extensionSpan->handle;
            const auto selectedOwner=s.legacyBlockRecordExtensionDictionaries.find(extensionHandle);
            const auto extensionStructural=s.structuralInputs.find(extensionHandle);
            const auto extensionResource=s.resources.find(extensionHandle);
            if(selectedOwner==s.legacyBlockRecordExtensionDictionaries.end()||selectedOwner->second!=origin.blockRecord
                ||extensionStructural==s.structuralInputs.end()||!extensionStructural->second
                ||extensionResource==s.resources.end()||extensionResource->second.family!=dx_tableResourceFamily::Dictionary) {fail();return;}
            const auto& extensionInput=*extensionStructural->second;
            const auto* extensionModel=dynamic_cast<const DRW_Dictionary*>(extensionResource->second.model.get());
            const auto& extensionRaw=extensionResource->second.raw;
            const auto& extensionPhysical=extensionInput.physical;
            const DRW_Dictionary* liveExtensionModel=nullptr;std::size_t liveExtensionMatches=0u;
            const auto liveExtension=liveDictionaries.find(extensionHandle);
            if(liveExtension!=liveDictionaries.end()&&liveExtension->second) {
                liveExtensionMatches=1u;liveExtensionModel=liveExtension->second;
            } else if(liveExtension!=liveDictionaries.end())liveExtensionMatches=2u;
            // This selected source and the generated controls use the exact
            // empty, five-field dictionary body; other dictionary graphs and
            // entry schemas remain outside this private join.
            const auto* extensionRecord=dx_legacy_identity_join::record(physical,index,extensionHandle,
                Source::Kind::Object,Source::Section::Objects,"DICTIONARY",1u);
            const auto extensionHit=index.ids.find(extensionHandle);
            if(!extensionRecord||extensionHit==index.ids.end()||extensionHit->second.record>=physical.records.size()
                ||static_cast<std::size_t>(extensionRecord-physical.records.data())!=extensionHit->second.record
                ||!extensionModel||!extensionRaw||!extensionPhysical
                ||!legacyAttdefEmptyExtensionDictionaryBodyMatches(*extensionModel,*extensionRaw,extensionHandle,
                    origin.blockRecord,identity->source->binary)
                ||liveExtensionMatches!=1u||!liveExtensionModel
                ||!legacyAttdefEmptyExtensionDictionaryModelMatches(*liveExtensionModel,*extensionModel,
                    extensionHandle,origin.blockRecord)
                ||extensionPhysical->status!=DRW_DxfObjectPhysicalSource::Status::Complete
                ||extensionPhysical->version!=DRW::AC1018||extensionPhysical->binary!=identity->source->binary
                ||extensionPhysical->name!="DICTIONARY"||extensionPhysical->fields.size()!=5u
                ||!blockDeliverySpanEqual(extensionPhysical->marker,extensionRecord->marker)
                ||!blockDeliverySpanEqual(extensionPhysical->endMarker,extensionRecord->endMarker)
                ||extensionInput.kind!=dxfRW::DxfStructuralSourceView::Kind::Dictionary||!extensionInput.paired
                ||extensionInput.originalState.first||extensionInput.originalState.second
                ||extensionInput.index>=s.structuralInputOwners.size()||!same(extensionStructural->second,s.structuralInputOwners[extensionInput.index])
                ||!same(extensionInput.model,extensionResource->second.model)||!same(extensionInput.raw,extensionRaw)
                ||!extensionInput.context||!sameContext(*extensionInput.context,*identity->context)
                ||extensionInput.container!=&data||extensionInput.generation!=s.generation
                ||extensionInput.containerId!=data.m_entitiesContainerIdentity.value
                ||!same(extensionInput.physical,extensionInput.physicalOwner)
                ||extensionInput.physicalStatus!=extensionPhysical->status
                ||extensionHit->second.candidate>=physical.candidates.size()) {fail();return;}
            const std::array<int,5> extensionCodes{{5,330,100,280,281}};
            for(std::size_t field=0u;field<extensionCodes.size();++field) {
                const auto& physicalField=extensionPhysical->fields[field];
                const auto& rawField=extensionRaw->groups[field];
                if(physicalField.code!=extensionCodes[field]||rawField.code()!=extensionCodes[field]
                    ||physicalField.span.ignoredComment||!dx_legacy_identity_join::spanInside(physicalField.span,
                        extensionRecord->marker,extensionRecord->endMarker)) {fail();return;}
            }
            std::uint32_t rawSelf=0u,rawOwner=0u;
            if(!dx_legacy_block_record_source::handle(extensionRaw->groups[0],rawSelf)||rawSelf!=extensionHandle
                ||!dx_legacy_block_record_source::handle(extensionRaw->groups[1],rawOwner)||rawOwner!=origin.blockRecord
                ||!blockDeliverySpanEqual(extensionPhysical->fields[0].span,
                    physical.candidates[extensionHit->second.candidate].span)) {fail();return;}
            std::size_t selfWork=0u;
            if(!addAssociativeSlotBytes(originalChild.groups.size(),128u,selfWork)
                ||!addAssociativeSlotBytes(extensionRaw->groups.size(),128u,selfWork)
                ||work>s.maxLegacyAttdefScopeWork||selfWork>s.maxLegacyAttdefScopeWork-work) {fail();return;}
            work+=selfWork;bool scalarMatched=false;
            for(std::size_t i=0u;i<originalChild.groups.size();++i)
                if(originalChild.groups[i].code()==5
                    &&blockDeliverySpanEqual(originalChild.spans[i],physical.candidates[self->second.candidate].span)) {
                    if(scalarMatched){scalarMatched=false;break;}scalarMatched=true;
                }
            if(!scalarMatched)continue;
            const auto begin=static_cast<std::size_t>(b-physical.records.data());
            const auto end=static_cast<std::size_t>(e-physical.records.data());
            if(end<=begin||end-begin-1u!=enclosure.children->records.size())continue;
            std::size_t extra=0u;
            if(!addAssociativeSlotBytes(enclosure.children->records.size(),128u,extra)
                ||work>s.maxLegacyAttdefScopeWork||extra>s.maxLegacyAttdefScopeWork-work) {fail();return;}
            work+=extra;bool exact=true;
            for(std::size_t i=0u;i<enclosure.children->records.size();++i) {
                const auto& row=physical.records[begin+1u+i];const auto& child=enclosure.children->records[i];
                std::size_t names=0u;
                if(!addAssociativeRetainedBytes(row.name.size(),names)||!addAssociativeRetainedBytes(child.name.size(),names)
                    ||work>s.maxLegacyAttdefScopeWork||names>s.maxLegacyAttdefScopeWork-work) {fail();return;}
                work+=names;
                if(row.kind!=Source::Kind::Entity||row.section!=b->section||row.name!=child.name
                    ||!blockDeliverySpanEqual(row.marker,child.marker)||row.endMarker.ordinal!=child.endOrdinal
                    ||row.endMarker.beginOffset!=child.endOffset) {exact=false;break;}
            }
            if(!exact)continue;
            const auto snapshotBytes=sizeof(DRW_Dictionary)+4u*sizeof(void*);
            if(bytes>s.maxLegacyAttdefScopeBytes||snapshotBytes>s.maxLegacyAttdefScopeBytes-bytes) {fail();return;}
            bytes+=snapshotBytes;
            auto saved=std::make_shared<Join>();saved->identity=identity;saved->structural=structural->second;saved->origin=attr.attdefOrigin;
            saved->attdef=static_cast<std::size_t>(a-physical.records.data());saved->block=static_cast<std::size_t>(b-physical.records.data());
            saved->endblk=static_cast<std::size_t>(e-physical.records.data());saved->record=static_cast<std::size_t>(r-physical.records.data());
            saved->table=static_cast<std::size_t>(t-physical.records.data());
            saved->extensionDictionary=static_cast<std::size_t>(extensionRecord-physical.records.data());
            saved->extensionDictionaryHandle=extensionHandle;saved->extensionDictionaryStructural=extensionStructural->second;
            saved->extensionDictionaryModel=std::make_shared<const DRW_Dictionary>(*liveExtensionModel);
            s.legacyAttdefScopeJoins.emplace(item.first,std::move(saved));
        }
        s.legacyAttdefScopeBytes=bytes;s.legacyAttdefScopeWork=work;
    }catch(...) {fail();}
}

void dx_iface::finishLegacyBlockRecordXDictionaryChains(dx_data& data) noexcept {
    using Source=DRW_DxfIdentitySource;
    using Capture=dx_data::TableDxfSourceCapture;
    using Chain=Capture::LegacyBlockRecordXDictionaryChain;
    auto& s=data.m_tableDxfSource;
    if(s.version!=DRW::AC1018||!s.legacyIdentityObservation||s.legacyIdentityCaptureFailed)return;
    const auto fail=[&]() noexcept {
        s.legacyBlockRecordXDictionaryFailed=true;
        s.legacyBlockRecordXDictionaryChains.clear();
        s.legacyBlockRecordXDictionaryBytes=s.legacyBlockRecordXDictionaryWork=0u;
    };
    const auto same=[](const auto& a,const auto& b) noexcept {
        return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);
    };
    const auto sameContext=[](const Capture::EntitiesReadContext& a,
                              const Capture::EntitiesReadContext& b) noexcept {
        return a.captured&&b.captured
            &&std::tie(a.sourceVersion,a.codecVersion,a.codecCodePage,a.declaration,a.hasDeclaration,
                a.compatibilityProfile,a.textEncoding,a.codePagePolicy,a.binary,a.applyExtrusion)
              ==std::tie(b.sourceVersion,b.codecVersion,b.codecCodePage,b.declaration,b.hasDeclaration,
                b.compatibilityProfile,b.textEncoding,b.codePagePolicy,b.binary,b.applyExtrusion);
    };
    const auto groupText=[](const DRW_Variant& value,const char* text) noexcept {
        return value.type()==DRW_Variant::STRING&&value.c_str()&&std::string_view(value.c_str())==text;
    };
    const auto exactReactorAppData=[&](const DRW_TableEntry& value,std::uint32_t expected) noexcept {
        if(value.appData.size()!=1u||value.reactorHandles.size()!=1u
            ||value.reactorHandles[0]!=expected)return false;
        const auto& group=value.appData.front();
        if(group.size()!=3u)return false;
        auto item=group.begin();
        if(item->code()!=102||!groupText(*item,"ACAD_REACTORS"))return false;
        ++item;std::uint32_t handle=0u;
        if(item->code()!=330||!dx_legacy_block_record_source::handle(*item,handle)||handle!=expected)return false;
        ++item;return item->code()==102&&groupText(*item,"}");
    };
    const auto identity=s.legacyIdentityObservation;
    if(!same(identity,s.legacyIdentityObservationOwner)||!identity->source||!identity->context
        ||!same(identity->source,s.legacyIdentitySourceOwner)||!identity->deliveryTicket
        ||!s.legacyIdentityContextSnapshot||identity->container!=&data||identity->generation!=s.generation
        ||s.generation!=data.importGeneration||identity->containerId!=data.m_entitiesContainerIdentity.value
        ||identity->context->sourceVersion!=DRW::AC1018||identity->context->codecVersion!=DRW::AC1015
        ||identity->context->binary!=identity->source->binary
        ||!sameContext(*identity->context,*s.legacyIdentityContextSnapshot)
        ||s.structuralCaptureFailed||s.resourceCaptureFailed||s.resourceProofCaptureFailed) {fail();return;}

    try {
        const auto& census=*identity->source;
        std::size_t bytes=0u,work=0u;
        std::size_t contextText=0u,perEdgeWork=256u,edgeScanWork=0u;
        if(!addAssociativeRetainedBytes(identity->context->codecCodePage.size(),contextText)
            ||!addAssociativeRetainedBytes(identity->context->declaration.size(),contextText)
            ||contextText>kMaxAssociativeDxfRetainedBytes/6u
            ||!addAssociativeRetainedBytes(contextText*6u,perEdgeWork)
            ||!addAssociativeSlotBytes(data.sortEntsTables.size(),64u,perEdgeWork)
            ||!addAssociativeSlotBytes(data.rawSortEntsTables.size(),64u,perEdgeWork)
            ||!addAssociativeSlotBytes(data.dictionaries.size(),128u,perEdgeWork)
            ||!addAssociativeSlotBytes(data.xRecords.size(),64u,perEdgeWork)
            ||!addAssociativeSlotBytes(s.legacyBlockRecordExtensionDictionaries.size(),perEdgeWork,edgeScanWork)
            ||!addAssociativeSlotBytes(1u,contextText*2u,work)
            ||!addAssociativeRetainedBytes(edgeScanWork,work)
            ||!addAssociativeSlotBytes(census.records.size(),64u,work)
            ||!addAssociativeSlotBytes(census.candidates.size(),64u,work)
            ||work>s.maxLegacyBlockRecordXDictionaryWork) {fail();return;}
        dx_legacy_identity_join::Index index;
        if(!dx_legacy_identity_join::buildIndex(census,index)) {fail();return;}
        std::map<std::uint32_t,std::shared_ptr<const Chain>> chains;
        for(const auto& edge:s.legacyBlockRecordExtensionDictionaries) {
            const std::uint32_t rootHandle=edge.first,ownerHandle=edge.second;
            const auto rootResource=s.resources.find(rootHandle);
            const auto rootInput=s.structuralInputs.find(rootHandle);
            if(rootResource==s.resources.end()||rootInput==s.structuralInputs.end()||!rootInput->second
                ||rootResource->second.family!=dx_tableResourceFamily::Dictionary) {continue;}
            const auto root=std::dynamic_pointer_cast<const DRW_Dictionary>(rootResource->second.model);
            const auto& rootRaw=rootResource->second.raw;
            if(!root||!rootRaw||root->m_entries.size()!=2u
                ||root->m_entries[0].m_name!="ACAD_SORTENTS"
                ||root->m_entries[0].m_dxfHandleCode!=DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                ||!root->m_entries[0].m_handle
                ||root->m_entries[1].m_name!="AcDbBlockTableRecordData"
                ||root->m_entries[1].m_dxfHandleCode!=DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                ||!root->m_entries[1].m_handle)continue;
            const std::uint32_t sortEntsHandle=root->m_entries[0].m_handle;
            const std::uint32_t childHandle=root->m_entries[1].m_handle;
            const auto childOwner=s.legacyBlockRecordDictionaryOwners.find(childHandle);
            const auto childResource=s.resources.find(childHandle);
            const auto childInput=s.structuralInputs.find(childHandle);
            if(childOwner==s.legacyBlockRecordDictionaryOwners.end()||childOwner->second!=rootHandle
                ||childResource==s.resources.end()||childInput==s.structuralInputs.end()||!childInput->second
                ||childResource->second.family!=dx_tableResourceFamily::Dictionary) {fail();return;}
            const auto child=std::dynamic_pointer_cast<const DRW_Dictionary>(childResource->second.model);
            const auto& childRaw=childResource->second.raw;
            if(!child||!childRaw||child->m_entries.size()!=1u||child->m_entries[0].m_name!="Edit"
                ||child->m_entries[0].m_dxfHandleCode!=DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                ||!child->m_entries[0].m_handle) {fail();return;}
            const std::uint32_t xrecordHandle=child->m_entries[0].m_handle;
            const auto xrecordResource=s.resources.find(xrecordHandle);
            if(xrecordResource==s.resources.end()||xrecordResource->second.family!=dx_tableResourceFamily::XRecord
                ||!xrecordResource->second.model||!xrecordResource->second.raw) {fail();return;}
            const auto xrecord=std::dynamic_pointer_cast<const DRW_XRecord>(xrecordResource->second.model);
            const auto& xrecordRaw=xrecordResource->second.raw;
            std::size_t sortEntsCount=0u,sortEntsRawCount=0u;
            const DRW_SortEntsTable* sortEnts=nullptr;
            const DRW_RawDxfObject* sortEntsRaw=nullptr;
            for(const auto& table:data.sortEntsTables)if(table.handle==sortEntsHandle) {
                ++sortEntsCount;sortEnts=&table;
            }
            for(const auto& raw:data.rawSortEntsTables)if(raw.handle==sortEntsHandle) {
                ++sortEntsRawCount;sortEntsRaw=&raw;
            }
            const bool binary=census.binary;
            const auto exactRaw=[&](const DRW_RawDxfObject& raw,std::uint32_t self,std::uint32_t owner,
                                    bool dictionary,bool rootBody) noexcept {
                if(raw.m_version!=DRW::AC1018||raw.hasRawValues==binary||raw.handle!=self
                    ||raw.parentHandle!=owner||raw.groups.size()!=(rootBody?9u:10u)
                    ||raw.rawValues.size()!=raw.groups.size())return false;
                const auto handleAt=[&](std::size_t at,std::uint32_t expected) {
                    std::uint32_t value=0u;return at<raw.groups.size()
                        &&dx_legacy_block_record_source::handle(raw.groups[at],value)&&value==expected;
                };
                if(raw.groups[0].code()!=5||!handleAt(0u,self))return false;
                if(rootBody) {
                    return raw.name=="DICTIONARY"&&raw.groups[1].code()==330&&handleAt(1u,owner)
                        &&raw.groups[2].code()==100&&groupText(raw.groups[2],"AcDbDictionary")
                        &&raw.groups[3].code()==280&&raw.groups[3].type()==DRW_Variant::INTEGER&&raw.groups[3].i_val()==1
                        &&raw.groups[4].code()==281&&raw.groups[4].type()==DRW_Variant::INTEGER&&raw.groups[4].i_val()==1
                        &&raw.groups[5].code()==3&&groupText(raw.groups[5],"ACAD_SORTENTS")
                        &&raw.groups[6].code()==360&&handleAt(6u,sortEntsHandle)
                        &&raw.groups[7].code()==3&&groupText(raw.groups[7],"AcDbBlockTableRecordData")
                        &&raw.groups[8].code()==360&&handleAt(8u,childHandle);
                }
                if(raw.groups[1].code()!=102||!groupText(raw.groups[1],"{ACAD_REACTORS")
                    ||raw.groups[2].code()!=330||!handleAt(2u,owner)||raw.groups[3].code()!=102
                    ||!groupText(raw.groups[3],"}")||raw.groups[4].code()!=330||!handleAt(4u,owner)
                    ||raw.groups[5].code()!=100)return false;
                if(dictionary) return raw.name=="DICTIONARY"&&groupText(raw.groups[5],"AcDbDictionary")
                    &&raw.groups[6].code()==280&&raw.groups[6].type()==DRW_Variant::INTEGER&&raw.groups[6].i_val()==1
                    &&raw.groups[7].code()==281&&raw.groups[7].type()==DRW_Variant::INTEGER&&raw.groups[7].i_val()==1
                    &&raw.groups[8].code()==3&&groupText(raw.groups[8],"Edit")
                    &&raw.groups[9].code()==360&&handleAt(9u,xrecordHandle);
                return raw.name=="XRECORD"&&groupText(raw.groups[5],"AcDbXrecord")
                    &&raw.groups[6].code()==280&&raw.groups[6].type()==DRW_Variant::INTEGER&&raw.groups[6].i_val()==1
                    &&raw.groups[7].code()==1070&&raw.groups[7].type()==DRW_Variant::INTEGER&&raw.groups[7].i_val()==0
                    &&raw.groups[8].code()==1070&&raw.groups[8].type()==DRW_Variant::INTEGER&&raw.groups[8].i_val()==1
                    &&raw.groups[9].code()==1070&&raw.groups[9].type()==DRW_Variant::INTEGER&&raw.groups[9].i_val()==1;
            };
            const auto exactSortEntsRaw=[&](const DRW_RawDxfObject& raw) noexcept {
                const auto handleAt=[&](std::size_t at,std::uint32_t expected) {
                    std::uint32_t value=0u;return at<raw.groups.size()
                        &&dx_legacy_block_record_source::handle(raw.groups[at],value)&&value==expected;
                };
                return raw.m_version==DRW::AC1018&&raw.hasRawValues!=binary
                    &&raw.name=="SORTENTSTABLE"&&raw.handle==sortEntsHandle&&raw.parentHandle==rootHandle
                    &&raw.groups.size()==7u&&raw.rawValues.size()==raw.groups.size()
                    &&raw.groups[0].code()==5&&handleAt(0u,sortEntsHandle)
                    &&raw.groups[1].code()==102&&groupText(raw.groups[1],"{ACAD_REACTORS")
                    &&raw.groups[2].code()==330&&handleAt(2u,rootHandle)
                    &&raw.groups[3].code()==102&&groupText(raw.groups[3],"}")
                    &&raw.groups[4].code()==330&&handleAt(4u,rootHandle)
                    &&raw.groups[5].code()==100&&groupText(raw.groups[5],"AcDbSortentsTable")
                    &&raw.groups[6].code()==330&&handleAt(6u,ownerHandle);
            };
            if(root->tType!=DRW::DICTIONARY||root->handle!=rootHandle||root->parentHandle!=ownerHandle
                ||root->hardOwner!=1||root->cloning!=1||root->countCap||!root->hasCompleteDxfEntries()
                ||!root->name.empty()||root->flags!=0||!root->extData.empty()||!root->appData.empty()
                ||!root->reactorHandles.empty()||root->xDictHandle!=0u||root->extensionDictionaryFlag()!=0u
                ||rootRaw->handle!=rootHandle||rootRaw->parentHandle!=ownerHandle
                ||!exactRaw(*rootRaw,rootHandle,ownerHandle,true,true)
                ||sortEntsCount!=1u||sortEntsRawCount!=1u||!sortEnts||!sortEntsRaw
                ||sortEnts->tType!=DRW::SORTENTSTABLE||sortEnts->handle!=sortEntsHandle
                ||sortEnts->parentHandle!=rootHandle||sortEnts->m_blockOwnerHandle!=ownerHandle
                ||!sortEnts->m_entityHandles.empty()||!sortEnts->m_sortHandles.empty()
                ||!sortEnts->name.empty()||sortEnts->flags!=0||!sortEnts->extData.empty()
                ||sortEnts->xDictHandle!=0u||sortEnts->extensionDictionaryFlag()!=0u
                ||!exactReactorAppData(*sortEnts,rootHandle)
                ||!exactSortEntsRaw(*sortEntsRaw)
                ||child->tType!=DRW::DICTIONARY||child->handle!=childHandle||child->parentHandle!=rootHandle
                ||child->hardOwner!=1||child->cloning!=1||child->countCap||!child->hasCompleteDxfEntries()
                ||!child->name.empty()||child->flags!=0||!child->extData.empty()
                ||child->xDictHandle!=0u||child->extensionDictionaryFlag()!=0u
                ||!exactReactorAppData(*child,rootHandle)
                ||childRaw->handle!=childHandle||childRaw->parentHandle!=rootHandle
                ||!exactRaw(*childRaw,childHandle,rootHandle,true,false)
                ||xrecord->tType!=DRW::XRECORD||xrecord->handle!=xrecordHandle||xrecord->parentHandle!=childHandle
                ||xrecord->m_cloning!=1||!exactReactorAppData(*xrecord,childHandle)
                ||!xrecord->name.empty()||xrecord->flags!=0||!xrecord->extData.empty()
                ||xrecord->xDictHandle!=0u||xrecord->extensionDictionaryFlag()!=0u
                ||xrecord->m_dataEntries.size()!=3u||xrecord->m_values.size()!=3u
                ||!xrecord->m_handleValues.empty()||!xrecord->m_rawData.empty()||xrecord->m_rawDataValid
                ||!exactRaw(*xrecordRaw,xrecordHandle,childHandle,false,false)
                ) {fail();return;}
            for(std::size_t i=0u;i<3u;++i)if(xrecord->m_dataEntries[i].code()!=1070
                ||xrecord->m_dataEntries[i].type()!=DRW_Variant::INTEGER
                ||xrecord->m_dataEntries[i].i_val()!=static_cast<int>(i==0u?0u:1u)
                ||xrecord->m_values[i].code()!=1070||xrecord->m_values[i].type()!=DRW_Variant::INTEGER
                ||xrecord->m_values[i].i_val()!=static_cast<int>(i==0u?0u:1u)) {fail();return;}

            const auto rootStructural=rootInput->second,childStructural=childInput->second;
            const auto contextMatches=[&](const std::shared_ptr<const Capture::StructuralInput>& input,
                                          const DRW_RawDxfObject& raw,const char* name) {
                return input&&input->paired&&input->kind==dxfRW::DxfStructuralSourceView::Kind::Dictionary
                    &&input->container==&data&&input->generation==s.generation
                    &&input->containerId==identity->containerId&&input->context
                    &&sameContext(*input->context,*identity->context)
                    &&input->physicalStatus==DRW_DxfObjectPhysicalSource::Status::Complete
                    &&input->physical&&same(input->physical,input->physicalOwner)
                    &&input->physical->version==DRW::AC1018&&input->physical->binary==binary
                    &&input->physical->name==name&&input->physical->fields.size()==raw.groups.size()
                    &&input->index<s.structuralInputOwners.size()
                    &&same(input,s.structuralInputOwners[input->index]);
            };
            if(!contextMatches(rootStructural,*rootRaw,"DICTIONARY")
                ||!contextMatches(childStructural,*childRaw,"DICTIONARY")) {fail();return;}
            const auto physicalMatches=[&](const auto& input,const DRW_RawDxfObject& raw,
                                           const Source::Record& record) {
                const auto& physical=*input->physical;
                if(!blockDeliverySpanEqual(physical.marker,record.marker)
                    ||!blockDeliverySpanEqual(physical.endMarker,record.endMarker))return false;
                for(std::size_t i=0u;i<physical.fields.size();++i)
                    if(physical.fields[i].code!=raw.groups[i].code()
                        ||physical.fields[i].span.ignoredComment
                        ||!dx_legacy_identity_join::spanInside(physical.fields[i].span,
                            record.marker,record.endMarker))return false;
                return true;
            };
            const auto ownerInput=s.structuralInputs.find(ownerHandle);
            const auto ownerResource=s.resources.find(ownerHandle);
            const auto* ownerRecord=dx_legacy_identity_join::record(census,index,ownerHandle,
                Source::Kind::TableRecord,Source::Section::Tables,"BLOCK_RECORD",0u);
            const auto* rootRecord=dx_legacy_identity_join::record(census,index,rootHandle,
                Source::Kind::Object,Source::Section::Objects,"DICTIONARY",1u);
            const auto* sortEntsRecord=dx_legacy_identity_join::record(census,index,sortEntsHandle,
                Source::Kind::Object,Source::Section::Objects,"SORTENTSTABLE",1u);
            const auto* childRecord=dx_legacy_identity_join::record(census,index,childHandle,
                Source::Kind::Object,Source::Section::Objects,"DICTIONARY",1u);
            const auto* xrecordRecord=dx_legacy_identity_join::record(census,index,xrecordHandle,
                Source::Kind::Object,Source::Section::Objects,"XRECORD",1u);
            if(ownerInput==s.structuralInputs.end()||!ownerInput->second
                ||ownerResource==s.resources.end()||ownerResource->second.family!=dx_tableResourceFamily::BlockRecord
                ||!ownerResource->second.model||!ownerResource->second.raw) {fail();return;}
            const auto ownerStructural=ownerInput->second;
            const auto ownerModel=std::dynamic_pointer_cast<const DRW_Block_Record>(ownerResource->second.model);
            const auto& ownerRaw=ownerResource->second.raw;
            const auto* ownerTableRecord=ownerModel&&ownerRecord
                ?dx_legacy_identity_join::record(census,index,ownerModel->parentHandle,
                    Source::Kind::TableControl,Source::Section::Tables,"TABLE",0u):nullptr;
            const dx_legacy_block_record_source::Span* extensionSpan=nullptr;
            std::size_t extensionSpanCount=0u;
            for(const auto& span:ownerStructural->legacyBlockRecordProfile.spans)
                if(span.role==dx_legacy_block_record_source::Role::ExtensionDictionary) {
                    ++extensionSpanCount;extensionSpan=&span;
                }
            // TABLES records do not publish DRW_DxfObjectPhysicalSource fields;
            // bind this selected row through its physical census record/table
            // control and the same-read paired raw/profile capture instead.
            if(!ownerRecord||!ownerTableRecord||ownerRecord->table>=census.records.size()
                ||ownerTableRecord!=&census.records[ownerRecord->table]
                ||!dx_legacy_identity_join::sameName(ownerTableRecord->tableName,"BLOCK_RECORD")
                ||!ownerModel||!ownerRaw||!ownerStructural->paired
                ||ownerStructural->kind!=dxfRW::DxfStructuralSourceView::Kind::BlockRecord
                ||!ownerStructural->legacyBlockRecordReplayMatched
                ||!ownerStructural->legacyBlockRecordProfile.complete()||extensionSpanCount!=1u||!extensionSpan
                ||ownerStructural->originalState.first||ownerStructural->originalState.second
                ||ownerStructural->container!=&data||ownerStructural->generation!=s.generation
                ||ownerStructural->containerId!=identity->containerId||!ownerStructural->context
                ||!sameContext(*ownerStructural->context,*identity->context)
                ||ownerStructural->index>=s.structuralInputOwners.size()
                ||!same(ownerStructural,s.structuralInputOwners[ownerStructural->index])
                ||!same(ownerStructural->model,ownerResource->second.model)
                ||!same(ownerStructural->raw,ownerRaw)
                ||ownerRaw->m_version!=DRW::AC1018||ownerRaw->name!="BLOCK_RECORD"
                ||ownerRaw->hasRawValues==census.binary||ownerRaw->handle!=ownerHandle
                ||ownerRaw->parentHandle!=ownerModel->parentHandle
                ||ownerModel->tType!=DRW::BLOCK_RECORD||ownerModel->handle!=ownerHandle
                ||ownerModel->xDictHandle!=rootHandle||extensionSpan->handle!=rootHandle
                ||extensionSpan->index>=ownerRaw->groups.size()
                ||ownerRaw->groups[extensionSpan->index].code()!=360
                ) {fail();return;}
            std::uint32_t rawExtensionHandle=0u;
            if(!dx_legacy_block_record_source::handle(ownerRaw->groups[extensionSpan->index],rawExtensionHandle)
                ||rawExtensionHandle!=rootHandle) {fail();return;}
            if(!rootRecord||!sortEntsRecord||!childRecord||!xrecordRecord
                ||rootRecord->marker.ordinal>=childRecord->marker.ordinal
                ||rootRecord->marker.ordinal>=sortEntsRecord->marker.ordinal
                ||sortEntsRecord->marker.ordinal>=childRecord->marker.ordinal
                ||childRecord->marker.ordinal>=xrecordRecord->marker.ordinal
                ||!physicalMatches(rootStructural,*rootRaw,*rootRecord)
                ||!physicalMatches(childStructural,*childRaw,*childRecord)) {fail();return;}
            std::size_t liveRootCount=0u,liveChildCount=0u,liveXrecordCount=0u;
            const DRW_Dictionary* liveRoot=nullptr;const DRW_Dictionary* liveChild=nullptr;
            const DRW_XRecord* liveXrecord=nullptr;
            for(const auto& dictionary:data.dictionaries) {
                if(dictionary.handle==rootHandle){++liveRootCount;liveRoot=&dictionary;}
                if(dictionary.handle==childHandle){++liveChildCount;liveChild=&dictionary;}
            }
            for(const auto& record:data.xRecords)if(record.handle==xrecordHandle) {
                ++liveXrecordCount;liveXrecord=&record;
            }
            const auto sameDictionary=[&](const DRW_Dictionary* live,const DRW_Dictionary& source,
                                          std::uint32_t handle,std::uint32_t parent) {
                return live&&live->tType==DRW::DICTIONARY&&live->handle==handle&&live->parentHandle==parent
                    &&live->hardOwner==1&&live->cloning==1&&!live->countCap&&live->hasCompleteDxfEntries()
                    &&live->sameSelectedDxfEntryState(source)&&standardDwgModelsEqual(*live,source,DRW::AC1018,dwgObjType::DICTIONARY);
            };
            if(liveRootCount!=1u||liveChildCount!=1u||liveXrecordCount!=1u
                ||!sameDictionary(liveRoot,*root,rootHandle,ownerHandle)
                ||!sameDictionary(liveChild,*child,childHandle,rootHandle)
                ||!liveXrecord||!standardDwgModelsEqual(*liveXrecord,*xrecord,DRW::AC1018,dwgObjType::XRECORD)) {fail();return;}
            std::size_t retained=sizeof(Chain)+8u*sizeof(void*),rootBytes=0u,childBytes=0u,xrecordBytes=0u,sortEntsBytes=0u,sortEntsItems=0u;
            std::size_t items=0u;
            if(!estimateDictionaryTypedBytes(*root,rootBytes,items)
                ||!estimateDictionaryTypedBytes(*child,childBytes,items)
                ||!estimateXRecordTypedBytes(*xrecord,xrecordBytes,items)
                ||!estimateSortEntsTypedBytes(*sortEnts,sortEntsBytes,sortEntsItems)
                ||!addAssociativeRetainedBytes(rootBytes,retained)
                ||!addAssociativeRetainedBytes(childBytes,retained)
                ||!addAssociativeRetainedBytes(xrecordBytes,retained)
                ||!addAssociativeRetainedBytes(sortEntsBytes,retained)
                ||!addAssociativeRetainedBytes(rootRaw->groups.size()*sizeof(DRW_Variant),retained)
                ||!addAssociativeRetainedBytes(childRaw->groups.size()*sizeof(DRW_Variant),retained)
                ||!addAssociativeRetainedBytes(xrecordRaw->groups.size()*sizeof(DRW_Variant),retained)
                ||!addAssociativeRetainedBytes(sortEntsRaw->groups.size()*sizeof(DRW_Variant),retained)
                ||bytes>s.maxLegacyBlockRecordXDictionaryBytes
                ||retained>s.maxLegacyBlockRecordXDictionaryBytes-bytes) {fail();return;}
            auto saved=std::make_shared<Chain>();saved->identity=identity;
            saved->ownerStructural=ownerStructural;
            saved->rootStructural=rootStructural;saved->childStructural=childStructural;
            saved->rootModel=root;saved->childModel=child;
            saved->sortEntsModel=std::make_shared<const DRW_SortEntsTable>(*sortEnts);
            saved->sortEntsRaw=std::make_shared<const DRW_RawDxfObject>(*sortEntsRaw);
            saved->xrecordModel=xrecord;saved->xrecordRaw=xrecordRaw;
            saved->blockRecord=static_cast<std::size_t>(ownerRecord-census.records.data());
            saved->root=static_cast<std::size_t>(rootRecord-census.records.data());
            saved->sortEnts=static_cast<std::size_t>(sortEntsRecord-census.records.data());
            saved->child=static_cast<std::size_t>(childRecord-census.records.data());
            saved->xrecord=static_cast<std::size_t>(xrecordRecord-census.records.data());
            saved->ownerHandle=ownerHandle;saved->rootHandle=rootHandle;saved->sortEntsHandle=sortEntsHandle;
            saved->childHandle=childHandle;saved->xrecordHandle=xrecordHandle;
            if(!chains.emplace(ownerHandle,std::move(saved)).second) {fail();return;}
            bytes+=retained;
        }
        s.legacyBlockRecordXDictionaryChains.swap(chains);
        s.legacyBlockRecordXDictionaryBytes=bytes;s.legacyBlockRecordXDictionaryWork=work;
    } catch(...) {fail();}
}

void dx_iface::finishLegacyEntitiesCompoundJoins(dx_data& data) noexcept {
    using Join=dx_data::TableDxfSourceCapture::LegacyEntitiesCompoundJoin;
    using Proof=dx_data::TableDxfSourceCapture::EntitiesCompoundProof;auto& s=data.m_tableDxfSource;
    if(s.version!=DRW::AC1018||!s.legacyIdentityObservation||s.legacyIdentityCaptureFailed)return;
    const auto fail=[&]() noexcept {s.legacyEntitiesCompoundFailed=true;s.legacyEntitiesCompoundJoins.clear();
        s.legacyEntitiesCompoundBytes=s.legacyEntitiesCompoundWork=0u;};
    const auto same=[](const auto& a,const auto& b) noexcept {return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
    const auto contextEqual=[](const auto& a,const auto& b) noexcept {
        return a.captured&&b.captured&&std::tie(a.sourceVersion,a.codecVersion,a.codecCodePage,a.declaration,
            a.hasDeclaration,a.compatibilityProfile,a.textEncoding,a.codePagePolicy,a.binary,a.applyExtrusion)
            ==std::tie(b.sourceVersion,b.codecVersion,b.codecCodePage,b.declaration,
            b.hasDeclaration,b.compatibilityProfile,b.textEncoding,b.codePagePolicy,b.binary,b.applyExtrusion);
    };
    const auto& identity=s.legacyIdentityObservation;
    if(!same(identity,s.legacyIdentityObservationOwner)||!identity->source||!identity->context
        ||!same(identity->source,s.legacyIdentitySourceOwner)||!identity->deliveryTicket||!s.legacyIdentityContextSnapshot
        ||identity->container!=&data||identity->generation!=s.generation||s.generation!=data.importGeneration
        ||!identity->containerId||identity->containerId!=data.m_entitiesContainerIdentity.value
        ||s.contextFailed||!s.successful||!s.closed||s.reader||s.entitiesReadInput
        ||s.entitiesCaptureFailed||s.entitiesDeliveryCaptureFailed||s.entitiesCompoundCaptureFailed) {fail();return;}
    const auto& census=*identity->source;std::size_t bytes=0u,work=0u,depth=1u;
    for(auto n=census.candidates.size();n;n>>=1u)++depth;
    if(!addAssociativeSlotBytes(census.candidates.size(),sizeof(std::pair<const std::uint64_t,dx_legacy_identity_join::Hit>)+12u*sizeof(void*),bytes)
        ||!addAssociativeSlotBytes(census.records.size(),sizeof(std::uint8_t),bytes)
        ||!addAssociativeSlotBytes(census.records.size(),128u,work)
        ||!addAssociativeSlotBytes(census.candidates.size(),128u,work)
        ||!addAssociativeSlotBytes(s.entitiesDeliveries.size(),512u,work)
        ||!addAssociativeSlotBytes(s.entitiesCompoundAudits.size(),512u,work)
        ||work>s.maxLegacyEntitiesCompoundWork/(depth+8u)||bytes>s.maxLegacyEntitiesCompoundBytes) {fail();return;}
    work*=depth+8u;
    for(const auto& candidate:census.candidates) {
        if(!addAssociativeSlotBytes(candidate.lexeme.size(),4u,work)||!addAssociativeSlotBytes(candidate.rawValue.size(),2u,work)
            ||work>s.maxLegacyEntitiesCompoundWork) {fail();return;}
    }
    std::size_t contextWork=0u;
    if(!addAssociativeSlotBytes(identity->context->codecCodePage.size(),4u,contextWork)
        ||!addAssociativeSlotBytes(identity->context->declaration.size(),4u,contextWork)
        ||!addAssociativeSlotBytes(s.legacyIdentityContextSnapshot->codecCodePage.size(),4u,contextWork)
        ||!addAssociativeSlotBytes(s.legacyIdentityContextSnapshot->declaration.size(),4u,contextWork)
        ||work>s.maxLegacyEntitiesCompoundWork||contextWork>s.maxLegacyEntitiesCompoundWork-work) {fail();return;}
    work+=contextWork;
    if(!contextEqual(*identity->context,*s.legacyIdentityContextSnapshot)
        ||identity->context->sourceVersion!=DRW::AC1018||identity->context->codecVersion!=DRW::AC1015
        ||identity->context->applyExtrusion||identity->context->binary!=census.binary
        ||entitiesDeliveryReport(data).state!=EntitiesDeliveryState::ObservedTransportComplete
        ||s.entitiesCompoundAudits.size()!=s.entitiesDeliveries.size()
        ||s.entitiesCompoundOwners.size()!=s.entitiesCompoundAudits.size()) {fail();return;}
    try {
        dx_legacy_identity_join::Index index;if(!dx_legacy_identity_join::buildIndex(census,index)){fail();return;}
        for(std::size_t section=0;section<s.entitiesCompoundAudits.size();++section) {
            const auto& audit=s.entitiesCompoundAudits[section];const auto& row=s.entitiesDeliveries[section];
            if(!audit||!same(audit,s.entitiesCompoundOwners[section])||audit->section!=section
                ||audit->container!=&data||audit->generation!=s.generation||audit->containerId!=data.m_entitiesContainerIdentity.value
                ||!same(audit->physical,row.physical)||!same(audit->delivery,row.delivery)||!same(audit->observed,row.observed)
                ||!same(audit->context,row.context)||!audit->context||!s.entitiesSources[section].ticket){fail();return;}
            std::size_t textWork=0u;
            if(!addAssociativeSlotBytes(audit->context->codecCodePage.size(),2u,textWork)
                ||!addAssociativeSlotBytes(audit->context->declaration.size(),2u,textWork)
                ||!addAssociativeSlotBytes(identity->context->codecCodePage.size(),2u,textWork)
                ||!addAssociativeSlotBytes(identity->context->declaration.size(),2u,textWork)
                ||!addAssociativeSlotBytes(audit->proofs.size(),512u*(depth+8u),textWork)
                ||work>s.maxLegacyEntitiesCompoundWork||textWork>s.maxLegacyEntitiesCompoundWork-work) {fail();return;}
            work+=textWork;if(!contextEqual(*audit->context,*identity->context)){fail();return;}
            for(std::size_t p=0;p<audit->proofs.size();++p) {
                const auto& proof=audit->proofs[p];
                if(!proof.compound||proof.state!=Proof::State::ProfileMismatch||!proof.modeledMatched
                    ||proof.next<proof.first||proof.next-proof.first!=3u||proof.first>=audit->physical->records.size()
                    ||proof.next>audit->physical->records.size()||proof.profiles.size()!=3u||proof.replayStates.size()!=3u)continue;
                if(!std::all_of(proof.profiles.begin(),proof.profiles.end(),[](const auto& v){return v.reason==dx_attdef_source::Reason::Revision;})
                    ||proof.dispatch>=audit->delivery->dispatches.size()||proof.event>=audit->observed->size()
                    ||audit->delivery->dispatches[proof.dispatch].firstEvent!=proof.event)continue;
                const auto& observed=(*audit->observed)[proof.event];
                if(!observed.valueObserved||!observed.model||observed.modelUnavailable||!observed.compoundStatesCaptured
                    ||observed.compoundStates.size()!=proof.replayStates.size())continue;
                bool statesMatch=true;
                for(std::size_t i=0u;i<proof.replayStates.size();++i)
                    if(!proof.replayStates[i].hasNoPendingXdata()||!observed.compoundStates[i].hasNoPendingXdata()
                        ||!(proof.replayStates[i]==observed.compoundStates[i])) {statesMatch=false;break;}
                if(!statesMatch)continue;
                std::size_t scan=0u,extra=0u,localBytes=sizeof(Join)+16u*sizeof(void*);
                for(std::size_t i=proof.first;i<proof.next;++i) {
                    const auto& record=audit->physical->records[i];
                    if(record.groups.size()!=record.rawValues.size()||record.groups.size()!=record.spans.size()
                        ||!addAssociativeSlotBytes(record.groups.size(),128u,scan)
                        ||!addAssociativeSlotBytes(record.name.size(),2u,scan)) {fail();return;}
                }
                if(work>s.maxLegacyEntitiesCompoundWork||scan>s.maxLegacyEntitiesCompoundWork-work) {fail();return;}
                work+=scan;
                for(std::size_t i=proof.first;i<proof.next;++i) {
                    const auto& record=audit->physical->records[i];
                    for(const auto& group:record.groups)if(group.type()==DRW_Variant::STRING&&group.content.s
                        &&!addAssociativeSlotBytes(group.content.s->size(),8u,extra)){fail();return;}
                    for(const auto& raw:record.rawValues)if(!addAssociativeSlotBytes(raw.size(),4u,extra)){fail();return;}
                }
                if(work>s.maxLegacyEntitiesCompoundWork||extra>s.maxLegacyEntitiesCompoundWork-work
                    ||bytes>s.maxLegacyEntitiesCompoundBytes||localBytes>s.maxLegacyEntitiesCompoundBytes-bytes) {fail();return;}
                work+=extra;bytes+=localBytes;
                dx_legacy_attribute_compound_join::Result joined;
                if(!dx_legacy_attribute_compound_join::join(*audit->physical,*audit->delivery,census,index,proof.first,proof.dispatch,joined))continue;
                auto saved=std::make_shared<Join>();saved->identity=identity;saved->audit=audit;saved->proof=p;
                saved->ownerRecord=joined.ownerRecord;saved->root=joined.root.self;saved->attribute=joined.attribute.self;saved->footer=joined.footer.self;
                if(!s.legacyEntitiesCompoundJoins.emplace(saved->root,std::move(saved)).second){fail();return;}
            }
        }
        s.legacyEntitiesCompoundBytes=bytes;s.legacyEntitiesCompoundWork=work;
    }catch(...) {fail();}
}

bool dx_iface::legacyBlockRefSourceRelation(const dx_data& data,std::uint32_t blockId,std::uint32_t insertId,std::size_t limit,std::size_t bytesLimit,blockref_source_relation::Result& output) noexcept {
 try {output={};const auto& capture=data.m_tableDxfSource;
  const auto own=[](const auto& a,const auto& b) noexcept {return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
  if(!capture.wholeSelected||!capture.wholePending||!capture.wholeFinished||capture.wholeFailed||!capture.wholeInput
    ||!own(capture.wholeInput,capture.wholeInputOwner)||!capture.wholeInput->source
    ||!own(capture.wholeInput->source,capture.wholeSourceOwner)||capture.wholeInput->container!=&data
    ||capture.wholeInput->generation!=data.importGeneration||capture.wholeInput->generation!=capture.generation
    ||!capture.wholeInput->containerId||capture.wholeInput->containerId!=data.m_entitiesContainerIdentity.value)return false;
  const auto& whole=*capture.wholeInput->source;const auto& s=data.m_tableDxfSource;std::size_t work=0,bytes=0;
  const auto pay=[&](std::size_t n,std::size_t unit){if(unit&&n>limit/unit)return false;const auto amount=n*unit;if(work>limit||amount>limit-work)return false;work+=amount;return true;};
  if(s.entitiesSources.size()!=s.entitiesDeliveries.size()
   ||!pay(s.entitiesSources.size(),1024u)||!pay(s.entitiesDeliveries.size(),1024u)||!pay(1u,8192u))return false;
  using S=dx_data::TableDxfSourceCapture;if(data.importGeneration!=1u||s.generation!=1u||s.contextFailed||!s.closed||!s.successful||s.reader||s.entitiesReadInput
   ||s.legacyIdentityCaptureFailed||!s.legacyIdentityObservation||!s.legacyIdentityObservationOwner||!s.legacyIdentityContextSnapshot
   ||s.legacyIdentityObservation->container!=&data||s.legacyIdentityObservation->generation!=s.generation
   ||s.legacyIdentityObservation->containerId!=data.m_entitiesContainerIdentity.value
   ||s.legacyIdentityObservation.get()!=s.legacyIdentityObservationOwner.get()||s.legacyIdentityObservation.owner_before(s.legacyIdentityObservationOwner)||s.legacyIdentityObservationOwner.owner_before(s.legacyIdentityObservation)
   ||dx_iface::entitiesDeliveryReport(data).state!=dx_iface::EntitiesDeliveryState::ObservedTransportComplete)return false;
  const auto& identity=*s.legacyIdentityObservation;if(!identity.source||!identity.context||!identity.deliveryTicket||!s.legacyIdentitySourceOwner
   ||identity.source.get()!=s.legacyIdentitySourceOwner.get()||identity.source.owner_before(s.legacyIdentitySourceOwner)||s.legacyIdentitySourceOwner.owner_before(identity.source)
   ||whole.version()!=DRW::AC1018||whole.binary()!=identity.source->binary)return false;
  const auto rec=s.structuralInputs.find(blockId);const auto en=s.legacyEntitiesCompoundJoins.find(insertId);
  if(rec==s.structuralInputs.end()||!rec->second||en==s.legacyEntitiesCompoundJoins.end()||!en->second)return false;
  const auto sameOwner=[](const auto&a,const auto&b){return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
  const auto& row=*rec->second;const auto& j=*en->second;if(!row.raw||!row.model||!row.context||!row.paired||row.kind!=dxfRW::DxfStructuralSourceView::Kind::BlockRecord
   ||row.originalState.first||row.originalState.second||!row.legacyBlockRecordReplayMatched||!row.legacyBlockRecordProfile.complete()
   ||row.container!=&data||row.generation!=s.generation||row.containerId!=identity.containerId||row.index>=s.structuralInputOwners.size()||!sameOwner(s.structuralInputOwners[row.index],rec->second)
   ||j.identity.get()!=s.legacyIdentityObservation.get()||j.identity.owner_before(s.legacyIdentityObservation)||s.legacyIdentityObservation.owner_before(j.identity)||!j.audit||!j.audit->context||j.proof>=j.audit->proofs.size())return false;
  if(j.audit->section>=s.entitiesCompoundAudits.size()||j.audit->section>=s.entitiesCompoundOwners.size()||j.audit->section>=s.entitiesSources.size()||j.audit->section>=s.entitiesDeliveries.size()
   ||!sameOwner(j.audit,s.entitiesCompoundAudits[j.audit->section])||!sameOwner(j.audit,s.entitiesCompoundOwners[j.audit->section])
   ||!sameOwner(j.audit->physical,s.entitiesSources[j.audit->section].physical)||!s.entitiesSources[j.audit->section].ticket
   ||!sameOwner(j.audit->delivery,s.entitiesDeliveries[j.audit->section].delivery)||!sameOwner(j.audit->observed,s.entitiesDeliveries[j.audit->section].observed)
   ||!sameOwner(j.audit->context,s.entitiesDeliveries[j.audit->section].context))return false;
  const auto resource=s.resources.find(blockId);if(resource==s.resources.end()||!sameOwner(row.model,resource->second.model)||!sameOwner(row.raw,resource->second.raw))return false;
  for(const auto* context:{identity.context.get(),s.legacyIdentityContextSnapshot.get(),row.context.get(),j.audit->context.get(),&capture.wholeInput->context})
   if(!pay(context->codecCodePage.size(),4u)||!pay(context->declaration.size(),4u))return false;
  const auto same=[](const S::EntitiesReadContext&a,const S::EntitiesReadContext&b){return a.captured&&b.captured&&std::tie(a.sourceVersion,a.codecVersion,a.codecCodePage,a.declaration,a.hasDeclaration,a.compatibilityProfile,a.textEncoding,a.codePagePolicy,a.applyExtrusion,a.binary)==std::tie(b.sourceVersion,b.codecVersion,b.codecCodePage,b.declaration,b.hasDeclaration,b.compatibilityProfile,b.textEncoding,b.codePagePolicy,b.applyExtrusion,b.binary);};
  if(!same(*identity.context,*s.legacyIdentityContextSnapshot)||!same(*identity.context,*row.context)||!same(*identity.context,*j.audit->context)||!same(*identity.context,capture.wholeInput->context)
   ||identity.context->sourceVersion!=DRW::AC1018||identity.context->codecVersion!=DRW::AC1015||identity.context->binary!=whole.binary())return false;
  const auto& census=*identity.source;std::size_t depth=8u;for(auto n=census.candidates.size();n;n>>=1u)++depth;
  const auto payBytes=[&](std::size_t n,std::size_t unit){if(unit&&n>bytesLimit/unit)return false;const auto amount=n*unit;if(bytes>bytesLimit||amount>bytesLimit-bytes)return false;bytes+=amount;return true;};
  if(!payBytes(census.candidates.size(),sizeof(std::pair<const std::uint64_t,dx_legacy_identity_join::Hit>)+12u*sizeof(void*))
    ||!payBytes(census.records.size(),sizeof(std::uint8_t))||!pay(census.records.size(),128u)||!pay(census.candidates.size(),128u*depth))return false;
  for(const auto& c:census.candidates)if(!pay(c.lexeme.size(),4u)||!pay(c.rawValue.size(),2u))return false;
  dx_legacy_identity_join::Index ix;try{if(!dx_legacy_identity_join::buildIndex(census,ix))return false;}catch(...){return false;}
  const auto* physical=dx_legacy_identity_join::record(census,ix,blockId,DRW_DxfIdentitySource::Kind::TableRecord,DRW_DxfIdentitySource::Section::Tables,"BLOCK_RECORD",0u);
  if(!physical||physical->endMarker.ordinal<=physical->marker.ordinal||physical->endMarker.ordinal>whole.fieldCount()||!pay(physical->endMarker.ordinal-physical->marker.ordinal,1024u)||!pay(row.raw->groups.size(),1024u))return false;
  for(std::size_t i=physical->marker.ordinal-1u;i<physical->endMarker.ordinal;++i){const auto f=whole.field(i);if(!whole.bounds(f)||!pay(f.valueSize,8u)||!pay(f.rawSize,8u))return false;}
  for(const auto& g:row.raw->groups)if(g.type()==DRW_Variant::STRING&&g.content.s&&!pay(g.content.s->size(),8u))return false;
  for(const auto& raw:row.raw->rawValues)if(!pay(raw.size(),8u))return false;
  const auto& p=j.audit->proofs[j.proof];dx_legacy_attribute_compound_join::Result entity;blockref_source_relation::Result result;
  if(!j.audit->physical||!j.audit->delivery||p.next<p.first||p.next-p.first!=3u||p.next>j.audit->physical->records.size())return false;
  for(std::size_t i=p.first;i<p.next;++i){const auto& r=j.audit->physical->records[i];if(r.groups.size()!=r.rawValues.size()||!pay(r.groups.size(),512u)||!pay(r.name.size(),4u))return false;}
  for(std::size_t i=p.first;i<p.next;++i){const auto& r=j.audit->physical->records[i];for(const auto& g:r.groups)if(g.type()==DRW_Variant::STRING&&g.content.s&&!pay(g.content.s->size(),8u))return false;for(const auto& raw:r.rawValues)if(!pay(raw.size(),8u))return false;}
  if(!p.modeledMatched||p.state!=S::EntitiesCompoundProof::State::ProfileMismatch
   ||!dx_legacy_attribute_compound_join::join(*j.audit->physical,*j.audit->delivery,*identity.source,ix,p.first,p.dispatch,entity))return false;
  if(!blockref_source_relation::match(whole,*identity.source,ix,*row.raw,row.legacyBlockRecordProfile,entity,result)||result.record!=blockId||result.insert!=insertId)return false;
  output=result;return true;
 } catch(...) {output={};return false;}
}

// Verify the selected INSERT name against the complete original BLOCK_RECORD
// table. This is an ASCII source-name census only, not native collation or
// target BLOCK/owner/output authority.
bool dx_iface::legacyBlockRefUniqueSourceName(const dx_data& data,std::uint32_t blockId,std::uint32_t insertId,
        std::size_t limit,std::size_t bytesLimit) noexcept {
 try {
  blockref_source_relation::Result relation;
  // Conservative independent shares bound the aggregate of the prior relation
  // and this census, even though each component fails without retaining state.
  const auto workLimit=limit/2u,memLimit=bytesLimit/2u;
  if(!legacyBlockRefSourceRelation(data,blockId,insertId,workLimit,memLimit,relation))return false;
  const auto& s=data.m_tableDxfSource;const auto& census=*s.legacyIdentityObservation->source;
  const auto& whole=*s.wholeInput->source;
  const auto pay = [&](std::size_t n, std::size_t unit, std::size_t &used,
                       std::size_t cap) noexcept {
    if (unit && n > cap / unit)
      return false;
    const auto amount = n * unit;
    if (used > cap || amount > cap - used)
      return false;
    used += amount;
    return true;
  };
  const auto validName = [](std::string_view text) noexcept {
    if (text.empty() || text.size() > 255u)
      return false;
    for (unsigned char c : text)
      if (c <= 32u || c >= 127u || c == '\\')
        return false;
    return true;
  };
  const auto parseHandle = [](std::string_view text,
                              std::uint32_t &out) noexcept {
    if (text.empty() || text.size() > 16u)
      return false;
    std::uint64_t value = 0u;
    const auto p =
        std::from_chars(text.data(), text.data() + text.size(), value, 16);
    if (p.ec != std::errc{} || p.ptr != text.data() + text.size() || !value ||
        value > UINT32_MAX)
      return false;
    out = static_cast<std::uint32_t>(value);
    return true;
  };
  std::size_t work=0u,bytes=0u,depth=8u;for(auto n=census.candidates.size();n;n>>=1u)++depth;
  if(!pay(census.records.size(),256u,work,workLimit)||!pay(census.sections.size(),256u,work,workLimit)
    ||!pay(census.candidates.size(),128u*depth,work,workLimit)
    ||!pay(census.candidates.size(),sizeof(std::pair<const std::uint64_t,dx_legacy_identity_join::Hit>)+12u*sizeof(void*),bytes,memLimit)
    ||!pay(census.records.size(),sizeof(std::uint8_t),bytes,memLimit))return false;
  for(const auto& c:census.candidates)if(!pay(c.lexeme.size(),4u,work,workLimit)||!pay(c.rawValue.size(),2u,work,workLimit))return false;
  dx_legacy_identity_join::Index index;if(!dx_legacy_identity_join::buildIndex(census,index))return false;
  using S=DRW_DxfIdentitySource;std::size_t tables=0u,tableIndex=S::NoIndex,tablesSection=S::NoIndex;
  for(std::size_t i=0;i<census.sections.size();++i)if(census.sections[i].kind==S::Section::Tables){++tables;tablesSection=i;}
  if(tables!=1u)return false;
  for(std::size_t i=0;i<census.records.size();++i){const auto& r=census.records[i];
   if(r.kind==S::Kind::TableControl&&r.section==tablesSection&&dx_legacy_identity_join::sameName(r.tableName,"BLOCK_RECORD")){
     if (tableIndex != S::NoIndex)
       return false;
     tableIndex = i;
   }
  }
  if(tableIndex==S::NoIndex||!relation.name.ordinal||relation.name.ordinal>whole.fieldCount())return false;
  const auto selected=whole.field(relation.name.ordinal-1u);if(selected.code!=2||selected.kind!=DxfReadRecordView::Text
    ||!whole.bounds(selected)||selected.ordinal!=relation.name.ordinal||selected.begin!=relation.name.beginOffset
    ||selected.end!=relation.name.endOffset||selected.ignored!=relation.name.ignoredComment)return false;
  const auto target=whole.value(selected);if(!pay(target.size(),2u,work,workLimit)||!validName(target))return false;
  std::uint32_t tableHandle=0u;const auto& table=census.records[tableIndex];
  for(const auto& item:index.ids)if(item.second.record==tableIndex&&!item.second.ambiguous&&item.first<=UINT32_MAX){
      if (tableHandle)
        return false;
      tableHandle = static_cast<std::uint32_t>(item.first);
    }
  if(!tableHandle||dx_legacy_identity_join::record(census,index,tableHandle,S::Kind::TableControl,S::Section::Tables,"TABLE",0u)!=&table)return false;
  unsigned matches=0u;bool selectedFound=false;
  for(const auto& r:census.records){
   // No record in the selected table may evade the name census by claiming
   // an unknown row type. Its group-2 role is otherwise not qualified.
   if(r.section==tablesSection&&r.table==tableIndex&&r.kind==S::Kind::TableRecord
      &&!dx_legacy_identity_join::sameName(r.name,"BLOCK_RECORD"))return false;
   if(!dx_legacy_identity_join::sameName(r.name,"BLOCK_RECORD"))continue;
   if(r.kind!=S::Kind::TableRecord||r.section!=tablesSection||r.table!=tableIndex
    ||!r.marker.ordinal||r.endMarker.ordinal<=r.marker.ordinal||r.endMarker.ordinal>whole.fieldCount())return false;
   const auto first=r.marker.ordinal-1u,last=r.endMarker.ordinal-1u;if(last>=whole.fieldCount()||!pay(last-first+1u,256u,work,workLimit))return false;
   const auto opening=whole.field(first),closing=whole.field(last);
   if(opening.code!=0||opening.kind!=DxfReadRecordView::Text||!whole.bounds(opening)||whole.value(opening)!="BLOCK_RECORD"
    ||opening.ordinal!=r.marker.ordinal||opening.begin!=r.marker.beginOffset||opening.end!=r.marker.endOffset
    ||closing.code!=0||closing.ordinal!=r.endMarker.ordinal||closing.begin!=r.endMarker.beginOffset||closing.end!=r.endMarker.endOffset)return false;
   unsigned nesting=0u,selfCount=0u,ownerCount=0u,nameCount=0u;bool body=false,xdata=false;std::uint32_t self=0u,owner=0u;
   std::string_view name;std::size_t priorEnd=opening.end;
   for(std::size_t i=first+1u;i<last;++i){const auto f=whole.field(i);
     if (!whole.bounds(f) || f.ordinal != i + 1u || f.begin != priorEnd ||
         f.end <= f.begin || f.code == 0)
       return false;
     priorEnd = f.end;
     if (f.ignored) {
       if (f.code != 999)
         return false;
       continue;
     }
    if(f.code==102){if(xdata||f.kind!=DxfReadRecordView::Text)return false;const auto t=whole.value(f);
     if(!pay(t.size(),2u,work,workLimit))return false;
     if(t=="}"){if(!nesting)return false;--nesting;}
     else if(!t.empty()&&t.front()=='{'){if(++nesting>DRW::kMaxDxfApplicationGroupNesting)return false;
     } else
       return false;
     continue;
    }
    if (nesting)
      continue;
    if (f.code >= 1000) {
      xdata = true;
      continue;
    }
    if (xdata)
      return false;
    if(f.code==100){if(f.kind!=DxfReadRecordView::Text)return false;const auto t=whole.value(f);
      if (!pay(t.size(), 2u, work, workLimit))
        return false;
      if (t == "AcDbBlockTableRecord") {
        if (body)
          return false;
        body = true;
      } else if (body)
        return false;
      continue;
    }
    if(f.code==5||f.code==330){if(body||f.kind!=DxfReadRecordView::Text)return false;
     const auto spelling=whole.value(f);std::uint32_t h=0u;
     if(!pay(spelling.size(),2u,work,workLimit)||!parseHandle(spelling,h))return false;
     if(f.code==5){if(++selfCount!=1u)return false;self=h;}else{if(++ownerCount!=1u)return false;owner=h;}continue;}
    if(f.code==2){if(!body||++nameCount!=1u||f.kind!=DxfReadRecordView::Text)return false;name=whole.value(f);
     if(!pay(name.size(),4u,work,workLimit)||!validName(name))return false;}
   }
   if(priorEnd!=closing.begin||nesting||!body||selfCount!=1u||ownerCount!=1u||owner!=tableHandle||nameCount!=1u
    ||dx_legacy_identity_join::record(census,index,self,S::Kind::TableRecord,S::Section::Tables,"BLOCK_RECORD",0u)!=&r)return false;
   if(dx_legacy_block_record_source::sameAsciiName(name,target)){++matches;if(self==blockId)selectedFound=true;}
  }
  return selectedFound&&matches==1u;
 }catch(...) {return false;}
}

// Selected AC1018 original BLOCK/ENDBLK target identity evidence only.
// No geometry, descendant graph, native collation or output authority.
bool dx_iface::legacyBlockTargetSource(const dx_data& data,std::uint32_t blockId,std::uint32_t insertId,
        std::size_t limit,std::size_t bytesLimit,std::array<std::uint32_t,2>& endpoints) noexcept {
 endpoints={};try {
  const auto priorWork=limit/2u,priorBytes=bytesLimit/2u;
  if(!legacyBlockRefUniqueSourceName(data,blockId,insertId,priorWork,priorBytes))return false;
  blockref_source_relation::Result relation;
  const auto workLimit=limit/4u,memLimit=bytesLimit/4u;
  if(!legacyBlockRefSourceRelation(data,blockId,insertId,workLimit,memLimit,relation))return false;
  const auto& s=data.m_tableDxfSource;const auto& source=*s.legacyIdentityObservation->source;const auto& whole=*s.wholeInput->source;
  const auto pay = [](std::size_t n, std::size_t unit, std::size_t &used,
                      std::size_t cap) noexcept {
    if (unit && n > cap / unit)
      return false;
    const auto amount = n * unit;
    if (used > cap || amount > cap - used)
      return false;
    used += amount;
    return true;
  };
  const auto validName = [](std::string_view name) noexcept {
    if (name.empty() || name.size() > 255u)
      return false;
    for (unsigned char c : name)
      if (c <= 32u || c >= 127u || c == '\\')
        return false;
    return true;
  };
  const auto handle = [](std::string_view text, std::uint32_t &value) noexcept {
    if (text.empty() || text.size() > 16u)
      return false;
    std::uint64_t h = 0u;
    const auto p =
        std::from_chars(text.data(), text.data() + text.size(), h, 16);
    if (p.ec != std::errc{} || p.ptr != text.data() + text.size() || !h ||
        h > UINT32_MAX)
      return false;
    value = static_cast<std::uint32_t>(h);
    return true;
  };
  std::size_t work=0u,bytes=0u,depth=8u;for(auto n=source.candidates.size();n;n>>=1u)++depth;
  if(!pay(source.records.size(),256u,work,workLimit)||!pay(source.sections.size(),256u,work,workLimit)
   ||!pay(source.candidates.size(),128u*depth,work,workLimit)
   ||!pay(source.candidates.size(),sizeof(std::pair<const std::uint64_t,dx_legacy_identity_join::Hit>)+12u*sizeof(void*),bytes,memLimit)
   ||!pay(source.records.size(),sizeof(std::uint8_t),bytes,memLimit))return false;
  for(const auto& candidate:source.candidates)if(!pay(candidate.lexeme.size(),4u,work,workLimit)||!pay(candidate.rawValue.size(),2u,work,workLimit))return false;
  dx_legacy_identity_join::Index index;if(!dx_legacy_identity_join::buildIndex(source,index))return false;
  if(!relation.name.ordinal||relation.name.ordinal>whole.fieldCount())return false;
  const auto f=whole.field(relation.name.ordinal-1u);if(f.code!=2||f.kind!=DxfReadRecordView::Text||!whole.bounds(f)
   ||f.ordinal!=relation.name.ordinal||f.begin!=relation.name.beginOffset||f.end!=relation.name.endOffset)return false;
  const auto target=whole.value(f);if(!pay(target.size(),4u,work,workLimit)||!validName(target))return false;
  using S=DRW_DxfIdentitySource;std::size_t section=S::NoIndex,count=0u;
  for(std::size_t i=0u;i<source.sections.size();++i)if(source.sections[i].kind==S::Section::Blocks){section=i;++count;}
  if(count!=1u)return false;
  struct Endpoint {std::uint32_t self=0u,owner=0u;std::string_view name,alt;};
  const auto readEndpoint=[&](const S::Record& record,bool begin,Endpoint& out) {
   if(record.kind!=S::Kind::Entity||record.section!=section||!record.marker.ordinal
    ||record.endMarker.ordinal<=record.marker.ordinal||record.endMarker.ordinal>whole.fieldCount())return false;
   const auto first=record.marker.ordinal-1u,last=record.endMarker.ordinal-1u;
   if(last>=whole.fieldCount()||!pay(last-first+1u,256u,work,workLimit))return false;
   const auto opening=whole.field(first),closing=whole.field(last);const auto marker=begin?"BLOCK":"ENDBLK";
   if(opening.code!=0||opening.kind!=DxfReadRecordView::Text||!whole.bounds(opening)||whole.value(opening)!=marker
    ||opening.ordinal!=record.marker.ordinal||opening.begin!=record.marker.beginOffset||opening.end!=record.marker.endOffset
    ||closing.code!=0||closing.ordinal!=record.endMarker.ordinal||closing.begin!=record.endMarker.beginOffset||closing.end!=record.endMarker.endOffset)return false;
   unsigned self=0u,owner=0u,name=0u,alt=0u,nesting=0u;bool body=false,xdata=false;std::size_t prior=opening.end;
   for(std::size_t i=first+1u;i<last;++i){const auto v=whole.field(i);
     if (!whole.bounds(v) || v.ordinal != i + 1u || v.begin != prior ||
         v.end <= v.begin || v.code == 0)
       return false;
     prior = v.end;
     if (v.ignored) {
       if (v.code != 999)
         return false;
       continue;
     }
    if(v.code==102){if(xdata||v.kind!=DxfReadRecordView::Text)return false;const auto t=whole.value(v);
      if (!pay(t.size(), 2u, work, workLimit))
        return false;
      if (t == "}") {
        if (!nesting)
          return false;
        --nesting;
      } else if (!t.empty() && t.front() == '{') {
        if (++nesting > DRW::kMaxDxfApplicationGroupNesting)
          return false;
      } else
        return false;
      continue;
    }
    if (nesting)
      continue;
    if (v.code >= 1000) {
      xdata = true;
      continue;
    }
    if (xdata)
      return false;
    if(v.code==100){if(v.kind!=DxfReadRecordView::Text)return false;const auto t=whole.value(v);
      if (!pay(t.size(), 2u, work, workLimit))
        return false;
      if (t == (begin ? "AcDbBlockBegin" : "AcDbBlockEnd")) {
        if (body)
          return false;
        body = true;
      } else if (body)
        return false;
      continue;
    }
    if(v.code==5||v.code==330){if(body||v.kind!=DxfReadRecordView::Text)return false;const auto t=whole.value(v);std::uint32_t h=0u;
      if (!pay(t.size(), 2u, work, workLimit) || !handle(t, h))
        return false;
      if (v.code == 5) {
        if (++self != 1u)
          return false;
        out.self = h;
      } else {
        if (++owner != 1u)
          return false;
        out.owner = h;
      }
      continue;
    }
    if(begin&&(v.code==2||v.code==3)){if(!body||v.kind!=DxfReadRecordView::Text)return false;const auto t=whole.value(v);
      if (!pay(t.size(), 4u, work, workLimit) || !validName(t))
        return false;
      if (v.code == 2) {
        if (++name != 1u)
          return false;
        out.name = t;
      } else {
        if (++alt != 1u)
          return false;
        out.alt = t;
      }
    }
   }
   return prior==closing.begin&&!nesting&&body&&self==1u&&owner==1u&&(!begin||(name==1u&&alt==1u))
    &&dx_legacy_identity_join::record(source,index,out.self,S::Kind::Entity,S::Section::Blocks,marker,1u)==&record;
  };
  bool open=false,selected=false;Endpoint start{};std::array<std::uint32_t,2> found{};unsigned matches=0u;
  for(const auto& row:source.records){if(row.section!=section)continue;
   if(dx_legacy_identity_join::sameName(row.name,"BLOCK")){if(open)return false;start={};if(!readEndpoint(row,true,start))return false;
    const bool same=dx_legacy_block_record_source::sameAsciiName(start.name,target);
    if(!dx_legacy_block_record_source::sameAsciiName(start.name,start.alt))return false;
    selected=same||start.owner==blockId;if(selected){if(!same||start.owner!=blockId||++matches!=1u)return false;found[0]=start.self;}open=true;
   }else if(dx_legacy_identity_join::sameName(row.name,"ENDBLK")){if(!open)return false;Endpoint end{};if(!readEndpoint(row,false,end)||end.owner!=start.owner)return false;
     if (selected)
       found[1] = end.self;
     open = false;
     selected = false;
   }else if(!open)return false;
  }
  if (open || matches != 1u || !found[0] || !found[1] || found[0] == found[1])
    return false;
  endpoints = found;
  return true;
 }catch(...){endpoints={};return false;}
}

// Selected original ATTRIB tag to uniquely scoped ATTDEF source evidence.
// This is not a child-model, graph, native semantics or output certificate.
bool dx_iface::legacyCompoundAttdefSource(const dx_data& data,std::uint32_t blockId,std::uint32_t insertId,
        std::size_t limit,std::size_t bytesLimit,std::uint32_t& result) noexcept {
 result=0u;try {
  std::array<std::uint32_t,2> endpoints{};const auto workLimit=limit/2u,memLimit=bytesLimit/2u;
  if(!legacyBlockTargetSource(data,blockId,insertId,workLimit,memLimit,endpoints))return false;
  const auto& s=data.m_tableDxfSource;const auto& source=*s.legacyIdentityObservation->source;const auto& whole=*s.wholeInput->source;
  const auto pay = [](std::size_t n, std::size_t unit, std::size_t &used,
                      std::size_t cap) noexcept {
    if (unit && n > cap / unit)
      return false;
    const auto amount = n * unit;
    if (used > cap || amount > cap - used)
      return false;
    used += amount;
    return true;
  };
  const auto valid = [](std::string_view text) noexcept {
    if (text.empty() || text.size() > 255u)
      return false;
    for (unsigned char c : text)
      if (c <= 32u || c >= 127u || c == '\\')
        return false;
    return true;
  };
  const auto handle = [](std::string_view text, std::uint32_t &value) noexcept {
    if (text.empty() || text.size() > 16u)
      return false;
    std::uint64_t h = 0u;
    const auto p =
        std::from_chars(text.data(), text.data() + text.size(), h, 16);
    if (p.ec != std::errc{} || p.ptr != text.data() + text.size() || !h ||
        h > UINT32_MAX)
      return false;
    value = static_cast<std::uint32_t>(h);
    return true;
  };
  std::size_t work=0u,bytes=0u,depth=8u;for(auto n=source.candidates.size();n;n>>=1u)++depth;
  if(!pay(source.records.size(),256u,work,workLimit)||!pay(source.candidates.size(),128u*depth,work,workLimit)
   ||!pay(source.candidates.size(),sizeof(std::pair<const std::uint64_t,dx_legacy_identity_join::Hit>)+12u*sizeof(void*),bytes,memLimit)
   ||!pay(source.records.size(),sizeof(std::uint8_t),bytes,memLimit))return false;
  for(const auto& c:source.candidates)if(!pay(c.lexeme.size(),4u,work,workLimit)||!pay(c.rawValue.size(),2u,work,workLimit))return false;
  dx_legacy_identity_join::Index index;if(!dx_legacy_identity_join::buildIndex(source,index))return false;
  const auto join=s.legacyEntitiesCompoundJoins.find(insertId);
  if(join==s.legacyEntitiesCompoundJoins.end()||!join->second||!join->second->audit
   ||!join->second->audit->physical||join->second->proof>=join->second->audit->proofs.size())return false;
  const auto& proof=join->second->audit->proofs[join->second->proof];const auto& records=join->second->audit->physical->records;
  if(proof.next<proof.first||proof.next-proof.first!=3u||proof.next>records.size())return false;
  const auto& attr=records[proof.first+1u];if(!pay(attr.groups.size(),256u,work,workLimit))return false;
  for(const auto& g:attr.groups)if(g.type()==DRW_Variant::STRING&&g.content.s&&!pay(g.content.s->size(),4u,work,workLimit))return false;
  dx_legacy_attribute_compound_profile::Roles roles;if(!dx_legacy_attribute_compound_profile::attribute(attr,DRW::AC1018,roles)
   ||!pay(roles.tag.size(),4u,work,workLimit)||!valid(roles.tag))return false;
  using S=DRW_DxfIdentitySource;const auto b=index.ids.find(endpoints[0]),e=index.ids.find(endpoints[1]);
  if(b==index.ids.end()||e==index.ids.end()||b->second.ambiguous||e->second.ambiguous
   ||b->second.record>=source.records.size()||e->second.record>=source.records.size()||b->second.record>=e->second.record)return false;
  const auto first=b->second.record,last=e->second.record;const auto& block=source.records[first];const auto& end=source.records[last];
  if(block.section!=end.section||!pay(last-first,256u,work,workLimit))return false;
  std::uint32_t found=0u;unsigned matches=0u;
  for(std::size_t i=first+1u;i<last;++i){const auto& row=source.records[i];const auto& before=source.records[i-1u];
   if(row.kind!=S::Kind::Entity||row.section!=block.section||!row.marker.ordinal||row.endMarker.ordinal<=row.marker.ordinal
    ||row.endMarker.ordinal>whole.fieldCount()||before.endMarker.ordinal!=row.marker.ordinal
    ||before.endMarker.beginOffset!=row.marker.beginOffset||before.endMarker.endOffset!=row.marker.endOffset)return false;
   const auto opening=whole.field(row.marker.ordinal-1u);if(!whole.bounds(opening)||opening.code!=0||opening.kind!=DxfReadRecordView::Text
    ||opening.ordinal!=row.marker.ordinal||opening.begin!=row.marker.beginOffset||opening.end!=row.marker.endOffset
    ||!pay(row.name.size(),2u,work,workLimit)||whole.value(opening)!=row.name)return false;
   if(!dx_legacy_identity_join::sameName(row.name,"ATTDEF"))continue;
   // A decoded mixed-case keyword dispatches as ATTDEF. Do not let it
   // evade the source census; this selected profile requires canonical form.
   if(row.name!="ATTDEF")return false;
   const auto start=row.marker.ordinal-1u,finish=row.endMarker.ordinal-1u;
   if(finish>=whole.fieldCount()||!pay(finish-start+1u,256u,work,workLimit))return false;
   const auto closing=whole.field(finish);std::size_t prior=opening.end;unsigned selfCount=0u,ownerCount=0u,tagCount=0u,nesting=0u;
   bool body=false,xdata=false;std::uint32_t self=0u,owner=0u;std::string_view tag;
   for(std::size_t j=start+1u;j<finish;++j){const auto f=whole.field(j);
     if (!whole.bounds(f) || f.ordinal != j + 1u || f.begin != prior ||
         f.end <= f.begin || f.code == 0)
       return false;
     prior = f.end;
     if (f.ignored) {
       if (f.code != 999)
         return false;
       continue;
     }
    if(f.code==102){if(xdata||f.kind!=DxfReadRecordView::Text)return false;const auto t=whole.value(f);
      if (!pay(t.size(), 2u, work, workLimit))
        return false;
      if (t == "}") {
        if (!nesting)
          return false;
        --nesting;
      } else if (!t.empty() && t.front() == '{') {
        if (++nesting > DRW::kMaxDxfApplicationGroupNesting)
          return false;
      } else
        return false;
      continue;
    }
    if (nesting)
      continue;
    if (f.code >= 1000) {
      xdata = true;
      continue;
    }
    if (xdata)
      return false;
    if(f.code==100){if(f.kind!=DxfReadRecordView::Text)return false;const auto t=whole.value(f);
      if (!pay(t.size(), 2u, work, workLimit))
        return false;
      if (t == "AcDbAttributeDefinition") {
        if (body)
          return false;
        body = true;
      } else if (body)
        return false;
      continue;
    }
    if(f.code==5||f.code==330){if(body||f.kind!=DxfReadRecordView::Text)return false;const auto t=whole.value(f);std::uint32_t h=0u;
      if (!pay(t.size(), 2u, work, workLimit) || !handle(t, h))
        return false;
      if (f.code == 5) {
        if (++selfCount != 1u)
          return false;
        self = h;
      } else {
        if (++ownerCount != 1u)
          return false;
        owner = h;
      }
      continue;
    }
    if(f.code==2){if(!body||++tagCount!=1u||f.kind!=DxfReadRecordView::Text)return false;tag=whole.value(f);
     if(!pay(tag.size(),4u,work,workLimit)||!valid(tag))return false;}
   }
   if(prior!=closing.begin||closing.code!=0||closing.ordinal!=row.endMarker.ordinal||closing.begin!=row.endMarker.beginOffset
    ||closing.end!=row.endMarker.endOffset||nesting||!body||selfCount!=1u||ownerCount!=1u||owner!=blockId||tagCount!=1u
    ||dx_legacy_identity_join::record(source,index,self,S::Kind::Entity,S::Section::Blocks,"ATTDEF",0u)!=&row)return false;
   if(dx_legacy_block_record_source::sameAsciiName(tag,roles.tag)){++matches;found=self;}
  }
  const auto& previous=source.records[last-1u];if(previous.endMarker.ordinal!=end.marker.ordinal
   ||previous.endMarker.beginOffset!=end.marker.beginOffset||previous.endMarker.endOffset!=end.marker.endOffset)return false;
  if (matches != 1u || !found)
    return false;
  result = found;
  return true;
 }catch(...){result=0u;return false;}
}

// Selected AC1018 ATTRIB APPID provider under an ASCII source-name census.
// This is not a native collation, XDATA semantic, graph or output proof.
bool dx_iface::legacyCompoundAppIdSource(const dx_data& data,std::uint32_t blockId,std::uint32_t insertId,
        std::size_t limit,std::size_t bytesLimit,std::uint32_t& provider) noexcept {
 provider=0u;try {
  blockref_source_relation::Result relation;
  // Conservative independent shares bound the aggregate of the prior relation
  // and this census, even though each component fails without retaining state.
  const auto workLimit=limit/2u,memLimit=bytesLimit/2u;
  if(!legacyBlockRefSourceRelation(data,blockId,insertId,workLimit,memLimit,relation))return false;
  const auto& s=data.m_tableDxfSource;const auto& census=*s.legacyIdentityObservation->source;
  const auto& whole=*s.wholeInput->source;
  const auto pay = [&](std::size_t n, std::size_t unit, std::size_t &used,
                       std::size_t cap) noexcept {
    if (unit && n > cap / unit)
      return false;
    const auto amount = n * unit;
    if (used > cap || amount > cap - used)
      return false;
    used += amount;
    return true;
  };
  const auto validName = [](std::string_view text) noexcept {
    if (text.empty() || text.size() > 255u)
      return false;
    for (unsigned char c : text)
      if (c <= 32u || c >= 127u || c == '\\')
        return false;
    return true;
  };
  const auto parseHandle = [](std::string_view text,
                              std::uint32_t &out) noexcept {
    if (text.empty() || text.size() > 16u)
      return false;
    std::uint64_t value = 0u;
    const auto p =
        std::from_chars(text.data(), text.data() + text.size(), value, 16);
    if (p.ec != std::errc{} || p.ptr != text.data() + text.size() || !value ||
        value > UINT32_MAX)
      return false;
    out = static_cast<std::uint32_t>(value);
    return true;
  };
  std::size_t work=0u,bytes=0u,depth=8u;for(auto n=census.candidates.size();n;n>>=1u)++depth;
  if(!pay(census.records.size(),256u,work,workLimit)||!pay(census.sections.size(),256u,work,workLimit)
    ||!pay(census.candidates.size(),128u*depth,work,workLimit)
    ||!pay(census.candidates.size(),sizeof(std::pair<const std::uint64_t,dx_legacy_identity_join::Hit>)+12u*sizeof(void*),bytes,memLimit)
    ||!pay(census.records.size(),sizeof(std::uint8_t),bytes,memLimit))return false;
  for(const auto& c:census.candidates)if(!pay(c.lexeme.size(),4u,work,workLimit)||!pay(c.rawValue.size(),2u,work,workLimit))return false;
  dx_legacy_identity_join::Index index;if(!dx_legacy_identity_join::buildIndex(census,index))return false;
  using S=DRW_DxfIdentitySource;std::size_t tables=0u,tableIndex=S::NoIndex,tablesSection=S::NoIndex;
  for(std::size_t i=0;i<census.sections.size();++i)if(census.sections[i].kind==S::Section::Tables){++tables;tablesSection=i;}
  if(tables!=1u)return false;
  for(std::size_t i=0;i<census.records.size();++i){const auto& r=census.records[i];
   if(r.kind==S::Kind::TableControl&&r.section==tablesSection&&dx_legacy_identity_join::sameName(r.tableName,"APPID")){
     if (tableIndex != S::NoIndex)
       return false;
     tableIndex = i;
   }
  }
  if(tableIndex==S::NoIndex)return false;
  const auto j=s.legacyEntitiesCompoundJoins.find(insertId);
  if(j==s.legacyEntitiesCompoundJoins.end()||!j->second||!j->second->audit
   ||j->second->proof>=j->second->audit->proofs.size()||!j->second->audit->physical)return false;
  const auto& proof=j->second->audit->proofs[j->second->proof];
  if(proof.next<proof.first||proof.next-proof.first!=3u||proof.next>j->second->audit->physical->records.size())return false;
  const auto& attribute=j->second->audit->physical->records[proof.first+1u];
  if(!pay(attribute.groups.size(),256u,work,workLimit))return false;
  for(const auto& group:attribute.groups)if(group.type()==DRW_Variant::STRING&&group.content.s
    &&!pay(group.content.s->size(),4u,work,workLimit))return false;
  dx_legacy_attribute_compound_profile::Roles roles;
  if(!dx_legacy_attribute_compound_profile::attribute(attribute,DRW::AC1018,roles))return false;
  const auto target=roles.appId;if(!pay(target.size(),2u,work,workLimit)||!validName(target))return false;
  std::uint32_t tableHandle=0u;const auto& table=census.records[tableIndex];
  for(const auto& item:index.ids)if(item.second.record==tableIndex&&!item.second.ambiguous&&item.first<=UINT32_MAX){
      if (tableHandle)
        return false;
      tableHandle = static_cast<std::uint32_t>(item.first);
    }
  if(!tableHandle||dx_legacy_identity_join::record(census,index,tableHandle,S::Kind::TableControl,S::Section::Tables,"TABLE",0u)!=&table)return false;
  unsigned matches=0u;std::uint32_t matchedHandle=0u;
  for(const auto& r:census.records){
   // No record in the selected table may evade the name census by claiming
   // an unknown row type. Its group-2 role is otherwise not qualified.
   if(r.section==tablesSection&&r.table==tableIndex&&r.kind==S::Kind::TableRecord
      &&!dx_legacy_identity_join::sameName(r.name,"APPID"))return false;
   if(!dx_legacy_identity_join::sameName(r.name,"APPID"))continue;
   if(r.kind!=S::Kind::TableRecord||r.section!=tablesSection||r.table!=tableIndex
    ||!r.marker.ordinal||r.endMarker.ordinal<=r.marker.ordinal||r.endMarker.ordinal>whole.fieldCount())return false;
   const auto first=r.marker.ordinal-1u,last=r.endMarker.ordinal-1u;if(last>=whole.fieldCount()||!pay(last-first+1u,256u,work,workLimit))return false;
   const auto opening=whole.field(first),closing=whole.field(last);
   if(opening.code!=0||opening.kind!=DxfReadRecordView::Text||!whole.bounds(opening)||whole.value(opening)!="APPID"
    ||opening.ordinal!=r.marker.ordinal||opening.begin!=r.marker.beginOffset||opening.end!=r.marker.endOffset
    ||closing.code!=0||closing.ordinal!=r.endMarker.ordinal||closing.begin!=r.endMarker.beginOffset||closing.end!=r.endMarker.endOffset)return false;
   unsigned nesting=0u,selfCount=0u,ownerCount=0u,nameCount=0u;bool body=false,xdata=false;std::uint32_t self=0u,owner=0u;
   std::string_view name;std::size_t priorEnd=opening.end;
   for(std::size_t i=first+1u;i<last;++i){const auto f=whole.field(i);
     if (!whole.bounds(f) || f.ordinal != i + 1u || f.begin != priorEnd ||
         f.end <= f.begin || f.code == 0)
       return false;
     priorEnd = f.end;
     if (f.ignored) {
       if (f.code != 999)
         return false;
       continue;
     }
    if(f.code==102){if(xdata||f.kind!=DxfReadRecordView::Text)return false;const auto t=whole.value(f);
     if(!pay(t.size(),2u,work,workLimit))return false;
     if(t=="}"){if(!nesting)return false;--nesting;}
     else if(!t.empty()&&t.front()=='{'){if(++nesting>DRW::kMaxDxfApplicationGroupNesting)return false;
     } else
       return false;
     continue;
    }
    if (nesting)
      continue;
    if (f.code >= 1000) {
      xdata = true;
      continue;
    }
    if (xdata)
      return false;
    if(f.code==100){if(f.kind!=DxfReadRecordView::Text)return false;const auto t=whole.value(f);
      if (!pay(t.size(), 2u, work, workLimit))
        return false;
      if (t == "AcDbRegAppTableRecord") {
        if (body)
          return false;
        body = true;
      } else if (body)
        return false;
      continue;
    }
    if(f.code==5||f.code==330){if(body||f.kind!=DxfReadRecordView::Text)return false;
     const auto spelling=whole.value(f);std::uint32_t h=0u;
     if(!pay(spelling.size(),2u,work,workLimit)||!parseHandle(spelling,h))return false;
     if(f.code==5){if(++selfCount!=1u)return false;self=h;}else{if(++ownerCount!=1u)return false;owner=h;}continue;}
    if(f.code==2){if(!body||++nameCount!=1u||f.kind!=DxfReadRecordView::Text)return false;name=whole.value(f);
     if(!pay(name.size(),4u,work,workLimit)||!validName(name))return false;}
   }
   // This selected captured route parses both raw and typed APPID values;
   // require its observed one repeated self admission, not a general DXF rule.
   if(priorEnd!=closing.begin||nesting||!body||selfCount!=1u||ownerCount!=1u||owner!=tableHandle||nameCount!=1u
    ||dx_legacy_identity_join::record(census,index,self,S::Kind::TableRecord,S::Section::Tables,"APPID",1u)!=&r)return false;
   if(dx_legacy_block_record_source::sameAsciiName(name,target)){++matches;matchedHandle=self;}
  }
  if (matches != 1u || !matchedHandle)
    return false;
  provider = matchedHandle;
  return true;
 }catch(...) {provider=0u;return false;}
}

// Bind one selected AC1018 BLOCK_RECORD EED APPID name to its original APPID
// table row. This is a source/role join only; it does not authorize replay,
// graph closure, output or semantic support.
dx_iface::LegacyBlockRecordAppIdResult dx_iface::legacyBlockRecordAppIdSource(
        const dx_data& data,std::uint32_t ownerHandle,std::size_t workLimit,
        std::size_t bytesLimit,
        std::shared_ptr<const dx_data::TableDxfSourceCapture::LegacyBlockRecordAppIdJoin>& output) noexcept {
    using Source=DRW_DxfIdentitySource;
    using Capture=dx_data::TableDxfSourceCapture;
    using Join=Capture::LegacyBlockRecordAppIdJoin;
    using Result=LegacyBlockRecordAppIdResult;
    output.reset();
    try {
        const auto& capture=data.m_tableDxfSource;
        if(capture.version!=DRW::AC1018||!capture.legacyIdentityObservation
            ||!capture.wholeInput||!capture.wholeInput->source)return Result::NotSelected;
        const auto same=[](const auto& a,const auto& b) noexcept {
            return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);
        };
        const auto sameContext=[](const Capture::EntitiesReadContext& a,
                                  const Capture::EntitiesReadContext& b) noexcept {
            return a.captured&&b.captured
                &&std::tie(a.sourceVersion,a.codecVersion,a.codecCodePage,a.declaration,a.hasDeclaration,
                    a.compatibilityProfile,a.textEncoding,a.codePagePolicy,a.applyExtrusion,a.binary)
                  ==std::tie(b.sourceVersion,b.codecVersion,b.codecCodePage,b.declaration,b.hasDeclaration,
                    b.compatibilityProfile,b.textEncoding,b.codePagePolicy,b.applyExtrusion,b.binary);
        };
        const auto pay=[](std::size_t n,std::size_t unit,std::size_t& used,std::size_t cap) noexcept {
            if(unit&&n>cap/unit)return false;
            const auto amount=n*unit;
            if(used>cap||amount>cap-used)return false;
            used+=amount;return true;
        };
        const auto parseHandle=[](std::string_view text,std::uint32_t& out) noexcept {
            if(text.empty()||text.size()>16u)return false;
            std::uint64_t value=0u;
            const auto parsed=std::from_chars(text.data(),text.data()+text.size(),value,16);
            if(parsed.ec!=std::errc{}||parsed.ptr!=text.data()+text.size()
                ||!value||value>UINT32_MAX)return false;
            out=static_cast<std::uint32_t>(value);return true;
        };
        const auto validName=[](std::string_view text) noexcept {
            if(text.empty()||text.size()>255u)return false;
            for(const unsigned char c:text)if(c<=32u||c>=127u||c=='\\')return false;
            return true;
        };
        const auto text=[](const DRW_Variant& value) noexcept {
            return value.type()==DRW_Variant::STRING&&value.content.s
                ?std::string_view(*value.content.s):std::string_view{};
        };

        const auto& identity=capture.legacyIdentityObservation;
        const auto& wholeInput=capture.wholeInput;
        if(!identity||!identity->source||!identity->context||!wholeInput||!wholeInput->source)
            return Result::Failed;
        const auto& census=*identity->source;
        const auto& whole=*wholeInput->source;
        if(!same(identity,capture.legacyIdentityObservationOwner)||!identity->source||!identity->context
            ||!same(identity->source,capture.legacyIdentitySourceOwner)||!identity->deliveryTicket
            ||!capture.legacyIdentityContextSnapshot
            ||!sameContext(*identity->context,*capture.legacyIdentityContextSnapshot)
            ||identity->container!=&data||identity->generation!=capture.generation
            ||capture.generation!=data.importGeneration||identity->containerId!=data.m_entitiesContainerIdentity.value
            ||identity->source->status!=Source::Status::Complete||identity->source->version!=DRW::AC1018
            ||identity->source->binary!=whole.binary()
            ||!wholeInput->source||!same(wholeInput, capture.wholeInputOwner)
            ||!same(wholeInput->source,capture.wholeSourceOwner)||wholeInput->container!=&data
            ||wholeInput->generation!=capture.generation||wholeInput->containerId!=identity->containerId
            ||!wholeInput->codec||!sameContext(*identity->context,wholeInput->context)
            ||whole.state()!=WholeSourceV2::State::ThroughEof||whole.version()!=DRW::AC1018
            ||!capture.wholeSelected||!capture.wholePending||!capture.wholeFinished||capture.wholeFailed
            ||!capture.successful||!capture.closed||capture.contextFailed||capture.structuralCaptureFailed
            ||capture.resourceCaptureFailed||capture.resourceProofCaptureFailed||capture.legacyIdentityCaptureFailed)
            return Result::Failed;

        const auto ownerInput=capture.structuralInputs.find(ownerHandle);
        const auto ownerResource=capture.resources.find(ownerHandle);
        if(ownerInput==capture.structuralInputs.end()||!ownerInput->second
            ||ownerResource==capture.resources.end()
            ||ownerResource->second.family!=dx_tableResourceFamily::BlockRecord
            ||!ownerResource->second.model||!ownerResource->second.raw)return Result::Rejected;
        const auto ownerStructural=ownerInput->second;
        const auto ownerModel=std::dynamic_pointer_cast<const DRW_Block_Record>(ownerResource->second.model);
        const auto& ownerRaw=ownerResource->second.raw;
        if(!ownerModel||!same(ownerStructural->model,ownerResource->second.model)
            ||!same(ownerStructural->raw,ownerRaw)||!ownerStructural->paired
            ||!ownerStructural->legacyBlockRecordReplayMatched
            ||!ownerStructural->legacyBlockRecordProfile.complete()
            ||ownerStructural->kind!=dxfRW::DxfStructuralSourceView::Kind::BlockRecord
            ||ownerStructural->container!=&data||ownerStructural->generation!=capture.generation
            ||ownerStructural->containerId!=identity->containerId||!ownerStructural->context
            ||!sameContext(*identity->context,*ownerStructural->context)
            ||ownerRaw->name!="BLOCK_RECORD"||ownerRaw->m_version!=DRW::AC1018
            ||ownerRaw->hasRawValues==whole.binary()||ownerRaw->handle!=ownerHandle
            ||ownerModel->tType!=DRW::BLOCK_RECORD||ownerModel->handle!=ownerHandle
            ||ownerModel->parentHandle!=ownerRaw->parentHandle)return Result::Rejected;

        std::array<std::size_t,4> ownerNameGroups{{Source::NoIndex,Source::NoIndex,Source::NoIndex,Source::NoIndex}};
        std::array<std::string_view,4> ownerNames{};
        std::size_t appIdNames=0u;
        std::size_t xdataObjectIdGroup=Source::NoIndex;
        std::uint32_t xdataObjectIdHandle=0u;
        for(const auto& span:ownerStructural->legacyBlockRecordProfile.spans) {
            if(span.role==dx_legacy_block_record_source::Role::AppIdName) {
                if(appIdNames==ownerNameGroups.size()||span.code!=1001
                    ||span.index>=ownerRaw->groups.size())return Result::Rejected;
                const auto name=text(ownerRaw->groups[span.index]);
                if(!validName(name))return Result::Rejected;
                for(std::size_t i=0u;i<appIdNames;++i)
                    if(dx_legacy_block_record_source::sameAsciiName(name,ownerNames[i]))
                        return Result::Rejected;
                ownerNameGroups[appIdNames]=span.index;
                ownerNames[appIdNames]=name;
                ++appIdNames;
            } else if(span.role==dx_legacy_block_record_source::Role::XdataObjectId) {
                if(xdataObjectIdGroup!=Source::NoIndex||span.code!=1005||!span.handle
                    ||span.index>=ownerRaw->groups.size())return Result::Rejected;
                std::uint32_t rawHandle=0u;
                if(!parseHandle(text(ownerRaw->groups[span.index]),rawHandle)||rawHandle!=span.handle)
                    return Result::Rejected;
                xdataObjectIdGroup=span.index;xdataObjectIdHandle=span.handle;
            }
        }
        if(!appIdNames)return Result::NotSelected;
        if(xdataObjectIdGroup!=Source::NoIndex
            &&(appIdNames!=1u
                ||!dx_legacy_block_record_source::sameAsciiName(ownerNames[0],"AcDbBlockRepBTag")))
            return Result::NotSelected;

        std::size_t bytes=0u,work=0u,depth=8u;
        for(auto n=census.candidates.size();n;n>>=1u)++depth;
        if(!pay(census.sections.size(),256u,work,workLimit)
            ||!pay(census.records.size(),256u,work,workLimit)
            ||!pay(census.candidates.size(),128u*depth,work,workLimit)
            ||!pay(whole.fieldCount(),8u,work,workLimit)
            ||!pay(census.candidates.size(),sizeof(std::pair<const std::uint64_t,dx_legacy_identity_join::Hit>)+12u*sizeof(void*),bytes,bytesLimit)
            ||!pay(census.records.size(),sizeof(std::uint8_t),bytes,bytesLimit)
            ||!pay(ownerStructural->legacyBlockRecordProfile.spans.size(),sizeof(dx_legacy_block_record_source::Span),bytes,bytesLimit)
            ||!pay(ownerRaw->groups.size(),64u*appIdNames,work,workLimit))return Result::Failed;
        for(const auto& candidate:census.candidates)
            if(!pay(candidate.lexeme.size(),4u,work,workLimit)
                ||!pay(candidate.rawValue.size(),2u,work,workLimit))return Result::Failed;
        for(const auto& group:ownerRaw->groups)if(group.type()==DRW_Variant::STRING&&group.content.s
            &&!pay(group.content.s->size(),4u,work,workLimit))return Result::Failed;

        dx_legacy_identity_join::Index index;
        if(!dx_legacy_identity_join::buildIndex(census,index))return Result::Failed;
        const auto* ownerRecord=dx_legacy_identity_join::record(census,index,ownerHandle,
            Source::Kind::TableRecord,Source::Section::Tables,"BLOCK_RECORD",0u);
        if(!ownerRecord||ownerRecord->table>=census.records.size())return Result::Rejected;
        const auto& ownerTable=census.records[ownerRecord->table];
        if(ownerTable.kind!=Source::Kind::TableControl||ownerTable.section!=ownerRecord->section
            ||!dx_legacy_identity_join::sameName(ownerTable.tableName,"BLOCK_RECORD")
            ||!wholeDxfSourceRecordMatchesRaw(whole,*ownerRecord,DRW::AC1018,*ownerRaw))
            return Result::Rejected;
        std::array<WholeSourceV2::Field,4> ownerNameFields{};
        for(std::size_t i=0u;i<appIdNames;++i) {
            if(!wholeDxfSourceRecordMatchesRaw(whole,*ownerRecord,DRW::AC1018,*ownerRaw,
                    ownerNameGroups[i],&ownerNameFields[i])
                ||ownerNameFields[i].code!=1001||whole.value(ownerNameFields[i])!=ownerNames[i])
                return Result::Rejected;
        }
        std::size_t liveOwnerCount=0u;const DRW_Block_Record* liveOwner=nullptr;
        for(const auto& item:data.blockRecords)if(item.handle==ownerHandle) {++liveOwnerCount;liveOwner=&item;}
        if(liveOwnerCount!=1u||!liveOwner||!blockRecordSourceEqual(*ownerModel,*liveOwner,DRW::AC1018))
            return Result::Rejected;

        Join::XdataObjectId xdataObjectId;
        if(xdataObjectIdGroup!=Source::NoIndex) {
            std::uint32_t blockRecordTableHandle=0u;
            for(const auto& id:index.ids)if(id.second.record==ownerRecord->table) {
                if(id.second.ambiguous||!id.first||id.first>UINT32_MAX||blockRecordTableHandle)
                    return Result::Rejected;
                blockRecordTableHandle=static_cast<std::uint32_t>(id.first);
            }
            if(!blockRecordTableHandle||ownerRaw->parentHandle!=blockRecordTableHandle
                ||dx_legacy_identity_join::record(census,index,blockRecordTableHandle,
                    Source::Kind::TableControl,Source::Section::Tables,"TABLE",0u)!=&ownerTable)
                return Result::Rejected;
            WholeSourceV2::Field xdataObjectIdField{};
            if(!wholeDxfSourceRecordMatchesRaw(whole,*ownerRecord,DRW::AC1018,*ownerRaw,
                    xdataObjectIdGroup,&xdataObjectIdField)
                ||xdataObjectIdField.code!=1005
                ||whole.value(xdataObjectIdField)!=text(ownerRaw->groups[xdataObjectIdGroup]))
                return Result::Rejected;

            const auto* targetRecord=dx_legacy_identity_join::record(census,index,xdataObjectIdHandle,
                Source::Kind::TableRecord,Source::Section::Tables,"BLOCK_RECORD",0u);
            if(!targetRecord||targetRecord->table!=ownerRecord->table)return Result::Rejected;
            const auto targetRecordIndex=static_cast<std::size_t>(targetRecord-census.records.data());
            const auto targetResource=capture.resources.find(xdataObjectIdHandle);
            const auto targetStructuralIt=capture.structuralInputs.find(xdataObjectIdHandle);
            if(targetResource==capture.resources.end()
                ||targetResource->second.family!=dx_tableResourceFamily::BlockRecord
                ||targetResource->second.awaitingSymbol||targetResource->second.invalidName
                ||targetResource->second.ambiguousName||!targetResource->second.model
                ||!targetResource->second.raw||targetStructuralIt==capture.structuralInputs.end()
                ||!targetStructuralIt->second)return Result::Rejected;
            const auto targetStructural=targetStructuralIt->second;
            const auto targetModel=std::dynamic_pointer_cast<const DRW_Block_Record>(targetResource->second.model);
            const auto& targetRaw=targetResource->second.raw;
            std::size_t targetRawBytes=0u,targetModelBytes=0u,targetItems=0u;
            if(!targetModel||!estimateRawDxfObjectBytes(*targetRaw,targetRawBytes)
                ||!estimateBlockRecordTypedBytes(*targetModel,targetModelBytes,targetItems)
                ||!pay(targetRaw->groups.size(),64u,work,workLimit)
                ||!pay(targetRawBytes,8u,work,workLimit)
                ||!pay(targetModelBytes,4u,work,workLimit)
                ||!pay(targetRawBytes,8u,bytes,bytesLimit)
                ||!pay(targetModelBytes,2u,bytes,bytesLimit))return Result::Failed;
            if(targetStructural->kind!=dxfRW::DxfStructuralSourceView::Kind::BlockRecord
                ||!targetStructural->paired||targetStructural->container!=&data
                ||targetStructural->generation!=capture.generation
                ||targetStructural->containerId!=identity->containerId||!targetStructural->context
                ||!sameContext(*identity->context,*targetStructural->context)
                ||!same(targetStructural->model,targetResource->second.model)
                ||!same(targetStructural->raw,targetRaw)
                ||targetRaw->name!="BLOCK_RECORD"||targetRaw->m_version!=DRW::AC1018
                ||targetRaw->hasRawValues==whole.binary()||targetRaw->handle!=xdataObjectIdHandle
                ||targetRaw->parentHandle!=blockRecordTableHandle
                ||targetModel->tType!=DRW::BLOCK_RECORD||targetModel->handle!=xdataObjectIdHandle
                ||targetModel->parentHandle!=blockRecordTableHandle
                ||!wholeDxfSourceRecordMatchesRaw(whole,*targetRecord,DRW::AC1018,*targetRaw))
                return Result::Rejected;
            std::size_t targetNameGroup=Source::NoIndex;
            for(std::size_t groupIndex=0u;groupIndex<targetRaw->groups.size();++groupIndex) {
                const auto& group=targetRaw->groups[groupIndex];
                if(group.code()!=2)continue;
                if(targetNameGroup!=Source::NoIndex||group.type()!=DRW_Variant::STRING||!group.content.s
                    ||!validName(*group.content.s))return Result::Rejected;
                targetNameGroup=groupIndex;
            }
            if(targetNameGroup==Source::NoIndex
                ||*targetRaw->groups[targetNameGroup].content.s!=targetModel->name)return Result::Rejected;
            WholeSourceV2::Field targetNameField{};
            if(!wholeDxfSourceRecordMatchesRaw(whole,*targetRecord,DRW::AC1018,*targetRaw,
                    targetNameGroup,&targetNameField)
                ||targetNameField.code!=2
                ||whole.value(targetNameField)!=*targetRaw->groups[targetNameGroup].content.s)
                return Result::Rejected;
            std::size_t liveTargetCount=0u;const DRW_Block_Record* liveTarget=nullptr;
            for(const auto& item:data.blockRecords)if(item.handle==xdataObjectIdHandle) {
                ++liveTargetCount;liveTarget=&item;
            }
            if(liveTargetCount!=1u||!liveTarget
                ||!blockRecordSourceEqual(*targetModel,*liveTarget,DRW::AC1018))return Result::Rejected;
            xdataObjectId.targetModel=targetResource->second.model;
            xdataObjectId.targetRaw=targetRaw;xdataObjectId.targetStructural=targetStructural;
            xdataObjectId.ownerGroup=xdataObjectIdGroup;xdataObjectId.targetRecord=targetRecordIndex;
            xdataObjectId.targetNameGroup=targetNameGroup;
            xdataObjectId.ownerOrdinal=xdataObjectIdField.ordinal;
            xdataObjectId.ownerBegin=xdataObjectIdField.begin;xdataObjectId.ownerEnd=xdataObjectIdField.end;
            xdataObjectId.targetNameOrdinal=targetNameField.ordinal;
            xdataObjectId.targetNameBegin=targetNameField.begin;xdataObjectId.targetNameEnd=targetNameField.end;
            xdataObjectId.handle=xdataObjectIdHandle;xdataObjectId.tableHandle=blockRecordTableHandle;
        }

        std::size_t tablesSections=0u,tablesSection=Source::NoIndex,appIdTableIndex=Source::NoIndex;
        for(std::size_t i=0u;i<census.sections.size();++i)
            if(census.sections[i].kind==Source::Section::Tables) {++tablesSections;tablesSection=i;}
        if(tablesSections!=1u)return Result::Rejected;
        for(std::size_t i=0u;i<census.records.size();++i) {
            const auto& record=census.records[i];
            if(record.kind==Source::Kind::TableControl&&record.section==tablesSection
                &&dx_legacy_identity_join::sameName(record.tableName,"APPID")) {
                if(appIdTableIndex!=Source::NoIndex)return Result::Rejected;
                appIdTableIndex=i;
            }
        }
        if(appIdTableIndex==Source::NoIndex)return Result::Rejected;
        const auto& appIdTable=census.records[appIdTableIndex];
        std::uint32_t tableHandle=0u;
        for(const auto& id:index.ids)if(id.second.record==appIdTableIndex) {
            if(id.second.ambiguous||id.first==0u||id.first>UINT32_MAX||tableHandle)
                return Result::Rejected;
            tableHandle=static_cast<std::uint32_t>(id.first);
        }
        if(!tableHandle||dx_legacy_identity_join::record(census,index,tableHandle,
            Source::Kind::TableControl,Source::Section::Tables,"TABLE",0u)!=&appIdTable)
            return Result::Rejected;

        std::size_t rowCount=0u;
        for(const auto& record:census.records) {
            if(record.section!=tablesSection||record.table!=appIdTableIndex)continue;
            if(record.kind==Source::Kind::TableRecord) {
                if(!dx_legacy_identity_join::sameName(record.name,"APPID"))return Result::Rejected;
                ++rowCount;
            }
        }
        if(!rowCount)return Result::Rejected;
        if(!pay(rowCount,128u,work,workLimit))return Result::Failed;

        struct ProviderCandidate {
            std::size_t record{Source::NoIndex};
            std::uint32_t handle{0u};
            std::size_t matches{0u};
        };
        std::array<ProviderCandidate,4> providerCandidates{};
        for(std::size_t recordIndex=0u;recordIndex<census.records.size();++recordIndex) {
            const auto& record=census.records[recordIndex];
            if(record.section!=tablesSection||record.table!=appIdTableIndex
                ||record.kind!=Source::Kind::TableRecord)continue;
            if(!record.marker.ordinal||record.endMarker.ordinal<=record.marker.ordinal
                ||record.endMarker.ordinal>whole.fieldCount())return Result::Rejected;
            const auto first=record.marker.ordinal-1u,last=record.endMarker.ordinal-1u;
            if(last>=whole.fieldCount()||!pay(last-first+1u,64u,work,workLimit))return Result::Failed;
            const auto opening=whole.field(first),closing=whole.field(last);
            if(!whole.bounds(opening)||opening.code!=0||opening.kind!=DxfReadRecordView::Text
                ||whole.value(opening)!="APPID"||opening.ordinal!=record.marker.ordinal
                ||opening.begin!=record.marker.beginOffset||opening.end!=record.marker.endOffset
                ||!whole.bounds(closing)||closing.code!=0||closing.ordinal!=record.endMarker.ordinal
                ||closing.begin!=record.endMarker.beginOffset||closing.end!=record.endMarker.endOffset)
                return Result::Rejected;
            unsigned nesting=0u,selfCount=0u,ownerCount=0u,nameCount=0u;
            bool body=false,xdata=false;std::uint32_t selfHandle=0u,owner=0u;
            std::string_view name;std::size_t priorEnd=opening.end;
            for(std::size_t fieldIndex=first+1u;fieldIndex<last;++fieldIndex) {
                const auto field=whole.field(fieldIndex);
                if(!whole.bounds(field)||field.ordinal!=fieldIndex+1u||field.begin!=priorEnd
                    ||field.end<=field.begin||field.code==0)return Result::Rejected;
                priorEnd=field.end;
                if(!pay(field.valueSize,2u,work,workLimit)||!pay(field.rawSize,2u,work,workLimit))
                    return Result::Failed;
                if(field.ignored) {if(field.code!=999)return Result::Rejected;continue;}
                if(field.code==102) {
                    if(xdata||field.kind!=DxfReadRecordView::Text)return Result::Rejected;
                    const auto marker=whole.value(field);
                    if(marker=="}") {if(!nesting)return Result::Rejected;--nesting;}
                    else if(!marker.empty()&&marker.front()=='{') {
                        if(++nesting>DRW::kMaxDxfApplicationGroupNesting)return Result::Rejected;
                    } else return Result::Rejected;
                    continue;
                }
                if(nesting)continue;
                if(field.code>=1000) {xdata=true;continue;}
                if(xdata)return Result::Rejected;
                if(field.code==100) {
                    if(field.kind!=DxfReadRecordView::Text)return Result::Rejected;
                    const auto subclass=whole.value(field);
                    if(!pay(subclass.size(),2u,work,workLimit))return Result::Failed;
                    if(subclass=="AcDbRegAppTableRecord") {if(body)return Result::Rejected;body=true;}
                    else if(body)return Result::Rejected;
                    continue;
                }
                if(field.code==5||field.code==330) {
                    if(body||field.kind!=DxfReadRecordView::Text)return Result::Rejected;
                    const auto spelling=whole.value(field);std::uint32_t handle=0u;
                    if(!pay(spelling.size(),2u,work,workLimit))return Result::Failed;
                    if(!parseHandle(spelling,handle))return Result::Rejected;
                    if(field.code==5) {if(++selfCount!=1u)return Result::Rejected;selfHandle=handle;}
                    else {if(++ownerCount!=1u)return Result::Rejected;owner=handle;}
                    continue;
                }
                if(field.code==2) {
                    if(!body||++nameCount!=1u||field.kind!=DxfReadRecordView::Text)
                        return Result::Rejected;
                    name=whole.value(field);
                    if(!pay(name.size(),4u,work,workLimit)||!validName(name))return Result::Rejected;
                }
            }
            if(priorEnd!=closing.begin||nesting||!body||selfCount!=1u||ownerCount!=1u
                ||owner!=tableHandle||nameCount!=1u
                ||dx_legacy_identity_join::record(census,index,selfHandle,Source::Kind::TableRecord,
                    Source::Section::Tables,"APPID",1u)!=&record)return Result::Rejected;
            for(std::size_t i=0u;i<appIdNames;++i) {
                if(!dx_legacy_block_record_source::sameAsciiName(name,ownerNames[i]))continue;
                ++providerCandidates[i].matches;
                providerCandidates[i].record=recordIndex;
                providerCandidates[i].handle=selfHandle;
            }
        }
        for(std::size_t i=0u;i<appIdNames;++i)
            if(providerCandidates[i].matches!=1u||!providerCandidates[i].handle
                ||providerCandidates[i].record==Source::NoIndex)return Result::Rejected;

        std::array<Capture::LegacyBlockRecordAppIdProvider,4> providers{};
        for(std::size_t i=0u;i<appIdNames;++i) {
            const auto providerHandle=providerCandidates[i].handle;
            const auto providerRecordIndex=providerCandidates[i].record;
            const auto resource=capture.resources.find(providerHandle);
            if(resource==capture.resources.end()||resource->second.family!=dx_tableResourceFamily::AppId
                ||resource->second.awaitingSymbol||resource->second.invalidName||resource->second.ambiguousName
                ||!resource->second.model||!resource->second.raw)return Result::Rejected;
            const auto providerModel=std::dynamic_pointer_cast<const DRW_AppId>(resource->second.model);
            const auto& providerRaw=resource->second.raw;
            const auto& providerIdentity=census.records[providerRecordIndex];
            std::size_t rawBytes=0u,modelBytes=0u,items=0u;
            if(!providerModel||!estimateRawDxfObjectBytes(*providerRaw,rawBytes)
                ||!estimateAppIdTypedBytes(*providerModel,modelBytes,items)
                ||!pay(providerRaw->groups.size(),64u,work,workLimit)
                ||!pay(rawBytes,8u,work,workLimit)||!pay(modelBytes,4u,work,workLimit)
                ||!pay(rawBytes,8u,bytes,bytesLimit)||!pay(modelBytes,2u,bytes,bytesLimit))
                return Result::Failed;
            std::size_t providerNameGroup=Source::NoIndex;
            for(std::size_t groupIndex=0u;groupIndex<providerRaw->groups.size();++groupIndex) {
                const auto& group=providerRaw->groups[groupIndex];
                if(group.code()!=2)continue;
                if(providerNameGroup!=Source::NoIndex||group.type()!=DRW_Variant::STRING||!group.content.s
                    ||!dx_legacy_block_record_source::sameAsciiName(*group.content.s,ownerNames[i]))
                    return Result::Rejected;
                providerNameGroup=groupIndex;
            }
            WholeSourceV2::Field providerNameField{};
            if(providerRaw->name!="APPID"||providerRaw->m_version!=DRW::AC1018
                ||providerRaw->hasRawValues==whole.binary()||providerRaw->handle!=providerHandle
                ||providerRaw->parentHandle!=tableHandle||providerModel->tType!=DRW::APPID
                ||providerModel->handle!=providerHandle||providerModel->parentHandle!=tableHandle
                ||providerNameGroup==Source::NoIndex
                ||providerModel->name!=*providerRaw->groups[providerNameGroup].content.s
                ||!dx_legacy_block_record_source::sameAsciiName(providerModel->name,ownerNames[i])
                ||!wholeDxfSourceRecordMatchesRaw(whole,providerIdentity,DRW::AC1018,*providerRaw,
                    providerNameGroup,&providerNameField)
                ||providerNameField.code!=2
                ||whole.value(providerNameField)!=*providerRaw->groups[providerNameGroup].content.s)
                return Result::Rejected;
            std::size_t liveProviderCount=0u;const DRW_AppId* liveProvider=nullptr;
            for(const auto& item:data.appIds)if(item.handle==providerHandle) {++liveProviderCount;liveProvider=&item;}
            if(liveProviderCount!=1u||!liveProvider
                ||!standardDwgCommonEqual(*providerModel,*liveProvider,DRW::AC1018)
                ||providerModel->unknown71!=liveProvider->unknown71
                ||!providerModel->sameDwgNameSource(*liveProvider))return Result::Rejected;

            std::string body;
            const std::size_t readerRetainedLimit=bytesLimit-bytes;
            if(!tableResourceSourceBody(*providerRaw,readerRetainedLimit,body))return Result::Failed;
            dxfRW::DxfObjectsWriteView view{};view.bytes=body;view.version=DRW::AC1018;
            view.binary=!providerRaw->hasRawValues;view.codePage=wholeInput->context.codecCodePage;
            view.compatibilityProfile=wholeInput->context.compatibilityProfile;
            dx_standard_output::InputBuffer buffer(body);std::istream input(&buffer);
            auto budget=std::make_shared<DxfReadRetainedBudget>(readerRetainedLimit);
            auto reader=dx_standard_output::readerFor(input,view,budget);
            if(!reader)return Result::Failed;
            reader->setDxfTextEncoding(wholeInput->context.textEncoding);
            reader->setDxfCodePagePolicy(wholeInput->context.codePagePolicy);
            reader->setSemanticStringMode(true);
            reader->setRecordBudget(providerRaw->groups.size());
            reader->setTypedVariantNodeBudget(workLimit-work);
            reader->setDecodeWorkBudget(workLimit-work);
            struct Replay:DRW_AppId {using DRW_AppId::parseCode;using DRW_AppId::validateDxf;};
            Replay parsed;int code=0;bool decoded=true;
            while(buffer.position()<body.size())
                if(!reader->readRec(&code)||code==0||!parsed.parseCode(code,reader)) {decoded=false;break;}
            const auto decodeWork=reader->decodeWorkCount();
            if(!pay(decodeWork,1u,work,workLimit)||budget->exceeded()||reader->recordBudgetExceeded()
                ||reader->tokenByteBudgetExceeded()||reader->inputByteBudgetExceeded()
                ||reader->decodeWorkBudgetExceeded()||reader->typedVariantNodeBudgetExceeded()
                ||!decoded||reader->recordCount()!=providerRaw->groups.size()||!parsed.validateDxf()
                ||!standardDwgCommonEqual(parsed,*providerModel,DRW::AC1018)
                ||parsed.unknown71!=providerModel->unknown71
                ||!parsed.sameDwgNameSource(*providerModel))return Result::Rejected;

            auto& provider=providers[i];
            provider.model=resource->second.model;provider.raw=providerRaw;
            provider.ownerNameGroup=ownerNameGroups[i];provider.providerRecord=providerRecordIndex;
            provider.providerNameGroup=providerNameGroup;provider.handle=providerHandle;
            provider.ownerNameOrdinal=ownerNameFields[i].ordinal;
            provider.ownerNameBegin=ownerNameFields[i].begin;
            provider.ownerNameEnd=ownerNameFields[i].end;
            provider.providerNameOrdinal=providerNameField.ordinal;
            provider.providerNameBegin=providerNameField.begin;
            provider.providerNameEnd=providerNameField.end;
        }

        if(!pay(sizeof(Join)+sizeof(std::pair<const std::uint32_t,
                std::shared_ptr<const Join>>)+12u*sizeof(void*),1u,bytes,bytesLimit))
            return Result::Failed;
        auto joined=std::make_shared<Join>();joined->identity=identity;joined->wholeInput=wholeInput;
        joined->ownerStructural=ownerStructural;
        joined->ownerRecord=static_cast<std::size_t>(ownerRecord-census.records.data());
        joined->tableRecord=appIdTableIndex;joined->ownerHandle=ownerHandle;
        joined->tableHandle=tableHandle;joined->providerCount=appIdNames;joined->providers=std::move(providers);
        joined->hasXdataObjectId=xdataObjectIdGroup!=Source::NoIndex;
        if(joined->hasXdataObjectId)joined->xdataObjectId=std::move(xdataObjectId);
        joined->providerHandle=joined->providers[0].handle;
        for(std::size_t i=0u;i<appIdNames;++i)
            if(dx_legacy_block_record_source::sameAsciiName(ownerNames[i],"ACAD"))
                joined->providerHandle=joined->providers[i].handle;
        joined->retainedBytes=bytes;joined->work=work;
        output=std::move(joined);return Result::Matched;
    } catch(...) {output.reset();return Result::Failed;}
}

void dx_iface::finishLegacyBlockRecordAppIdJoins(dx_data& data) noexcept {
    using Capture=dx_data::TableDxfSourceCapture;
    auto& source=data.m_tableDxfSource;
    if(source.version!=DRW::AC1018||!source.legacyIdentityObservation
        ||source.legacyIdentityCaptureFailed||!source.wholeInput||!source.wholeInput->source)return;
    source.legacyBlockRecordAppIdJoins.clear();
    source.legacyBlockRecordAppIdBytes=source.legacyBlockRecordAppIdWork=0u;
    const auto fail=[&]() noexcept {
        source.legacyBlockRecordAppIdCaptureFailed=true;
        source.legacyBlockRecordAppIdJoins.clear();
        source.legacyBlockRecordAppIdBytes=source.legacyBlockRecordAppIdWork=0u;
    };
    try {
        std::size_t enumerationWork=0u;
        if(!addAssociativeSlotBytes(source.structuralInputs.size(),128u,enumerationWork)
            ||enumerationWork>source.maxLegacyBlockRecordAppIdWork) {fail();return;}
        for(const auto& item:source.structuralInputs)if(item.second
            &&item.second->kind==dxfRW::DxfStructuralSourceView::Kind::BlockRecord
            &&item.second->legacyBlockRecordProfile.complete()) {
            if(!addAssociativeSlotBytes(item.second->legacyBlockRecordProfile.spans.size(),32u,enumerationWork)
                ||enumerationWork>source.maxLegacyBlockRecordAppIdWork) {fail();return;}
        }
        source.legacyBlockRecordAppIdWork=enumerationWork;
        enum class SelectedProfile {SingleAcad,DynamicGuidAcad,BlockRepBTag,
            BlockRepBTagRepeatedTarget,DynamicBlockTargetAppIds};
        struct ProfileCandidate {std::size_t count;std::uint32_t owner;SelectedProfile profile;};
        std::uint32_t singleAcadOwner=0u,dynamicGuidAcadOwner=0u,blockRepBTagOwner=0u;
        std::uint32_t repeatedBlockRepBTagOwner=0u,dynamicTargetOwner=0u;
        std::size_t singleAcadProfiles=0u,dynamicGuidAcadProfiles=0u,blockRepBTagProfiles=0u;
        std::size_t repeatedBlockRepBTagProfiles=0u,dynamicTargetProfiles=0u;
        for(const auto& item:source.structuralInputs) {
            if(!item.second||item.second->kind!=dxfRW::DxfStructuralSourceView::Kind::BlockRecord
                ||!item.second->legacyBlockRecordProfile.complete())continue;
            const auto resource=source.resources.find(item.first);
            if(resource==source.resources.end()||!resource->second.raw)continue;
            std::array<std::string_view,4> names{};std::size_t nameCount=0u;
            std::string_view blockName;std::size_t blockNames=0u,xdataObjectIds=0u;
            std::uint32_t xdataObjectIdHandle=0u;
            for(const auto& span:item.second->legacyBlockRecordProfile.spans) {
                if(span.index>=resource->second.raw->groups.size()) {fail();return;}
                if(span.role==dx_legacy_block_record_source::Role::AppIdName) {
                    if(nameCount==names.size()) {fail();return;}
                    const auto& name=resource->second.raw->groups[span.index];
                    if(name.type()!=DRW_Variant::STRING||!name.content.s) {fail();return;}
                    names[nameCount++]=*name.content.s;
                } else if(span.role==dx_legacy_block_record_source::Role::BlockName) {
                    const auto& name=resource->second.raw->groups[span.index];
                    if(name.type()!=DRW_Variant::STRING||!name.content.s) {fail();return;}
                    blockName=*name.content.s;++blockNames;
                } else if(span.role==dx_legacy_block_record_source::Role::XdataObjectId) {
                    if(span.code!=1005||!span.handle) {fail();return;}
                    ++xdataObjectIds;xdataObjectIdHandle=span.handle;
                }
            }
            if(nameCount==1u&&dx_legacy_block_record_source::sameAsciiName(names[0],"ACAD")) {
                ++singleAcadProfiles;singleAcadOwner=item.first;
            } else if(nameCount==2u
                &&((dx_legacy_block_record_source::sameAsciiName(names[0],"ACAD")
                        &&dx_legacy_block_record_source::sameAsciiName(names[1],"AcDbDynamicBlockGUID"))
                    ||(dx_legacy_block_record_source::sameAsciiName(names[1],"ACAD")
                        &&dx_legacy_block_record_source::sameAsciiName(names[0],"AcDbDynamicBlockGUID")))) {
                ++dynamicGuidAcadProfiles;dynamicGuidAcadOwner=item.first;
            } else if(nameCount==1u&&blockNames==1u&&xdataObjectIds==1u
                &&dx_legacy_block_record_source::sameAsciiName(names[0],"AcDbBlockRepBTag")
                &&blockName=="*U18"&&xdataObjectIdHandle==0xA7Eu) {
                ++blockRepBTagProfiles;blockRepBTagOwner=item.first;
            } else if(nameCount==1u&&blockNames==1u&&xdataObjectIds==1u
                &&dx_legacy_block_record_source::sameAsciiName(names[0],"AcDbBlockRepBTag")
                &&blockName=="*U19"&&xdataObjectIdHandle==0xA7Eu) {
                ++repeatedBlockRepBTagProfiles;repeatedBlockRepBTagOwner=item.first;
            } else if(nameCount==4u&&blockNames==1u&&!xdataObjectIds&&blockName=="*U17"
                &&dx_legacy_block_record_source::sameAsciiName(names[0],"AcDbBlockRepETag")
                &&dx_legacy_block_record_source::sameAsciiName(names[1],"AcDbDynamicBlockTrueName")
                &&dx_legacy_block_record_source::sameAsciiName(names[2],"AcDbDynamicBlockGUID")
                &&dx_legacy_block_record_source::sameAsciiName(names[3],"ACAD")) {
                ++dynamicTargetProfiles;dynamicTargetOwner=item.first;
            }
        }
        const std::array<ProfileCandidate,5> selected{{
            {singleAcadProfiles,singleAcadOwner,SelectedProfile::SingleAcad},
            {dynamicGuidAcadProfiles,dynamicGuidAcadOwner,SelectedProfile::DynamicGuidAcad},
            {blockRepBTagProfiles,blockRepBTagOwner,SelectedProfile::BlockRepBTag},
            {repeatedBlockRepBTagProfiles,repeatedBlockRepBTagOwner,SelectedProfile::BlockRepBTagRepeatedTarget},
            {dynamicTargetProfiles,dynamicTargetOwner,SelectedProfile::DynamicBlockTargetAppIds}}};
        for(const auto& candidate:selected) {
            if(candidate.count!=1u||!candidate.owner)continue;
            if(source.legacyBlockRecordAppIdWork>source.maxLegacyBlockRecordAppIdWork
                ||source.legacyBlockRecordAppIdBytes>source.maxLegacyBlockRecordAppIdBytes) {fail();return;}
            const auto workRemaining=source.maxLegacyBlockRecordAppIdWork-source.legacyBlockRecordAppIdWork;
            const auto bytesRemaining=source.maxLegacyBlockRecordAppIdBytes-source.legacyBlockRecordAppIdBytes;
            std::shared_ptr<const Capture::LegacyBlockRecordAppIdJoin> joined;
            const auto result=legacyBlockRecordAppIdSource(data,candidate.owner,workRemaining,bytesRemaining,joined);
            if(result==LegacyBlockRecordAppIdResult::Failed) {fail();return;}
            if(result!=LegacyBlockRecordAppIdResult::Matched)continue;
            if(candidate.profile==SelectedProfile::BlockRepBTag
                ||candidate.profile==SelectedProfile::BlockRepBTagRepeatedTarget) {
                if(!joined||!joined->hasXdataObjectId
                    ||!joined->xdataObjectId.targetModel||!joined->xdataObjectId.targetRaw
                    ||joined->xdataObjectId.targetNameGroup>=joined->xdataObjectId.targetRaw->groups.size())continue;
                const auto& targetName=joined->xdataObjectId.targetRaw->groups[joined->xdataObjectId.targetNameGroup];
                const auto* targetModel=dynamic_cast<const DRW_Block_Record*>(joined->xdataObjectId.targetModel.get());
                if(targetName.type()!=DRW_Variant::STRING||!targetName.content.s
                    ||*targetName.content.s!="*U17"||!targetModel||targetModel->name!="*U17")continue;
            }
            if(!joined||!joined->providerCount
                ||joined->work>workRemaining||joined->retainedBytes>bytesRemaining
                ||!source.legacyBlockRecordAppIdJoins.emplace(candidate.owner,joined).second) {fail();return;}
            source.legacyBlockRecordAppIdWork+=joined->work;
            source.legacyBlockRecordAppIdBytes+=joined->retainedBytes;
        }
    } catch(...) {fail();}
}

// Three selected AC1018 entity layer providers under a bounded ASCII source
// census. No native collation, layer behavior, graph or output is certified.
bool dx_iface::legacyCompoundLayerSources(const dx_data& data,std::uint32_t blockId,std::uint32_t insertId,
        std::size_t limit,std::size_t bytesLimit,std::array<std::uint32_t,3>& providers) noexcept {
 providers={};try {
  blockref_source_relation::Result relation;
  // Conservative independent shares bound the aggregate of the prior relation
  // and this census, even though each component fails without retaining state.
  const auto workLimit=limit/2u,memLimit=bytesLimit/2u;
  if(!legacyBlockRefSourceRelation(data,blockId,insertId,workLimit,memLimit,relation))return false;
  const auto& s=data.m_tableDxfSource;const auto& census=*s.legacyIdentityObservation->source;
  const auto& whole=*s.wholeInput->source;
  const auto pay = [&](std::size_t n, std::size_t unit, std::size_t &used,
                       std::size_t cap) noexcept {
    if (unit && n > cap / unit)
      return false;
    const auto amount = n * unit;
    if (used > cap || amount > cap - used)
      return false;
    used += amount;
    return true;
  };
  const auto validName = [](std::string_view text) noexcept {
    if (text.empty() || text.size() > 255u)
      return false;
    for (unsigned char c : text)
      if (c < 32u || c >= 127u || c == '\\')
        return false;
    return true;
  };
  const auto parseHandle = [](std::string_view text,
                              std::uint32_t &out) noexcept {
    if (text.empty() || text.size() > 16u)
      return false;
    std::uint64_t value = 0u;
    const auto p =
        std::from_chars(text.data(), text.data() + text.size(), value, 16);
    if (p.ec != std::errc{} || p.ptr != text.data() + text.size() || !value ||
        value > UINT32_MAX)
      return false;
    out = static_cast<std::uint32_t>(value);
    return true;
  };
  std::size_t work=0u,bytes=0u,depth=8u;for(auto n=census.candidates.size();n;n>>=1u)++depth;
  if(!pay(census.records.size(),256u,work,workLimit)||!pay(census.sections.size(),256u,work,workLimit)
    ||!pay(census.candidates.size(),128u*depth,work,workLimit)
    ||!pay(census.candidates.size(),sizeof(std::pair<const std::uint64_t,dx_legacy_identity_join::Hit>)+12u*sizeof(void*),bytes,memLimit)
    ||!pay(census.records.size(),sizeof(std::uint8_t),bytes,memLimit))return false;
  for(const auto& c:census.candidates)if(!pay(c.lexeme.size(),4u,work,workLimit)||!pay(c.rawValue.size(),2u,work,workLimit))return false;
  dx_legacy_identity_join::Index index;if(!dx_legacy_identity_join::buildIndex(census,index))return false;
  using S=DRW_DxfIdentitySource;std::size_t tables=0u,tableIndex=S::NoIndex,tablesSection=S::NoIndex;
  for(std::size_t i=0;i<census.sections.size();++i)if(census.sections[i].kind==S::Section::Tables){++tables;tablesSection=i;}
  if(tables!=1u)return false;
  for(std::size_t i=0;i<census.records.size();++i){const auto& r=census.records[i];
   if(r.kind==S::Kind::TableControl&&r.section==tablesSection&&dx_legacy_identity_join::sameName(r.tableName,"LAYER")){
     if (tableIndex != S::NoIndex)
       return false;
     tableIndex = i;
   }
  }
  if(tableIndex==S::NoIndex)return false;
  const auto j=s.legacyEntitiesCompoundJoins.find(insertId);
  if(j==s.legacyEntitiesCompoundJoins.end()||!j->second||!j->second->audit
   ||j->second->proof>=j->second->audit->proofs.size()||!j->second->audit->physical)return false;
  const auto& proof=j->second->audit->proofs[j->second->proof];
  if(proof.next<proof.first||proof.next-proof.first!=3u||proof.next>j->second->audit->physical->records.size())return false;
  const auto& records=j->second->audit->physical->records;
  for(std::size_t i=proof.first;i<proof.next;++i){const auto& record=records[i];
   if(!pay(record.groups.size(),256u,work,workLimit))return false;
   for(const auto& group:record.groups)if(group.type()==DRW_Variant::STRING&&group.content.s
      &&!pay(group.content.s->size(),4u,work,workLimit))return false;
  }
  dx_legacy_attribute_compound_profile::Roles root,attribute,footer;
  if(!dx_legacy_attribute_compound_profile::root(records[proof.first],DRW::AC1018,root)
   ||!dx_legacy_attribute_compound_profile::attribute(records[proof.first+1u],DRW::AC1018,attribute)
   ||!dx_legacy_attribute_compound_profile::footer(records[proof.first+2u],DRW::AC1018,footer))return false;
  const std::array<std::string_view,3> targets{{root.layer,attribute.layer,footer.layer}};
  for(auto target:targets)if(!pay(target.size(),2u,work,workLimit)||!validName(target))return false;
  std::uint32_t tableHandle=0u;const auto& table=census.records[tableIndex];
  for(const auto& item:index.ids)if(item.second.record==tableIndex&&!item.second.ambiguous&&item.first<=UINT32_MAX){
      if (tableHandle)
        return false;
      tableHandle = static_cast<std::uint32_t>(item.first);
    }
  if(!tableHandle||dx_legacy_identity_join::record(census,index,tableHandle,S::Kind::TableControl,S::Section::Tables,"TABLE",0u)!=&table)return false;
  std::array<unsigned,3> matches{};std::array<std::uint32_t,3> selected{};
  for(const auto& r:census.records){
   // No record in the selected table may evade the name census by claiming
   // an unknown row type. Its group-2 role is otherwise not qualified.
   if(r.section==tablesSection&&r.table==tableIndex&&r.kind==S::Kind::TableRecord
      &&!dx_legacy_identity_join::sameName(r.name,"LAYER"))return false;
   if(!dx_legacy_identity_join::sameName(r.name,"LAYER"))continue;
   if(r.kind!=S::Kind::TableRecord||r.section!=tablesSection||r.table!=tableIndex
    ||!r.marker.ordinal||r.endMarker.ordinal<=r.marker.ordinal||r.endMarker.ordinal>whole.fieldCount())return false;
   const auto first=r.marker.ordinal-1u,last=r.endMarker.ordinal-1u;if(last>=whole.fieldCount()||!pay(last-first+1u,256u,work,workLimit))return false;
   const auto opening=whole.field(first),closing=whole.field(last);
   if(opening.code!=0||opening.kind!=DxfReadRecordView::Text||!whole.bounds(opening)||whole.value(opening)!="LAYER"
    ||opening.ordinal!=r.marker.ordinal||opening.begin!=r.marker.beginOffset||opening.end!=r.marker.endOffset
    ||closing.code!=0||closing.ordinal!=r.endMarker.ordinal||closing.begin!=r.endMarker.beginOffset||closing.end!=r.endMarker.endOffset)return false;
   unsigned nesting=0u,selfCount=0u,ownerCount=0u,nameCount=0u;bool body=false,xdata=false;std::uint32_t self=0u,owner=0u;
   std::string_view name;std::size_t priorEnd=opening.end;
   for(std::size_t i=first+1u;i<last;++i){const auto f=whole.field(i);
     if (!whole.bounds(f) || f.ordinal != i + 1u || f.begin != priorEnd ||
         f.end <= f.begin || f.code == 0)
       return false;
     priorEnd = f.end;
     if (f.ignored) {
       if (f.code != 999)
         return false;
       continue;
     }
    if(f.code==102){if(xdata||f.kind!=DxfReadRecordView::Text)return false;const auto t=whole.value(f);
     if(!pay(t.size(),2u,work,workLimit))return false;
     if(t=="}"){if(!nesting)return false;--nesting;}
     else if(!t.empty()&&t.front()=='{'){if(++nesting>DRW::kMaxDxfApplicationGroupNesting)return false;
     } else
       return false;
     continue;
    }
    if (nesting)
      continue;
    if (f.code >= 1000) {
      xdata = true;
      continue;
    }
    if (xdata)
      return false;
    if(f.code==100){if(f.kind!=DxfReadRecordView::Text)return false;const auto t=whole.value(f);
      if (!pay(t.size(), 2u, work, workLimit))
        return false;
      if (t == "AcDbLayerTableRecord") {
        if (body)
          return false;
        body = true;
      } else if (body)
        return false;
      continue;
    }
    if(f.code==5||f.code==330){if(body||f.kind!=DxfReadRecordView::Text)return false;
     const auto spelling=whole.value(f);std::uint32_t h=0u;
     if(!pay(spelling.size(),2u,work,workLimit)||!parseHandle(spelling,h))return false;
     if(f.code==5){if(++selfCount!=1u)return false;self=h;}else{if(++ownerCount!=1u)return false;owner=h;}continue;}
    if(f.code==2){if(!body||++nameCount!=1u||f.kind!=DxfReadRecordView::Text)return false;name=whole.value(f);
     if(!pay(name.size(),8u,work,workLimit)||!validName(name))return false;}
   }
   // This selected captured route parses both raw and typed LAYER values;
   // require its observed one repeated self admission, not a general DXF rule.
   if(priorEnd!=closing.begin||nesting||!body||selfCount!=1u||ownerCount!=1u||owner!=tableHandle||nameCount!=1u
    ||dx_legacy_identity_join::record(census,index,self,S::Kind::TableRecord,S::Section::Tables,"LAYER",1u)!=&r)return false;
   for(std::size_t i=0u;i<targets.size();++i)if(dx_legacy_block_record_source::sameAsciiName(name,targets[i])){++matches[i];selected[i]=self;}
  }
  for (std::size_t i = 0u; i < matches.size(); ++i)
    if (matches[i] != 1u || !selected[i])
      return false;
  providers = selected;
  return true;
 }catch(...) {providers={};return false;}
}

void dx_iface::finishStructuralSourceAudits(dx_data& data) noexcept {
    auto& s=data.m_tableDxfSource;if(s.structuralCaptureFailed)return;
    const auto identities=identitySourceReportInternal(data, true);
    const bool ready=identities.state==IdentitySourceState::NamespaceReady;
    try {
        for(const auto& row:s.structuralInputs) {
            using A=dx_data::TableDxfSourceCapture::StructuralAudit;
            A audit;audit.input=row.second;audit.identities=s.identityAudit;audit.index=s.structuralAuditOwners.size();
            audit.stateComplete=!row.second->originalState.first&&!row.second->originalState.second;
            const auto resource=s.resources.find(row.first);
            audit.bodyMatched=resource!=s.resources.end()&&resource->second.rawTypedMatched;
            // The legacy identity snapshot is admitted only for the root
            // dictionary used by the default-plot observer. Existing legacy
            // block and extension audits must retain their previous status.
            const bool legacyRoot=(data.sourceVersion==DRW::AC1015 || s.legacyPlotAc1018Selected)
                &&row.second->kind==dxfRW::DxfStructuralSourceView::Kind::RootDictionary;
            if(s.legacyPlotAc1018Selected && legacyRoot)
                audit.legacyPlotRootBodyMatched=resource!=s.resources.end()&&resource->second.legacyPlotRootRawTypedMatched;
            if(ready&&((data.sourceVersion!=DRW::AC1015 && !s.legacyPlotAc1018Selected)||legacyRoot)) {
                const auto& source=*s.identityInput->source;const auto id=s.identityAudit->identities.find(row.first);
                if(id!=s.identityAudit->identities.end()&&id->second<source.records.size()) {
                    const auto& physical=source.records[id->second];const auto& section=source.sections[physical.section];
                    const bool block=row.second->kind==dxfRW::DxfStructuralSourceView::Kind::BlockRecord;
                    const bool scope=block?(physical.kind==DRW_DxfIdentitySource::Kind::TableRecord&&section.kind==DRW_DxfIdentitySource::Section::Tables
                        &&physical.table<source.records.size()&&asciiIdentifierEquals(source.records[physical.table].tableName,"BLOCK_RECORD")
                        &&asciiIdentifierEquals(physical.name,"BLOCK_RECORD")):
                        (physical.kind==DRW_DxfIdentitySource::Kind::Object&&section.kind==DRW_DxfIdentitySource::Section::Objects
                         &&asciiIdentifierEquals(physical.name,"DICTIONARY")
                         &&((!id->second||source.records[id->second-1u].section!=physical.section)
                            ==(row.second->kind==dxfRW::DxfStructuralSourceView::Kind::RootDictionary)));
                    if(scope&&(s.legacyPlotAc1018Selected?audit.legacyPlotRootBodyMatched:audit.bodyMatched)&&audit.stateComplete&&row.second->paired) {
                        if(s.legacyPlotAc1018Selected)audit.legacyPlotRootOriginBound=true;else audit.originBound=true;
                        audit.physical=id->second;
                    }
                }
            }
            auto saved=std::make_shared<const A>(std::move(audit));s.structuralAudits.emplace(row.first,saved);s.structuralAuditOwners.push_back(std::move(saved));
        }
    }catch(...) {s.structuralCaptureFailed=true;}
}

void dx_iface::finishLayoutRoleAudit(dx_data& data) noexcept {
    auto& s=data.m_tableDxfSource;if(s.layoutRoleCaptureFailed)return;
    using A=dx_data::TableDxfSourceCapture::LayoutRoleAudit;using S=LayoutRoleState;
    try {
        const auto base=sizeof(A)+16u*sizeof(void*);
        if(base>s.maxLayoutRoleBytes||base>s.maxLayoutRoleWork) {s.layoutRoleCaptureFailed=true;return;}
        s.layoutRoleBytes=base;s.layoutRoleWork=base;
        A audit;audit.container=&data;audit.generation=s.generation;audit.containerId=data.m_entitiesContainerIdentity.value;
        audit.identity=s.identityInput;audit.identities=s.identityAudit;
        const auto save=[&](S state,std::uint32_t handle=0u) {
            audit.state=state;audit.firstHandle=handle;
            s.layoutRoleAudit=std::make_shared<const A>(std::move(audit));s.layoutRoleOwner=s.layoutRoleAudit;
        };
        const auto structural=structuralSourceReport(data);const auto layout=layoutSourceReport(data);
        if(identitySourceReport(data).state!=IdentitySourceState::NamespaceReady
            ||structural.state==StructuralSourceState::CaptureFailed||structural.state==StructuralSourceState::ContextMismatch
            ||layout.state==LayoutSourceState::CaptureFailed||layout.state==LayoutSourceState::ContextMismatch) {save(S::SourceNotReady);return;}
        const auto& source=*s.identityInput->source;
        std::size_t bytes=sizeof(A)+64u*sizeof(void*),work=4096u;
        if(!addAssociativeSlotBytes(source.records.size(),192u,bytes)
            ||!addAssociativeSlotBytes(s.structuralAudits.size()+s.layoutAudits.size(),128u,bytes)) {s.layoutRoleCaptureFailed=true;return;}
        for(const auto& row:s.structuralInputs)if(row.second->model) {
            if(!addAssociativeSlotBytes(row.second->model->name.size(),2u,bytes)) {s.layoutRoleCaptureFailed=true;return;}
            if(const auto* dict=dynamic_cast<const DRW_Dictionary*>(row.second->model.get())) {
                if(!addAssociativeSlotBytes(dict->m_entries.size(),128u,bytes)) {s.layoutRoleCaptureFailed=true;return;}
                for(const auto& entry:dict->m_entries)if(!addAssociativeSlotBytes(entry.m_name.size(),2u,bytes)) {s.layoutRoleCaptureFailed=true;return;}
            }
        }
        for(const auto& row:s.layoutInputs)if(!addAssociativeSlotBytes(row.second.input->model->name.size(),2u,bytes)) {s.layoutRoleCaptureFailed=true;return;}
        if(!addAssociativeRetainedBytes(bytes,work)||!addAssociativeSlotBytes(source.records.size(),128u,work)
            ||bytes>s.maxLayoutRoleBytes||work>s.maxLayoutRoleWork) {s.layoutRoleCaptureFailed=true;return;}
        s.layoutRoleBytes=bytes;s.layoutRoleWork=work;
        const auto context=[&](const auto& c) {
            const auto& original=*s.identityInput->context;
            return c&&c->captured&&std::tie(c->sourceVersion,c->codecVersion,c->codecCodePage,c->declaration,c->hasDeclaration,
                c->compatibilityProfile,c->textEncoding,c->codePagePolicy,c->applyExtrusion,c->binary)
                ==std::tie(original.sourceVersion,original.codecVersion,original.codecCodePage,original.declaration,original.hasDeclaration,
                original.compatibilityProfile,original.textEncoding,original.codePagePolicy,original.applyExtrusion,original.binary);
        };
        std::map<std::uint32_t,const DRW_Block_Record*> blocks;
        std::map<std::uint32_t,const DRW_Layout*> layouts;
        std::map<std::uint32_t,const DRW_Dictionary*> dictionaries;
        std::vector<std::uint32_t> roots;
        for(const auto& id:s.identityAudit->identities) {
            const auto& physical=source.records.at(id.second);const auto section=source.sections.at(physical.section).kind;
            const bool isBlock=physical.kind==DRW_DxfIdentitySource::Kind::TableRecord&&asciiIdentifierEquals(physical.name,"BLOCK_RECORD");
            const bool isLayout=section==DRW_DxfIdentitySource::Section::Objects&&asciiIdentifierEquals(physical.name,"LAYOUT");
            const bool isRoot=section==DRW_DxfIdentitySource::Section::Objects&&asciiIdentifierEquals(physical.name,"DICTIONARY")
                &&(!id.second||source.records[id.second-1u].section!=physical.section);
            if(!isBlock&&!isLayout&&!isRoot)continue;
            if(id.first>UINT32_MAX) {save(S::MissingBody);return;}const auto handle=static_cast<std::uint32_t>(id.first);
            if(isLayout) {
                const auto found=s.layoutAudits.find(handle);
                if(found==s.layoutAudits.end()||found->second->state!=dx_data::TableDxfSourceCapture::LayoutAudit::State::Matched
                    ||!context(found->second->input->context)) {save(S::MissingBody,handle);return;}
                audit.layouts.push_back(found->second);layouts.emplace(handle,found->second->input->model.get());
            } else {
                const auto found=s.structuralAudits.find(handle);
                if(found==s.structuralAudits.end()||!found->second->originBound||!context(found->second->input->context)) {save(S::MissingBody,handle);return;}
                audit.structural.push_back(found->second);
                if(isBlock) {
                    const auto* block=static_cast<const DRW_Block_Record*>(found->second->input->model.get());
                    const auto owner=s.identityAudit->identities.find(block->parentHandle);
                    if(!block->parentHandle||owner==s.identityAudit->identities.end()||owner->second!=physical.table) {save(S::WrongOwner,handle);return;}
                    blocks.emplace(handle,block);
                }
                else {roots.push_back(handle);dictionaries.emplace(handle,static_cast<const DRW_Dictionary*>(found->second->input->model.get()));}
            }
        }
        audit.blocks=blocks.size();
        if(roots.empty()) {
            const bool needsRoot=!layouts.empty()||std::any_of(blocks.begin(),blocks.end(),[](const auto& b){return b.second->layoutHandle!=0u;});
            save(needsRoot?S::MissingRoot:S::NoLayouts);return;
        }
        if(roots.size()!=1u) {save(S::AmbiguousRoot);return;}audit.root=roots.front();
        const auto& root=*dictionaries.at(audit.root);
        if(root.parentHandle) {save(S::WrongOwner,audit.root);return;}
        std::set<std::string> rootNames;std::uint32_t target=0u;std::size_t layoutEntries=0u;
        for(const auto& entry:root.m_entries) {
            const auto key=layoutSymbolKey(entry.m_name);
            if(key.empty()||!rootNames.insert(key).second) {save(S::InvalidNames,audit.root);return;}
            if(key=="ACAD_LAYOUT") {target=entry.m_handle;++layoutEntries;}
        }
        if(layouts.empty()&&!layoutEntries) {
            if(std::any_of(blocks.begin(),blocks.end(),[](const auto& b){return b.second->layoutHandle!=0u;})) {save(S::MissingBody);return;}
            save(S::NoLayouts);return;
        }
        if(layoutEntries!=1u||!target) {save(S::MissingLayoutDictionary);return;}
        if(std::count_if(root.m_entries.begin(),root.m_entries.end(),[&](const auto& e){return e.m_handle==target;})!=1) {save(S::InvalidNames,target);return;}
        const auto dictionary=s.structuralAudits.find(target);
        if(dictionary==s.structuralAudits.end()||!dictionary->second->originBound
            ||dictionary->second->input->kind!=dxfRW::DxfStructuralSourceView::Kind::Dictionary
            ||!context(dictionary->second->input->context)) {save(S::MissingLayoutDictionary,target);return;}
        audit.structural.push_back(dictionary->second);audit.layoutDictionary=target;
        const auto& dict=static_cast<const DRW_Dictionary&>(*dictionary->second->input->model);
        if(dict.parentHandle!=audit.root) {save(S::WrongOwner,target);return;}
        audit.dictionaryEntries=dict.m_entries.size();
        if(dict.m_entries.size()!=layouts.size()) {save(S::ReferenceMismatch,target);return;}
        std::set<std::string> names,blockNames;std::set<std::uint32_t> targets;
        for(const auto& block:blocks)if(block.second->name.empty()||!blockNames.insert(layoutSymbolKey(block.second->name)).second) {save(S::InvalidNames,block.first);return;}
        for(const auto& entry:dict.m_entries) {
            const auto found=layouts.find(entry.m_handle);const auto key=layoutSymbolKey(entry.m_name);
            if(key.empty()||!names.insert(key).second||!targets.insert(entry.m_handle).second||found==layouts.end()
                ||layoutSymbolKey(found->second->name)!=key) {save(S::InvalidNames,entry.m_handle);return;}
            if(found->second->parentHandle!=target) {save(S::WrongOwner,entry.m_handle);return;}
        }
        std::string failure;
        if(!reciprocalLayoutAssociations(layouts,blocks,failure)) {save(S::ReferenceMismatch);return;}
        audit.associations=layouts.size();save(S::Matched);
    }catch(...) {s.layoutRoleCaptureFailed=true;}
}

void dx_iface::finishDxfBlockOriginAudits(dx_data& data) noexcept {
    auto& s=data.m_tableDxfSource;if(s.blockOriginCaptureFailed)return;
    using A=dx_data::TableDxfSourceCapture::BlockOriginAudit;
    try {
        const bool ready=identitySourceReport(data).state==IdentitySourceState::NamespaceReady;
        for(const auto& item:s.blockSources) {
            const auto& row=item.second;std::size_t bytes=sizeof(A)+16u*sizeof(void*),work=1024u;
            if(row.children&&(!addAssociativeRetainedBytes(row.children->bytes,work)||!addAssociativeSlotBytes(row.children->records.size(),128u,work))){s.blockOriginCaptureFailed=true;return;}
            if(s.blockOriginBytes>s.maxBlockOriginBytes||bytes>s.maxBlockOriginBytes-s.blockOriginBytes
                ||s.blockOriginWork>s.maxBlockOriginWork||work>s.maxBlockOriginWork-s.blockOriginWork){s.blockOriginCaptureFailed=true;return;}
            s.blockOriginBytes+=bytes;s.blockOriginWork+=work;
            A audit;audit.container=&data;audit.generation=s.generation;audit.containerId=data.m_entitiesContainerIdentity.value;
            audit.original=row.original;audit.effective=row.effective;audit.footer=row.footer;audit.beginRaw=row.beginRaw;audit.endRaw=row.endRaw;
            audit.children=row.children;audit.delivery=row.delivery;audit.context=row.context;audit.identity=s.identityInput;audit.identities=s.identityAudit;
            audit.events=row.originEvents;
            audit.publications=!row.originFailed&&row.originPhases==255u&&!row.originPending&&!row.publishedEndpoint&&!row.publishedEndpointRaw
                &&!row.publishedChildren&&!row.publishedDelivery&&row.closed&&row.contextMatched&&row.context
                &&row.delivery&&row.deliveryFinished&&row.originEvents==row.delivery->events.size();
            if(audit.publications&&ready&&row.original&&row.footer&&row.children) {
                const auto first=s.identityAudit->identities.find(row.original->handle),last=s.identityAudit->identities.find(row.footer->handle);
                if(first!=s.identityAudit->identities.end()&&last!=s.identityAudit->identities.end()&&first->second<last->second) {
                    const auto& source=*s.identityInput->source;const auto& begin=source.records.at(first->second);const auto& end=source.records.at(last->second);
                    bool bound=begin.kind==DRW_DxfIdentitySource::Kind::Entity&&end.kind==DRW_DxfIdentitySource::Kind::Entity&&begin.section==end.section
                        &&source.sections.at(begin.section).kind==DRW_DxfIdentitySource::Section::Blocks&&asciiIdentifierEquals(begin.name,"BLOCK")&&asciiIdentifierEquals(end.name,"ENDBLK")
                        &&last->second-first->second-1u==row.children->records.size()&&blockDeliverySpanEqual(end.marker,row.children->endMarker);
                    for(std::size_t i=0u;bound&&i<row.children->records.size();++i) {
                        const auto& p=source.records[first->second+1u+i];const auto& child=row.children->records[i];
                        bound=p.kind==DRW_DxfIdentitySource::Kind::Entity&&p.section==begin.section&&p.name==child.name&&blockDeliverySpanEqual(p.marker,child.marker)
                            &&p.endMarker.ordinal==child.endOrdinal&&p.endMarker.beginOffset==child.endOffset;
                    }
                    audit.bound=bound;audit.first=first->second;audit.last=last->second;
                }
            }
            auto frozen=std::make_shared<const A>(std::move(audit));
            if(!s.blockOriginOwners.emplace(item.first,frozen).second||!s.blockOriginAudits.emplace(item.first,std::move(frozen)).second){s.blockOriginCaptureFailed=true;return;}
        }
    }catch(...){s.blockOriginCaptureFailed=true;}
}

void dx_iface::finishBlockRoleAudit(dx_data& data) noexcept {
    auto& s=data.m_tableDxfSource;if(s.blockRoleCaptureFailed)return;
    using A=dx_data::TableDxfSourceCapture::BlockRoleAudit;using S=A::State;using R=A::Reason;using I=DRW_DxfIdentitySource;
    try {
        const auto base=sizeof(A)+16u*sizeof(void*);s.blockRoleBytes=s.blockRoleWork=base;
        if(base>s.maxBlockRoleBytes||base>s.maxBlockRoleWork){s.blockRoleCaptureFailed=true;return;}
        A result;result.container=&data;result.generation=s.generation;result.containerId=data.m_entitiesContainerIdentity.value;
        result.identity=s.identityInput;result.identities=s.identityAudit;result.graph=s.layoutRoleAudit;result.published=s.blockOriginAudits.size();
        const auto save=[&](S state){result.state=state;s.blockRoleAudit=std::make_shared<const A>(std::move(result));s.blockRoleOwner=s.blockRoleAudit;};
        if(!s.identityInput||!s.identityInput->source||!s.identityInput->context){save(S::SourceNotReady);return;}
        const auto& source=*s.identityInput->source;std::size_t bytes=base,work=4096u;
        if(!addAssociativeSlotBytes(source.records.size(),sizeof(A::Scope)+sizeof(A::Row)+256u,bytes)
            ||!addAssociativeSlotBytes(source.records.size(),256u,work)){s.blockRoleCaptureFailed=true;return;}
        for(const auto& item:s.blockSources) {
            const auto& b=item.second;
            if(b.children&&(!addAssociativeSlotBytes(b.children->bytes,8u,bytes)||!addAssociativeSlotBytes(b.children->groups,128u,work))){s.blockRoleCaptureFailed=true;return;}
            if(!addAssociativeSlotBytes(b.beginProfile.spans.size()+b.endProfile.spans.size(),sizeof(dx_attdef_source::Span),bytes)){s.blockRoleCaptureFailed=true;return;}
            for(const auto& raw:{b.beginRaw,b.endRaw})if(raw)for(const auto& v:raw->groups) {
                std::size_t payload=0u;if(!v.estimateRetainedPayloadBytes(s.maxBlockRoleBytes,payload)||!addAssociativeSlotBytes(payload+sizeof(dx_attdef_source::Span),8u,bytes)){s.blockRoleCaptureFailed=true;return;}
            }
        }
        if(result.graph) {
            for(const auto& p:result.graph->structural)if(!addAssociativeSlotBytes(p->input->model->name.size()+128u,8u,bytes)){s.blockRoleCaptureFailed=true;return;}
            for(const auto& p:result.graph->layouts)if(!addAssociativeSlotBytes(p->input->model->name.size()+128u,8u,bytes)){s.blockRoleCaptureFailed=true;return;}
        }
        if(!addAssociativeRetainedBytes(bytes,work)||bytes>s.maxBlockRoleBytes||work>s.maxBlockRoleWork){s.blockRoleCaptureFailed=true;return;}
        s.blockRoleBytes=bytes;s.blockRoleWork=work;result.scopes.reserve(source.records.size());result.rows.reserve(source.records.size());
        std::vector<std::uint32_t> ids(source.records.size(),0u);
        if(s.identityAudit)for(const auto& id:s.identityAudit->identities)if(id.first<=UINT32_MAX&&id.second<ids.size())ids[id.second]=static_cast<std::uint32_t>(id.first);
        std::size_t open=I::None;bool census=true;
        const auto scope=[&](std::size_t first,std::size_t last,bool boundary){A::Scope row;row.first=first;row.last=last;row.section=source.records[first].section;
            row.handle=ids[first];row.boundary=boundary;row.reason=boundary?R::NotPublished:R::InvalidBoundary;result.scopes.push_back(std::move(row));if(!boundary)census=false;};
        for(std::size_t i=0u;i<source.records.size();++i) {
            const auto& p=source.records[i];const bool blocks=p.section<source.sections.size()&&source.sections[p.section].kind==I::Section::Blocks;
            if(open!=I::None&&(!blocks||p.section!=source.records[open].section)){scope(open,i-1u,false);open=I::None;}
            if (!blocks)
              continue;
            ++result.records;
            if(p.kind!=I::Kind::Entity){if(open!=I::None){scope(open,i-1u,false);open=I::None;}scope(i,i,false);continue;}
            if(asciiIdentifierEquals(p.name,"BLOCK")){if(open!=I::None)scope(open,i-1u,false);open=i;}
            else if(asciiIdentifierEquals(p.name,"ENDBLK")){if(open==I::None)scope(i,i,false);else {scope(open,i,true);open=I::None;}}
            else if(open==I::None)scope(i,i,false);
        }
        if(open!=I::None)scope(open,source.records.size()-1u,false);
        result.censusComplete=census&&source.status==I::Status::Complete;
        const auto graph=layoutRoleReport(data);const auto origins=blockOriginReport(data);
        const bool ready=identitySourceReport(data).state==IdentitySourceState::NamespaceReady
            &&(graph.rolesMatched||graph.state==LayoutRoleState::NoLayouts)&&origins.state!=BlockOriginState::CaptureFailed;
        std::map<std::uint32_t,std::shared_ptr<const dx_data::TableDxfSourceCapture::StructuralAudit>> blocks;
        std::map<std::uint32_t,const DRW_Layout*> layouts;
        if(result.graph){for(const auto& p:result.graph->structural)if(p->input->kind==dxfRW::DxfStructuralSourceView::Kind::BlockRecord)blocks.emplace(p->input->model->handle,p);
            for(const auto& p:result.graph->layouts)layouts.emplace(p->input->model->handle,p->input->model.get());}
        const auto& c=*s.identityInput->context;DRW_TextCodec codec;const char* version=nullptr;
        for(const auto& v:DRW::dwgVersionStrings)if(v.second==c.sourceVersion)version=v.first;
        if(!version){save(S::SourceNotReady);return;}codec.setVersion(version,true);codec.setDxfTextEncoding(c.textEncoding);codec.setDxfCodePagePolicy(c.codePagePolicy);
        codec.setCodePage(c.hasDeclaration?c.declaration:c.codecCodePage,true);
        const auto context=[&](const auto& p){return p&&p->captured&&std::tie(p->sourceVersion,p->codecVersion,p->codecCodePage,p->declaration,p->hasDeclaration,p->compatibilityProfile,p->textEncoding,p->codePagePolicy,p->applyExtrusion,p->binary)
            ==std::tie(c.sourceVersion,c.codecVersion,c.codecCodePage,c.declaration,c.hasDeclaration,c.compatibilityProfile,c.textEncoding,c.codePagePolicy,c.applyExtrusion,c.binary);};
        std::map<std::uint32_t,std::size_t> owners;
        for(std::size_t index=0u;index<result.scopes.size();++index) {
            auto& target=result.scopes[index];if(!target.boundary)continue;
            const auto input=s.blockSources.find(target.handle);const auto origin=s.blockOriginAudits.find(target.handle);
            if(input==s.blockSources.end()||origin==s.blockOriginAudits.end())continue;
            const auto& b=input->second;target.origin=origin->second;target.membership=b.membership;target.block=b.original?b.original->parentHandle:0u;
            if(!ready){target.reason=R::SourceNotReady;continue;}
            if(!target.origin->bound||!target.origin->publications||target.origin->first!=target.first||target.origin->last!=target.last
                ||!context(b.context)){target.reason=R::OriginMismatch;continue;}
            if(!b.original||!b.effective||!b.footer||!b.beginRaw||!b.endRaw||!b.beginFieldsMatched||!b.footerFieldsMatched
                ||b.originalCursor.present||b.originalCursor.coordinateMask||b.footerCursor.present||b.footerCursor.coordinateMask){target.reason=R::BodyNotReady;continue;}
            const auto found=blocks.find(target.block);
            if(found==blocks.end()||b.footer->parentHandle!=target.block){target.reason=R::OwnerMissing;continue;}
            target.record=found->second;const auto& record=static_cast<const DRW_Block_Record&>(*target.record->input->model);
            if(b.effective->name!=(record.name.empty()?b.original->name:record.name)||b.effective->insUnits!=record.insUnits||b.effective->previewData!=record.previewData){target.reason=R::BodyNotReady;continue;}
            const auto key=layoutSymbolKey(record.name);constexpr std::string_view prefix="*PAPER_SPACE";
            const bool model=key=="*MODEL_SPACE",active=key==prefix;
            const bool inactive=key.size()>prefix.size()&&key.compare(0u,prefix.size(),prefix)==0&&std::all_of(key.begin()+static_cast<std::ptrdiff_t>(prefix.size()),key.end(),[](char ch){return ch>='0'&&ch<='9';});
            target.definition=!model&&!active&&!inactive;target.paper=active||inactive;target.layout=record.layoutHandle;target.reason=R::Matched;
            if((target.definition&&record.layoutHandle)||((model||target.paper)&&!layouts.count(record.layoutHandle))
                ||(target.definition&&key.compare(0u,prefix.size(),prefix)==0)){target.reason=R::OwnerMissing;continue;}
            const auto owner=owners.emplace(target.block,index);if(!owner.second){target.reason=R::DuplicateDefinition;result.scopes[owner.first->second].reason=R::DuplicateDefinition;}
            const bool placement=(model||active)&&target.last-target.first>1u;
            const auto emit=[&](const auto& groups,const dx_attdef_source::Audit& profile,std::size_t physical,std::uint32_t self,std::uint32_t wireOwner,std::size_t parent,bool endpoint,bool primary,R reason) {
                A::Row row;row.scope=index;row.physical=physical;row.self=self;row.wireOwner=wireOwner;row.parent=parent;row.block=target.block;row.layout=target.layout;
                row.endpoint=endpoint;row.primary=primary;row.selected=reason!=R::UnsupportedPrimary;row.paper=target.paper;row.definition=target.definition;row.reason=reason;
                if(reason==R::Matched)for(const auto& span:profile.spans)if(span.scope==dx_attdef_source::Scope::Host&&span.field==dx_attdef_source::Field::Common) {
                    if(span.code==67){row.spacePresent=true;row.space=groups[span.groupIndex].i_val();}
                    if(span.role==dx_attdef_source::Role::LayoutName){row.layoutPresent=true;row.layoutGroup=span.groupIndex;}
                }
                // Endpoint default space is definition metadata, not the location
                // of its members. Member67 retains its actual model-space default.
                if(row.reason==R::Matched&&!endpoint&&row.space!=(target.paper?1:0))row.reason=R::SpaceConflict;
                if(row.reason==R::Matched&&row.layoutPresent) {
                    const auto name=codec.toUtf8(dx_attdef_source::text(groups[row.layoutGroup]),!c.binary);
                    if(codec.lastDecodeObservation().issues)row.reason=R::TextUnqualified;
                    else if(!target.layout)row.reason=R::LayoutUnresolved;
                    else if(layoutSymbolKey(name)!=layoutSymbolKey(layouts.at(target.layout)->name))row.reason=R::LayoutConflict;
                }
                result.rows.push_back(row);
            };
            for(bool footer:{false,true}) {
                const auto& raw=footer?*b.endRaw:*b.beginRaw;const auto& block=footer?*b.footer:*b.original;
                bool redundant=true;
                auto profile=dx_block_source::audit(raw,footer,true,true);
                if(profile.complete())for(const auto& span:profile.spans)if(span.role==dx_attdef_source::Role::RedundantBlockName) {
                    const auto name=codec.toUtf8(dx_attdef_source::text(raw.groups[span.groupIndex]),!c.binary);
                    if(codec.lastDecodeObservation().issues||name!=block.name)redundant=false;
                }
                emit(raw.groups,profile,footer?target.last:target.first,block.handle,block.parentHandle,target.first,true,false,
                    profile.complete()&&redundant?R::Matched:R::BodyNotReady);
            }
            if(!b.membership||!hasMatchedBlockMembership(data,target.handle)){target.reason=R::BodyNotReady;continue;}
            for(std::size_t d=0u;d<b.membership->ranges.size();++d) {
                const auto range=b.membership->ranges[d];const auto& p=b.children->records[range.first];
                const bool attdef=dx_block_membership::equal(p.name,"ATTDEF");
                const bool table=dx_block_membership::equal(p.name,"ACAD_TABLE");
                const bool selected=table||attdef||dx_block_membership::equal(p.name,"POINT")||dx_block_membership::equal(p.name,"LINE")||dx_block_membership::equal(p.name,"VIEWPORT")||dx_block_membership::equal(p.name,"POLYLINE")||dx_block_membership::equal(p.name,"INSERT")||dx_block_membership::equal(p.name,"MINSERT");
                const auto body=b.compoundBodies.find(d);const auto tableBody=s.tableBodies.find(b.membership->members[range.first].self);
                const bool tableReady=table&&tableBody!=s.tableBodies.end()&&tableBody->second->source->inBlock&&tableBody->second->source->block==target.handle
                    &&tableBody->second->dispatch==d&&tableBody->second->first==range.first&&tableBody->second->next==range.next
                    &&hasMatchedTableSource(data,tableBody->second);
                const bool modeled=table?tableReady:selected&&hasMatchedCompoundBody(data,target.handle,d)&&body!=b.compoundBodies.end()&&body->second->profilesComplete
                    &&(!attdef||attdefPairReady(data,body->second->attdef,target.handle));
                if(body!=b.compoundBodies.end())target.bodies.emplace_back(d,body->second);
                if(tableReady)target.tableBodies.emplace_back(d,tableBody->second);
                for(auto i=range.first;i<range.next;++i) {
                    const auto& member=b.membership->members[i];const auto physical=target.first+1u+i;
                    const auto reason=!selected?R::UnsupportedPrimary:!modeled?R::BodyNotReady:placement?R::WrongPlacement:
                        physical>=target.last||ids[physical]!=member.self?R::OriginMismatch:R::Matched;
                    const dx_attdef_source::Audit empty;
                    emit(b.children->records[i].groups,!modeled?empty:table?tableBody->second->profiles[i-range.first]:body->second->profiles[i-range.first],physical,member.self,member.owner,
                        target.first+1u+member.parent,false,i==range.first,reason);
                }
            }
        }
        std::vector<bool> matched(result.scopes.size(),true);
        for(auto& row:result.rows){if(result.scopes[row.scope].reason==R::DuplicateDefinition&&row.reason==R::Matched)row.reason=R::DuplicateDefinition;
            if(row.reason!=R::Matched)matched[row.scope]=false;}
        for(std::size_t i=0u;i<result.scopes.size();++i)if(result.scopes[i].reason==R::Matched&&!matched[i])result.scopes[i].reason=R::BodyNotReady;
        const auto published=static_cast<std::size_t>(std::count_if(result.scopes.begin(),result.scopes.end(),[](const auto& p){return p.origin!=nullptr;}));
        const bool complete=result.censusComplete&&published==result.published&&std::all_of(result.scopes.begin(),result.scopes.end(),[](const auto& p){return p.reason==R::Matched;});
        save(!ready?S::SourceNotReady:result.scopes.empty()?S::NoScopes:complete?S::RolesReady:S::Unqualified);
    }catch(...){s.blockRoleCaptureFailed=true;}
}

void dx_iface::finishEntitiesRoleAudit(dx_data& data) noexcept {
    auto& s=data.m_tableDxfSource;if(s.entitiesRoleCaptureFailed)return;
    using A=dx_data::TableDxfSourceCapture::EntitiesRoleAudit;using S=A::State;using R=A::Reason;
    try {
        const auto base=sizeof(A)+16u*sizeof(void*);
        if(base>s.maxEntitiesRoleBytes||base>s.maxEntitiesRoleWork){s.entitiesRoleCaptureFailed=true;return;}
        s.entitiesRoleBytes=s.entitiesRoleWork=base;
        A result;result.container=&data;result.generation=s.generation;result.containerId=data.m_entitiesContainerIdentity.value;result.graph=s.layoutRoleAudit;
        const auto save=[&](S state){result.state=state;s.entitiesRoleAudit=std::make_shared<const A>(std::move(result));s.entitiesRoleOwner=s.entitiesRoleAudit;};
        const auto bodies=entitiesCompoundReport(data);
        if(!layoutRoleReport(data).rolesMatched||bodies.state==EntitiesCompoundState::ContextMismatch||bodies.state==EntitiesCompoundState::CaptureFailed
            ||bodies.state==EntitiesCompoundState::SourceNotReady||bodies.state==EntitiesCompoundState::NotCaptured){save(S::SourceNotReady);return;}
        std::size_t records=0u,groups=0u,bytes=base,work=4096u;
        for(const auto& scope:s.entitiesCompoundAudits) {
            // Reuse the already attested physical source's retained bound;
            // precharge decoding/folding temporaries before scanning tags.
            if(!addAssociativeRetainedBytes(scope->members.size(),records)||!addAssociativeRetainedBytes(scope->physical->groups,groups)
                ||!addAssociativeSlotBytes(scope->physical->bytes,8u,bytes)){s.entitiesRoleCaptureFailed=true;return;}
        }
        if(!addAssociativeSlotBytes(records,sizeof(A::Row)+128u,bytes)
            ||!addAssociativeSlotBytes(s.entitiesCompoundAudits.size(),sizeof(DRW_TextCodec)+512u,bytes)
            ||!addAssociativeSlotBytes(result.graph->structural.size()+result.graph->layouts.size(),192u,bytes)
            ||!addAssociativeSlotBytes(groups,128u,work)){s.entitiesRoleCaptureFailed=true;return;}
        for(const auto& p:result.graph->structural)if(!addAssociativeSlotBytes(p->input->model->name.size(),2u,bytes)){s.entitiesRoleCaptureFailed=true;return;}
        for(const auto& p:result.graph->layouts)if(!addAssociativeSlotBytes(p->input->model->name.size(),2u,bytes)){s.entitiesRoleCaptureFailed=true;return;}
        if(!addAssociativeRetainedBytes(bytes,work)
            ||bytes>s.maxEntitiesRoleBytes||work>s.maxEntitiesRoleWork){s.entitiesRoleCaptureFailed=true;return;}
        s.entitiesRoleBytes=bytes;s.entitiesRoleWork=work;result.scopes=s.entitiesCompoundAudits;result.rows.reserve(records);
        std::map<std::uint32_t,const DRW_Block_Record*> blocks;std::map<std::uint32_t,const DRW_Layout*> layouts;
        for(const auto& p:result.graph->structural)if(p->input->kind==dxfRW::DxfStructuralSourceView::Kind::BlockRecord)
            blocks.emplace(p->input->model->handle,static_cast<const DRW_Block_Record*>(p->input->model.get()));
        for(const auto& p:result.graph->layouts)layouts.emplace(p->input->model->handle,p->input->model.get());
        unsigned modelSpaces=0u;
        for(const auto& block:blocks)if(layoutSymbolKey(block.second->name)=="*MODEL_SPACE")++modelSpaces;
        if(modelSpaces!=1u){save(S::SourceNotReady);return;}
        const auto& identity=*result.graph->identity->source;const auto& context=*result.graph->identity->context;
        for(std::size_t section=0;section<result.scopes.size();++section) {
            const auto& scope=*result.scopes[section];const auto& c=*scope.context;
            if(!c.captured||std::tie(c.sourceVersion,c.codecVersion,c.codecCodePage,c.declaration,c.hasDeclaration,c.compatibilityProfile,c.textEncoding,c.codePagePolicy,c.applyExtrusion,c.binary)
                !=std::tie(context.sourceVersion,context.codecVersion,context.codecCodePage,context.declaration,context.hasDeclaration,context.compatibilityProfile,context.textEncoding,context.codePagePolicy,context.applyExtrusion,context.binary)) {
                save(S::SourceNotReady);return;
            }
            DRW_TextCodec codec;const char* version=nullptr;
            for(const auto& v:DRW::dwgVersionStrings)if(v.second==c.sourceVersion)version=v.first;
            if(!version){save(S::SourceNotReady);return;}
            codec.setVersion(version,true);codec.setDxfTextEncoding(c.textEncoding);codec.setDxfCodePagePolicy(c.codePagePolicy);
            codec.setCodePage(c.hasDeclaration?c.declaration:c.codecCodePage,true);
            for(const auto& proof:scope.proofs) {
                const bool selected=proof.tablePrimary||proof.primary||proof.compound||proof.attributeDefinition;
                const auto& root=scope.members[proof.first];const auto block=blocks.find(root.owner);
                R target=R::Matched;std::uint32_t layout=0u;bool paper=false;
                if(!selected)target=R::UnsupportedPrimary;
                // The old body pass cannot resolve an absent child410 against
                // an original target. This pinned graph can, without inventing
                // a source field or relaxing a real space/name conflict.
                else if((proof.state!=EntitiesCompoundProof::State::Matched&&proof.state!=EntitiesCompoundProof::State::LayoutUnresolved)
                    ||(proof.attributeDefinition&&!attdefPairReady(data,proof.attdef,0u)))target=R::BodyNotReady;
                else if(block==blocks.end())target=R::OwnerMissing;
                else {
                    const auto key=layoutSymbolKey(block->second->name);const auto found=layouts.find(block->second->layoutHandle);
                    if(key!="*MODEL_SPACE"&&key!="*PAPER_SPACE") {
                        constexpr std::string_view prefix="*PAPER_SPACE";
                        const bool inactive=key.size()>prefix.size()&&key.compare(0u,prefix.size(),prefix)==0
                            &&std::all_of(key.begin()+static_cast<std::ptrdiff_t>(prefix.size()),key.end(),[](char ch){return ch>='0'&&ch<='9';});
                        target=inactive?R::InactivePaper:R::NotLayoutBlock;
                    } else if(found==layouts.end())target=R::OwnerMissing;
                    else {paper=key=="*PAPER_SPACE";layout=found->first;}
                }
                for(std::size_t i=proof.first;i<proof.next;++i) {
                    const auto& member=scope.members[i];const auto& record=scope.physical->records[i];
                    A::Row row;row.section=section;row.record=i;row.self=member.self;row.wireOwner=member.owner;
                    row.primary=i==proof.first;row.reason=target;row.paper=paper;row.block=root.owner;row.layout=layout;
                    if(selected)++result.selected;else ++result.unsupported;
                    if(row.reason==R::Matched) {
                        const auto original=result.graph->identities->identities.find(member.self);
                        if(original==result.graph->identities->identities.end())row.reason=R::OriginMismatch;
                        else {
                            row.physical=original->second;const auto& p=identity.records.at(original->second);const auto& ownerSection=identity.sections.at(p.section);
                            if(p.kind!=DRW_DxfIdentitySource::Kind::Entity||ownerSection.kind!=DRW_DxfIdentitySource::Section::Entities
                                ||!dx_block_membership::equal(p.name,record.name)||!blockDeliverySpanEqual(p.marker,record.marker)
                                ||p.endMarker.ordinal!=record.endOrdinal||p.endMarker.beginOffset!=record.endOffset
                                ||ownerSection.endMarker.ordinal!=scope.physical->endMarker.ordinal)row.reason=R::OriginMismatch;
                        }
                    }
                    if(row.reason==R::Matched) {
                        int space=0;
                        const auto& profile=proof.tablePrimary?proof.table->profiles[i-proof.first]:proof.profiles[i-proof.first];
                        for(const auto& span:profile.spans)if(span.scope==dx_attdef_source::Scope::Host&&span.field==dx_attdef_source::Field::Common) {
                            if(span.code==67){space=record.groups[span.groupIndex].i_val();row.spacePresent=true;}
                            if(span.role==dx_attdef_source::Role::LayoutName){row.layoutPresent=true;row.layoutGroup=span.groupIndex;}
                        }
                        // An absent67 is the documented model-space default,
                        // not permission to infer paper space from an owner.
                        if(space!=(paper?1:0))row.reason=R::SpaceConflict;
                        if(row.layoutPresent) {
                            const auto decoded=codec.toUtf8(dx_attdef_source::text(record.groups[row.layoutGroup]),!c.binary);
                            if(codec.lastDecodeObservation().issues)row.reason=R::TextUnqualified;
                            else if(layoutSymbolKey(decoded)!=layoutSymbolKey(layouts.at(layout)->name))row.reason=R::LayoutConflict;
                        }
                    }
                    if (row.reason == R::Matched)
                      ++result.matched;
                    result.rows.push_back(row);
                }
            }
        }
        save(!result.selected&&!result.unsupported?S::NoSelected:result.selected==result.matched&&!result.unsupported?S::SelectedRolesReady:S::Unqualified);
    }catch(...){s.entitiesRoleCaptureFailed=true;}
}

bool dx_iface::wantsDxfLayoutSource() const {
    if(!tableSourceCaptureOpen())return false;
    const auto* input=cData->m_tableDxfSource.entitiesReadInput;dxfRW::DxfReadContext context;
    return input&&input->getDxfReadContext(context)&&context.sourceVersion>=DRW::AC1021&&context.sourceVersion<=DRW::AC1032;
}

bool dx_iface::chargeLayoutSource(std::size_t bytes,std::size_t groups,std::size_t work) noexcept {
    auto& s=cData->m_tableDxfSource;
    if(s.layoutBytes>s.maxLayoutBytes||bytes>s.maxLayoutBytes-s.layoutBytes||s.layoutGroups>s.maxLayoutGroups||groups>s.maxLayoutGroups-s.layoutGroups
        ||s.layoutWork>s.maxLayoutWork||work>s.maxLayoutWork-s.layoutWork){s.layoutCaptureFailed=true;return false;}
    s.layoutBytes+=bytes;s.layoutGroups+=groups;s.layoutWork+=work;return true;
}

void dx_iface::addDxfLayoutSource(const DRW_Layout& value,const DRW_RawDxfObject& raw) {
  if (!cData)
    return;
  auto &s = cData->m_tableDxfSource;
  const auto fail = [&]() { s.layoutCaptureFailed = true; };
  if (s.layoutCaptureFailed)
    return;
  dxfRW::DxfReadContext live;
  dxfRW::DxfLayoutSourceView publication;
  if (!tableSourceCaptureOpen() || !s.entitiesReadInput ||
      !s.entitiesReadInput->getDxfReadContext(live) ||
      !s.entitiesReadInput->getDxfLayoutSourceView(publication) ||
      publication.phase != dxfRW::DxfLayoutSourceView::Phase::Source ||
      publication.model != &value || publication.source != &raw ||
      s.layoutPendingModel || s.layoutPendingHandle ||
      s.layoutRecords >= s.maxLayoutRecords || !value.handle ||
      typeid(value) != typeid(DRW_Layout) || value.tType != DRW::LAYOUT ||
      raw.handle != value.handle || raw.parentHandle != value.parentHandle ||
      !asciiIdentifierEquals(raw.name, "LAYOUT") ||
      raw.groups.size() != raw.rawValues.size() ||
      raw.m_version != live.sourceVersion || raw.hasRawValues == live.binary ||
      live.sourceVersion < DRW::AC1021 || live.sourceVersion > DRW::AC1032 ||
      live.codecVersion != DRW::AC1021 || live.codecCodePage.size() > 128u ||
      s.layoutInputs.count(value.handle)) {
    fail();
    return;
  }
    const auto groups=raw.groups.size();std::size_t bytes=sizeof(dx_data::TableDxfSourceCapture::LayoutInput)+sizeof(dx_data::TableDxfSourceCapture::LayoutCaptured)+32u*sizeof(void*);
    std::size_t model=0u,items=0u,rawBytes=sizeof(raw),work=0u;
    if(!addAssociativeSlotBytes(groups,64u,work)||!chargeLayoutSource(0u,0u,work))return;
    if(!estimateLayoutTypedBytes(value,model,items)||!addAssociativeRetainedBytes(raw.name.size(),rawBytes)
        ||!addAssociativeSlotBytes(groups,sizeof(DRW_Variant)+sizeof(UTF8STRING),rawBytes)){fail();return;}
    for(std::size_t i=0;i<groups;++i) {
        std::size_t payload=0u;
        if(raw.groups[i].code()==0||!dx_compound_source::scalarType(raw.groups[i])||!raw.groups[i].estimateRetainedPayloadBytes(s.maxLayoutBytes,payload)
            ||!addAssociativeRetainedBytes(payload,rawBytes)||!addAssociativeRetainedBytes(raw.rawValues[i].size(),rawBytes)){fail();return;}
    }
    if(!addAssociativeSlotBytes(model,2u,bytes)||!addAssociativeSlotBytes(rawBytes,2u,bytes)
        ||!addAssociativeRetainedBytes(sizeof(dx_data::TableDxfSourceCapture::EntitiesReadContext)+live.codecCodePage.size(),bytes)
        ||!addAssociativeRetainedBytes(live.declaration.size(),bytes)||!chargeLayoutSource(bytes,groups,bytes)){fail();return;}
    ++s.layoutRecords;
    try {
        using Input=dx_data::TableDxfSourceCapture::LayoutInput;using Context=dx_data::TableDxfSourceCapture::EntitiesReadContext;
        auto context=std::make_shared<Context>();context->sourceVersion=live.sourceVersion;context->codecVersion=live.codecVersion;
        context->codecCodePage=live.codecCodePage;context->declaration=live.declaration;context->hasDeclaration=live.hasDeclaration;
        context->compatibilityProfile=live.compatibilityProfile;context->textEncoding=live.textEncoding;context->codePagePolicy=live.codePagePolicy;
        context->binary=live.binary;context->applyExtrusion=live.applyExtrusion;context->captured=true;
        auto input=std::make_shared<Input>();input->container=cData;input->generation=s.generation;input->containerId=cData->m_entitiesContainerIdentity.value;
        input->state=dxfLayout::Decoder::observe(value);input->context=std::move(context);
        input->model=std::make_shared<const DRW_Layout>(value);input->raw=std::make_shared<const DRW_RawDxfObject>(raw);
        if(!s.layoutInputs.emplace(value.handle,dx_data::TableDxfSourceCapture::LayoutCaptured{std::move(input)}).second){fail();return;}
        s.layoutPendingModel=&value;s.layoutPendingHandle=value.handle;
    }catch(...){fail();}
}

void dx_iface::pairLayoutSource(const DRW_Layout& value) noexcept {
  if (!cData)
    return;
  auto &s = cData->m_tableDxfSource;
  if (s.layoutCaptureFailed)
    return;
  dxfRW::DxfLayoutSourceView publication;
  const bool publishing =
      s.entitiesReadInput &&
      s.entitiesReadInput->getDxfLayoutSourceView(publication);
  if (!s.layoutPendingHandle && !s.layoutPendingModel) {
    if (publishing &&
        publication.phase == dxfRW::DxfLayoutSourceView::Phase::Typed)
      s.layoutCaptureFailed = true;
    return;
  }
    const auto pending=s.layoutInputs.find(s.layoutPendingHandle);using Pair=dx_data::TableDxfSourceCapture::LayoutPair;
    if(!tableSourceCaptureOpen()||!publishing||publication.phase!=dxfRW::DxfLayoutSourceView::Phase::Typed||publication.model!=&value
        ||s.layoutPendingModel!=&value||pending==s.layoutInputs.end()||pending->second.pair!=Pair::Pending||value.handle!=s.layoutPendingHandle) {
        s.layoutCaptureFailed=true;s.layoutPendingHandle=0u;s.layoutPendingModel=nullptr;return;
    }
    auto& row=pending->second;const auto& input=*row.input;
    row.pair=!(dxfLayout::Decoder::observe(value)==input.state)?Pair::StateMismatch:
        dxfLayout::Decoder::sameModel(*input.model,value,[&](const auto& a,const auto& b){return standardDwgCommonEqual(a,b,input.context->sourceVersion);})
        ?Pair::Matched:Pair::ModelMismatch;
    s.layoutPendingHandle=0u;s.layoutPendingModel=nullptr;
}

void dx_iface::finishLayoutSourceAudits(dx_data& data) noexcept {
    auto& s=data.m_tableDxfSource;using A=dx_data::TableDxfSourceCapture::LayoutAudit;using Pair=dx_data::TableDxfSourceCapture::LayoutPair;
    if(s.layoutCaptureFailed||!s.successful)return;
    try {for(const auto& row:s.layoutInputs) {
        const auto& source=*row.second.input;const auto& raw=*source.raw;const auto& context=*source.context;
        std::size_t rawBytes=0u,modelBytes=0u,items=0u,bytes=sizeof(A)+32u*sizeof(void*),work=0u;
        if(!estimateRawDxfObjectBytes(raw,rawBytes)||!estimateLayoutTypedBytes(*source.model,modelBytes,items)
            ||!addAssociativeSlotBytes(rawBytes,6u,bytes)||!addAssociativeSlotBytes(modelBytes,3u,bytes)
            ||!addAssociativeSlotBytes(raw.groups.size(),sizeof(dx_layout_source::Span),bytes)
            ||!addAssociativeSlotBytes(raw.groups.size(),128u,work)||!addAssociativeRetainedBytes(bytes,work)||!chargeLayoutSource(bytes,0u,work))return;
        auto audit=std::make_shared<A>();audit->input=row.second.input;audit->index=s.layoutAuditOwners.size();
        audit->profile=dx_layout_source::audit(raw);audit->profilesMatched=audit->profile.complete();
        if(row.second.pair!=Pair::Matched)audit->state=A::State::PairMismatch;
        else {
            std::string wire;if(!tableResourceSourceBody(raw,s.maxLayoutBytes,wire)){s.layoutCaptureFailed=true;return;}
            dxfRW::DxfObjectsWriteView view{};view.bytes=wire;view.version=context.sourceVersion;view.binary=context.binary;
            view.codePage=context.codecCodePage;view.compatibilityProfile=context.compatibilityProfile;
            dx_standard_output::InputBuffer buffer(wire);std::istream input(&buffer);auto budget=std::make_shared<DxfReadRetainedBudget>(s.maxLayoutBytes);
            auto reader=dx_standard_output::readerFor(input,view,budget);if(!reader){s.layoutCaptureFailed=true;return;}
            reader->setDxfCodePagePolicy(context.codePagePolicy);reader->setDxfTextEncoding(context.textEncoding);reader->setSemanticStringMode(true);
            reader->setRecordBudget(raw.groups.size());reader->setTypedVariantNodeBudget(raw.groups.size());reader->setDecodeWorkBudget(s.maxLayoutWork-s.layoutWork);
            DRW_Layout parsed;dxfLayout::Decoder decoder(parsed);int code=0;bool decoded=true;
            while(buffer.position()<wire.size())if(!reader->readRec(&code)||code==0||!decoder.parseCode(code,reader)){decoded=false;break;}
            if(!chargeLayoutSource(0u,0u,reader->decodeWorkCount()))return;
            if(!decoded||reader->recordCount()!=raw.groups.size()||budget->exceeded()||reader->recordBudgetExceeded()||reader->tokenByteBudgetExceeded()
                ||reader->inputByteBudgetExceeded()||reader->decodeWorkBudgetExceeded()||reader->typedVariantNodeBudgetExceeded()){s.layoutCaptureFailed=true;return;}
            audit->replayState=dxfLayout::Decoder::observe(parsed);
            audit->modeledMatched=dxfLayout::Decoder::sameModel(parsed,*source.model,[&](const auto& a,const auto& b){return standardDwgCommonEqual(a,b,context.sourceVersion);});
            if(!source.state.complete()||!audit->replayState.complete()||!(source.state==audit->replayState))audit->state=A::State::StateMismatch;
            else if(!audit->modeledMatched)audit->state=A::State::ModelMismatch;
            else audit->state=audit->profilesMatched?A::State::Matched:A::State::ProfileMismatch;
        }
        s.layoutAuditOwners.push_back(audit);s.layoutAudits.emplace(row.first,std::move(audit));
    }}catch(...){s.layoutCaptureFailed=true;}
}

void dx_iface::addSection(const DRW_Section& data) {
    if (cData == nullptr || cData->sectionRecordsCaptureFailed)
        return;
    if (cData->sectionRecordsRetainedRecords
            >= SectionCaptureMaxRecords) {
        cData->sectionRecordsCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateSectionRetainedBytes(data, estimatedBytes)
        || cData->sectionRecordsRetainedBytes
            > SectionCaptureMaxRetainedBytes
        || estimatedBytes > SectionCaptureMaxRetainedBytes
                                - cData->sectionRecordsRetainedBytes) {
        cData->sectionRecordsCaptureFailed = true;
        return;
    }

    try {
        cData->sectionRecords.push_back(data);
        ++cData->sectionRecordsRetainedRecords;
        cData->sectionRecordsRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->sectionRecordsCaptureFailed = true;
    }
}
