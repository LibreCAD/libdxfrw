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
bool dx_iface::prepareDxfMLineConsumers(DRW::Version version,bool binary) noexcept {
    m_dxfMLineConsumers.clear();m_dxfMLineConsumerInspected=0u;
    if (!cData) return false;
    (void)binary; // The owning style/output state binds the target format.
    if (cData->sourceFormat!=dx_source_format::DXF || version<DRW::AC1021) return true;
    if (version>DRW::AC1032) return false;
    try {
        using Capture=dx_data::TableDxfSourceCapture;
        using Certificate=Capture::EntitiesDelivery::Certificate;
        using BlockOrigin=Capture::BlockOriginAudit;
        const auto& captured=cData->m_tableDxfSource;
        std::size_t bytes=0u;
        struct Live {const DRW_MLine* model;const dx_ifaceBlock* block;};
        std::unordered_map<std::uint32_t,Live> live;
        const auto addLive=[&](const dx_ifaceBlock* block) {
            if (!block) return true;
            for (const auto* entity:block->ent) if (entity && entity->eType==DRW::MLINE) {
                const auto* value=dynamic_cast<const DRW_MLine*>(entity);
                std::size_t modelBytes=0u;
                if (!value || typeid(*value)!=typeid(DRW_MLine) || !value->handle || value->handle==DRW::NoHandle
                    || live.size()>=100000u
                    || !estimateTypedEntityRetainedBytes(*value,sizeof(DRW_MLine),modelBytes)
                    || !chargeNamedResourceBytes(bytes,modelBytes)
                    || !chargeNamedResourceBytes(bytes,sizeof(DxfMLineConsumerSource)+sizeof(Live)+12u*sizeof(void*))
                    || !live.emplace(value->handle,Live{value,block}).second) return false;
            }
            return true;
        };
        if (!addLive(cData->mBlock)) return false;
        for (const auto* block:cData->blocks) if (!addLive(block)) return false;
        // Keep the common 2D route free of additional physical-source scans.
        if (live.empty()) return true;
        if (version!=cData->sourceVersion) return false;
        bool needsEntities=false;std::unordered_set<std::uint32_t> selectedBlocks;
        for (const auto& row:live) {
            if (row.second.block==cData->mBlock) needsEntities=true;
            else selectedBlocks.insert(row.second.block->handle);
        }
        bool originalEntities=false,originalBlocks=false;
        if (needsEntities) for (const auto& section:captured.entitiesSources) if (section.physical)
            for (const auto& record:section.physical->records)
                if (asciiIdentifierEquals(record.name,"MLINE")) originalEntities=true;
        for (const auto& block:captured.blockSources) if (selectedBlocks.count(block.first) && block.second.children)
            for (const auto& record:block.second.children->records)
                if (asciiIdentifierEquals(record.name,"MLINE")) originalBlocks=true;
        if (!cData->hasSingleSuccessfulNamedResourceImport()) return false;
        const auto same=[](const auto& a,const auto& b) {
            return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);
        };
        const auto span=[](const DRW_DxfPhysicalRecordSpan& a,const DRW_DxfPhysicalRecordSpan& b) {
            return a.ordinal==b.ordinal && a.beginOffset==b.beginOffset && a.endOffset==b.endOffset
                && a.ignoredComment==b.ignoredComment;
        };
        struct GeometrySourceStyle {DRW_MLineStyle model;};
        std::unordered_map<std::uint32_t,GeometrySourceStyle> geometrySourceStyles;
        std::size_t projectionWork=0u;
        const auto visitProjection=[&](std::size_t count) {
            if (projectionWork>kMaxAdapterBasicTableItems
                || count>kMaxAdapterBasicTableItems-projectionWork) return false;
            projectionWork+=count;return true;
        };
        const auto geometrySourceStyle=[&](std::uint32_t handle)->const DRW_MLineStyle* {
            if (!visitProjection(1u)) return nullptr;
            const auto cached=geometrySourceStyles.find(handle);
            if (cached!=geometrySourceStyles.end()) return &cached->second.model;
            const auto source=m_dxfMLineStyles.find(handle);
            const auto saved=cData->m_mlineStyleBodyBaselines.find(handle);
            if (source==m_dxfMLineStyles.end() || !source->second.baseline
                || !source->second.dictionaryOrigin
                || saved==cData->m_mlineStyleBodyBaselines.end() || !saved->second
                || source->second.baseline.get()!=saved->second.get()
                || source->second.baseline.owner_before(saved->second)
                || saved->second.owner_before(source->second.baseline)
                || geometrySourceStyles.size()>=kMaxAdapterBasicTableRecords) return nullptr;
            const auto& baseline=*saved->second;
            std::size_t rawBytes=0u,typedBytes=0u,items=0u;
            if (!estimateRawDxfObjectBytes(baseline,rawBytes)
                || !estimateMLineStyleTypedBytes(source->second.model,typedBytes,items)
                || !visitProjection(baseline.groups.size()) || !visitProjection(items)
                || !chargeNamedResourceBytes(bytes,rawBytes) || !chargeNamedResourceBytes(bytes,typedBytes)
                || !chargeNamedResourceBytes(bytes,sizeof(GeometrySourceStyle)+16u*sizeof(void*))) return nullptr;
            GeometrySourceStyle qualified;MlineSlots slots;std::size_t insertion=0u;bool reactor=false;
            if (!mlineRetargetCoreBody(baseline,reactor)
                || !decodeMlineBody(baseline,baseline,qualified.model,slots,insertion)
                || qualified.model.handle!=handle || !mlineRetargetGeometryKnown(qualified.model)) return nullptr;
            return &geometrySourceStyles.emplace(handle,std::move(qualified)).first->second.model;
        };
        struct RetargetStyle {
            DRW_MLineStyle original;
            bool ownerReactor{false},targetChecked{false};
        };
        std::unordered_map<std::uint32_t,RetargetStyle> retargetStyles;
        std::size_t retargetWork=0u;
        const auto visit=[&](std::size_t count) {
            if (retargetWork>kMaxAdapterBasicTableItems || count>kMaxAdapterBasicTableItems-retargetWork) return false;
            retargetWork+=count;return true;
        };
        const auto originalStyle=[&](std::uint32_t handle)->RetargetStyle* {
            if (!visit(1u)) return nullptr;
            const auto cached=retargetStyles.find(handle);
            if (cached!=retargetStyles.end()) return &cached->second;
            const auto source=m_dxfMLineStyles.find(handle);
            const auto capturedBaseline=cData->m_mlineStyleBodyBaselines.find(handle);
            if (source==m_dxfMLineStyles.end() || !source->second.baseline
                || !source->second.dictionaryOrigin || !source->second.linetypesBound
                || capturedBaseline==cData->m_mlineStyleBodyBaselines.end() || !capturedBaseline->second
                || !same(source->second.baseline,capturedBaseline->second)
                || retargetStyles.size()>=kMaxAdapterBasicTableRecords) return nullptr;
            const auto& baseline=*capturedBaseline->second;
            std::size_t rawBytes=0u,typedBytes=0u,items=0u;
            if (!estimateRawDxfObjectBytes(baseline,rawBytes)
                || !estimateMLineStyleTypedBytes(source->second.model,typedBytes,items)
                || !visit(baseline.groups.size()) || !visit(items)
                || !chargeNamedResourceBytes(bytes,rawBytes) || !chargeNamedResourceBytes(bytes,typedBytes)
                || !chargeNamedResourceBytes(bytes,sizeof(RetargetStyle)+16u*sizeof(void*))) return nullptr;
            RetargetStyle qualified;MlineSlots slots;std::size_t insertion=0u;
            if (!mlineRetargetCoreBody(baseline,qualified.ownerReactor)
                || !decodeMlineBody(baseline,baseline,qualified.original,slots,insertion)
                || qualified.original.handle!=handle || !mlineRetargetGeometryKnown(qualified.original)) return nullptr;
            return &retargetStyles.emplace(handle,std::move(qualified)).first->second;
        };
        const auto compatibleTarget=[&](const DRW_MLine& value,const DRW_MLine& original,
                DRW_MLine& geometryProjection,bool& geometryProjected) {
            geometryProjected=false;
            const auto* old=originalStyle(original.styleHandle);
            auto* target=originalStyle(value.styleHandle);
            if (!old || !target || old->original.elements.size()!=original.numLines) return false;
            const auto& planned=m_dxfMLineStyles.at(value.styleHandle);
            if (!target->targetChecked) {
                std::size_t rawBytes=0u;bool ownerReactor=false;
                if (!estimateRawDxfObjectBytes(planned.output,rawBytes) || !visit(planned.output.groups.size())
                    || !chargeNamedResourceBytes(bytes,rawBytes)
                    || !mlineRetargetCoreBody(planned.output,ownerReactor)
                    || planned.output.handle!=target->original.handle
                    || planned.output.parentHandle!=target->original.parentHandle
                    || ownerReactor!=target->ownerReactor) return false;
                target->targetChecked=true;
            }
            const auto variant=[&](const DRW_Variant& a,const DRW_Variant& b) noexcept {
                return standardDwgVariantEqual(a,b,version);
            };
            if (!mlineGeometryEqual(value,original)
                || !dxfAttdef::Decoder::sameEntityModel(value,original,variant)) return false;
            if (mlineRetargetGeometryEqual(old->original,planned.projection)) return true;
            const bool geometryCompatible=mlineRetargetGeometryProjectionCompatible(old->original,planned.projection);
            const bool appendCompatible=mlineRetargetGeometryAppendCompatible(old->original,planned.projection);
            const bool removalCompatible=version==DRW::AC1027
                && mlineRetargetGeometryRemovalCompatible(old->original,planned.projection);
            const bool anglesChanged=!retainedDoubleEqual(old->original.startAngle,planned.projection.startAngle)
                || !retainedDoubleEqual(old->original.endAngle,planned.projection.endAngle);
            const bool offsetOnlyRetarget=version==DRW::AC1027 && !anglesChanged && geometryCompatible
                && !appendCompatible && !removalCompatible;
            const bool targetDefinitionAppend=planned.projection.elements.size()>target->original.elements.size();
            const bool targetDefinitionRemoval=planned.projection.elements.size()<target->original.elements.size();
            const auto chargeAppendProjection=[&]() {
                if (!appendCompatible) return true;
                const std::size_t additions=planned.projection.elements.size()-old->original.elements.size();
                std::size_t perElement=4u*sizeof(std::vector<double>)+2u*sizeof(double),perVertex=0u,appendBytes=0u;
                return WholeSourceV2::product(additions,perElement,perVertex)
                    && WholeSourceV2::product(original.vertlist.size(),perVertex,appendBytes)
                    && chargeNamedResourceBytes(bytes,appendBytes);
            };
            if ((planned.countChanged && !targetDefinitionAppend && !targetDefinitionRemoval)
                || (!geometryCompatible && !appendCompatible && !removalCompatible)
                || original.numLines==0u
                || original.vertlist.size()>kMaxAdapterBasicTableItems/original.numLines
                || !visit(original.vertlist.size()*original.numLines)
                || ((appendCompatible || removalCompatible)
                    && (original.vertlist.size()>kMaxAdapterBasicTableItems/planned.projection.elements.size()
                    || !visit(original.vertlist.size()*planned.projection.elements.size())))
                || !chargeMlineComparisonWork(old->original.elements,1u,retargetWork,kMaxAdapterBasicTableItems)
                || (removalCompatible && !chargeMlineComparisonWork(planned.projection.elements,1u,
                    retargetWork,kMaxAdapterBasicTableItems))
                || (appendCompatible && !chargeMlineComparisonWork(planned.projection.elements,1u,retargetWork,
                    kMaxAdapterBasicTableItems))) return false;
            std::size_t modelBytes=0u;
            if (!estimateTypedEntityRetainedBytes(original,sizeof(DRW_MLine),modelBytes)
                || !chargeNamedResourceBytes(bytes,modelBytes)
                || !chargeAppendProjection()
                || !mlineReprojectUncut(original,old->original,planned.projection,geometryProjection,
                    appendCompatible,removalCompatible,anglesChanged,removalCompatible,offsetOnlyRetarget)) return false;
            // Group 2 is redundant; only the authoritative 340 target changes.
            geometryProjection.styleHandle=value.styleHandle;
            geometryProjected=true;
            return true;
        };
        const auto addOriginal=[&](const std::shared_ptr<const DRW_MLine>& original,
                const DRW_DxfPhysicalEntitySource& physical,const Capture::EntitiesReadContext& context,
                const dx_ifaceBlock* block,const std::shared_ptr<const Certificate>& entities,
                const std::shared_ptr<const BlockOrigin>& blocks,std::size_t dispatch) {
            const auto* originalModel=original.get();
            if (!originalModel || typeid(*originalModel)!=typeid(DRW_MLine) || !original->handle) return false;
            const auto current=live.find(original->handle);
            if (current==live.end()) return true;
            if (original->handle==DRW::NoHandle || !asciiIdentifierEquals(physical.name,"MLINE")
                || physical.groups.size()!=physical.rawValues.size() || physical.spans.size()!=physical.groups.size()
                || !context.captured || context.sourceVersion!=version || context.codecVersion!=DRW::AC1021
                || context.codecCodePage.size()>128u || !mlineAuthorityFields(physical.groups)) return false;
            if (current->second.block!=block) return false;
            const auto& value=*current->second.model;
            DRW_MLine retargetProjection;bool retargetGeometryProjected=false;
            if (value.styleHandle!=original->styleHandle
                && (!visit(physical.groups.size()) || !mlineRetargetConsumerFields(physical.groups)
                    || !compatibleTarget(value,*original,retargetProjection,retargetGeometryProjected))) return false;
            if (value.handle!=original->handle || value.parentHandle!=original->parentHandle
                || value.styleName!=original->styleName
                || m_dxfMLineStyles.count(value.styleHandle)!=1u) return false;
            // The captured physical group span is already retained and remains
            // immutable here; charge its exact serialized work and parsed MLINE
            // before allocating either, without cloning groups/raw spellings.
            std::size_t decodedBytes=0u;
            if (!estimateTypedEntityRetainedBytes(*original,sizeof(DRW_MLine),decodedBytes)
                || !dx_material_body::decodePhysicalGroups<DRW_MLine>(physical.groups,version,
                    context.binary,context.codecCodePage,context.textEncoding,
                    context.codePagePolicy,context.compatibilityProfile,
                    [&](std::size_t wireBytes) {
                        if (wireBytes>kMaxAdapterRawNamedResourceRetainedBytes/2u) return false;
                        std::size_t workBytes=2u*wireBytes;
                        constexpr std::size_t writerBytes=sizeof(dxfWriterAscii)>sizeof(dxfWriterBinary)
                            ?sizeof(dxfWriterAscii):sizeof(dxfWriterBinary);
                        const std::size_t fixedBytes=sizeof(std::string)+sizeof(std::ostream)
                            +2u*sizeof(std::streambuf)+writerBytes+sizeof(dx_standard_output::Decoder)
                            +sizeof(dxfRW::DxfObjectsWriteView)+sizeof(std::unique_ptr<dxfWriter>);
                        return addAssociativeRetainedBytes(decodedBytes,workBytes)
                            && addAssociativeRetainedBytes(fixedBytes,workBytes)
                            && chargeNamedResourceBytes(bytes,workBytes);
                    },
                    [&](const DRW_MLine& decoded) {
                        return decoded.handle==original->handle
                            && decoded.parentHandle==original->parentHandle
                            && decoded.styleName==original->styleName
                            && decoded.styleHandle==original->styleHandle
                            && mlineGeometryEqual(decoded,*original);
                    })) return false;
            DxfMLineConsumerSource planned;planned.live=current->second.model;planned.block=block;
            planned.model=value;planned.original=original;planned.entities=entities;planned.blocks=blocks;planned.dispatch=dispatch;
            if (retargetGeometryProjected) {
                planned.projection=std::move(retargetProjection);
                planned.geometryProjected=true;
            }
            const auto style=m_dxfMLineStyles.find(original->styleHandle);
            if (style==m_dxfMLineStyles.end()) return false;
            // A compatible retarget may move this exact, source-bound
            // consumer off the edited style. In that case the edited
            // definition no longer supplies its emitted geometry, so the
            // retarget proof above is sufficient and no offset projection is
            // applicable. Consumers that still reference the edited style
            // must pass the narrow geometry reprojection below.
            if ((style->second.geometryChanged || style->second.countChanged)
                && value.styleHandle==original->styleHandle) {
                const auto* before=geometrySourceStyle(original->styleHandle);
                const auto variant=[&](const DRW_Variant& a,const DRW_Variant& b) {
                    return standardDwgVariantEqual(a,b,version);
                };
                const auto& targetStyle=style->second.projection;
                const bool append=style->second.countChanged && before
                    && before->elements.size()>=2u
                    && before->elements.size()<UINT8_MAX
                    && targetStyle.elements.size()>before->elements.size()
                    && targetStyle.elements.size()<=UINT8_MAX;
                const bool removeElements=style->second.countChanged && before
                    && before->elements.size()>1u && before->elements.size()<=UINT8_MAX
                    && !targetStyle.elements.empty() && targetStyle.elements.size()<before->elements.size()
                    && targetStyle.elements.size()<=UINT8_MAX;
                std::size_t modelBytes=0u,appendBytes=0u;
                const auto retainedAppendBytes=[&]() {
                    if (!append) return true;
                    const std::size_t additions=targetStyle.elements.size()-before->elements.size();
                    std::size_t perElement=4u*sizeof(std::vector<double>)+2u*sizeof(double),perVertex=0u;
                    return WholeSourceV2::product(additions,perElement,perVertex)
                        && WholeSourceV2::product(original->vertlist.size(),perVertex,appendBytes)
                        && chargeNamedResourceBytes(bytes,appendBytes);
                };
                const auto chargeStyleTextWork=[&](const DRW_MLineStyle& selected,std::size_t passes) {
                    std::size_t staged=projectionWork;
                    if (!chargeMlineComparisonWork(selected.elements,passes,staged,kMaxAdapterBasicTableItems)) return false;
                    for (const auto* text:{&selected.name,&selected.description,&selected.fillColorName,&selected.fillColorBookName}) {
                        if (text->size()>kMaxAdapterBasicTableItems-staged) return false;
                        staged+=text->size();
                    }
                    projectionWork=staged;return true;
                };
                const bool removalStyleWork=!removeElements
                    || (chargeStyleTextWork(*before,2u) && chargeStyleTextWork(targetStyle,2u));
                const bool fieldScope=!style->second.countChanged
                    ? before && mlineFieldsEqual(*before,targetStyle,true,true,true,true,true,false)
                    : append || removeElements;
                const std::size_t sourceElementCount=before?before->elements.size():0u;
                const bool admitted=fieldScope
                    && removalStyleWork
                    && mlineGeometryEqual(value,*original) && dxfAttdef::Decoder::sameEntityModel(value,*original,variant)
                    && mlineRetargetConsumerFields(physical.groups) && before
                    && original->numLines!=0u
                    && !targetStyle.elements.empty()
                    && targetStyle.elements.size()<=kMaxAdapterBasicTableItems
                    && sourceElementCount<=kMaxAdapterBasicTableItems
                    && sourceElementCount!=0u
                    && original->vertlist.size()<=kMaxAdapterBasicTableItems/sourceElementCount
                    && original->vertlist.size()<=kMaxAdapterBasicTableItems/targetStyle.elements.size()
                    && visitProjection(original->vertlist.size()*sourceElementCount)
                    && visitProjection(original->vertlist.size()*targetStyle.elements.size())
                    && (removeElements || chargeMlineComparisonWork(before->elements,1u,projectionWork,kMaxAdapterBasicTableItems))
                    && (removeElements || chargeMlineComparisonWork(targetStyle.elements,1u,projectionWork,kMaxAdapterBasicTableItems))
                    && estimateTypedEntityRetainedBytes(*original,sizeof(DRW_MLine),modelBytes)
                    && chargeNamedResourceBytes(bytes,modelBytes) && retainedAppendBytes();
                const bool selectedCapFlagAppend=before && version==DRW::AC1027 && append
                    && before->elements.size()==2u && targetStyle.elements.size()==3u;
                const bool selectedCapFlagRemoval=before && version==DRW::AC1027 && removeElements
                    && before->elements.size()==2u && targetStyle.elements.size()==1u;
                const auto styleOffsetsChanged=[&]() {
                    if (!before || before->elements.size()!=targetStyle.elements.size()) return false;
                    for (std::size_t i=0u;i<before->elements.size();++i)
                        if (!retainedDoubleEqual(before->elements[i].offset,targetStyle.elements[i].offset)) return true;
                    return false;
                };
                const bool selectedCapFlagOffsetEdit=before && version==DRW::AC1027
                    && !append && !removeElements && before->elements.size()>=2u
                    && before->elements.size()<=UINT8_MAX
                    && targetStyle.elements.size()==before->elements.size()
                    && (original->openClosed==5 || original->openClosed==9 || original->openClosed==13)
                    && (!retainedDoubleEqual(before->elements[0].offset,targetStyle.elements[0].offset)
                        || !retainedDoubleEqual(before->elements[1].offset,targetStyle.elements[1].offset));
                const bool selectedSimpleFillOffsetEdit=before && version==DRW::AC1027
                    && !append && !removeElements && before->elements.size()>=2u
                    && before->elements.size()<=UINT8_MAX
                    && targetStyle.elements.size()==before->elements.size()
                    && (original->openClosed==1 || original->openClosed==5
                        || original->openClosed==9 || original->openClosed==13)
                    && original->vertlist.size()>=2u && original->vertlist.size()<=4u
                    && std::all_of(original->vertlist.begin(),original->vertlist.end(),[&](const DRW_MLineVertex& vertex) {
                        return vertex.areaFillParms.size()==targetStyle.elements.size()
                            && std::all_of(vertex.areaFillParms.begin(),vertex.areaFillParms.end(),
                                [](const std::vector<double>& parameters) {return parameters.size()==2u;});
                    }) && styleOffsetsChanged();
                if (!admitted || !mlineReprojectUncut(*original,*before,targetStyle,planned.projection,
                        append,removeElements,false,false,false,selectedCapFlagAppend,
                        selectedCapFlagRemoval,selectedCapFlagOffsetEdit,selectedSimpleFillOffsetEdit)) return false;
                planned.geometryProjected=true;
            }
            return m_dxfMLineConsumers.emplace(value.handle,std::move(planned)).second;
        };
        if (originalEntities) {
            if (entitiesDeliveryReport(*cData).state!=EntitiesDeliveryState::ObservedTransportComplete) return false;
            for (const auto& section:captured.entitiesDeliveries) {
                const auto& records=section.physical->records;
                std::size_t record=0u;
                for (std::size_t d=0u;d<section.delivery->dispatches.size();++d) {
                    const auto& dispatch=section.delivery->dispatches[d];const auto first=record;
                    if (record>=records.size() || !span(dispatch.begin,records[record].marker)) return false;
                    while (record<records.size() && records[record].marker.ordinal<dispatch.end.ordinal) ++record;
                    if (!span(dispatch.end,record<records.size()?records[record].marker:section.physical->endMarker)
                        || dispatch.firstEvent>section.delivery->events.size()
                        || dispatch.events>section.delivery->events.size()-dispatch.firstEvent) return false;
                    bool mline=asciiIdentifierEquals(records[first].name,"MLINE");
                    for (std::size_t i=0u;i<dispatch.events;++i)
                        mline=mline || section.delivery->events[dispatch.firstEvent+i].callback==DRW_DxfEntitiesCallback::addMLine;
                    if (!mline) continue;
                    if (record!=first+1u || records[first].endOrdinal!=dispatch.end.ordinal
                        || records[first].endOffset!=dispatch.end.beginOffset
                        || dispatch.events!=1u || dispatch.firstEvent>=section.observed->size()
                        || records[first].endOrdinal!=dispatch.end.ordinal || records[first].endOffset!=dispatch.end.beginOffset
                        || !asciiIdentifierEquals(records[first].name,"MLINE")) return false;
                    const auto& event=section.delivery->events[dispatch.firstEvent];
                    const auto& observed=(*section.observed)[dispatch.firstEvent];
                    const auto original=std::dynamic_pointer_cast<const DRW_MLine>(observed.model);
                    if (event.dispatch!=d || event.callback!=DRW_DxfEntitiesCallback::addMLine
                        || event.origin!=DRW_DxfEntitiesDeliveryEvent::Origin::Parser || !event.hasValue
                        || event.entityType!=static_cast<std::int32_t>(DRW::MLINE) || !observed.valueObserved
                        || observed.modelUnavailable || !original || event.handle!=original->handle || event.owner!=original->parentHandle
                        || !addOriginal(original,records[first],*section.context,cData->mBlock,section.certificate,{},d)) return false;
                }
                if (record!=records.size()) return false;
            }
        }
        if (originalBlocks) {
            if (blockOriginReport(*cData).state!=BlockOriginState::OriginsBound || captured.compoundBodyCaptureFailed) return false;
            for (const auto& input:captured.blockSources) {
                if (!selectedBlocks.count(input.first)) continue;
                const auto& source=input.second;
                if (!source.children) continue;
                const bool required=std::any_of(source.children->records.begin(),source.children->records.end(),
                    [](const auto& p){return asciiIdentifierEquals(p.name,"MLINE");});
                if (!required) {if (!source.mlineModels.empty() || !source.mlineModelOwners.empty()) return false;continue;}
                if (!hasMatchedBlockMembership(*cData,input.first) || !source.contextMatched || !source.context
                    || !same(source.context,source.contextOwner) || !source.membership || !source.delivery
                    || source.children->version!=version || source.delivery->version!=version
                    || source.context->binary!=source.children->binary || source.delivery->binary!=source.children->binary) return false;
                const auto origin=captured.blockOriginAudits.find(input.first);
                if (origin==captured.blockOriginAudits.end() || !origin->second || !origin->second->bound
                    || source.mlineModels.size()!=source.mlineModelOwners.size()) return false;
                if (source.mlineModels.empty() || !source.mlineModels.begin()->second) return false;
                auto firstLive=live.end();
                for (const auto& model:source.mlineModels) if (model.second) {
                    firstLive=live.find(model.second->handle);if (firstLive!=live.end()) break;
                }
                if (firstLive==live.end()) continue;
                const auto* liveBlock=firstLive->second.block;
                if (!liveBlock || liveBlock==cData->mBlock || liveBlock->handle!=input.first) return false;
                std::size_t selected=0u;
                for (std::size_t d=0u;d<source.membership->ranges.size();++d) {
                    const auto range=source.membership->ranges[d];
                    if (range.first>=range.next || range.next>source.children->records.size()
                        || range.next>source.membership->members.size()) return false;
                    const auto& physical=source.children->records[range.first];
                    if (!asciiIdentifierEquals(physical.name,"MLINE")) continue;
                    if (range.next!=range.first+1u || range.reason!=dx_block_membership::Reason::Matched
                        || d>=source.delivery->dispatches.size()) return false;
                    const auto& dispatch=source.delivery->dispatches[d];
                    if (!span(dispatch.begin,physical.marker) || physical.endOrdinal!=dispatch.end.ordinal
                        || physical.endOffset!=dispatch.end.beginOffset || source.children->version!=version
                        || source.delivery->version!=version || source.children->binary!=source.context->binary
                        || source.delivery->binary!=source.context->binary) return false;
                    if (dispatch.events!=1u || dispatch.firstEvent>=source.delivery->events.size()
                        || !span(dispatch.begin,physical.marker) || physical.endOrdinal!=dispatch.end.ordinal
                        || physical.endOffset!=dispatch.end.beginOffset) return false;
                    const auto& event=source.delivery->events[dispatch.firstEvent];
                    const auto model=source.mlineModels.find(d),owner=source.mlineModelOwners.find(d);
                    const auto& member=source.membership->members[range.first];
                    if (model==source.mlineModels.end() || owner==source.mlineModelOwners.end() || !model->second
                        || !same(model->second,owner->second) || event.dispatch!=d || !event.hasValue
                        || event.callback!=DRW_DxfBlockCallback::addMLine || event.entityType!=static_cast<std::int32_t>(DRW::MLINE)
                        || event.handle!=model->second->handle || event.owner!=model->second->parentHandle
                        || member.reason!=dx_block_membership::Reason::Matched || member.role!=dx_block_membership::Role::Primary
                        || member.ownerRole!=dx_block_membership::Owner::BlockRecord || member.dispatch!=d
                        || member.self!=event.handle || member.owner!=event.owner
                        || !addOriginal(model->second,physical,*source.context,liveBlock,{},origin->second,d)) return false;
                    ++selected;
                }
                if (selected!=source.mlineModels.size()) return false;
            }
        }
        return m_dxfMLineConsumers.size()==live.size() && hasUnchangedDxfMLineConsumers();
    } catch (...) {return false;}
}

