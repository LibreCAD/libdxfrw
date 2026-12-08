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
bool dx_iface::inspectDxfLayerPlotObjects(const dxfRW::DxfObjectsWriteView& view) noexcept {
    auto& state=m_dxfLayerMaterialState;
    if(!state.plotActive)return true;
    if(!hasUnchangedDxfLayerPlot()||state.plotObjectsInspected||!dxfW||!cData
       ||view.version!=DRW::AC1027)return false;
    try {
        const auto root=dxfW->remapHandle(cData->namedObjectDictionary.handle);
        const auto dictionary=dxfW->remapHandle(state.plotOwner);
        const auto target=dxfW->remapHandle(state.plotTarget);
        if(!root||!dictionary||!target||root==dictionary||root==target||dictionary==target)return false;
        if (state.auditedDefaultPlotSource) {
            if (view.bytes.size()>8u*1024u*1024u
                || view.compatibilityProfile != dxfW->dxfCompatibilityProfile()
                || !hasUnchangedXrecordWriteSources()) return false;
            const auto& capture=cData->m_tableDxfSource;
            if (!capture.identityInput || !capture.identityInput->source
                || !capture.identityAudit) return false;
            const auto& physical=capture.identityInput->source->records;
            std::vector<dxfRW::DxfDictionaryOutputExpectation> entries;
            std::map<std::uint32_t,const DRW_XRecord*> xrecords;
            std::map<std::uint32_t,std::string> leaves;
            std::map<std::uint32_t,const DRW_TableEntry*> leafModels;
            std::unordered_set<std::uint32_t> wanted;
            for (const auto& rootEntry:cData->namedObjectDictionary.m_entries) {
                if (rootEntry.m_handle==state.plotOwner) continue;
                for (const auto& childDictionary:cData->dictionaries)
                    if (childDictionary.handle==rootEntry.m_handle)
                        for (const auto& child:childDictionary.m_entries)
                            if (!wanted.insert(child.m_handle).second) return false;
            }
            struct LeafModel { const DRW_TableEntry* value; std::string_view type; };
            std::unordered_map<std::uint32_t,LeafModel> models;
            const auto collect=[&](const auto& values,std::string_view type) {
                for (const auto& value:values)
                    if (wanted.count(value.handle)
                        && !models.emplace(value.handle,LeafModel{&value,type}).second) return false;
                return true;
            };
            if (!collect(cData->layouts,"LAYOUT") || !collect(cData->materials,"MATERIAL")
                || !collect(cData->mLeaderStyles,"MLEADERSTYLE")
                || !collect(cData->mLineStyles,"MLINESTYLE")
                || !collect(cData->dictionaryVars,"DICTIONARYVAR")
                || !collect(cData->xRecords,"XRECORD")) return false;
            std::unordered_map<std::uint32_t,const DRW_XRecord*> frozenXrecords;
            for (const auto& value:m_xrecordWriteSources)
                if (wanted.count(value.handle)
                    && !frozenXrecords.emplace(value.handle,&value).second) return false;
            const auto rootCount = cData->namedObjectDictionary.m_entries.size();
            entries.reserve(rootCount);
            std::vector<dx_standard_output::DictionaryOutputView> dictionaries;
            std::vector<std::vector<dxfRW::DxfDictionaryOutputExpectation>> childEntries;
            dictionaries.reserve(rootCount);
            // The plan borrows these list objects, at most one per root entry.
            childEntries.reserve(rootCount);
            for (const auto& entry:cData->namedObjectDictionary.m_entries) {
                const auto emitted=dxfW->remapHandle(entry.m_handle);
                const char* type=entry.m_handle==state.plotOwner
                    ? "ACDBDICTIONARYWDFLT" : "DICTIONARY";
                if (!emitted || emitted==DRW::NoHandle
                    || dxfW->dxfWriteRecordHandleCount(emitted)!=1u
                    || !dxfW->dxfWriteRecordHasIdentity(emitted,type,"OBJECTS")
                    || !dxfW->dxfWriteRecordHasOwner(emitted,root)) return false;
                entries.push_back({entry.m_name,emitted,static_cast<int>(entry.m_dxfHandleCode)});
                if (entry.m_handle==state.plotOwner) continue;
                const DRW_Dictionary* source=nullptr;
                for (const auto& candidate:cData->dictionaries)
                    if (candidate.handle==entry.m_handle) {
                        if (source) return false;
                        source=&candidate;
                    }
                if (!source) return false;
                childEntries.emplace_back();
                auto& children = childEntries.back();
                children.reserve(source->m_entries.size());
                for (const auto& child:source->m_entries) {
                    const auto identity=capture.identityAudit->identities.find(child.m_handle);
                    const auto childTarget=dxfW->remapHandle(child.m_handle);
                    if (identity==capture.identityAudit->identities.end()
                        || identity->second>=physical.size() || !childTarget
                        || childTarget==DRW::NoHandle) return false;
                    const auto& record=physical[identity->second];
                    if (record.kind!=DRW_DxfIdentitySource::Kind::Object
                        || (record.name!="LAYOUT" && record.name!="MATERIAL"
                            && record.name!="MLEADERSTYLE" && record.name!="MLINESTYLE"
                            && record.name!="DICTIONARYVAR" && record.name!="XRECORD")
                        || dxfW->dxfWriteRecordHandleCount(childTarget)!=1u
                        || !dxfW->dxfWriteRecordHasIdentity(childTarget,record.name,"OBJECTS")
                        || !dxfW->dxfWriteRecordHasOwner(childTarget,emitted)) return false;
                    if (!leaves.emplace(childTarget,record.name).second) return false;
                    const auto model=models.find(child.m_handle);
                    if (model==models.end() || model->second.type!=record.name
                        || model->second.value->xDictHandle
                        || !model->second.value->extData.empty()
                        || model->second.value->reactorHandles.size()>1u
                        || (!model->second.value->reactorHandles.empty()
                            && model->second.value->reactorHandles.front()!=source->handle)
                        || !leafModels.emplace(childTarget,model->second.value).second) return false;
                    if (record.name=="XRECORD") {
                        const auto found=frozenXrecords.find(child.m_handle);
                        if (found==frozenXrecords.end()
                            || !xrecords.emplace(childTarget,found->second).second) return false;
                    }
                    children.push_back({child.m_name,childTarget,static_cast<int>(child.m_dxfHandleCode)});
                }
                dictionaries.push_back({emitted, root, source->hardOwner, source->cloning, children});
            }
            dictionaries.push_back({root, 0u, cData->namedObjectDictionary.hardOwner,
                                    cData->namedObjectDictionary.cloning, entries});
            const std::vector<const DRW_RawDxfObject*> raw{
                &cData->rawDictionaryWithDefaults.front(),&cData->rawPlaceholders.front()};
            if (dxfW->dxfWriteRecordHandleCount(root)!=1u
                || dxfW->dxfWriteRecordHandleCount(target)!=1u
                || !dxfW->dxfWriteRecordHasIdentity(root,"DICTIONARY","OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(root,0u)
                || !dxfW->dxfWriteRecordHasIdentity(target,"ACDBPLACEHOLDER","OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(target,dictionary)
                || !dx_standard_output::inspectDictionaries(view, dictionaries.data(), dictionaries.size())
                || !dxfW->inspectDxfRawObjectRecords(view,raw)) return false;
            dx_standard_output::Decoder decoder(view);
            std::size_t inspected=0u,inspectedLeaves=0u;
            auto map=[this](std::uint32_t source,std::uint32_t& emitted) {
                emitted=source?dxfW->remapHandle(source):0u;
                return !source || (emitted && emitted!=DRW::NoHandle);
            };
            if (!decoder.good() || !dx_standard_output::inspectSelected(view,
                [&](std::string_view name,std::uint32_t handle) {
                    const auto found=leaves.find(handle);
                    return found!=leaves.end() && found->second==name;
                },[&](const auto& shape,std::string_view body) {
                    dx_standard_output::RecordCursor cursor(body,view);
                    cursor.setRecordContext(shape.name);
                    dx_standard_output::RecordCursor::Token token;
                    const auto model=leafModels.find(shape.handle);
                    if (model==leafModels.end()) return false;
                    bool reactorGroup=false, reactorSeen=false;
                    std::size_t reactorCount=0u;
                    while (!cursor.done()) {
                        if (!cursor.next(token) || token.code==1001) return false;
                        if (token.code==102) {
                            if (token.text=="{ACAD_REACTORS" && !reactorGroup && !reactorSeen) {
                                reactorGroup=true;reactorSeen=true;
                            } else if (token.text=="}" && reactorGroup) reactorGroup=false;
                            else return false;
                        } else if (reactorGroup) {
                            std::uint32_t emitted=0u,expected=0u;
                            if (token.code!=330 || reactorCount>=model->second->reactorHandles.size()
                                || !parsePlotSettingsHexHandle(token.text,emitted)
                                || !map(model->second->reactorHandles[reactorCount++],expected)
                                || emitted!=expected || dxfW->dxfWriteRecordHandleCount(emitted)!=1u)
                                return false;
                        }
                    }
                    if (reactorGroup || reactorCount!=model->second->reactorHandles.size()
                        || reactorSeen!=(reactorCount!=0u)) return false;
                    ++inspectedLeaves;
                    const auto found=xrecords.find(shape.handle);
                    if (found==xrecords.end()) return true;
                    if (!shape.valid) return false;
                    std::vector<std::uint32_t> references;
                    const bool equal=decoder.decodeRecord<DRW_XRecord>(body,[&](const auto& actual) {
                        return dx_standard_output::equal(*found->second,actual,map,references);
                    });
                    if (!equal) return false;
                    for (const auto reference:references)
                        if (reference && dxfW->dxfWriteRecordHandleCount(reference)!=1u) return false;
                    ++inspected;return true;
                }) || inspected!=xrecords.size() || inspectedLeaves!=leaves.size()) return false;
            state.plotObjectsInspected=true;
            return true;
        }
        unsigned rootRows=0,dictRows=0,placeRows=0;
        const bool good=dx_standard_output::inspectSelected(view,
          [](std::string_view name,std::uint32_t){return name=="DICTIONARY"||name=="ACDBDICTIONARYWDFLT"||name=="ACDBPLACEHOLDER";},
          [&](const auto& shape,std::string_view body){
            if(shape.handle!=root&&shape.handle!=dictionary&&shape.handle!=target)return true;
            if((shape.handle==root&&++rootRows!=1u)||(shape.handle==dictionary&&++dictRows!=1u)
                ||(shape.handle==target&&++placeRows!=1u))return false;
            dx_standard_output::RecordCursor cursor(body,view);dx_standard_output::RecordCursor::Token token;
            cursor.setRecordContext(shape.name);
            unsigned ownerCount=0u,entryCount=0u,defaultCount=0u;std::string_view name;
            std::array<bool,3> rootEntries{{false,false,false}};
            while(!cursor.done()) {
                if(!cursor.next(token))return false;
                if(token.code==102 || token.code>=1000)return false;
                if(token.code==3){if(!name.empty())return false;name=token.text;continue;}
                if(token.code!=330&&token.code!=350&&token.code!=340)continue;
                std::uint32_t value=0;const auto parsed=std::from_chars(token.text.data(),token.text.data()+token.text.size(),value,16);
                if(token.text.empty()||parsed.ec!=std::errc{}||parsed.ptr!=token.text.data()+token.text.size())return false;
                if(token.code==330){if(++ownerCount!=1u||value!=(shape.handle==root?0u:shape.handle==dictionary?root:dictionary))return false;}
                else if(token.code==350) {
                    if(name.empty())return false;
                    if(shape.handle==root) {
                        const auto& source=cData->namedObjectDictionary.m_entries;
                        std::size_t index=0u;while(index<source.size()&&source[index].m_name!=name)++index;
                        if(index>=3u||rootEntries[index]||value!=dxfW->remapHandle(source[index].m_handle))return false;
                        rootEntries[index]=true;++entryCount;
                    } else if(shape.handle==dictionary) {
                        if(name!="Normal"||value!=target||++entryCount!=1u)return false;
                    } else return false;
                    name={};
                } else {if(shape.handle!=dictionary||value!=target||++defaultCount!=1u)return false;}
            }
            if(!name.empty()||ownerCount!=1u)return false;
            if(shape.handle==root)return entryCount==3u&&defaultCount==0u
                &&std::all_of(rootEntries.begin(),rootEntries.end(),[](bool x){return x;});
            if(shape.handle==dictionary)return entryCount==1u&&defaultCount==1u;
            return entryCount==0u&&defaultCount==0u;
          });
        if(!good||rootRows!=1u||dictRows!=1u||placeRows!=1u)return false;
        state.plotObjectsInspected=true;return true;
    }catch(...){return false;}
}
