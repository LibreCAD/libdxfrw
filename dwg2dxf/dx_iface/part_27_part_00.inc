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