bool dx_iface::hasUnchangedDxfMLineConsumers() const noexcept {
    if (m_dxfMLineConsumers.empty()) return true;
    if (!cData || !hasUnchangedDxfMLineStyles()) return false;
    try {
        const auto& s=cData->m_tableDxfSource;
        const auto same=[](const auto& a,const auto& b){return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
        const bool entities=std::any_of(m_dxfMLineConsumers.begin(),m_dxfMLineConsumers.end(),[](const auto& p){return p.second.entities!=nullptr;});
        const bool blocks=std::any_of(m_dxfMLineConsumers.begin(),m_dxfMLineConsumers.end(),[](const auto& p){return p.second.blocks!=nullptr;});
        if ((entities && entitiesDeliveryReport(*cData).state!=EntitiesDeliveryState::ObservedTransportComplete)
            || (blocks && (blockOriginReport(*cData).state!=BlockOriginState::OriginsBound || s.compoundBodyCaptureFailed))) return false;
        std::size_t count=0u;
        const auto check=[&](const dx_ifaceBlock* block) {
            if (!block) return true;
            for (const auto* entity:block->ent) if (entity && entity->eType==DRW::MLINE) {
                const auto* value=dynamic_cast<const DRW_MLine*>(entity);
                if (!value) return false;
                const auto found=m_dxfMLineConsumers.find(value->handle);
                if (found==m_dxfMLineConsumers.end()) return false;
                const auto& source=found->second;
                const auto variant=[&](const DRW_Variant& a,const DRW_Variant& b){return standardDwgVariantEqual(a,b,cData->sourceVersion);};
                if (source.live!=value || source.block!=block || !source.original || value->styleName!=source.model.styleName
                    || value->styleHandle!=source.model.styleHandle || !mlineGeometryEqual(*value,source.model)
                    || !dxfAttdef::Decoder::sameEntityModel(*value,source.model,variant)) return false;
                if (source.entities) {
                    const auto section=source.entities->section;
                    if (section>=s.entitiesDeliveries.size() || !same(source.entities,s.entitiesDeliveries[section].certificate)
                        || source.dispatch>=source.entities->delivery->dispatches.size()) return false;
                    const auto& dispatch=source.entities->delivery->dispatches[source.dispatch];
                    if (dispatch.events!=1u || dispatch.firstEvent>=source.entities->observed->size()
                        || !same(source.original,(*source.entities->observed)[dispatch.firstEvent].model)) return false;
                } else if (source.blocks) {
                    if (!source.blocks->original) return false;
                    const auto handle=source.blocks->original->handle;
                    const auto origin=s.blockOriginAudits.find(handle);const auto row=s.blockSources.find(handle);
                    if (origin==s.blockOriginAudits.end() || row==s.blockSources.end() || !same(source.blocks,origin->second)
                        || !hasMatchedBlockMembership(*cData,handle)) return false;
                    const auto model=row->second.mlineModels.find(source.dispatch);
                    const auto owner=row->second.mlineModelOwners.find(source.dispatch);
                    if (model==row->second.mlineModels.end() || owner==row->second.mlineModelOwners.end()
                        || !same(source.original,model->second) || !same(source.original,owner->second)) return false;
                } else return false;
                ++count;
            }
            return true;
        };
        if (!check(cData->mBlock)) return false;
        for (const auto* block:cData->blocks) if (!check(block)) return false;
        return count==m_dxfMLineConsumers.size();
    } catch (...) {return false;}
}

bool dx_iface::inspectDxfMLineConsumers(const dxfRW::DxfObjectsWriteView& view,std::string_view section) noexcept {
    if (!needsDxfMLineConsumerInspection()) return true;
    const unsigned bit=section=="BLOCKS"?1u:section=="ENTITIES"?2u:0u;
    if (!bit || !dxfW || (m_dxfMLineConsumerInspected&bit) || !hasUnchangedDxfMLineConsumers()
        || view.version!=m_dxfMLineStyleState.version || view.binary!=m_dxfMLineStyleState.binary
        || (view.version>=DRW::AC1021?std::string_view("UTF-8"):view.codePage)!=m_dxfMLineStyleState.codePage) return false;
    try {
        std::unordered_map<std::uint32_t,const DxfMLineConsumerSource*> expected;
        for (const auto& row:m_dxfMLineConsumers) if ((row.second.block!=cData->mBlock
                && !isFixedSpaceBlock(row.second.block))==(section=="BLOCKS")) {
            const auto handle=dxfW->remapEntityHandle(row.first);
            if (!handle || handle==DRW::NoHandle || !expected.emplace(handle,&row.second).second) return false;
        }
        if (view.bytes.empty()) {
            if (!expected.empty()) return false;
            m_dxfMLineConsumerInspected|=static_cast<std::uint8_t>(bit);
            return true;
        }
        bool names=true;std::unordered_set<std::uint32_t> seen;
        const bool good=dx_standard_output::inspectSelected(view,[&](std::string_view name,std::uint32_t handle) {
            const bool selected=asciiIdentifierEquals(name,"MLINE");
            if (selected!=static_cast<bool>(expected.count(handle))) names=false;
            return selected;
        },[&](const auto& shape,std::string_view body) {
            const auto source=expected.find(shape.handle);
            if (source==expected.end() || !seen.insert(shape.handle).second) return false;
            const auto& model=source->second->geometryProjected
                ? source->second->projection : source->second->model;
            const bool retarget=source->second->geometryProjected
                || model.styleHandle!=source->second->original->styleHandle;
            if (!mlineAuthorityBody(view,body,retarget)) return false;
            const auto owner=dxfMLineConsumerOwnerToWrite(*source->second);
            if (!owner) return false;
            dx_standard_output::Decoder decoder(view);
            return decoder.decodeRecord<DRW_MLine>(body,[&](const auto& actual) {
                return actual.handle==shape.handle && actual.parentHandle==owner
                    && actual.styleHandle==dxfW->remapHandle(model.styleHandle) && actual.styleName==model.styleName
                    && actual.space==model.space
                    && (!retarget || mlineRetargetCommonOutputEqual(model,actual,*dxfW,shape.handle,owner,view.version))
                    && mlineGeometryEqual(model,actual,true);
            });
        });
        if (!good || !names || seen.size()!=expected.size()) return false;
        m_dxfMLineConsumerInspected|=static_cast<std::uint8_t>(bit);return true;
    } catch (...) {return false;}
}

std::uint32_t dx_iface::dxfMLineConsumerOwnerToWrite(const DxfMLineConsumerSource& source) const {
    if (!dxfW || !cData || !source.block) return 0u;
    const std::string_view name=source.block==cData->mBlock
        ? (source.model.space==DRW::PaperSpace?std::string_view("*PAPER_SPACE"):std::string_view("*MODEL_SPACE"))
        : std::string_view(source.block->name);
    return asciiIdentifierEquals(name,"*MODEL_SPACE")?DRW::DxfModelSpaceBlockRecordHandle
        :asciiIdentifierEquals(name,"*PAPER_SPACE")?DRW::DxfPaperSpaceBlockRecordHandle:dxfW->getBlockRecordHandleToWrite(source.block->name);
}

bool dx_iface::prepareDxfDictionaryVars(DRW::Version version,bool binary,DRW::DxfTextWritePolicy policy) noexcept {
    m_dxfDictionaryVars.clear();
    m_dxfDictionaryVarOwner = nullptr;
    m_dxfDictionaryVarsInspected = false;
    if (!cData) return false;
    if (cData->sourceFormat != dx_source_format::DXF) return true;
    if (m_extensionDictionaryVarHandles.empty()) return true;
    try {
        if (!cData->hasSingleSuccessfulNamedResourceImport()
            || version != cData->sourceVersion || version < DRW::AC1014) return false;
        std::string_view declaration = "ANSI_1252";
        auto pageEntry = cData->headerC.vars.find("$DWGCODEPAGE");
        if (pageEntry == cData->headerC.vars.end()) pageEntry = cData->headerC.vars.find("DWGCODEPAGE");
        if (pageEntry != cData->headerC.vars.end() && pageEntry->second
            && pageEntry->second->type() == DRW_Variant::STRING && pageEntry->second->content.s)
            declaration = *pageEntry->second->content.s;
        if (declaration.size() > 128u) return false;
        m_dxfDictionaryVarDeclarationPresent = pageEntry != cData->headerC.vars.end();
        m_dxfDictionaryVarOutputDeclaration = declaration;
        DRW_TextCodec outputCodec;
        outputCodec.setVersion(version, true);
        outputCodec.setCodePage(std::string(declaration), true);
        m_dxfDictionaryVarOutputVersion = version;
        m_dxfDictionaryVarOutputPage = version >= DRW::AC1021 ? "UTF-8" : outputCodec.getCodePage();
        m_dxfDictionaryVarOutputBinary = binary;
        const std::unordered_set<std::uint32_t> handles(
            m_extensionDictionaryVarHandles.begin(), m_extensionDictionaryVarHandles.end());
        std::size_t bytes = 0u;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> raws;
        for (const auto& raw : cData->rawNamedResourceObjects) {
            if (handles.count(raw.handle)
                && !raws.emplace(raw.handle, &raw).second) return false;
        }
        for (const auto& value : cData->dictionaryVars) {
            if (!handles.count(value.handle)) continue;
            const auto found = raws.find(value.handle);
            if (found == raws.end()) return false;
            const auto& raw = *found->second;
            std::size_t retained = 0u, typed = 0u;
            // Charge temporary decoding and both retained raw copies before
            // allocating them. This logical allowance is not an RSS bound.
            if (!estimateRawDxfObjectBytes(raw, retained)
                || !estimateNamedResourceTypedBytes(value, typed)
                || retained > (kMaxAdapterRawNamedResourceRetainedBytes - bytes) / 64u)
                return false;
            bytes += 64u * retained;
            // Include typed edit expansion, semantic overrides and decoding
            // temporaries before any of those strings are materialized.
            if (typed > (kMaxAdapterRawNamedResourceRetainedBytes - bytes) / 64u) return false;
            bytes += 64u * typed;
            const auto baseline = cData->m_dictionaryVarBodyBaselines.find(value.handle);
            if (baseline == cData->m_dictionaryVarBodyBaselines.end() || !baseline->second
                || baseline->second->handle != raw.handle
                || baseline->second->m_version != raw.m_version) return false;
            std::size_t originalBytes = 0u;
            if (!estimateRawDxfObjectBytes(*baseline->second, originalBytes)
                || originalBytes > (kMaxAdapterRawNamedResourceRetainedBytes - bytes) / 64u) return false;
            bytes += 64u * originalBytes;
            const bool sourceBinary = !baseline->second->hasRawValues;
            DRW_DictionaryVar original, parsed;
            const auto& context = *baseline->second;
            DRW_TextCodec sourceCodec;
            sourceCodec.setVersion(raw.m_version,true);
            if (sourceCodec.getVersion()!=static_cast<int>(context.codecVersion)) return false;
            if (!dx_material_body::decodeRecord(context, original, sourceBinary,
                    context.codePage, context.encoding, context.policy, context.compatibility)
                || !dx_material_body::decodeRecord(raw, parsed, sourceBinary,
                    context.codePage, context.encoding, context.policy, context.compatibility)
                || !standardDwgCommonEqual(value, parsed, cData->sourceVersion)) return false;
            const auto choose = [](const auto& old, const auto& typedValue,
                                   const auto& rawValue, auto& result) {
                if (typedValue != old && rawValue != old && typedValue != rawValue) return false;
                result = typedValue != old ? typedValue : rawValue;
                return true;
            };
            int schema = 0;
            UTF8STRING text;
            if (!choose(original.m_schema, value.m_schema, parsed.m_schema, schema)
                || !choose(original.m_value, value.m_value, parsed.m_value, text)
                || schema < 0 || schema > 255) return false;

            std::size_t slot = raw.groups.size(), schemaSlot = raw.groups.size(), bodyEnd = raw.groups.size();
            unsigned depth = 0u, markers = 0u, schemas = 0u;
            bool body = false;
            for (std::size_t i = 0; i < raw.groups.size(); ++i) {
                const auto& field = raw.groups[i];
                const auto code = field.code();
                if (code == 102) {
                    if (field.type() != DRW_Variant::STRING || !field.content.s) return false;
                    if (*field.content.s == "}") {
                        if (!depth) return false;
                        --depth;
                    } else if (!field.content.s->empty() && field.content.s->front() == '{') {
                        ++depth;
                    } else return false;
                    continue;
                }
                if (depth) continue;
                if (code >= 1000) { bodyEnd = (std::min)(bodyEnd, i); break; }
                if (code == 100) {
                    if (body) bodyEnd = (std::min)(bodyEnd, i);
                    body = field.type() == DRW_Variant::STRING && field.content.s
                        && *field.content.s == "DictionaryVariables";
                    if (body) ++markers;
                    continue;
                }
                if (code == 1) {
                    if (!body || slot != raw.groups.size()) return false;
                    slot = i;
                }
                if (code == 280) {
                    if (!body || ++schemas != 1u) return false;
                    schemaSlot = i;
                }
            }
            if (depth || markers != 1u) return false;
            DxfDictionaryVarSource source;
            source.model = value;
            source.raw = raw;
            source.output = raw;
            source.baseline = baseline->second;
            source.schema = schema;
            source.value = text;
            // Preserve unchanged spelling and absence. Insert or rewrite only
            // represented edits and the known text slot for a format change.
            dx_material_body::BodyWriter encoded(binary,version,m_dxfDictionaryVarOutputPage);
            if (!encoded.writeInt16(280, schema) || !encoded.writeUtf8String(1, text)
                || encoded.groups.size() != 2u) return false;
            const bool editSchema = schema != parsed.m_schema;
            const auto effectiveSourcePage = raw.m_version >= DRW::AC1021
                ? std::string_view("UTF-8") : std::string_view(context.codePage);
            const bool pageChanged = effectiveSourcePage != m_dxfDictionaryVarOutputPage;
            if (pageChanged) {
                // Unknown text has no semantic transcoder. Preserve ASCII
                // opaque fields but refuse non-ASCII payload reinterpretation.
                for (std::size_t i=0u;i<raw.groups.size();++i) {
                    const auto& field=raw.groups[i];
                    if (i!=slot && field.type()==DRW_Variant::STRING && field.content.s)
                        for (unsigned char c:*field.content.s) if (c>=128u) return false;
                }
            }
            const bool editValue = text != parsed.m_value
                || ((sourceBinary != binary || pageChanged) && slot != raw.groups.size());
            const auto replace = [&](std::size_t index, const DRW_Variant& field) {
                source.output.groups[index] = field;
                if (source.output.hasRawValues && !binary) {
                    std::string spelling;
                    if (!dx_material_body::spelling(field, spelling)) return false;
                    source.output.rawValues.at(index) = std::move(spelling);
                }
                return true;
            };
            if (editSchema && schemaSlot != raw.groups.size()
                && !replace(schemaSlot, encoded.groups[0])) return false;
            if (editValue && slot != raw.groups.size()
                && !replace(slot, encoded.groups[1])) return false;
            std::size_t outputValueSlot=slot==raw.groups.size()
                ? (std::numeric_limits<std::size_t>::max)() : slot;
            std::vector<DRW_Variant> added;
            if (editSchema && schemaSlot == raw.groups.size()) added.push_back(encoded.groups[0]);
            if (editValue && slot == raw.groups.size()) {
                outputValueSlot=bodyEnd+added.size();
                added.push_back(encoded.groups[1]);
            }
            if (!added.empty()) {
                source.output.groups.insert(source.output.groups.begin() + bodyEnd, added.begin(), added.end());
                if (source.output.hasRawValues && !binary) {
                    std::vector<std::string> spellings;
                    for (const auto& field : added) {
                        std::string spelling;
                        if (!dx_material_body::spelling(field, spelling)) return false;
                        spellings.push_back(std::move(spelling));
                    }
                    source.output.rawValues.insert(source.output.rawValues.begin() + bodyEnd, spellings.begin(), spellings.end());
                }
            }
            if (policy==DRW::DxfTextWritePolicy::RequireLossless && version<DRW::AC1021
                && outputValueSlot<source.output.groups.size()) {
                const auto& field=source.output.groups[outputValueSlot];
                const bool nonAscii=field.type()==DRW_Variant::STRING && field.content.s
                    && std::any_of(field.content.s->begin(),field.content.s->end(),[](unsigned char c){return c>=128u;});
                if (nonAscii) {
                    // The owning decoder has validated value1. Send it through
                    // semantic text encoding, leaving unknown fields opaque.
                    if (!replace(outputValueSlot,encoded.groups[1])) return false;
                    source.stringOverrides.emplace_back(outputValueSlot,text);
                }
            }
            if (binary) {
                source.output.hasRawValues = false;
                source.output.rawValues.clear();
            }
            DRW_DictionaryVar projected;
            if (!dx_material_body::decodeRecord(source.output, projected, binary,m_dxfDictionaryVarOutputPage)
                || projected.m_schema != schema || projected.m_value != text
                || !m_dxfDictionaryVars.emplace(value.handle, std::move(source)).second) return false;
        }
        if (m_dxfDictionaryVars.size() != handles.size()) return false;
        m_dxfDictionaryVarOwner = cData;
        m_dxfDictionaryVarGeneration = cData->importGeneration;
        return hasUnchangedDxfDictionaryVars();
    } catch (...) { return false; }
}

bool dx_iface::hasUnchangedDxfDictionaryVars() const noexcept {
    if (m_dxfDictionaryVars.empty()) return true;
    if (!cData || cData != m_dxfDictionaryVarOwner
        || cData->sourceFormat != dx_source_format::DXF
        || cData->importGeneration != m_dxfDictionaryVarGeneration) return false;
    try {
        auto page = cData->headerC.vars.find("$DWGCODEPAGE");
        if (page == cData->headerC.vars.end()) page = cData->headerC.vars.find("DWGCODEPAGE");
        if ((page != cData->headerC.vars.end()) != m_dxfDictionaryVarDeclarationPresent) return false;
        if (page != cData->headerC.vars.end()
            && (!page->second || page->second->type() != DRW_Variant::STRING || !page->second->content.s
                || *page->second->content.s != m_dxfDictionaryVarOutputDeclaration)) return false;
        if (!cData->hasSingleSuccessfulNamedResourceImport()) return false;
        std::unordered_set<std::uint32_t> typed, raws;
        for (const auto& value : cData->dictionaryVars) {
            const auto found = m_dxfDictionaryVars.find(value.handle);
            if (found == m_dxfDictionaryVars.end()) continue;
            const auto& source = found->second.model;
            const auto baseline = cData->m_dictionaryVarBodyBaselines.find(value.handle);
            if (baseline == cData->m_dictionaryVarBodyBaselines.end()
                || baseline->second != found->second.baseline) return false;
            if (!typed.insert(value.handle).second
                || source.m_schema != value.m_schema || source.m_value != value.m_value
                || !standardDwgCommonEqual(source, value, cData->sourceVersion)) return false;
        }
        for (const auto& value : cData->rawNamedResourceObjects) {
            const auto found = m_dxfDictionaryVars.find(value.handle);
            if (found == m_dxfDictionaryVars.end()) continue;
            const auto& source = found->second.raw;
            if (!raws.insert(value.handle).second
                || source.name != value.name || source.parentHandle != value.parentHandle
                || source.m_version != value.m_version || source.hasRawValues != value.hasRawValues
                || source.rawValues != value.rawValues || source.groups.size() != value.groups.size()) return false;
            for (std::size_t i = 0; i < value.groups.size(); ++i)
                if (!retainedVariantEqual(source.groups[i], value.groups[i])) return false;
        }
        return typed.size() == m_dxfDictionaryVars.size() && raws.size() == typed.size();
    } catch (...) { return false; }
}

bool dx_iface::inspectDxfDictionaryVars(const dxfRW::DxfObjectsWriteView& view) noexcept {
    if (m_dxfDictionaryVars.empty()) return true;
    if (m_dxfDictionaryVarsInspected || !hasUnchangedDxfDictionaryVars()
        || view.version != m_dxfDictionaryVarOutputVersion
        || (view.version >= DRW::AC1021 ? std::string_view("UTF-8") : view.codePage)
            != m_dxfDictionaryVarOutputPage
        || view.binary != m_dxfDictionaryVarOutputBinary) return false;
    try {
        std::map<std::uint32_t, const DxfDictionaryVarSource*> expected;
        for (const auto& row : m_dxfDictionaryVars)
            if (!expected.emplace(dxfW->remapHandle(row.first), &row.second).second) return false;
        std::unordered_set<std::uint32_t> seen;
        const auto map = [this](std::uint32_t key, std::uint32_t& actual) {
            actual = dxfW->remapHandle(key);
            return key == 0u || (actual != 0u && actual != DRW::NoHandle);
        };
        bool namesMatch = true;
        const bool ok = dx_standard_output::inspectSelected(view, [&](std::string_view name, std::uint32_t handle) {
            if (expected.count(handle) && !asciiIdentifierEquals(name, "DICTIONARYVAR")) namesMatch = false;
            return expected.count(handle) != 0u;
        }, [&](const auto& shape, std::string_view body) {
            if (!seen.insert(shape.handle).second) return false;
            const auto& source = *expected.at(shape.handle);
            dx_standard_output::Decoder decoder(view);
            return dx_standard_output::rawScalarTransportEqual(source.output.groups, body, view, map, true)
                && decoder.decodeRecord<DRW_DictionaryVar>(body, [&](const auto& value) {
                    return value.m_schema == source.schema && value.m_value == source.value;
                });
        });
        m_dxfDictionaryVarsInspected = ok && namesMatch && seen.size() == expected.size();
        return m_dxfDictionaryVarsInspected;
    } catch (...) { return false; }
}

bool dx_iface::hasUnchangedDxfMaterialSources() const noexcept {
    if (!m_dxfMaterialWriteRequired) return true;
    try {
        if (!cData || cData->sourceFormat != dx_source_format::DXF
            || cData->materials.size() != m_dxfMaterialWriteSources.size()
            || cData->rawMaterialObjects.size() != m_dxfMaterialWriteSources.size()) return false;
        if (m_dxfMaterialWriteSources.empty()) return true;
        if (!cData->hasSingleSuccessfulMaterialImport()) return false;
        const auto& a = cData->materialImport; const auto& b = m_dxfMaterialWriteReceipt;
        if (a.generation != b.generation || a.sourceFormat != b.sourceFormat || a.sourceVersion != b.sourceVersion
            || a.typedRange.begin != b.typedRange.begin || a.typedRange.end != b.typedRange.end
            || a.rawRange.begin != b.rawRange.begin || a.rawRange.end != b.rawRange.end
            || a.rawCallbacks != b.rawCallbacks || a.rawGroupCount != b.rawGroupCount
            || a.retainedBytes != b.retainedBytes || a.resourceLimitExceeded != b.resourceLimitExceeded
            || a.captureFailed != b.captureFailed || a.successful != b.successful) return false;
        std::unordered_map<std::uint32_t, const DRW_Material*> typed;
        for (const auto& material : cData->materials)
            if (!typed.emplace(material.handle, &material).second) return false;
        auto raw = cData->rawMaterialObjects.begin();
        for (const auto& frozen : m_dxfMaterialWriteSources) {
            const auto& source = frozen.raw;
            const auto baseline=cData->m_materialBodyBaselines.find(source.handle);
            if(baseline==cData->m_materialBodyBaselines.end()||baseline->second!=frozen.baseline)return false;
            if (raw->name != source.name || raw->handle != source.handle || raw->parentHandle != source.parentHandle
                || raw->m_version != source.m_version || raw->hasRawValues != source.hasRawValues
                || raw->rawValues != source.rawValues || raw->groups.size() != source.groups.size()) return false;
            for (std::size_t i = 0u; i != raw->groups.size(); ++i)
                if (!retainedVariantEqual(raw->groups[i], source.groups[i])) return false;
            const auto found = typed.find(source.handle);
            if (found == typed.end()) return false;
            const auto& current = *found->second;
            if (!dxfMaterial::sameState(current,frozen.common)
                || current.parentHandle != frozen.common.parentHandle || current.m_name != frozen.common.m_name
                || current.xDictHandle != frozen.common.xDictHandle
                || current.reactorHandles != frozen.common.reactorHandles
                || !retainedVariantListsEqual(current.appData, frozen.common.appData)
                || current.extData.size() != frozen.common.extData.size()) return false;
            for (std::size_t i = 0u; i != current.extData.size(); ++i)
                if (!current.extData[i] || !frozen.common.extData[i]
                    || !retainedVariantEqual(*current.extData[i], *frozen.common.extData[i])) return false;
            ++raw;
        }
        for (const auto& frozen : m_dxfMaterialWriteDictionaries) {
            const DRW_Dictionary* current = nullptr;
            for (const auto& dictionary : cData->dictionaries) if (dictionary.handle == frozen.handle) {
                if (current)
                  return false;
                current = &dictionary;
            }
            if (!current || !current->hasCompleteDxfEntries()
                || !standardDwgModelsEqual(frozen, *current, cData->sourceVersion, dwgObjType::DICTIONARY)) return false;
        }
        return true;
    } catch (...) { return false; }
}

void dx_iface::retainAerialDwgGlobalMaterialEedPublication(
        const DRW_DwgFramePublication& event) noexcept {
    if (event.m_version != DRW::AC1024 || event.m_handle != 0x98u
        || (event.m_recordName != "MATERIAL"
            && event.m_className != "AcDbMaterial")
        || typeid(*this) != typeid(dx_iface) || cData == nullptr
        || m_classEvidenceReadData != cData
        || m_classEvidenceReadAttempt == 0u
        || cData->m_classEvidenceOwner != this
        || cData->m_classEvidenceAttempt != m_classEvidenceReadAttempt
        || cData->m_classEvidenceGeneration != cData->importGeneration)
        return;
    auto& proof = m_dwgAerialGlobalMaterialEed;
    if (proof.frame.generation != 0u || proof.captureFailed) {
        proof = {};
        proof.captureFailed = true;
        return;
    }
    const bool valid = event.m_hasSourceLocation
        && (event.m_sourceOffsetSpace == DRW_DwgFrameOffsetSpace::PhysicalFile
            || event.m_sourceOffsetSpace
                == DRW_DwgFrameOffsetSpace::DecodedBuffer)
        && event.m_recordName == "MATERIAL"
        && event.m_className == "AcDbMaterial"
        && event.m_encodedType == 505 && event.m_resolvedType == 505
        && !event.m_isEntity && event.m_isCustomClass
        && event.m_carrier
            == DRW_DwgFramePublication::Carrier::TypedAndRaw
        && event.m_classStreamOrdinal.has_value()
        && event.m_controlHandles.empty();
    if (!valid) {
        proof.captureFailed = true;
        return;
    }
    try {
        proof.owner = cData;
        proof.frame.publication = event;
        proof.frame.generation = cData->importGeneration;
        proof.frame.attempt = m_classEvidenceReadAttempt;
    } catch (...) {
        proof = {};
        proof.captureFailed = true;
    }
}

void dx_iface::finishAerialDwgGlobalMaterialEedSource() noexcept {
    auto& proof = m_dwgAerialGlobalMaterialEed;
    if (cData == nullptr || typeid(*this) != typeid(dx_iface)
        || proof.captureFailed || proof.owner != cData
        || proof.frame.generation != cData->importGeneration
        || proof.frame.attempt == 0u
        || proof.frame.attempt != aerialMaterialAppIdClassAttempt())
        return;
    try {
        const auto* material = uniqueDwgSourceRecord(cData->materials, 0x98u);
        if (material == nullptr)
            return;
        const auto* raw = boundAc1024DwgClassObject(
            *cData, 0x98u, proof.frame, nullptr);
        const auto appIdSource = [this](std::uint32_t handle,
                                        std::string_view name) noexcept {
            return hasQualifiedDwgStandardAppIdSource(handle, name);
        };
        if (raw == nullptr
            || (!dx_ac1024_material_eed_wire::observeGlobal(
                    *raw, *material, appIdSource)
                && !dx_ac1024_material_eed_wire::observeMechanicalGlobal(
                    *raw, *material, appIdSource)))
            return;
        proof.material = *material;
        proof.body = raw->m_rawBytes;
    } catch (...) {
        proof.material.reset();
        proof.body.clear();
        proof.captureFailed = true;
    }
}

void dx_iface::retainAerialDwgOtherMaterialEedPublication(
        const DRW_DwgFramePublication& event) noexcept {
    if (event.m_version != DRW::AC1024
        || dx_ac1024_material_eed_wire::otherProfileIndex(event.m_handle)
            >= m_dwgAerialOtherMaterialEed.size()
        || (event.m_recordName != "MATERIAL"
            && event.m_className != "AcDbMaterial")
        || typeid(*this) != typeid(dx_iface) || cData == nullptr
        || m_classEvidenceReadData != cData
        || m_classEvidenceReadAttempt == 0u
        || cData->m_classEvidenceOwner != this
        || cData->m_classEvidenceAttempt != m_classEvidenceReadAttempt
        || cData->m_classEvidenceGeneration != cData->importGeneration)
        return;
    const auto index = dx_ac1024_material_eed_wire::otherProfileIndex(
        event.m_handle);
    auto& proof = m_dwgAerialOtherMaterialEed[index];
    if (proof.frame.generation != 0u || proof.captureFailed) {
        proof = {};
        proof.captureFailed = true;
        return;
    }
    const bool valid = event.m_hasSourceLocation
        && (event.m_sourceOffsetSpace == DRW_DwgFrameOffsetSpace::PhysicalFile
            || event.m_sourceOffsetSpace
                == DRW_DwgFrameOffsetSpace::DecodedBuffer)
        && event.m_recordName == "MATERIAL"
        && event.m_className == "AcDbMaterial"
        && event.m_encodedType == 505 && event.m_resolvedType == 505
        && !event.m_isEntity && event.m_isCustomClass
        && event.m_carrier
            == DRW_DwgFramePublication::Carrier::TypedAndRaw
        && event.m_classStreamOrdinal.has_value()
        && event.m_controlHandles.empty();
    if (!valid) {
        proof.captureFailed = true;
        return;
    }
    try {
        proof.owner = cData;
        proof.frame.publication = event;
        proof.frame.generation = cData->importGeneration;
        proof.frame.attempt = m_classEvidenceReadAttempt;
    } catch (...) {
        proof = {};
        proof.captureFailed = true;
    }
}

void dx_iface::finishAerialDwgOtherMaterialEedSources() noexcept {
    if (cData == nullptr || typeid(*this) != typeid(dx_iface))
        return;
    for (std::size_t index = 0u;
         index < m_dwgAerialOtherMaterialEed.size(); ++index) {
        auto& proof = m_dwgAerialOtherMaterialEed[index];
        const auto& profile = dx_ac1024_material_eed_wire::profiles[index + 1u];
        if (proof.captureFailed || proof.owner != cData
            || proof.frame.generation != cData->importGeneration
            || proof.frame.attempt == 0u
            || proof.frame.attempt != aerialMaterialAppIdClassAttempt())
            continue;
        try {
            const auto* material = uniqueDwgSourceRecord(
                cData->materials, profile.handle);
            const auto* raw = material == nullptr ? nullptr
                : boundAc1024DwgClassObject(
                    *cData, profile.handle, proof.frame, nullptr);
            if (material == nullptr || raw == nullptr
                || !dx_ac1024_material_eed_wire::observeOther(
                    *raw, *material,
                    [this](std::uint32_t handle,
                           std::string_view name) noexcept {
                        return hasQualifiedDwgStandardAppIdSource(handle, name);
                    }))
                continue;
            proof.material = *material;
            proof.body = raw->m_rawBytes;
        } catch (...) {
            proof.material.reset();
            proof.body.clear();
            proof.captureFailed = true;
        }
    }
}

bool dx_iface::hasQualifiedAc1024AerialGlobalMaterialEed(
        const dx_data& data) const noexcept {
    const auto& proof = m_dwgAerialGlobalMaterialEed;
    if (&data != cData || typeid(*this) != typeid(dx_iface)
        || proof.captureFailed || proof.owner != &data
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024
        || data.importGeneration == 0u
        || proof.frame.generation != data.importGeneration
        || proof.frame.attempt == 0u
        || proof.frame.attempt != aerialMaterialAppIdClassAttempt()
        || !proof.material || proof.body.empty()
        || !hasQualifiedAerialMaterialAppIdSource())
        return false;
    try {
        const auto* root = uniqueDwgSourceRecord(data.dictionaries, 0x72u);
        const auto* material = uniqueDwgSourceRecord(data.materials, 0x98u);
        const auto* extension = uniqueDwgSourceRecord(data.dictionaries, 0x290u);
        const auto* record = uniqueDwgSourceRecord(data.xRecords, 0x291u);
        const auto* raw = boundAc1024DwgClassObject(
            data, 0x98u, proof.frame, nullptr);
        const auto* extensionFrame = extension == nullptr ? nullptr
            : boundAc1024DwgStandardObject(
                data, *extension, dwgObjType::DICTIONARY);
        const auto* recordFrame = record == nullptr ? nullptr
            : boundAc1024DwgStandardObject(
                data, *record, dwgObjType::XRECORD);
        const bool extensionEdge = extension != nullptr
            && extension->parentHandle == 0x98u
            && extension->m_entries.size() == 1u
            && extension->m_entries.front().m_name == "FBXASSET"
            && extension->m_entries.front().m_handle == 0x291u;
        const bool recordEdge = record != nullptr
            && record->parentHandle == 0x290u && record->xDictHandle == 0u
            && record->reactorHandles.size() == 1u
            && record->reactorHandles.front() == 0x290u
            && record->m_dataEntries.size() == 193u
            && record->m_values.size() == 193u;
        const bool rootEdge = root != nullptr && root->parentHandle == 0xCu
            && root->m_entries.size() == 9u
            && std::count_if(root->m_entries.begin(), root->m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "Global" && entry.m_handle == 0x98u;
                }) == 1;
        return rootEdge && material != nullptr && raw != nullptr
            && material->m_name == "Global"
            && material->parentHandle == 0x72u
            && material->xDictHandle == 0x290u
            && extensionEdge && recordEdge
            && extensionFrame != nullptr && recordFrame != nullptr
            && proof.body == raw->m_rawBytes
            && dxfMaterial::sameState(*proof.material, *material)
            && standardDwgCommonEqual(*proof.material, *material,
                                      DRW::AC1024)
            && dx_ac1024_material_eed_wire::observeGlobal(
                *raw, *material,
                [this](std::uint32_t handle,
                       std::string_view name) noexcept {
                    return hasQualifiedDwgStandardAppIdSource(handle, name);
                });
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasQualifiedAc1024MechanicalGlobalTileSources(
        const dx_data& data) const noexcept {
    return hasQualifiedAc1024MechanicalGlobalTileSources(data, false);
}

// Source-only proof; complete MATERIAL root and staged output remain open.
bool dx_iface::hasQualifiedAc1024MechanicalGlobalTileSources(
        const dx_data& data, bool includeArchitectural) const noexcept {
    const auto& proof = m_dwgAerialGlobalMaterialEed;
    if (&data != cData || typeid(*this) != typeid(dx_iface)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024 || data.importGeneration == 0u
        || proof.captureFailed || proof.owner != &data || !proof.material
        || proof.body.empty() || proof.frame.generation != data.importGeneration
        || proof.frame.attempt == 0u
        || proof.frame.attempt != aerialMaterialAppIdClassAttempt()
        || !hasQualifiedMechanicalMaterialAppIdSource()
        || !hasQualifiedMechanicalBasicMaterialSource(data, 0x96u)
        || !hasQualifiedMechanicalBasicMaterialSource(data, 0x97u)) return false;
    try {
        const auto* material = uniqueDwgSourceRecord(data.materials, 0x98u);
        const auto* root = uniqueDwgSourceRecord(data.dictionaries, 0x72u);
        const auto* extension = uniqueDwgSourceRecord(data.dictionaries, 0x110u);
        const auto* raw = boundAc1024DwgClassObject(data, 0x98u, proof.frame, nullptr);
        const auto* dictionaryRaw = extension == nullptr ? nullptr
            : boundAc1024DwgStandardObject(data, *extension, dwgObjType::DICTIONARY);
        const auto* rootRaw = root == nullptr ? nullptr
            : boundAc1024DwgStandardObject(data, *root, dwgObjType::DICTIONARY);
        const auto* nodRaw = !data.hasNamedObjectDictionary ? nullptr
            : boundAc1024DwgStandardObject(data, data.namedObjectDictionary, dwgObjType::DICTIONARY);
        if (!nodRaw) return false;
        const bool mechanicalProfile =
            dx_ac1024_mechanical_tile_wire::observeNamedRoot(*nodRaw, data.namedObjectDictionary)
            && dx_ac1024_aerial_appid_wire::detail::mechanicalControl(
                m_dwgAerialMaterialAppIdControl.raw, m_dwgAerialMaterialAppIdControl.publication);
        const bool generalizedProfile = !mechanicalProfile && includeArchitectural
            && dx_ac1024_mechanical_tile_wire::observeArchitecturalNamedRoot(*nodRaw, data.namedObjectDictionary)
            && dx_ac1024_aerial_appid_wire::detail::architecturalControl(
                m_dwgAerialMaterialAppIdControl.raw, m_dwgAerialMaterialAppIdControl.publication)
            && hasQualifiedArchitecturalMaterialAppIdTargets();
        if (generalizedProfile) {
            if (data.dictionaries.size() > 4096u
                || data.dictionaryWithDefaults.size() > 4096u - data.dictionaries.size()) return false;
            struct DictionaryOwner { std::uint32_t owner; bool withDefault; };
            std::unordered_map<std::uint32_t, DictionaryOwner> owners;
            owners.reserve(data.dictionaries.size() + data.dictionaryWithDefaults.size());
            for (const auto& dictionary : data.dictionaries)
                if (!owners.emplace(dictionary.handle, DictionaryOwner{dictionary.parentHandle, false}).second)
                    return false;
            for (const auto& dictionary : data.dictionaryWithDefaults)
                if (!owners.emplace(dictionary.handle, DictionaryOwner{dictionary.parentHandle, true}).second)
                    return false;
            bool checkedDefaultImport = false;
            bool hasDefaultImport = false;
            for (const auto& entry : data.namedObjectDictionary.m_entries) {
                if (!data.hasCompleteDwgDictionaryEntry(
                        data.namedObjectDictionary.handle, entry.m_name.c_str(), entry.m_handle))
                    return false;
                const auto found = owners.find(entry.m_handle);
                if (found == owners.end() || found->second.owner != data.namedObjectDictionary.handle)
                    return false;
                if (!found->second.withDefault) {
                    std::uint32_t owner = 0u;
                    if (!data.getCompleteDwgDictionaryOwner(entry.m_handle, owner)
                        || owner != data.namedObjectDictionary.handle) return false;
                } else {
                    if (!checkedDefaultImport) {
                        hasDefaultImport = data.hasSingleSuccessfulDictionaryDefaultImport();
                        checkedDefaultImport = true;
                    }
                    if (!hasDefaultImport) return false;
                }
            }
        }
        if (!(mechanicalProfile || generalizedProfile)
            || !hasAc1024DwgRootMember(data, "ACAD_MATERIAL", 0x72u)
            || !root || !rootRaw
            || !dx_ac1024_mechanical_tile_wire::observeMaterialRoot(*rootRaw, *root)
            || !data.hasCompleteDwgDictionaryEntry(0x72u, "Global", 0x98u)
            || !material || material->m_name != "Global" || material->parentHandle != 0x72u
            || material->xDictHandle != 0x110u || !raw || !dictionaryRaw
            || proof.body != raw->m_rawBytes
            || !dxfMaterial::sameState(*proof.material, *material)
            || !standardDwgCommonEqual(*proof.material, *material, DRW::AC1024)
            || !dx_ac1024_material_eed_wire::observeMechanicalGlobal(
                *raw, *material, [this](std::uint32_t app, std::string_view name) noexcept {
                    return hasQualifiedDwgStandardAppIdSource(app, name);
                })
            || !dx_ac1024_byblock_material_wire::observeMechanicalGlobalBody(*raw, *material)
            || !dx_ac1024_mechanical_tile_wire::observeExtension(*dictionaryRaw, *extension))
            return false;
        for (std::size_t i = 0u; i < dx_ac1024_mechanical_tile_wire::handles.size(); ++i) {
            const auto handle = dx_ac1024_mechanical_tile_wire::handles[i];
            const auto* record = uniqueDwgSourceRecord(data.xRecords, handle);
            const auto* recordRaw = record == nullptr ? nullptr
                : boundAc1024DwgStandardObject(data, *record, dwgObjType::XRECORD);
            if (!record || !recordRaw
                || !data.hasCompleteDwgDictionaryEntry(0x110u,
                    dx_ac1024_mechanical_tile_wire::names[i], handle)
                || !dx_ac1024_mechanical_tile_wire::observeRecord(*recordRaw, *record))
                return false;
        }
        return true;
    } catch (...) { return false; }
}

void dx_iface::finishMechanicalBasicMaterialSources() noexcept {
    if (cData == nullptr || typeid(*this) != typeid(dx_iface)) return;
    for (std::size_t i = 0u; i < m_dwgMechanicalBasicMaterials.size(); ++i) {
        auto& proof = m_dwgMechanicalBasicMaterials[i];
        const std::uint32_t handle = i == 0u ? 0x96u : 0x97u;
        const auto& source = i == 0u ? m_dwgAerialByLayerMaterial : m_dwgAerialByBlockMaterial;
        if (source.frame.generation != cData->importGeneration
            || source.frame.attempt == 0u
            || source.frame.attempt != aerialMaterialAppIdClassAttempt()) continue;
        try {
            const auto* material = uniqueDwgSourceRecord(cData->materials, handle);
            const auto* raw = material == nullptr ? nullptr
                : boundAc1024DwgClassObject(*cData, handle, source.frame, nullptr);
            if (!raw || !dx_ac1024_byblock_material_wire::observeMechanicalMaterial(*raw, *material)) continue;
            proof.owner = cData;
            proof.frame = source.frame;
            proof.material = *material;
            proof.body = raw->m_rawBytes;
        } catch (...) {
            proof = {};
            proof.captureFailed = true;
        }
    }
}

bool dx_iface::hasQualifiedMechanicalBasicMaterialSource(
        const dx_data& data, std::uint32_t handle) const noexcept {
    if (handle != 0x96u && handle != 0x97u) return false;
    const auto& proof = m_dwgMechanicalBasicMaterials[handle == 0x96u ? 0u : 1u];
    if (&data != cData || proof.owner != &data || proof.captureFailed || !proof.material
        || proof.frame.generation != data.importGeneration || proof.frame.attempt == 0u
        || proof.frame.attempt != aerialMaterialAppIdClassAttempt()) return false;
    try {
        const auto* material = uniqueDwgSourceRecord(data.materials, handle);
        const auto* raw = material == nullptr ? nullptr
            : boundAc1024DwgClassObject(data, handle, proof.frame, nullptr);
        return material && raw && !proof.body.empty() && proof.body == raw->m_rawBytes
            && standardDwgCommonEqual(*proof.material, *material, DRW::AC1024)
            && dxfMaterial::sameState(*proof.material, *material)
            && dx_ac1024_byblock_material_wire::observeMechanicalMaterial(*raw, *material);
    } catch (...) { return false; }
}

bool dx_iface::hasQualifiedAc1024AerialOtherMaterialEed(
        const dx_data& data, std::uint32_t handle) const noexcept {
    const std::size_t index =
        dx_ac1024_material_eed_wire::otherProfileIndex(handle);
    if (index >= m_dwgAerialOtherMaterialEed.size())
        return false;
    const auto& proof = m_dwgAerialOtherMaterialEed[index];
    if (&data != cData || typeid(*this) != typeid(dx_iface)
        || proof.captureFailed || proof.owner != &data
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024
        || data.importGeneration == 0u
        || proof.frame.generation != data.importGeneration
        || proof.frame.attempt == 0u
        || proof.frame.attempt != aerialMaterialAppIdClassAttempt()
        || !proof.material || proof.body.empty()
        || !hasQualifiedAerialMaterialAppIdSource())
        return false;
    try {
        const auto* material = uniqueDwgSourceRecord(data.materials, handle);
        const auto* raw = boundAc1024DwgClassObject(
            data, handle, proof.frame, nullptr);
        return material != nullptr && raw != nullptr
            && proof.body == raw->m_rawBytes
            && dxfMaterial::sameState(*proof.material, *material)
            && standardDwgCommonEqual(*proof.material, *material,
                                      DRW::AC1024)
            && dx_ac1024_material_eed_wire::observeOther(
                *raw, *material,
                [this](std::uint32_t appId,
                       std::string_view name) noexcept {
                    return hasQualifiedDwgStandardAppIdSource(appId, name);
                });
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasQualifiedAc1024AerialTileFrames(
        const dx_data& data) const noexcept {
    if (&data != cData || typeid(*this) != typeid(dx_iface)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024 || data.importGeneration == 0u
        || aerialMaterialAppIdClassAttempt() == 0u)
        return false;
    try {
        for (std::size_t profileIndex = 0u;
             profileIndex < dx_ac1024_aerial_tile_wire::materials.size();
             ++profileIndex) {
            const auto& profile =
                dx_ac1024_aerial_tile_wire::materials[profileIndex];
            if (!hasQualifiedAc1024AerialOtherMaterialEed(
                    data, profile.materialHandle))
                return false;
            const auto* material = uniqueDwgSourceRecord(
                data.materials, profile.materialHandle);
            const auto* extension = uniqueDwgSourceRecord(
                data.dictionaries, profile.extensionHandle);
            if (material == nullptr || extension == nullptr
                || material->parentHandle != 0x72u
                || material->xDictHandle != profile.extensionHandle
                || extension->parentHandle != profile.materialHandle
                || !data.hasCompleteDwgDictionaryEntry(
                    0x72u, material->m_name.c_str(),
                    profile.materialHandle))
                return false;
            const auto* extensionFrame = boundAc1024DwgStandardObject(
                data, *extension, dwgObjType::DICTIONARY);
            if (extensionFrame == nullptr
                || !dx_ac1024_aerial_tile_wire::observeExtensionDictionary(
                    *extensionFrame, *extension, profile))
                return false;
            for (std::size_t keyIndex = 0u;
                 keyIndex < profile.tileHandles.size(); ++keyIndex) {
                const auto handle = profile.tileHandles[keyIndex];
                const auto* record = uniqueDwgSourceRecord(data.xRecords,
                                                           handle);
                if (record == nullptr
                    || !data.hasCompleteDwgDictionaryEntry(
                        profile.extensionHandle,
                        dx_ac1024_aerial_tile_wire::keys[keyIndex], handle))
                    return false;
                const auto* frame = boundAc1024DwgStandardObject(
                    data, *record, dwgObjType::XRECORD);
                dx_ac1024_aerial_tile_wire::TileProfile tile{
                    profileIndex, keyIndex, profile.materialHandle,
                    profile.extensionHandle, handle};
                if (frame == nullptr
                    || !dx_ac1024_aerial_tile_wire::observeRecord(
                        *frame, *record, tile))
                    return false;
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasQualifiedAc1024AerialFbxAssetFrames(
        const dx_data& data) const noexcept {
    if (&data != cData || typeid(*this) != typeid(dx_iface)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024 || data.importGeneration == 0u
        || !hasQualifiedAc1024AerialTileFrames(data))
        return false;
    try {
        for (const auto& profile : dx_ac1024_aerial_fbxasset_wire::profiles) {
            const auto* material = uniqueDwgSourceRecord(
                data.materials, profile.materialHandle);
            const auto* extension = uniqueDwgSourceRecord(
                data.dictionaries, profile.extensionHandle);
            const auto* record = uniqueDwgSourceRecord(
                data.xRecords, profile.recordHandle);
            if (material == nullptr || extension == nullptr || record == nullptr
                || material->parentHandle != 0x72u
                || material->xDictHandle != profile.extensionHandle
                || extension->parentHandle != profile.materialHandle
                || record->parentHandle != profile.extensionHandle
                || !data.hasCompleteDwgDictionaryEntry(
                    profile.extensionHandle, "FBXASSET",
                    profile.recordHandle))
                return false;
            const auto named = std::count_if(extension->m_entries.begin(),
                extension->m_entries.end(), [](const DRW_Dictionary::Entry& row) {
                    return row.m_name == "FBXASSET";
                });
            const auto targeted = std::count_if(extension->m_entries.begin(),
                extension->m_entries.end(), [&profile](
                        const DRW_Dictionary::Entry& row) {
                    return row.m_handle == profile.recordHandle;
                });
            if (named != 1u || targeted != 1u)
                return false;
            const auto* frame = boundAc1024DwgStandardObject(
                data, *record, dwgObjType::XRECORD);
            if (frame == nullptr
                || !dx_ac1024_aerial_fbxasset_wire::observeRecord(
                    *frame, *record, profile))
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasQualifiedAc1024AerialAdvMaterial(
        const dx_data& data,
        const dx_ac1024_aerial_advmaterial_wire::Profile& profile) const noexcept {
    if (&data != cData || typeid(*this) != typeid(dx_iface)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024 || data.importGeneration == 0u
        || !hasQualifiedAc1024AerialTileFrames(data))
        return false;
    try {
        const auto* material = uniqueDwgSourceRecord(
            data.materials, profile.materialHandle);
        const auto* extension = uniqueDwgSourceRecord(
            data.dictionaries, profile.extensionHandle);
        const auto* record = uniqueDwgSourceRecord(
            data.xRecords, profile.recordHandle);
        if (material == nullptr || extension == nullptr || record == nullptr
            || material->parentHandle != 0x72u
            || material->xDictHandle != profile.extensionHandle
            || extension->parentHandle != profile.materialHandle
            || record->parentHandle != profile.extensionHandle
            || !data.hasCompleteDwgDictionaryEntry(
                profile.extensionHandle, "ADVMATERIAL",
                profile.recordHandle))
            return false;
        const auto named = std::count_if(extension->m_entries.begin(),
            extension->m_entries.end(), [](const DRW_Dictionary::Entry& row) {
                return row.m_name == "ADVMATERIAL";
            });
        const auto targeted = std::count_if(extension->m_entries.begin(),
            extension->m_entries.end(), [&profile](
                    const DRW_Dictionary::Entry& row) {
                return row.m_handle == profile.recordHandle;
            });
        if (named != 1u || targeted != 1u)
            return false;
        const auto* frame = boundAc1024DwgStandardObject(
            data, *record, dwgObjType::XRECORD);
        return frame != nullptr
            && dx_ac1024_aerial_advmaterial_wire::observe(
                *frame, *record, profile);
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasQualifiedAc1024AerialDiffuseBump(
        const dx_data& data) const noexcept {
    if (&data != cData || typeid(*this) != typeid(dx_iface)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024 || data.importGeneration == 0u
        || !hasQualifiedAc1024AerialOtherMaterialEed(data, 0x2EAu)
        || !hasQualifiedAc1024AerialTileFrames(data))
        return false;
    try {
        const auto* root = uniqueDwgSourceRecord(data.dictionaries, 0x72u);
        const auto* material = uniqueDwgSourceRecord(data.materials, 0x2EAu);
        const auto* extension = uniqueDwgSourceRecord(data.dictionaries, 0x2EBu);
        if (root == nullptr || material == nullptr || extension == nullptr
            || root->parentHandle != 0xCu
            || material->parentHandle != root->handle
            || material->xDictHandle != extension->handle
            || extension->parentHandle != material->handle
            || extension->m_entries.size() != 10u
            || !data.hasCompleteDwgDictionaryEntry(
                root->handle, material->m_name.c_str(), material->handle))
            return false;
        for (const auto& profile :
             dx_ac1024_aerial_material_wide_wire::profiles) {
            const auto* record = uniqueDwgSourceRecord(
                data.xRecords, profile.recordHandle);
            if (record == nullptr || record->parentHandle != extension->handle
                || !data.hasCompleteDwgDictionaryEntry(
                    extension->handle, profile.dictionaryKey,
                    profile.recordHandle))
                return false;
            const auto named = std::count_if(extension->m_entries.begin(),
                extension->m_entries.end(), [&profile](const auto& entry) {
                    return entry.m_name == profile.dictionaryKey;
                });
            const auto targeted = std::count_if(extension->m_entries.begin(),
                extension->m_entries.end(), [&profile](const auto& entry) {
                    return entry.m_handle == profile.recordHandle;
                });
            const auto* raw = boundAc1024DwgStandardObject(
                data, *record, dwgObjType::XRECORD);
            if (named != 1u || targeted != 1u || raw == nullptr
                || !dx_ac1024_aerial_material_wide_wire::observe(
                    *raw, *record, profile))
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::requiresAc1024AerialGlobalMaterialEedOutput() const noexcept {
    return cData != nullptr && cData->sourceFormat == dx_source_format::DWG
        && cData->sourceVersion == DRW::AC1024
        && std::find(m_extensionMaterialHandles.begin(),
                     m_extensionMaterialHandles.end(), 0x98u)
            != m_extensionMaterialHandles.end();
}

bool dx_iface::inspectAc1024AerialGlobalMaterialEedTables(
        const dxfRW::DxfTablesWriteView& view) noexcept {
    if (!requiresAc1024AerialGlobalMaterialEedOutput())
        return true;
    if (m_dwgAerialGlobalMaterialEedTablesInspected || dxfW == nullptr
        || view.version != DRW::AC1024
        || std::count(m_extensionMaterialHandles.begin(),
                      m_extensionMaterialHandles.end(), 0x98u) != 1
        || !(hasQualifiedAc1024AerialGlobalMaterialEed(*cData)
             || hasQualifiedAc1024MechanicalGlobalTileSources(*cData, true)))
        return false;
    const std::uint32_t expectedHandle = dxfW->remapHandle(0x12u);
    if (expectedHandle == 0u || expectedHandle == DRW::NoHandle)
        return false;
    try {
        std::size_t acadRows = 0u;
        bool rowMatches = false;
        const bool inspected = dx_symbol_output::inspect(view,
            [&](const dx_symbol_output::NameRecord& row) {
                if (row.type != dx_symbol_output::Kind::AppId)
                    return true;
                if (!asciiIdentifierEquals(row.name, "ACAD"))
                    return true;
                ++acadRows;
                rowMatches = row.qualified && row.handle == expectedHandle
                    && row.owner == row.tableHandle;
                return rowMatches;
            });
        m_dwgAerialGlobalMaterialEedTablesInspected = inspected
            && acadRows == 1u && rowMatches;
        return m_dwgAerialGlobalMaterialEedTablesInspected;
    } catch (...) {
        return false;
    }
}

bool dx_iface::finalizeAc1024AerialGlobalMaterialEedOutput() const noexcept {
    if (!requiresAc1024AerialGlobalMaterialEedOutput())
        return true;
    if (dxfW == nullptr || dxfW->getVersion() != DRW::AC1024
        || !m_dwgAerialGlobalMaterialEedTablesInspected
        || !m_dwgAerialGlobalMaterialEedObjectsInspected
        || !(hasQualifiedAc1024AerialGlobalMaterialEed(*cData)
             || hasQualifiedAc1024MechanicalGlobalTileSources(*cData, true)))
        return false;
    try {
        const auto appId = dxfW->remapHandle(0x12u);
        const auto material = dxfW->remapHandle(0x98u);
        const auto root = dxfW->remapHandle(0x72u);
        const auto nod = dxfW->remapHandle(0xCu);
        if (hasQualifiedAc1024MechanicalGlobalTileSources(*cData, true)) {
            const auto extension = dxfW->remapHandle(0x110u);
            if (!appId || appId == DRW::NoHandle
                || dxfW->dxfWriteEmittedSourceTableHandle(0x12u) != appId
                || !dxfW->dxfWriteSourceObjectHasIdentity(0x72u, root, "DICTIONARY", "OBJECTS", nod)
                || !dxfW->dxfWriteSourceObjectHasIdentity(0x110u, extension, "DICTIONARY", "OBJECTS", material))
                return false;
            for (const auto source : {0x96u, 0x97u, 0x98u}) {
                const auto emitted = dxfW->remapHandle(source);
                if (!dxfW->dxfWriteSourceObjectHasIdentity(source, emitted, "MATERIAL", "OBJECTS", root)) return false;
            }
            for (const auto source : dx_ac1024_mechanical_tile_wire::handles) {
                const auto emitted = dxfW->remapHandle(source);
                if (!dxfW->dxfWriteSourceObjectHasIdentity(source, emitted, "XRECORD", "OBJECTS", extension)) return false;
            }
            return true;
        }
        const auto extension = dxfW->remapHandle(0x290u);
        const auto xrecord = dxfW->remapHandle(0x291u);
        return appId != 0u && appId != DRW::NoHandle
            && dxfW->dxfWriteEmittedSourceTableHandle(0x12u) == appId
            && material != 0u && material != DRW::NoHandle
            && root != 0u && root != DRW::NoHandle
            && nod != 0u && nod != DRW::NoHandle
            && dxfW->dxfWriteSourceObjectHasIdentity(
                0x72u, root, "DICTIONARY", "OBJECTS", nod)
            && dxfW->dxfWriteSourceObjectHasIdentity(
                0x98u, material, "MATERIAL", "OBJECTS", root)
            && dxfW->dxfWriteSourceObjectHasIdentity(
                0x290u, extension, "DICTIONARY", "OBJECTS", material)
            && dxfW->dxfWriteSourceObjectHasIdentity(
                0x291u, xrecord, "XRECORD", "OBJECTS", extension);
    } catch (...) {
        return false;
    }
}

void dx_iface::retainAerialDwgByBlockMaterialPublication(const DRW_DwgFramePublication& event) noexcept {
    if (event.m_version != DRW::AC1024 || (event.m_handle != 0x97u && event.m_handle != 0x96u)
        || (event.m_recordName != "MATERIAL" && event.m_className != "AcDbMaterial")
        || typeid(*this) != typeid(dx_iface) || cData == nullptr || m_classEvidenceReadData != cData
        || m_classEvidenceReadAttempt == 0u || cData->m_classEvidenceOwner != this
        || cData->m_classEvidenceAttempt != m_classEvidenceReadAttempt
        || cData->m_classEvidenceGeneration != cData->importGeneration)
        return;
    auto& receipt = (event.m_handle == 0x96u ? m_dwgAerialByLayerMaterial : m_dwgAerialByBlockMaterial).frame;
    const bool first = receipt.generation == 0u;
    receipt.generation = cData->importGeneration;
    receipt.attempt = 0u;
    if (!first || event.m_recordName != "MATERIAL" || event.m_className != "AcDbMaterial"
        || !event.m_controlHandles.empty())
        return;
    try {
        receipt.publication = event;
        receipt.attempt = m_classEvidenceReadAttempt;
    } catch (...) { receipt.attempt = 0u; }
}

bool dx_iface::requiresAc1024AerialDwgByBlockMaterialProof(const dx_data& data, std::uint32_t materialHandle) const noexcept {
    if (materialHandle != 0x97u && materialHandle != 0x96u) return false;
    const bool byLayer = materialHandle == 0x96u;
    const auto& proof = byLayer ? m_dwgAerialByLayerMaterial : m_dwgAerialByBlockMaterial;
    if (data.sourceFormat != dx_source_format::DWG || data.sourceVersion != DRW::AC1024)
        return false;
    if (proof.owner == &data)
        return true;
    if (!data.hasNamedObjectDictionary || data.namedObjectDictionary.handle != 0xCu
        || std::none_of(data.namedObjectDictionary.m_entries.begin(),
            data.namedObjectDictionary.m_entries.end(), [](const auto& entry) {
                return entry.m_name == "ACAD_MATERIAL" && entry.m_handle == 0x72u;
            }))
        return false;
    const auto* root = uniqueDwgSourceRecord(data.dictionaries, 0x72u);
    const auto* material = uniqueDwgSourceRecord(data.materials, materialHandle);
    return root && root->m_entries.size() == 9u && material && material->m_name == (byLayer ? "ByLayer" : "ByBlock")
        && material->parentHandle == 0x72u && material->xDictHandle == (byLayer ? 0x297u : 0x295u);
}

std::array<const DRW_UnsupportedObject*, 4> dx_iface::boundAerialDwgByBlockMaterialFrames(
        const dx_data& data, const DRW_Material& material, DRW_Class* outputClass) const {
    const bool byLayer = material.handle == 0x96u;
    if (!byLayer && material.handle != 0x97u) return {};
    const auto extensionHandle = byLayer ? 0x297u : 0x295u;
    const auto recordHandle = byLayer ? 0x298u : 0x296u;
    const auto& proof = byLayer ? m_dwgAerialByLayerMaterial : m_dwgAerialByBlockMaterial;
    const auto* root = uniqueDwgSourceRecord(data.dictionaries, 0x72u);
    const auto* extension = uniqueDwgSourceRecord(data.dictionaries, extensionHandle);
    const auto* record = uniqueDwgSourceRecord(data.xRecords, recordHandle);
    if (!root || !extension || !record
        || !hasAc1024DwgRootMember(data, "ACAD_MATERIAL", 0x72u)
        || !data.hasCompleteDwgDictionaryEntry(0x72u, byLayer ? "ByLayer" : "ByBlock", material.handle)
        || !data.hasCompleteDwgDictionaryEntry(extensionHandle, "FBXASSET", record->handle))
        return {};
    DRW_Class row;
    std::array<const DRW_UnsupportedObject*, 4> frames{{
        boundAc1024DwgStandardObject(data, *root, dwgObjType::DICTIONARY),
        boundAc1024DwgClassObject(data, material.handle, proof.frame, &row),
        boundAc1024DwgStandardObject(data, *extension, dwgObjType::DICTIONARY),
        boundAc1024DwgStandardObject(data, *record, dwgObjType::XRECORD)
    }};
    if (std::any_of(frames.begin(), frames.end(), [](const auto* frame) { return frame == nullptr; }))
        return {};
    const auto& source = proof.frame.publication;
    for (const auto handle : {0x72u, extensionHandle, recordHandle}) {
        const auto& event = data.m_standardDwgObjectFrames.at({data.importGeneration, handle}).publication;
        if (event.m_sourceMapOrdinal == source.m_sourceMapOrdinal
            || (event.m_sourceOffsetSpace == source.m_sourceOffsetSpace
                && event.m_sourceOffset == source.m_sourceOffset))
            return {};
    }
    if (outputClass) {
        row.instanceCount = 1;
        *outputClass = std::move(row);
    }
    return frames;
}

void dx_iface::finishAerialDwgByBlockMaterialSource() noexcept {
    if (cData == nullptr || typeid(*this) != typeid(dx_iface)) return;
    for (const auto handle : {0x97u, 0x96u}) {
        if (!requiresAc1024AerialDwgByBlockMaterialProof(*cData, handle)) continue;
        const bool byLayer = handle == 0x96u;
        const auto extensionHandle = byLayer ? 0x297u : 0x295u;
        const auto recordHandle = byLayer ? 0x298u : 0x296u;
        auto& proof = byLayer ? m_dwgAerialByLayerMaterial : m_dwgAerialByBlockMaterial;
        proof.owner = cData;
        try {
            const auto* material = uniqueDwgSourceRecord(cData->materials, handle);
            if (!material) continue;
            const auto frames = boundAerialDwgByBlockMaterialFrames(*cData, *material, nullptr);
            if (!frames.front()
                || !dx_ac1024_byblock_material_wire::observeDictionary(*frames[0], *uniqueDwgSourceRecord(cData->dictionaries, 0x72u))
                || !dx_ac1024_byblock_material_wire::observeMaterial(*frames[1], *material)
                || !dx_ac1024_byblock_material_wire::observeDictionary(*frames[2], *uniqueDwgSourceRecord(cData->dictionaries, extensionHandle))
                || !dx_ac1024_byblock_material_wire::observeXRecord(*frames[3], *uniqueDwgSourceRecord(cData->xRecords, recordHandle))) continue;
            proof.material = *material;
            for (std::size_t index = 0u; index < frames.size(); ++index) proof.bodies[index] = frames[index]->m_rawBytes;
        } catch (...) { proof.material.reset(); }
    }
}

bool dx_iface::hasQualifiedAc1024AerialDwgByBlockMaterial(const dx_data& data,
                                                          DRW_Class* outputClass, std::uint32_t materialHandle) const noexcept {
    if (materialHandle != 0x97u && materialHandle != 0x96u) return false;
    const auto& proof = materialHandle == 0x96u ? m_dwgAerialByLayerMaterial : m_dwgAerialByBlockMaterial;
    if (proof.owner != &data || !proof.material)
        return false;
    try {
        const auto* material = uniqueDwgSourceRecord(data.materials, materialHandle);
        if (!material || !standardDwgCommonEqual(*proof.material, *material, DRW::AC1024)
            || !dxfMaterial::sameState(*proof.material, *material))
            return false;
        DRW_Class row;
        const auto frames = boundAerialDwgByBlockMaterialFrames(data, *material, outputClass ? &row : nullptr);
        if (!frames.front())
            return false;
        for (std::size_t index = 0u; index < frames.size(); ++index) {
            if (proof.bodies[index].empty() || proof.bodies[index] != frames[index]->m_rawBytes)
                return false;
        }
        if (outputClass)
            *outputClass = std::move(row);
        return true;
    } catch (...) { return false; }
}

bool dx_iface::hasUnchangedExtensionMaterialSources() const noexcept {
    if (m_extensionMaterialSourceOwner == nullptr)
        return m_extensionMaterialHandles.empty()
            && m_extensionMaterialSources.empty()
            && m_extensionMaterialSourceBytes == 0u;
    if (cData != m_extensionMaterialSourceOwner || !cData
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != m_extensionMaterialSourceVersion
        || (cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024
            && cData->sourceVersion != DRW::AC1027)
        || cData->importGeneration != m_extensionMaterialSourceGeneration
        || m_extensionMaterialHandles.size()
            != m_extensionMaterialSources.size()
        || m_extensionMaterialDictionaryHandles.size()
            != m_extensionMaterialDictionaries.size())
        return false;
    try {
        std::unordered_map<std::uint32_t, const DRW_Material*> current;
        current.reserve(m_extensionMaterialHandles.size());
        for (const DRW_Material& material : cData->materials) {
            if (material.handle == 0u || material.handle == DRW::NoHandle
                || !current.emplace(material.handle, &material).second)
                return false;
        }
        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionMaterialHandles.size());
        for (std::size_t index = 0u;
             index < m_extensionMaterialHandles.size(); ++index) {
            const std::uint32_t handle = m_extensionMaterialHandles[index];
            const DRW_Material& frozen = m_extensionMaterialSources[index];
            const auto found = current.find(handle);
            if (!selected.insert(handle).second || found == current.end()
                || frozen.handle != handle
                || !frozen.hasDwgRawData()
                || frozen.dwgRawDataVersion() != cData->sourceVersion
                || !frozen.hasCompleteDwgSemanticFields()
                || !found->second->hasCompleteDwgSemanticFields()
                || !dxfMaterial::sameState(*found->second, frozen)
                || !standardDwgCommonEqual(*found->second, frozen,
                                           cData->sourceVersion)
                || (cData->sourceVersion == DRW::AC1027
                    && ([&]() {
                        const auto frame = cData->m_opaqueDwgSourceFrames.find(
                            {cData->importGeneration, handle});
                        return frame == cData->m_opaqueDwgSourceFrames.end()
                            || !exactAc1027ClassSourceMatches(*cData, frame->second, "MATERIAL", "AcDbMaterial", 3)
                            || !exactAc1027ClassFrameCensus(cData->m_opaqueDwgSourceFrames,
                                cData->importGeneration, frame->second, 3u)
                            || !exactAc1027MaterialSourceMatches(frame->second, *found->second);
                    })()))
                return false;
        }
        std::unordered_map<std::uint32_t, const DRW_Dictionary*> currentDictionaries;
        currentDictionaries.reserve(
            m_extensionMaterialDictionaryHandles.size());
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            if (!currentDictionaries.emplace(dictionary.handle,
                                              &dictionary).second)
                return false;
        }
        for (std::size_t index = 0u;
             index < m_extensionMaterialDictionaryHandles.size(); ++index) {
            const std::uint32_t handle =
                m_extensionMaterialDictionaryHandles[index];
            const auto found = currentDictionaries.find(handle);
            if (found == currentDictionaries.end()
                || !found->second->hasCompleteDwgEntries()
                || !standardDwgModelsEqual(
                    m_extensionMaterialDictionaries[index], *found->second,
                    cData->sourceVersion, dwgObjType::DICTIONARY))
                return false;
            if (cData->sourceVersion == DRW::AC1027) {
                const auto frame = cData->m_standardDwgObjectFrames.find(
                    {cData->importGeneration, handle});
                if (frame == cData->m_standardDwgObjectFrames.end()
                    || !frame->second.payloadMatched || !frame->second.sourceProfileBound
                    || !dx_ac1027_material_wire::dictionary(frame->second.raw,
                        *found->second, cData->namedObjectDictionary.handle))
                    return false;
            }
        }
        return true;
    } catch (...) { return false; }
}

namespace {
// Record names shared by material347 and the existing348 carrier checks.
// Autodesk documents347 but omits348 from the generic entity table; selected
//348 transport checks must not be advertised as universal native semantics.
const char* commonReferenceRecordName(const DRW_Entity& value) noexcept {
    switch(value.eType){
    case DRW::POINT:return "POINT";case DRW::LINE:return "LINE";case DRW::THREEDLINE:return "3DLINE";
    case DRW::RAY:return "RAY";case DRW::XLINE:return "XLINE";case DRW::CIRCLE:return "CIRCLE";case DRW::ARC:return "ARC";
    case DRW::SOLID:return "SOLID";case DRW::DXF_TRACE:return "TRACE";case DRW::E3DFACE:return "3DFACE";
    case DRW::ELLIPSE:return "ELLIPSE";case DRW::LWPOLYLINE:return "LWPOLYLINE";case DRW::POLYLINE:return "POLYLINE";
    case DRW::VERTEX:return "VERTEX";case DRW::SEQEND:return "SEQEND";case DRW::ATTRIB:return "ATTRIB";
    case DRW::MLINE:return "MLINE";case DRW::MESH:return "MESH";case DRW::HELIX:return "HELIX";case DRW::SPLINE:return "SPLINE";
    case DRW::INSERT:return "INSERT";case DRW::TABLE:return "ACAD_TABLE";case DRW::ATTDEF:return "ATTDEF";
    case DRW::MTEXT:return "MTEXT";case DRW::TOLERANCE:return "TOLERANCE";
    case DRW::TEXT:return dynamic_cast<const DRW_RText*>(&value)?"RTEXT":dynamic_cast<const DRW_ArcAlignedText*>(&value)?"ARCALIGNEDTEXT":"TEXT";
    case DRW::DIMLINEAR:case DRW::DIMALIGNED:case DRW::DIMANGULAR:case DRW::DIMANGULAR3P:case DRW::DIMRADIAL:case DRW::DIMDIAMETRIC:case DRW::DIMORDINATE:return "DIMENSION";
    case DRW::DIMARC:return "ARC_DIMENSION";case DRW::LEADER:return "LEADER";case DRW::HATCH:return "HATCH";case DRW::MPOLYGON:return "MPOLYGON";
    case DRW::VIEWPORT:return "VIEWPORT";case DRW::IMAGE:return "IMAGE";case DRW::WIPEOUT:return "WIPEOUT";
    case DRW::PLANESURFACE:return "PLANESURFACE";case DRW::EXTRUDEDSURFACE:return "EXTRUDEDSURFACE";case DRW::REVOLVEDSURFACE:return "REVOLVEDSURFACE";
    case DRW::SWEPTSURFACE:return "SWEPTSURFACE";case DRW::LOFTEDSURFACE:return "LOFTEDSURFACE";case DRW::NURBSURFACE:return "NURBSSURFACE";
    case DRW::E3DSOLID:return "3DSOLID";case DRW::REGION:return "REGION";case DRW::BODY:return "BODY";
    default:return nullptr;
    }
}
bool rawCommonReference(const DRW_RawDxfObject& raw,std::uint32_t& target,int& space,int referenceCode) noexcept {
    unsigned depth=0u,fields=0u;bool common=false,xdata=false;target=0u;space=0;
    for(const auto& group:raw.groups){const int code=group.code();
        if(code==102){const auto* text=group.content.s;if(group.type()!=DRW_Variant::STRING||!text)return false;
            if(*text=="}"){if(!depth)return false;--depth;}
            else if(!text->empty()&&text->front()=='{'){if(++depth>DRW::kMaxDxfApplicationGroupNesting)return false;
            } else
              return false;
            continue;
        }
        if (depth)
          continue;
        if (code >= 1000) {
          xdata = true;
          continue;
        }
        if (xdata)
          return false;
        if(code==100){if(group.type()!=DRW_Variant::STRING||!group.content.s)return false;common=*group.content.s=="AcDbEntity";}
        else if(common&&code==referenceCode){std::uint64_t handle=0u;if(++fields!=1u||!dx_standard_output::handleValue(group,handle)||handle>UINT32_MAX)return false;target=static_cast<std::uint32_t>(handle);}
        else if(common&&code==67){if(group.type()!=DRW_Variant::INTEGER||group.i_val()<0||group.i_val()>1)return false;space=group.i_val();}
    }
    return !depth;
}
}

namespace {
// ODA v5.4.1 §§20.1 and 20.4.79. Admit an exact body, absolute soft
// owner and counted soft pointers. R2007+ places one absent-string bit
// before the handles, with alignment only at the end of the frame.
bool readSelectedDwgIdBuffer(const DRW_UnsupportedObject& raw,
        std::uint32_t owner, std::vector<std::uint32_t>& members) {
    using dx_raster_wire::detail::Bits;
    const bool split = raw.m_version >= DRW::AC1021;
    const bool detached = raw.m_version >= DRW::AC1024;
    if (raw.m_rawBytes.empty() || raw.m_rawBytes.size() > 32768u
        || (!detached && raw.m_bodyBitSize != 0u) || raw.m_isEntity || !raw.m_isCustomClass)
        return false;
    const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
    if (detached && (raw.m_bodyBitSize == 0u || raw.m_bodyBitSize >= total)) return false;
    Bits body{raw.m_rawBytes.data(), 0u, total};
    const auto absolute = [](Bits& bits, unsigned role, std::uint32_t& value) {
        if (bits.take(4u) != role) return false;
        const auto size = bits.take(4u);
        if (size == 0u || size > 4u) return false;
        value = static_cast<std::uint32_t>(bits.take(size * 8u));
        return bits.good && value != 0u && value != DRW::NoHandle;
    };
    unsigned type = 0u;
    if (detached) {
        const auto tag = body.take(2u);
        if (tag > 2u) return false;
        type = tag == 2u ? body.little(2u) : body.take(8u) + (tag == 1u ? 0x1f0u : 0u);
    } else {
        type = body.shortValue();
    }
    if (type != static_cast<std::uint32_t>(raw.m_objectType)) return false;
    const auto end = detached ? total - raw.m_bodyBitSize
                              : static_cast<std::uint32_t>(body.little(4u));
    if (!body.good || end > total || end <= body.pos) return false;
    body.end = end;
    std::uint32_t self = 0u;
    if (!absolute(body, 0u, self) || self != raw.m_handle
        || body.shortValue() != 0u || body.longValue() != 0u
        || (raw.m_version >= DRW::AC1018 && body.take(1u) != (split ? 1u : 0u))
        || (raw.m_version >= DRW::AC1027 && body.take(1u) != 0u)
        || body.take(8u) != 0u)
        return false;
    const auto count = body.longValue();
    if ((split && body.take(1u) != 0u) || !body.good || body.pos != end || count > 4096u
        || count > (total - end) / 16u)
        return false;
    Bits handles{raw.m_rawBytes.data(), end, total};
    std::uint32_t sourceOwner = 0u;
    if (!absolute(handles, DRW::DwgSoftPointer, sourceOwner)
        || sourceOwner != owner || (!split && handles.take(8u) != 0u))
        return false;
    members.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        std::uint32_t member = 0u;
        if (!absolute(handles, DRW::DwgSoftPointer, member)) return false;
        members.push_back(member);
    }
    const auto remaining = handles.end - handles.pos;
    return handles.good && remaining < 8u && handles.take(remaining) == 0u && handles.good;
}
std::uint32_t selectedDwgIdBufferOwner(const dx_data& data) noexcept {
    std::uint32_t owner = 0u;
    for (const auto& block : data.blockRecords) {
        if (!asciiIdentifierEquals(block.name, "*MODEL_SPACE")) continue;
        if (owner || block.handle == 0u || block.handle == DRW::NoHandle) return 0u;
        owner = block.handle;
    }
    return owner;
}

std::unordered_map<std::uint32_t, const DRW_Line*> selectedDwgIdBufferLines(
    const dx_ifaceBlock& model) {
    std::unordered_map<std::uint32_t, const DRW_Line*> lines;
    for (const auto* entity : model.ent) {
        if (!entity || !entity->handle || entity->handle == DRW::NoHandle) continue;
        const auto* line = entity->eType == DRW::LINE && entity->space == DRW::ModelSpace
                && typeid(*entity) == typeid(DRW_Line)
            ? static_cast<const DRW_Line*>(entity) : nullptr;
        const auto inserted = lines.emplace(entity->handle, line);
        if (!inserted.second) inserted.first->second = nullptr;
    }
    return lines;
}

bool sameSelectedDwgIdBufferLine(const DRW_Line& a, const DRW_Line& b,
                                 DRW::Version version) noexcept {
    const auto real = [](const double& x, const double& y) {
        return std::memcmp(&x, &y, sizeof(x)) == 0;
    };
    const auto point = [&](const DRW_Coord& x, const DRW_Coord& y) {
        return real(x.x, y.x) && real(x.y, y.y) && real(x.z, y.z);
    };
    return dxfAttdef::Decoder::sameEntityModel(a, b,
            [&](const DRW_Variant& x, const DRW_Variant& y) {
                return standardDwgVariantEqual(x, y, version);
            })
        && point(a.basePoint, b.basePoint) && point(a.secPoint, b.secPoint)
        && point(a.extPoint, b.extPoint) && real(a.thickness, b.thickness)
        && real(a.xAxisAngle, b.xAxisAngle);
}
} // namespace

bool dx_iface::prepareDwgIdBufferOutput(DRW::Version target) noexcept {
    if (!m_requireCompleteDwgOutputQualification || !cData || !hasStrictDxfExportLease(cData)
        || cData->sourceFormat != dx_source_format::DWG || cData->sourceVersion != target
        || target < DRW::AC1015 || target == DRW::AC1027 || target > DRW::AC1032)
        return true;
    try {
        std::vector<const DRW_UnsupportedObject*> sources;
        for (const auto& captured : cData->m_opaqueDwgSourceFrames) {
            if (captured.first.first != cData->importGeneration
                || captured.second.m_className != "AcDbIdBuffer") continue;
            if (sources.size() == 64u) return false;
            sources.push_back(&captured.second);
        }
        if (sources.empty()) return true;
        const auto owner = selectedDwgIdBufferOwner(*cData);
        if (!owner || !cData->mBlock) return false;
        const auto model = selectedDwgIdBufferLines(*cData->mBlock);
        auto& state = m_dwgIdBufferState;
        state.source = cData;
        state.generation = cData->importGeneration;
        state.modelSpace = cData->mBlock;
        state.owner = owner;
        if (!dxfRW::dxfClassForRecordName("IDBUFFER", state.outputClass)) return false;
        state.outputClass.instanceCount = target == DRW::AC1015
            ? 0 : static_cast<int>(sources.size());
        std::size_t snapshotBytes = 0u;
        for (const auto* source : sources) {
            DwgIdBufferOutput output;
            if (!exactModernClassSourceMatches(*cData, *source, "IDBUFFER", "AcDbIdBuffer",
                                               state.outputClass.instanceCount, target)
                || !readSelectedDwgIdBuffer(*source, owner, output.members))
                return false;
            output.sourceFrame = *source;
            auto& object = output.object;
            object.name = "IDBUFFER";
            object.m_version = target;
            object.handle = source->m_handle;
            object.parentHandle = owner;
            object.groups.emplace_back(5, DRW::toHexStr(object.handle));
            object.groups.emplace_back(330, DRW::toHexStr(owner));
            object.groups.emplace_back(100, UTF8STRING("AcDbIdBuffer"));
            for (const auto member : output.members) {
                const auto found = model.find(member);
                if (found == model.end() || !found->second) return false;
                if (state.lines.count(member) == 0u) {
                    std::size_t bytes = 0u;
                    if (!estimateTypedEntityRetainedBytes(*found->second, sizeof(DRW_Line), bytes)
                        || bytes > TypedEntityCaptureMaxRetainedBytes - snapshotBytes)
                        return false;
                    snapshotBytes += bytes;
                    state.lines.emplace(member, *found->second);
                }
                object.groups.emplace_back(330, DRW::toHexStr(member));
            }
            state.outputs.push_back(std::move(output));
        }
        return true;
    } catch (...) { return false; }
}

bool dx_iface::hasUnchangedDwgIdBufferOutputSources() const noexcept {
    const auto& state = m_dwgIdBufferState;
    if (state.outputs.empty()) return true;
    if (cData != state.source || cData->importGeneration != state.generation
        || cData->mBlock != state.modelSpace || selectedDwgIdBufferOwner(*cData) != state.owner
        || !cData->hasUnchangedDwgClassEvidence() || !cData->hasCompleteOpaqueDwgSourceCapture())
        return false;
    try {
        const auto lines = selectedDwgIdBufferLines(*state.modelSpace);
        for (const auto& selected : state.lines) {
            const auto found = lines.find(selected.first);
            if (found == lines.end() || !found->second
                || !sameSelectedDwgIdBufferLine(selected.second, *found->second, cData->sourceVersion))
                return false;
        }
        for (const auto& output : state.outputs) {
            const auto found = cData->m_opaqueDwgSourceFrames.find({state.generation, output.object.handle});
            if (found == cData->m_opaqueDwgSourceFrames.end()
                || !sameOpaqueDwgSourceFrame(output.sourceFrame, found->second))
                return false;
        }
        return true;
    } catch (...) { return false; }
}

bool dx_iface::inspectDwgIdBufferOutput(const dxfRW::DxfObjectsWriteView& view) noexcept {
    if (m_dwgIdBufferState.outputs.empty()) return true;
    if (!dxfW || m_dwgIdBufferState.inspected) return false;
    try {
        std::vector<const DRW_RawDxfObject*> expected;
        for (const auto& output : m_dwgIdBufferState.outputs) expected.push_back(&output.object);
        m_dwgIdBufferState.inspected = dxfW->inspectDxfRawObjectRecords(view, expected);
        return m_dwgIdBufferState.inspected;
    } catch (...) { return false; }
}

bool dx_iface::finalizeDwgIdBufferOutput() noexcept {
    if (m_dwgIdBufferState.outputs.empty()) return true;
    if (!dxfW || !m_dwgIdBufferState.inspected || !hasUnchangedDwgIdBufferOutputSources()
        || !dxfW->dxfWriteClassMatches(m_dwgIdBufferState.outputClass)) return false;
    try {
        for (const auto& output : m_dwgIdBufferState.outputs) {
            const auto& object = output.object;
            const auto owner = DRW::DxfModelSpaceBlockRecordHandle;
            const auto emitted = dxfW->remapHandle(object.handle);
            if (!dxfW->dxfWriteRecordHasIdentity(owner, "BLOCK_RECORD", "TABLES")
                || !dxfW->dxfWriteRecordHasIdentity(emitted, "IDBUFFER", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, owner)) return false;
            for (const auto member : output.members) {
                const auto target = dxfW->remapEntityHandle(member);
                if (!dxfW->dxfWriteSourceEntityHasIdentity(member, target, "LINE", "ENTITIES", owner))
                    return false;
            }
            if (!recordOpaqueDwgOutputQualification(object.handle)) return false;
        }
        return true;
    } catch (...) { return false; }
}

bool dx_iface::prepareDxfHeaderMaterial(DRW::Version targetVersion) noexcept {
    auto& state=m_dxfHeaderMaterialState;
    if(!cData||!cData->headerC.canWriteDxfMaterialReference(targetVersion)
        ||!cData->headerC.getDxfMaterialReferenceHandle(state.target,state.present))return false;
    state.owner=cData;state.generation=cData->importGeneration;
    state.format=cData->sourceFormat;state.version=cData->sourceVersion;
    // The independently qualified mechanical graph already publishes all
    // three default MATERIAL providers. Its nondefault current choice still
    // needs the same staged HEADER and provider-identity checks.
    const bool mechanicalCurrentMaterial = targetVersion == DRW::AC1024
        && state.format == dx_source_format::DWG && state.version == DRW::AC1024
        && cData->m_ac1024HeaderMaterialSource
        && cData->m_ac1024HeaderMaterialSource->ref != 0x96u
        && hasStrictDxfExportLease(cData)
        && hasQualifiedAc1024MechanicalGlobalTileSources(*cData);
    if (usesAc1027DefaultLayerProfile() || usesAc1024DefaultLayersProfile()
        || mechanicalCurrentMaterial) {
        if (state.present || !(usesAc1027DefaultLayerProfile()
                ? validateAc1027HeaderMaterial(state.target)
                : validateAc1024HeaderMaterial(state.target))) return false;
        state.present = true; state.active = true;
        for (const auto& material : m_extensionMaterialSources)
            if (material.handle == state.target) { state.targetOwner = material.parentHandle; return true; }
        return false;
    }
    state.active=state.present||!m_dxfMaterialWriteSources.empty();
    if(state.target) {
        if(state.format!=dx_source_format::DXF)return false;
        unsigned matches=0u;
        for(const auto& source:m_dxfMaterialWriteSources)if(source.raw.handle==state.target) {
            if (++matches != 1u)
              return false;
            state.targetOwner = source.raw.parentHandle;
        }
        if(matches!=1u)return false;
    }
    return true;
}

bool dx_iface::hasUnchangedDxfHeaderMaterial() const noexcept {
    const auto& state=m_dxfHeaderMaterialState;
    if(!state.owner)return true;
    std::uint32_t target=0u;bool present=false;
    if (state.format == dx_source_format::DWG && state.version == DRW::AC1027
        && usesAc1027DefaultLayerProfile())
        return cData==state.owner && cData->importGeneration==state.generation
            && validateAc1027HeaderMaterial(target) && target==state.target && state.present;
    if (state.format == dx_source_format::DWG && state.version == DRW::AC1024
        && state.active && state.present && state.target != 0u)
        return cData==state.owner && cData->importGeneration==state.generation
            && validateAc1024HeaderMaterial(target) && target==state.target && state.present;
    return cData==state.owner&&cData->importGeneration==state.generation
        &&cData->sourceFormat==state.format&&cData->sourceVersion==state.version
        &&cData->headerC.getDxfMaterialReferenceHandle(target,present)
        &&target==state.target&&present==state.present;
}

bool dx_iface::inspectDxfHeaderMaterial(const dxfRW::DxfHeaderWriteView& view) noexcept {
    auto& state=m_dxfHeaderMaterialState;
    if(!hasUnchangedDxfHeaderMaterial()||!dxfW)return false;
    if(!state.active)return true;
    if(state.inspected)return false;
    try {
        const auto target = state.target ? dxfW->remapHandle(state.target) : 0u;
        if(!dx_standard_output::inspectHeaderMaterial(view,state.present,target))return false;
        state.inspected=true;return true;
    }catch(...){return false;}
}

bool dx_iface::finalizeDxfHeaderMaterial() const noexcept {
    const auto& state=m_dxfHeaderMaterialState;
    if(!state.owner)return true;
    if(!hasUnchangedDxfHeaderMaterial())return false;
    if(!state.active)return true;
    if(!state.inspected||!dxfW)return false;
    if(!state.target)return true;
    try {
        const auto target=dxfW->remapHandle(state.target);
        return dxfW->dxfWriteRecordHasIdentity(target,"MATERIAL","OBJECTS")
            &&dxfW->dxfWriteRecordHasOwner(target,dxfW->remapHandle(state.targetOwner));
    }catch(...){return false;}
}

bool dx_iface::prepareDxfLayerMaterials(DRW::Version version) noexcept {
    auto& state=m_dxfLayerMaterialState;
    if(!cData)return false;
    const bool mechanical = version == DRW::AC1024 && hasStrictDxfExportLease(cData)
        && hasQualifiedAc1024MechanicalGlobalTileSources(*cData, true);
    if (cData->sourceFormat != dx_source_format::DXF && !mechanical) return true;
    state.owner=cData;state.generation=cData->importGeneration;state.version=cData->sourceVersion;
    state.format = cData->sourceFormat;
    try {
        state.active=!m_dxfMaterialWriteSources.empty();
        for(const auto& layer:cData->layers) {
            std::uint32_t handle=0u;bool present=false;
            if(!layer.getDxfMaterialHandle(handle,present)||(present&&version<DRW::AC1021))return false;
            state.active=state.active||present;
        }
        if(!state.active)return true; // no row/name/index retention on ordinary 2D input
        if(cData->layers.size()>state.recordLimit||cData->materials.size()>200000u)return false;
        constexpr auto slot=sizeof(std::pair<const std::uint32_t,DxfLayerMaterialState::Provider>)+8u*sizeof(void*);
        if(!addAssociativeSlotBytes(cData->materials.size(),slot,state.bytes)||state.bytes>state.byteLimit)return false;
        state.providers.reserve(cData->materials.size());
        for(const auto& material:cData->materials)
            if(!material.handle||material.handle==DRW::NoHandle
                ||!state.providers.emplace(material.handle,DxfLayerMaterialState::Provider{material.parentHandle,false}).second)return false;
        for(const auto& layer:cData->layers) {
            std::uint32_t target=0u;bool present=false;
            if(!layer.getDxfMaterialHandle(target,present)||(target&&!state.providers.count(target)))return false;
            std::size_t charge=sizeof(DxfLayerMaterialState::Row)+24u*sizeof(void*);
            // Include the persistent name, pointer index and both inspection indexes
            // before making any name copy. Logical bytes are not allocator/RSS.
            if(!addStringPayloadBytes(layer.name,charge)||!addStringPayloadBytes(layer.name,charge)
                ||state.bytes>state.byteLimit||charge>state.byteLimit-state.bytes)return false;
            const auto index=state.rows.size();
            if(!state.layers.emplace(&layer,index).second)return false;
            state.rows.push_back({&layer,layer.handle,layer.parentHandle,target,0u,layer.name,present,false,false});state.bytes+=charge;
        }
        return hasUnchangedDxfLayerMaterials();
    }catch(...){return false;}
}

bool dx_iface::checkDxfLayerMaterial(const DRW_Layer& layer) const noexcept {
    const auto& state=m_dxfLayerMaterialState;
    if(!state.owner)return true;
    std::uint32_t target=0u;bool present=false;
    if(!layer.getDxfMaterialHandle(target,present))return false;
    if(!state.active)return !present;
    const auto found=state.layers.find(&layer);
    if(found==state.layers.end())return false;
    const auto& row=state.rows[found->second];
    return layer.handle==row.handle&&layer.parentHandle==row.owner&&layer.name==row.name
        &&present==row.present&&target==row.target;
}

bool dx_iface::hasUnchangedDxfLayerMaterials() const noexcept {
    const auto& state=m_dxfLayerMaterialState;
    if(!state.owner)return true;
    if(cData!=state.owner||cData->sourceFormat!=state.format
        ||cData->sourceVersion!=state.version||cData->importGeneration!=state.generation
        ||(state.active&&cData->layers.size()!=state.rows.size()))return false;
    if (state.format == dx_source_format::DWG
        && !hasCompleteAc1024MechanicalLayerMaterialSource(*cData)) return false;
    std::size_t index=0u;
    for(const auto& layer:cData->layers) {
        if(!checkDxfLayerMaterial(layer)||(state.active&&state.rows[index++].layer!=&layer))return false;
    }
    if(state.active) {
        if(cData->materials.size()!=state.providers.size())return false;
        for(const auto& material:cData->materials) {
            const auto found=state.providers.find(material.handle);
            if(found==state.providers.end()||found->second.owner!=material.parentHandle)return false;
        }
    }
    return true;
}

bool dx_iface::inspectDxfLayerMaterials(const dxfRW::DxfTablesWriteView& view) noexcept {
    auto& state=m_dxfLayerMaterialState;
    if(!hasUnchangedDxfLayerMaterials()||!hasUnchangedDxfLayerPlot()||!dxfW)return false;
    if(!state.active)return true;
    if(state.inspected||view.version<DRW::AC1021)return false;
    state.inspected=true;
    try {
        std::map<std::string, std::size_t> names;
        for (std::size_t i = 0u; i < state.rows.size(); ++i) {
            std::string key;
            if (!dx_symbol_output::nameKey(state.rows[i].name, key)
                || !names.emplace(std::move(key), i).second) return false;
        }
        std::unordered_map<std::uint32_t, std::uint32_t> targets;
        for (const auto& provider : state.providers) {
            const auto target = dxfW->remapHandle(provider.first);
            if (!target || target == DRW::NoHandle || !targets.emplace(target, provider.first).second)
                return false;
        }
        const auto fields = state.plotActive ? dx_symbol_output::LayerReferenceFields::MaterialAndPlotStyle
            : dx_symbol_output::LayerReferenceFields::Material;
        const auto plotTarget = state.plotActive ? dxfW->remapHandle(state.plotTarget) : 0u;
        std::unordered_set<std::uint32_t> emitted;
        std::string key;
        if (!dx_symbol_output::inspect(view, [&](const auto& named) {
                if (named.type != dx_symbol_output::Kind::Layer) return true;
                if (!named.handle || !emitted.insert(named.handle).second
                    || !dx_symbol_output::nameKey(named.name, key)) return false;
                const auto found = names.find(key);
                const auto& actual = named.layerReferences;
                if (found != names.end()) {
                    auto& row = state.rows[found->second];
                    const auto handle = row.handle && row.handle != DRW::NoHandle
                        ? dxfW->dxfWriteEmittedSourceTableHandle(row.handle) : named.handle;
                    if (row.named || !named.qualified || row.name != named.name
                        || named.owner != 0x2u || named.tableHandle != 0x2u
                        || !handle || handle != named.handle || actual.hasMaterial != row.present
                        || actual.material != (row.target ? dxfW->remapHandle(row.target) : 0u)
                        || (state.plotActive && (!actual.hasPlotStyle || actual.plotStyle != plotTarget)))
                        return false;
                    row.named = row.inspected = true;
                    row.emitted = named.handle;
                }
                if (actual.material) {
                    if (state.format == dx_source_format::DWG && found == names.end()) return false;
                    const auto provider = targets.find(actual.material);
                    if (provider == targets.end()) return false;
                    state.providers.at(provider->second).observed = true;
                }
                return true;
            }, {}, fields)) return false;
        return std::all_of(state.rows.begin(), state.rows.end(), [](const auto& row) {
            return row.inspected;
        });
    }catch(...){return false;}
}

bool dx_iface::finalizeDxfLayerMaterials() const noexcept {
    const auto& state=m_dxfLayerMaterialState;
    if(!state.owner)return !cData || !cData->m_dxfWideProjectionRequired;
    if(!hasUnchangedDxfLayerMaterials()||!hasUnchangedDxfLayerPlot()||!dxfW)return false;
    if(!state.active)return !cData->m_dxfWideProjectionRequired;
    if(!state.inspected)return false;
    if(state.plotActive && (!state.plotObjectsInspected
        || !dxfW->dxfWriteRecordHasIdentity(dxfW->remapHandle(cData->namedObjectDictionary.handle),"DICTIONARY","OBJECTS")
        || !dxfW->dxfWriteRecordHasIdentity(dxfW->remapHandle(state.plotOwner),"ACDBDICTIONARYWDFLT","OBJECTS")
        || !dxfW->dxfWriteRecordHasOwner(dxfW->remapHandle(state.plotOwner),dxfW->remapHandle(cData->namedObjectDictionary.handle))
        || !dxfW->dxfWriteRecordHasIdentity(dxfW->remapHandle(state.plotTarget),"ACDBPLACEHOLDER","OBJECTS")
        || !dxfW->dxfWriteRecordHasOwner(dxfW->remapHandle(state.plotTarget),dxfW->remapHandle(state.plotOwner))))return false;
    if(!hasUnchangedDxfWideProjection(true))return false;
    try {
        for(const auto& row:state.rows) {
            if(!row.named||!row.inspected||!dxfW->dxfWriteRecordHasIdentity(row.emitted,"LAYER","TABLES")
                ||!dxfW->dxfWriteRecordHasOwner(row.emitted,0x2u))return false;
            if(row.handle&&row.handle!=DRW::NoHandle
                &&!dxfW->dxfWriteSourceTableHasIdentity(row.handle,row.emitted,"LAYER",0x2u))return false;
        }
        for(const auto& provider:state.providers)if(provider.second.observed) {
            const auto target=dxfW->remapHandle(provider.first);
            if(!dxfW->dxfWriteRecordHasIdentity(target,"MATERIAL","OBJECTS")
                ||!dxfW->dxfWriteRecordHasOwner(target,dxfW->remapHandle(provider.second.owner)))return false;
        }
        return true;
    }catch(...){return false;}
}

bool dx_iface::visitDxfCommonReferences(const dx_data& data,int code,const DxfCommonReferenceState& state,
        const std::function<bool(DxfCommonReferenceSource&&)>& visit) const noexcept {
    if(code==347&&data.sourceFormat!=dx_source_format::DXF)return true;
    try {
        std::unordered_map<std::uint32_t,std::uint32_t> providers;bool indexed=false;
        std::size_t rows=0u,bytes=0u;
        const auto providerCount=code==347?data.materials.size():data.visualStyles.size();
        const auto providersEach=[&](const auto& visitor){
            if(code==347){for(const auto& value:data.materials)if(!visitor(value))return false;}
            else{for(const auto& value:data.visualStyles)if(!visitor(value))return false;}return true;
        };
        // Preflight and frozen-state visits must obey the same logical bounds
        // before copying borrowed names or allocating the provider index.
        const auto admit=[&](std::string_view name,std::string_view owner,std::string_view parent){
            if(rows>=state.recordLimit)return false;
            std::size_t charge=sizeof(DxfCommonReferenceSource)+24u*sizeof(void*);
            for(const auto text:{name,owner,parent})if(text.size()==std::numeric_limits<std::size_t>::max()
                ||!addAssociativeRetainedBytes(text.size()+1u,charge))return false;
            if(bytes>state.byteLimit||charge>state.byteLimit-bytes)return false;
            bytes+=charge;++rows;return true;
        };
        const auto deliver=[&](DxfCommonReferenceSource source){
            if(!indexed){
                constexpr auto slot=sizeof(std::pair<const std::uint32_t,DxfCommonReferenceState::Provider>)+8u*sizeof(void*);
                if(providerCount>200000u||!addAssociativeSlotBytes(providerCount,slot,bytes)
                    ||bytes>state.byteLimit)return false;
                providers.reserve(providerCount);
                if (!providersEach([&](const auto &value) {
                      return providers.emplace(value.handle, value.parentHandle)
                          .second;
                    }))
                  return false;
                indexed = true;
            }
            const auto found=providers.find(source.target);if(found==providers.end()||!source.target||source.target==DRW::NoHandle)return false;
            source.targetOwner=found->second;return visit(std::move(source));
        };
        const auto container=[&](const dx_ifaceBlock* block){if(!block)return true;
            const bool blocks=block!=data.mBlock&&!isFixedSpaceBlock(block);
            const auto typed=[&](const DRW_Entity* value,const DRW_Entity* parent,DxfCommonReferenceSource::Kind kind,const char* name){
                if(!value||!(code==347?value->material:value->fullVisualStyleHandle))return true;
                if(!name)return false;
                const auto* parentName=parent?commonReferenceRecordName(*parent):"";if(!parentName)return false;
                const auto space=parent?parent->space:value->space;
                const std::string_view ownerName=block==data.mBlock?(space==DRW::PaperSpace?std::string_view("*PAPER_SPACE"):std::string_view("*MODEL_SPACE")):std::string_view(block->name);
                if(!admit(name,ownerName,parentName))return false;
                DxfCommonReferenceSource source;source.kind=kind;source.entity=value;source.parent=parent;source.block=block;
                source.handle=value->handle;source.owner=value->parentHandle;source.target=(code==347?value->material:value->fullVisualStyleHandle);source.space=value->space;source.name=name;
                source.parentHandle=parent?parent->handle:0u;source.parentName=parentName;
                source.blocks=kind==DxfCommonReferenceSource::BlockBegin||kind==DxfCommonReferenceSource::BlockEnd||blocks;
                source.ownerName=ownerName;
                return deliver(std::move(source));
            };
            if(block!=data.mBlock&&!typed(block,nullptr,DxfCommonReferenceSource::BlockBegin,"BLOCK"))return false;
            for(const auto* value:block->ent){if(!value)return false;
                if(!typed(value,nullptr,DxfCommonReferenceSource::Entity,commonReferenceRecordName(*value)))return false;
                if(const auto* polyline=dynamic_cast<const DRW_Polyline*>(value)){
                    for(const auto& child:polyline->vertlist)if(!child||!typed(child.get(),value,DxfCommonReferenceSource::Child,"VERTEX"))return false;
                    if(!typed(polyline->seqEndEntity.get(),value,DxfCommonReferenceSource::Child,"SEQEND"))return false;
                }
                if(const auto* insert=dynamic_cast<const DRW_Insert*>(value)){
                    for(const auto& child:insert->attlist)if(!child||!typed(child.get(),value,DxfCommonReferenceSource::Child,"ATTRIB"))return false;
                    if(!typed(insert->seqEndEntity.get(),value,DxfCommonReferenceSource::Child,"SEQEND"))return false;
                }
            }
            for(const auto& event:block->rawEntities){std::uint32_t target=0u;int space=0;if(!rawCommonReference(event.record,target,space,code))return false;if(!target)continue;
                const std::string_view ownerName=block==data.mBlock?(space==DRW::PaperSpace?std::string_view("*PAPER_SPACE"):std::string_view("*MODEL_SPACE")):std::string_view(block->name);
                if(!admit(event.record.name,ownerName,{}))return false;
                DxfCommonReferenceSource source;source.kind=DxfCommonReferenceSource::Raw;source.raw=&event.record;source.block=block;source.handle=event.record.handle;
                source.owner=event.record.parentHandle;source.target=target;source.space=space;source.name=event.record.name;source.blocks=blocks;
                source.ownerName=ownerName;if(!deliver(std::move(source)))return false;
            }
            return block==data.mBlock||!block->hasEndBlockData||typed(&block->endBlockData,nullptr,DxfCommonReferenceSource::BlockEnd,"ENDBLK");
        };
        if (!container(data.mBlock))
          return false;
        for (const auto *block : data.blocks)
          if (!container(block))
            return false;
        return true;
    }catch(...){return false;}
}

bool dx_iface::prepareDxfCommonReferences(DRW::Version version,int code,DxfCommonReferenceState& state) noexcept {
    if(code==347&&cData&&cData->sourceFormat!=dx_source_format::DXF)return true;
    if(!cData)return false;
    try{
        if(!visitDxfCommonReferences(*cData,code,state,[&](DxfCommonReferenceSource&& source){
            if(version<=DRW::AC1018||state.sources.size()>=state.recordLimit)return false;
            std::size_t charge=sizeof(source)+24u*sizeof(void*);
            if(!addStringPayloadBytes(source.name,charge)||!addStringPayloadBytes(source.ownerName,charge)||!addStringPayloadBytes(source.parentName,charge)
                ||state.bytes>state.byteLimit||charge>state.byteLimit-state.bytes)return false;
            const auto index=state.sources.size();
            if(source.entity&&!state.entities.emplace(source.entity,index).second)return false;
            state.sources.push_back(std::move(source));state.bytes+=charge;return true;
        }))return false;
        if(!state.sources.empty()){
            constexpr auto slot=sizeof(std::pair<const std::uint32_t,DxfCommonReferenceState::Provider>)+8u*sizeof(void*);
            const auto count=code==347?cData->materials.size():cData->visualStyles.size();
            if(count>200000u||!addAssociativeSlotBytes(count,slot,state.bytes)||state.bytes>state.byteLimit)return false;
            const auto add=[&](const auto& value){return state.providers.emplace(value.handle,DxfCommonReferenceState::Provider{value.parentHandle,false}).second;};
            if(code==347){for(const auto& value:cData->materials)if(!add(value))return false;}
            else{for(const auto& value:cData->visualStyles)if(!add(value))return false;}
        }
        state.owner=cData;state.generation=cData->importGeneration;state.sourceFormat=cData->sourceFormat;state.sourceVersion=cData->sourceVersion;return hasUnchangedDxfCommonReferences(code,state);
    }catch(...){return false;}
}

bool dx_iface::hasUnchangedDxfCommonReferences(int code,const DxfCommonReferenceState& state) const noexcept {
    if(!state.owner)return true;
    if(cData!=state.owner||cData->importGeneration!=state.generation||cData->sourceFormat!=state.sourceFormat||cData->sourceVersion!=state.sourceVersion)return false;
    std::size_t index=0u;
    const bool same = visitDxfCommonReferences(
        *cData, code, state, [&](DxfCommonReferenceSource &&value) {
          if (index == state.sources.size())
            return false;
          const auto &row = state.sources[index++];
          return std::tie(value.kind, value.entity, value.raw, value.parent,
                          value.block, value.handle, value.owner, value.target,
                          value.targetOwner, value.parentHandle, value.space,
                          value.name, value.ownerName, value.parentName,
                          value.blocks) ==
                 std::tie(row.kind, row.entity, row.raw, row.parent, row.block,
                          row.handle, row.owner, row.target, row.targetOwner,
                          row.parentHandle, row.space, row.name, row.ownerName,
                          row.parentName, row.blocks);
        });
    if(!same||index!=state.sources.size())return false;
    if(!state.sources.empty()){
        if(state.providers.size()!=(code==347?cData->materials.size():cData->visualStyles.size()))return false;
        const auto sameProvider=[&](const auto& value){const auto found=state.providers.find(value.handle);return found!=state.providers.end()&&found->second.owner==value.parentHandle;};
        if(code==347){for(const auto& value:cData->materials)if(!sameProvider(value))return false;}
        else{for(const auto& value:cData->visualStyles)if(!sameProvider(value))return false;}
    }
    return true;
}

bool dx_iface::checkDxfCommonEntity(const DRW_Entity* entity,int code,const DxfCommonReferenceState& state) const noexcept {
  if (!state.owner)
    return true;
  if (!entity)
    return false;
  const auto check =
      [&](const DRW_Entity *value) {
        if (!value)
          return true;
        const auto found = state.entities.find(value);
        if (found == state.entities.end())
          return (code == 347 ? value->material
                              : value->fullVisualStyleHandle) == 0u;
        const auto &row = state.sources[found->second];
        return (code==347?value->material:value->fullVisualStyleHandle)==row.target&&value->handle==row.handle&&value->parentHandle==row.owner&&value->space==row.space;
      };
  if (!check(entity))
    return false;
  if (const auto *polyline = dynamic_cast<const DRW_Polyline *>(entity)) {
    for (const auto &child : polyline->vertlist)
      if (!child || !check(child.get()))
        return false;
    if (!check(polyline->seqEndEntity.get()))
      return false;
  }
    if(const auto* insert=dynamic_cast<const DRW_Insert*>(entity)){
      for (const auto &child : insert->attlist)
        if (!child || !check(child.get()))
          return false;
      if (!check(insert->seqEndEntity.get()))
        return false;
    }
    return true;
}

bool dx_iface::inspectDxfCommonReferences(const dxfRW::DxfObjectsWriteView& view,std::string_view section,int code,DxfCommonReferenceState& state) noexcept {
  if (!hasUnchangedDxfCommonReferences(code, state) || !dxfW)
    return false;
  if (state.sources.empty())
    return true;
  const unsigned bit = section == "BLOCKS"     ? 1u
                       : section == "ENTITIES" ? 2u
                                               : 0u;
  if (!bit || (state.sections & bit))
    return false;
  state.sections |= bit;
  try {
    std::map<std::uint32_t, std::size_t> identified;
    using Key = std::pair<std::string, std::uint32_t>;
    std::map<Key, std::vector<std::size_t>> anonymous;
    std::map<Key, std::size_t> next;
    const auto blockOwner = [&](const DxfCommonReferenceSource &row) {
      const auto name = layoutSymbolKey(row.ownerName);
      return name == "*MODEL_SPACE" ? DRW::DxfModelSpaceBlockRecordHandle
             : name == "*PAPER_SPACE"
                 ? DRW::DxfPaperSpaceBlockRecordHandle
                 : dxfW->getBlockRecordHandleToWrite(row.ownerName);
    };
    for (std::size_t i = 0u; i < state.sources.size(); ++i) {
      const auto &row = state.sources[i];
      if (row.blocks != (bit == 1u))
        continue;
      const auto end = dxfW->getBlockEndHandleToWrite(row.ownerName);
      auto emitted =
          row.kind == DxfCommonReferenceSource::BlockBegin
              ? (end && end != DRW::NoHandle
                     ? end - 1u
                     : static_cast<std::uint32_t>(DRW::NoHandle))
          : row.kind == DxfCommonReferenceSource::BlockEnd
              ? dxfW->getBlockEndHandleToWrite(row.ownerName)
          : (row.handle && row.handle != DRW::NoHandle)
              ? dxfW->remapEntityHandle(row.handle)
              : 0u;
      if (emitted) {
        if (emitted == DRW::NoHandle || !identified.emplace(emitted, i).second)
          return false;
      } else {
        const auto owner = blockOwner(row);
        if (!owner || owner == DRW::NoHandle)
          return false;
        anonymous[{row.name, owner}].push_back(i);
      }
    }
    struct Parent {
      std::uint32_t owner;
      std::string name;
    };
    std::unordered_map<std::uint32_t, Parent> parents;
    std::unordered_map<std::uint32_t, std::uint32_t> targets;
    for (const auto &source : state.providers) {
      const auto target = dxfW->remapHandle(source.first);
      if (!target || target == DRW::NoHandle ||
          !targets.emplace(target, source.first).second)
        return false;
    }
    std::string selectedName;
    const bool good =
        view.bytes.empty()
            ? identified.empty() && anonymous.empty()
            : dx_standard_output::inspectSelected(
                  view,
                  [&](std::string_view name, std::uint32_t) {
                    selectedName = std::string(name);
                    return true;
                  },
                  [&](const auto &shape, std::string_view body) {
                    dx_standard_output::RecordCursor cursor(body, view);
                    cursor.setRecordContext(shape.name);
                    dx_standard_output::RecordCursor::Token token;
                    dx_standard_output::CommonEntityScope scope(view.binary);
                    unsigned owners = 0u, styles = 0u;
                    std::uint32_t owner = 0u, target = 0u;
                    const auto handle = [](std::string_view text,
                                           std::uint32_t &value) {
                      while (!text.empty() &&
                             (text.front() == ' ' || text.front() == '\t'))
                        text.remove_prefix(1);
                      while (!text.empty() &&
                             (text.back() == ' ' || text.back() == '\t'))
                        text.remove_suffix(1);
                      if (text.empty())
                        return false;
                      const auto parsed = std::from_chars(
                          text.data(), text.data() + text.size(), value, 16);
                      return parsed.ec == std::errc{} &&
                             parsed.ptr == text.data() + text.size();
                    };
                    while (!cursor.done()) {
                      if (!cursor.next(token) || !scope.observe(token.code, token.text))
                        return false;
                      if (scope.inHeader() && token.code == 330) {
                        if (++owners != 1u || !handle(token.text, owner))
                          return false;
                      } else if (scope.inCommon() && token.code == code) {
                        if (++styles != 1u || !handle(token.text, target))
                          return false;
                      }
                    }
                    if (!scope.complete())
                      return false;
                    if (selectedName == "INSERT" ||
                        selectedName == "POLYLINE" ||
                        selectedName == "ACAD_TABLE") {
                      if (parents.size() >= 200000u ||
                          !parents
                               .emplace(shape.handle,
                                        Parent{owner, selectedName})
                               .second)
                        return false;
                    }
                    auto found = identified.find(shape.handle);
                    std::size_t index = state.sources.size();
                    if (found != identified.end())
                      index = found->second;
                    if (!target && index == state.sources.size())
                      return true;
                    if (styles != 1u || owners != 1u || !target ||
                        !shape.handle || shape.handle == DRW::NoHandle ||
                        !targets.count(target))
                      return false;
                    if (state.observedFields >= state.recordLimit)
                      return false;
                    ++state.observedFields;
                    state.providers.at(targets.at(target)).observed = true;
                    const auto parent = parents.find(owner);
                    const auto rootOwner =
                        parent == parents.end() ? owner : parent->second.owner;
                    if (index == state.sources.size()) {
                      Key key{selectedName, rootOwner};
                      const auto bucket = anonymous.find(key);
                      if (bucket == anonymous.end())
                        return true; // Generated/direct extra: actual provider
                                     // binding only, no original-source
                                     // certificate.
                      auto &ordinal = next[key];
                      if (ordinal == bucket->second.size())
                        return true;
                      index = bucket->second[ordinal++];
                    }
                    auto &row = state.sources[index];
                    if (row.inspected || row.name != selectedName ||
                        target != dxfW->remapHandle(row.target))
                      return false;
                    const auto expectedOwner = blockOwner(row);
                    if (row.parent) {
                      if (parent == parents.end() ||
                          parent->second.owner != expectedOwner ||
                          parent->second.name != row.parentName ||
                          (row.parentHandle &&
                           row.parentHandle != DRW::NoHandle &&
                           owner != dxfW->remapEntityHandle(row.parentHandle)))
                        return false;
                    } else if (owner != (row.raw ? rawEntityOwnerToWrite(
                                                       *row.raw, row.block)
                                                 : expectedOwner))
                      return false;
                    row.inspected = true;
                    row.emitted = shape.handle;
                    row.emittedOwner = owner;
                    return true;
                  });
    if (!good)
      return false;
    for (const auto &row : state.sources)
      if (row.blocks == (bit == 1u) && !row.inspected)
        return false;
    return true;
  } catch (...) {
    return false;
  }
}
