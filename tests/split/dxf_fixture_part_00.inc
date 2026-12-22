#include <cstddef>
#include <cstdlib>
#include <new>
#include "intern/dxfcode.h"
#include "intern/dxfparserlimits.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <clocale>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <list>
#include <limits>
#include <locale>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "drw_entities.h"
#include "drw_classes.h"
#include "drw_objects.h"
#include "dwg2dxf/dx_data.h"
#include "dwg2dxf/dx_iface.h"
#include "dwg2dxf/dx_layout_associations.h"
#include "src/intern/dxfmaterial.h"
#include "dwg2dxf/dx_raster_output.h"
#include "dwg2dxf/dx_symbol_name_key.h"
#include "../dxf_entity_identity_test_helpers.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"
#include "intern/dwgsafety.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgbufferw.h"
#include "intern/dxftablecapacity.h"
#include "intern/drw_dimvar_migration.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "libdwgr.h"

namespace independentLayoutWire {
#include "../independent_dxf_scalar_walker.h"
}

class DxfGroupSetterTestAccess {
public:
    static void configureWriter(dxfRW& owner, std::ostream& output,
                                bool binary) {
        owner.version = DRW::AC1032;
        owner.binFile = binary;
        if (binary)
            owner.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            owner.writer = std::make_unique<dxfWriterAscii>(&output);
    }
    static bool plan(dxfRW& owner) {
        return owner.planDxfGroupHandles();
    }
    static bool groupPlanFrozen(const dxfRW& owner) {
        return owner.m_dxfGroupPlanFrozen;
    }
    static std::size_t plannedGroupHandleCount(const dxfRW& owner) {
        return owner.m_plannedDxfGroupHandles.size();
    }
    static std::uint32_t plannedGroupHandle(const dxfRW& owner,
                                            std::size_t index) {
        return index < owner.m_plannedDxfGroupHandles.size()
            ? owner.m_plannedDxfGroupHandles[index] : 0u;
    }
    static bool writeObjects(dxfRW& owner) {
        return owner.writeObjects();
    }
    static void resetWriteSession(dxfRW& owner) {
        owner.resetDxfWriteSession();
    }
    static bool groupsRejected(const dxfRW& owner) {
        return owner.m_dxfGroupsInputRejected;
    }
    static bool estimateGroups(const std::vector<DRW_Group>& groups,
                               std::size_t byteLimit,
                               std::size_t& bytes,
                               std::size_t& items) {
        return dxfRW::estimateGroupsRetainedBytes(
            groups, byteLimit, bytes, items);
    }
    static bool estimateGroups(const std::list<DRW_Group>& groups,
                               std::size_t byteLimit,
                               std::size_t& bytes,
                               std::size_t& items) {
        return dxfRW::estimateGroupsRetainedBytes(
            groups, byteLimit, bytes, items);
    }
    static std::size_t imageDefinitionPlanCount(const dxfRW& owner) {
        return owner.m_sourceImageDefinitionPlan.size();
    }
    static bool hasImageDefinitionPlan(const dxfRW& owner,
                                      dxfRW::ImageDefinitionKey key) {
        return owner.m_sourceImageDefinitionPlan.count(key) != 0u;
    }
    static bool estimateImageDefinitionPlan(
            const std::vector<dxfRW::ImageDefinitionPlanEntry>& definitions,
            std::size_t byteLimit, std::size_t& bytes,
            std::size_t& items) {
        return dxfRW::estimateImageDefinitionPlanRetainedBytes(
            definitions, byteLimit, bytes, items);
    }
    static bool rootEntriesRejected(const dxfRW& owner) {
        return owner.m_dxfRootDictEntriesInputRejected;
    }
    static std::size_t rootEntriesCount(const dxfRW& owner) {
        return owner.m_rootDictEntries.size();
    }
    static bool estimateRootEntries(
            const std::vector<std::pair<std::string, std::string>>& entries,
            std::size_t byteLimit, std::size_t& estimate) {
        return dxfRW::estimateRootDictEntriesRetainedBytes(
            entries, byteLimit, estimate);
    }
    static bool namedDictObjectsRejected(const dxfRW& owner) {
        return owner.m_dxfNamedDictObjectsInputRejected;
    }
    static std::size_t namedDictObjectsCount(const dxfRW& owner) {
        return owner.m_namedDictObjects.size();
    }
    static std::uint32_t generatedNodSourceHandle(const dxfRW& owner) {
        return owner.m_generatedNodSourceHandle;
    }
    static const DRW_Dictionary* generatedNodSource(const dxfRW& owner) {
        return owner.m_generatedNodSource.get();
    }
    static const DRW_Dictionary* generatedGroupDictionarySource(
            const dxfRW& owner) {
        return owner.m_generatedGroupDictionarySource.get();
    }
    static const DRW_Dictionary* generatedImageDictionarySource(
            const dxfRW& owner) {
        return owner.m_generatedImageDictionarySource.get();
    }
    static bool estimateNamedDictObjects(
            const std::vector<DRW_Dictionary>& dicts,
            std::size_t byteLimit, std::size_t& bytes,
            std::size_t& items) {
        return dxfRW::estimateNamedDictObjectsRetainedBytes(
            dicts, byteLimit, bytes, items);
    }
    static bool classesRejected(const dxfRW& owner) {
        return owner.m_dxfClassesInputRejected;
    }
    static std::size_t classesCount(const dxfRW& owner) {
        return owner.m_dxfClasses.size();
    }
    static std::size_t maxClassEntries() {
        return dxfRW::kMaxDxfClassEntries;
    }
    static bool preflightClasses(dxfRW& owner) {
        return owner.preflightDxfClasses();
    }
    static bool estimateClasses(const std::vector<DRW_Class>& classes,
                                std::size_t byteLimit,
                                std::size_t& estimate) {
        return dxfRW::estimateDxfClassMetadataRetainedBytes(
            classes, byteLimit, estimate);
    }
    static bool rawSectionsRejected(const dxfRW& owner) {
        return owner.m_dxfRawDxfSectionsInputRejected;
    }
    static std::size_t rawSectionsCount(const dxfRW& owner) {
        return owner.m_rawDxfSections.size();
    }
    static bool preflightRawSections(dxfRW& owner) {
        return owner.preflightRawDxfSections();
    }
    static bool estimateRawSection(const DRW_RawDxfSection& section,
                                   std::size_t limit,
                                   std::size_t& estimate) {
        return dxfRW::estimateRawDxfSectionRetainedBytes(
            section, limit, estimate);
    }
    static std::size_t maxResolvedWriteReferences() {
        return dxfRW::kMaxResolvedWriteReferences;
    }
    static std::uint8_t resolvedWriteInputRejectedMask(
            const dxfRW& owner) {
        return owner.m_dxfResolvedWriteInputRejectedMask;
    }
    static std::size_t resolvedTableStyleHandleCount(const dxfRW& owner) {
        return owner.m_resolvedTableStyleHandles.size();
    }
    static std::size_t resolvedTableStyleBaseIdCount(const dxfRW& owner) {
        return owner.m_resolvedTableStyleBaseIds.size();
    }
    static std::size_t resolvedBackgroundHandleCount(const dxfRW& owner) {
        return owner.m_resolvedBackgroundHandles.size();
    }
    static std::size_t resolvedSunHandleCount(const dxfRW& owner) {
        return owner.m_resolvedSunHandles.size();
    }
    static std::size_t maxDxfHandleRemapEntries() {
        return dxfRW::kMaxDxfHandleRemapEntries;
    }
    static bool dxfHandleRemapRejected(const dxfRW& owner) {
        return owner.m_dxfHandleRemapInputRejected;
    }
    static std::size_t dxfHandleRemapCount(const dxfRW& owner) {
        return owner.m_handleRemap.size();
    }
    static std::size_t maxDxfSourceTableItems() {
        return dxfRW::kMaxDxfSourceTableItems;
    }
    static bool sourceBlockRecordsRejected(const dxfRW& owner) {
        return owner.m_dxfSourceBlockRecordsInputRejected;
    }
    static std::size_t sourceBlockRecordsCount(const dxfRW& owner) {
        return owner.m_sourceBlockRecords.size();
    }
    static bool estimateSourceBlockRecords(
            const std::vector<DRW_Block_Record>& records,
            std::size_t& bytes, std::size_t& items) {
        return dxfRW::estimateSourceBlockRecordsRetainedBytes(
            records, bytes, items);
    }
    static bool canonicalLineTypesRejected(const dxfRW& owner) {
        return owner.m_dxfCanonicalLineTypeMetadataInputRejected;
    }
    static std::size_t canonicalLineTypesCount(const dxfRW& owner) {
        return owner.m_canonicalLineTypeMetadata.size();
    }
    static bool estimateCanonicalLineTypes(
            const std::vector<DRW_LType>& lineTypes,
            std::size_t& bytes, std::size_t& items) {
        return dxfRW::estimateCanonicalLineTypeMetadataRetainedBytes(
            lineTypes, bytes, items);
    }
};

namespace {
long materialAllocationCountdown=-1;std::size_t materialFailedAllocations=0u;bool materialAllocationPersistent=false;
struct MaterialAllocationFailure {explicit MaterialAllocationFailure(long value){materialAllocationCountdown=value;}~MaterialAllocationFailure(){materialAllocationCountdown=-1;}};
}
void* operator new(std::size_t size){
    if(materialAllocationCountdown==0){
        ++materialFailedAllocations;
        if(!materialAllocationPersistent)materialAllocationCountdown=-1;
        throw std::bad_alloc();
    }
    if(materialAllocationCountdown>0)--materialAllocationCountdown;
    if(void* value=std::malloc(size?size:1u))return value;throw std::bad_alloc();
}
void* operator new[](std::size_t size){return ::operator new(size);}
void operator delete(void* value)noexcept{std::free(value);}
void operator delete[](void* value)noexcept{std::free(value);}
void operator delete(void* value,std::size_t)noexcept{std::free(value);}
void operator delete[](void* value,std::size_t)noexcept{std::free(value);}
class DxIfaceMaterialReferenceTestAccess {
public:
    static bool viewportProjection(dx_iface& adapter, dx_data& source, std::size_t& count) {
        auto* previous = adapter.cData;
        adapter.cData = &source;
        std::string failure;
        const bool result = adapter.prepareDwgViewportProjection(failure);
        count = adapter.m_dwgViewportProjections.size();
        adapter.cData = previous;
        return result;
    }
    static bool prepareBody(dx_iface& value,long offset,bool binary){
        value.m_dxfMaterialWriteSources.clear();value.m_dxfMaterialWriteDictionaries.clear();
        value.m_dxfMaterialWriteInspected=false;value.m_dxfMaterialWriteRequired=false;
        MaterialAllocationFailure injection(offset);return value.prepareDxfMaterialSources(DRW::AC1027,binary);
    }
    static bool materialReplay(dx_iface& value,const dxfRW::DxfObjectsWriteView& view){
        const auto saved=value.m_dxfMaterialWriteInspected;value.m_dxfMaterialWriteInspected=false;
        const bool good=value.inspectDxfMaterialOutput(view);value.m_dxfMaterialWriteInspected=saved;return good;
    }
    static bool prepareVariables(dx_iface& value,long offset,bool binary){MaterialAllocationFailure injection(offset);return value.prepareDxfDictionaryVars(value.cData->sourceVersion,binary);}
    static bool prepareMLineStyles(dx_iface& value,long offset,bool binary){MaterialAllocationFailure injection(offset);return value.prepareDxfMLineStyles(value.cData->sourceVersion,binary);}
    static bool prepareMLineConsumers(dx_iface& value,long offset,bool binary){MaterialAllocationFailure injection(offset);return value.prepareDxfMLineConsumers(value.cData->sourceVersion,binary);}
    static bool prepareMLineLinetypes(dx_iface& value,long offset){MaterialAllocationFailure injection(offset);return value.prepareDxfMLineLinetypes();}
    static bool mlineLinetypeProofAbsent(const dx_iface& value){
        if(!value.m_dxfMLineLinetypes.empty()||value.m_dxfMLineStyles.empty())return false;
        for(const auto& style:value.m_dxfMLineStyles)if(style.second.linetypesBound)return false;
        return true;
    }
    static bool mlineLinetypeProofBound(const dx_iface& value,std::uint32_t source){
        const auto row=value.m_dxfMLineLinetypes.find(source);
        if(row==value.m_dxfMLineLinetypes.end()||!value.m_dxfMLineLinetypesInspected
            ||!row->second.live||row->second.model.handle!=source||!row->second.emitted||row->second.table!=5u
            ||!row->second.origin||!row->second.origin->bodyMatched||!row->second.origin->stateComplete||!row->second.origin->originBound
            ||value.m_dxfMLineStyles.empty())return false;
        for(const auto& style:value.m_dxfMLineStyles)if(!style.second.linetypesBound)return false;
        return true;
    }
    static bool mlineLinetypeAppIdProofBound(const dx_iface& value,std::uint32_t source){
        const auto row=value.m_dxfMLineAppIds.find(source);
        if(row==value.m_dxfMLineAppIds.end()||!value.m_dxfMLineLinetypesInspected
            ||!row->second.live||row->second.model.handle!=source||!row->second.emitted||row->second.table!=9u
            ||!row->second.origin||!row->second.origin->bodyMatched||!row->second.origin->stateComplete||!row->second.origin->originBound)
            return false;
        for(const auto& linetype:value.m_dxfMLineLinetypes)
            if(std::find(linetype.second.appIdHandles.begin(),linetype.second.appIdHandles.end(),source)!=linetype.second.appIdHandles.end())
                return true;
        return false;
    }
    static bool mlineLinetypeEntityProofBound(
            const dx_iface& value,std::uint32_t source,
            const std::vector<std::uint32_t>& targets,
            bool expectBlockSection=false,
            DRW::ETYPE expectedType=DRW::LINE,
            std::uint32_t expectedBlockRecord=0u) {
        const auto row=value.m_dxfMLineLinetypes.find(source);
        if(row==value.m_dxfMLineLinetypes.end()
            ||row->second.xdataEntityHandles!=targets
            ||row->second.xdataEntityModels.size()!=targets.size()
            ||row->second.xdataEntityOwners.size()!=targets.size()
            ||row->second.xdataEntityTypes.size()!=targets.size()
            ||row->second.xdataEntitySourceSections.size()!=targets.size()
            ||row->second.xdataEntityBlockRecords.size()!=targets.size())return false;
        for(std::size_t i=0u;i<targets.size();++i)
            if(row->second.xdataEntityModels[i]==nullptr
                ||row->second.xdataEntityOwners[i]==0u
                ||row->second.xdataEntityTypes[i]!=expectedType
                ||row->second.xdataEntitySourceSections[i]
                    !=(expectBlockSection
                        ?dx_iface::DxfMLineXdataEntitySection::Blocks
                        :dx_iface::DxfMLineXdataEntitySection::Entities)
                ||row->second.xdataEntityBlockRecords[i]
                    !=expectedBlockRecord)
                return false;
        return true;
    }
    static bool mlineLinetypeMixedEntityProofBound(
            const dx_iface& value,std::uint32_t source,
            const std::vector<std::uint32_t>& targets,
            const std::vector<bool>& blockSections) {
        const auto row=value.m_dxfMLineLinetypes.find(source);
        if(row==value.m_dxfMLineLinetypes.end()
            ||row->second.xdataEntityHandles!=targets
            ||targets.size()!=blockSections.size()
            ||row->second.xdataEntityModels.size()!=targets.size()
            ||row->second.xdataEntityOwners.size()!=targets.size()
            ||row->second.xdataEntityTypes.size()!=targets.size()
            ||row->second.xdataEntitySourceSections.size()!=targets.size())
            return false;
        for(std::size_t i=0u;i<targets.size();++i)
            if(row->second.xdataEntityModels[i]==nullptr
                ||row->second.xdataEntityOwners[i]==0u
                ||row->second.xdataEntityTypes[i]!=DRW::LINE
                ||row->second.xdataEntitySourceSections[i]
                    !=(blockSections[i]
                        ?dx_iface::DxfMLineXdataEntitySection::Blocks
                        :dx_iface::DxfMLineXdataEntitySection::Entities))
                return false;
        return true;
    }
    static bool mlineLinetypeTypedEntityProofBound(
            const dx_iface& value,std::uint32_t source,
            const std::vector<std::uint32_t>& targets,
            const std::vector<DRW::ETYPE>& expectedTypes,
            const std::vector<std::uint32_t>& expectedOwners,
            const std::vector<bool>& blockSections,
            const std::vector<std::uint32_t>& expectedBlockRecords) {
        const auto row=value.m_dxfMLineLinetypes.find(source);
        if(row==value.m_dxfMLineLinetypes.end()
            ||row->second.xdataEntityHandles!=targets
            ||targets.size()!=expectedTypes.size()
            ||targets.size()!=expectedOwners.size()
            ||targets.size()!=blockSections.size()
            ||targets.size()!=expectedBlockRecords.size()
            ||row->second.xdataEntityModels.size()!=targets.size()
            ||row->second.xdataEntityOwners.size()!=targets.size()
            ||row->second.xdataEntityTypes.size()!=targets.size()
            ||row->second.xdataEntitySourceSections.size()!=targets.size()
            ||row->second.xdataEntityBlockRecords.size()!=targets.size())
            return false;
        for(std::size_t i=0u;i<targets.size();++i)
            if(row->second.xdataEntityModels[i]==nullptr
                ||row->second.xdataEntityOwners[i]!=expectedOwners[i]
                ||row->second.xdataEntityTypes[i]!=expectedTypes[i]
                ||row->second.xdataEntitySourceSections[i]
                    !=(blockSections[i]
                        ?dx_iface::DxfMLineXdataEntitySection::Blocks
                        :dx_iface::DxfMLineXdataEntitySection::Entities)
                ||row->second.xdataEntityBlockRecords[i]
                    !=expectedBlockRecords[i])
                return false;
        return true;
    }
    static bool mlineXdataEntitySourceBound(
            dx_iface& value,dx_data& data,std::uint32_t target,
            std::uint32_t owner,bool expectBlockSection=true,
            DRW::ETYPE expectedType=DRW::LINE,
            std::uint32_t expectedBlockRecord=0u) {
        auto* previous=value.cData;
        value.cData=&data;
        std::map<std::uint32_t,dx_iface::DxfMLineXdataEntitySource> sources;
        std::size_t work=0u,bytes=0u;
        const bool collected=value.collectDxfMLineXdataEntitySources(
            sources,work,bytes);
        value.cData=previous;
        if(!collected)return false;
        const auto found=sources.find(target);
        return found!=sources.end()&&found->second.live!=nullptr
            &&found->second.live->handle==target
            &&found->second.live->parentHandle==owner
            &&found->second.owner==owner
            &&found->second.entityType==expectedType
            &&found->second.referencedBlockRecord==expectedBlockRecord
            &&found->second.sourceSection
                ==(expectBlockSection
                    ?dx_iface::DxfMLineXdataEntitySection::Blocks
                    :dx_iface::DxfMLineXdataEntitySection::Entities);
    }
    static bool mlineLinetypeLayerProofBound(const dx_iface& value,std::uint32_t source){
        const auto row=value.m_dxfMLineLayers.find(source);
        return row!=value.m_dxfMLineLayers.end()&&row->second.live
            &&row->second.model.handle==source&&row->second.emitted&&row->second.table==0x2u
            &&row->second.origin&&row->second.origin->bodyMatched
            &&row->second.origin->stateComplete&&row->second.origin->originBound;
    }
    static void limitMLineBlockSource(dx_iface& value);
    static bool mlineBlockSourceCaptureFailed(const dx_data& value);
    struct MLineBlockModelSwap {
        std::uint32_t block{0u};std::size_t dispatch{0u};std::shared_ptr<const DRW_MLine> original,anchor;
    };
    static MLineBlockModelSwap replaceMLineBlockModel(dx_data& value);
    static bool mlineBlockOwnerUnchanged(const dx_data& value,const MLineBlockModelSwap& saved);
    static bool restoreMLineBlockModel(dx_data& value,const MLineBlockModelSwap& saved);
    static bool chargeMLineComparisons(const std::vector<DRW_MLineElement>& elements,
            std::size_t passes,std::size_t& work,std::size_t limit){
        return dx_iface::chargeMlineComparisonWork(elements,passes,work,limit);
    }
    static bool prepareMLineStyleGeometry(dx_iface& value,bool binary){return value.prepareDxfMLineStyles(value.cData->sourceVersion,binary);}
    static bool mlineStylesReplay(dx_iface& value,const dxfRW::DxfObjectsWriteView& view){
        const auto saved=value.m_dxfMLineStylesInspected;value.m_dxfMLineStylesInspected=false;
        const bool good=value.inspectDxfMLineStyles(view);value.m_dxfMLineStylesInspected=saved;return good;
    }
    static bool mlineAuthorityObjectsReplay(dx_iface& value,const dxfRW::DxfObjectsWriteView& view){
        const auto styleInspected=value.m_dxfMLineStylesInspected;
        auto proofs=std::move(value.m_generatedRootOutputProofs);
        const auto bytes=value.m_generatedRootOutputBytes;
        const auto inspected=value.m_generatedRootOutputInspected;
        const auto finalized=value.m_generatedRootOutputFinalized;
        const auto published=value.m_generatedRootOutputPublished;
        value.m_dxfMLineStylesInspected=false;value.m_generatedRootOutputProofs.clear();
        value.m_generatedRootOutputBytes=0u;value.m_generatedRootOutputInspected=false;
        value.m_generatedRootOutputFinalized=false;value.m_generatedRootOutputPublished=false;
        const bool good=value.inspectDxfMLineStyles(view)&&value.inspectGeneratedRootOutput(view);
        value.m_dxfMLineStylesInspected=styleInspected;value.m_generatedRootOutputProofs=std::move(proofs);
        value.m_generatedRootOutputBytes=bytes;value.m_generatedRootOutputInspected=inspected;
        value.m_generatedRootOutputFinalized=finalized;value.m_generatedRootOutputPublished=published;
        return good;
    }
    static bool mlineConsumersReplay(dx_iface& value,const dxfRW::DxfObjectsWriteView& view,std::string_view section){
        const auto saved=value.m_dxfMLineConsumerInspected;value.m_dxfMLineConsumerInspected=0u;
        const bool good=value.inspectDxfMLineConsumers(view,section);value.m_dxfMLineConsumerInspected=saved;return good;
    }
    static bool mlineLinetypesReplay(dx_iface& value,const dxfRW::DxfTablesWriteView& view){
        auto saved=value.m_dxfMLineLinetypes;const auto inspected=value.m_dxfMLineLinetypesInspected;
        value.m_dxfMLineLinetypesInspected=false;const bool good=value.inspectDxfMLineLinetypes(view);
        value.m_dxfMLineLinetypes=std::move(saved);value.m_dxfMLineLinetypesInspected=inspected;return good;
    }
    static std::function<void()> removeMLineLinetypeOrigin(dx_data& value,std::uint32_t handle);
    static std::function<void()> unqualifyMLineLinetypeOrigin(dx_data& value,std::uint32_t handle);
    static std::function<void()> removeMLineDictionaryOrigin(dx_data& value,std::uint32_t handle);
    static std::function<void()> removeMLineConsumerEvidence(dx_data& value,bool block);
    static bool mlineRetargetProofBound(const dx_iface& value,unsigned mask){
        if(!value.m_dxfMLineStylesInspected||value.m_dxfMLineConsumerInspected!=3u||value.m_dxfMLineConsumers.size()!=2u)return false;
        for(const auto handle:{0xDu,0xD2u}) {
            const auto style=value.m_dxfMLineStyles.find(handle);
            if(style==value.m_dxfMLineStyles.end()||!style->second.baseline||!style->second.dictionaryOrigin||!style->second.linetypesBound)return false;
        }
        for(unsigned i=0u;i<2u;++i) {
            const auto source=value.m_dxfMLineConsumers.find(i?0xD101u:0xD100u);
            if(source==value.m_dxfMLineConsumers.end()||!source->second.original||source->second.original->styleHandle!=0xDu
                ||source->second.model.styleHandle!=((mask&(1u<<i))?0xD2u:0xDu)||source->second.model.styleName!="OLD_ENTITY_NAME")return false;
        }
        return mlineLinetypeProofBound(value,0x101u)&&mlineLinetypeProofBound(value,0x102u);
    }
    static bool mlineStyleGeometryChanged(const dx_iface& value,std::uint32_t handle){
        const auto row=value.m_dxfMLineStyles.find(handle);return row!=value.m_dxfMLineStyles.end()&&row->second.geometryChanged;
    }
    static std::function<void()> misbindMLineLinetypeName(dx_data& value);
    static bool prepareScales(dx_iface& value,long offset,bool binary){MaterialAllocationFailure injection(offset);return value.prepareDxfScales(value.cData->sourceVersion,binary);}
    static bool scalesUnchanged(const dx_iface& value){return value.hasUnchangedDxfScales()&&value.m_dxfScalesInspected;}
    static bool scalesReplay(dx_iface& value,const dxfRW::DxfObjectsWriteView& view){
        const auto saved=value.m_dxfScalesInspected;value.m_dxfScalesInspected=false;
        const bool good=value.inspectDxfScales(view);value.m_dxfScalesInspected=saved;return good;
    }
    static bool customVariableUnchanged(const dx_iface& value){return value.hasUnchangedDxfDictionaryVars();}
    static bool customVariableReplay(dx_iface& value,const dxfRW::DxfObjectsWriteView& view){
        const auto saved=value.m_dxfDictionaryVarsInspected;value.m_dxfDictionaryVarsInspected=false;
        const bool good=value.inspectDxfDictionaryVars(view);value.m_dxfDictionaryVarsInspected=saved;return good;
    }
    static auto size(const dx_iface& value){return std::make_pair(value.m_dxfMaterialReferenceState.sources.size(),value.m_dxfMaterialReferenceState.bytes);}
    static void limit(dx_iface& value,std::size_t records,std::size_t bytes){value.m_dxfMaterialReferenceState.recordLimit=records;value.m_dxfMaterialReferenceState.byteLimit=bytes;}
    static bool finalize(const dx_iface& value){return value.finalizeDxfCommonReferences(347,value.m_dxfMaterialReferenceState);}
    static bool replay(dx_iface& value,const dxfRW::DxfObjectsWriteView& view,std::string_view section){
        auto& state=value.m_dxfMaterialReferenceState;auto saved=state;
        state.sections&=~(section=="BLOCKS"?1u:2u);state.observedFields=0u;
        for(auto& row:state.sources)if(row.blocks==(section=="BLOCKS"))row.inspected=false;
        const bool result=value.inspectDxfCommonReferences(view,section,347,state);state=std::move(saved);return result;
    }
    static bool headerInactive(const dx_iface& value){return !value.m_dxfHeaderMaterialState.active&&!value.m_dxfHeaderMaterialState.inspected;}
    static bool headerReplay(dx_iface& value,const dxfRW::DxfHeaderWriteView& view){
        const auto saved=value.m_dxfHeaderMaterialState;value.m_dxfHeaderMaterialState.inspected=false;
        const bool good=value.inspectDxfHeaderMaterial(view)&&value.finalizeDxfHeaderMaterial();value.m_dxfHeaderMaterialState=saved;return good;
    }
    static auto layerSize(const dx_iface& value){return std::make_pair(value.m_dxfLayerMaterialState.rows.size(),value.m_dxfLayerMaterialState.bytes);}
    static void layerLimit(dx_iface& value,std::size_t records,std::size_t bytes){value.m_dxfLayerMaterialState.recordLimit=records;value.m_dxfLayerMaterialState.byteLimit=bytes;}
    static bool layerInactive(const dx_iface& value){return !value.m_dxfLayerMaterialState.active&&value.m_dxfLayerMaterialState.rows.empty()&&!value.m_dxfLayerMaterialState.inspected;}
    static bool layerReplay(dx_iface& value,const dxfRW::DxfObjectsWriteView& view,long fault=-1){
        auto& state=value.m_dxfLayerMaterialState;auto saved=state;state.inspected=false;
        for(auto& row:state.rows){row.named=false;row.inspected=false;row.emitted=0u;}
        for(auto& provider:state.providers)provider.second.observed=false;
        bool result=false;{MaterialAllocationFailure failure(fault);result=value.inspectDxfLayerMaterials(view)&&value.finalizeDxfLayerMaterials();}
        state=std::move(saved);return result;
    }
    static bool inactive(const dx_iface& value){return value.m_dxfMaterialReferenceState.sources.empty()&&value.m_dxfMaterialReferenceState.sections==0u&&value.dxfW
        &&value.dxfW->dxfWriteRecordHandleCount(value.dxfW->remapEntityHandle(0xE801u))==0u;}
};

class DxfDimensionDstyleTestAccess {
public:
    static bool matches(const DRW_Dimension& dimension,
                        bool canonicalOverrides) noexcept {
        if (canonicalOverrides) {
            return dimension.tolPlus == 0.25
                && dimension.tolMinus == 0.5
                && dimension.genTol && dimension.limGen
                && dimension.tolScale == 1.75
                && dimension.tolDecimals == 4
                && dimension.altTolDecimals == 3
                && dimension.textMove == 2
                && dimension.tolAlign == 1
                && dimension.tolZero == 5
                && dimension.altZero == 6
                && dimension.altTolZero == 7;
        }
        return dimension.tolPlus == 9.0
            && dimension.tolMinus == 8.0
            && dimension.tolScale == 7.0
            && !dimension.genTol && !dimension.limGen
            && dimension.tolDecimals == 1 && dimension.tolAlign == 0
            && dimension.tolZero == 0 && dimension.altTolDecimals == 0
            && dimension.altZero == 0 && dimension.altTolZero == 0
            && dimension.textMove == 0;
    }
};

class DrwBlockStateTestAccess {
public:
    static void reset(DRW_Block& block) { block.resetDwgState(); }
};

class DrwObjectEncodeTestAccess {
public:
    static void renderingHeader(DRW_TableEntry& value,unsigned which) {
        if(which==0u)++value.oType;else if(which==1u)++value.objSize;else ++value.handleStreamBitSize;
    }
    static void renderingCursor(DRW_TableEntry& value) {if(!value.extData.empty())value.curr=value.extData.front();}
    static void setLayerColorCmc(DRW_Layer& layer, std::uint8_t method,
                                 std::uint8_t flags, std::uint16_t rawIndex,
                                 const UTF8STRING& colorName,
                                 const UTF8STRING& bookName) {
        layer.m_colorDwgMethod = method;
        layer.m_hasDwgColorCmcMetadata = true;
        layer.m_colorDwgFlags = flags;
        layer.m_colorDwgRawIndex = rawIndex;
        layer.m_colorDwgName = colorName;
        layer.m_colorDwgBookName = bookName;
    }

    static void setVportAmbientCmc(DRW_Vport& vport, std::uint8_t method,
                                   std::uint8_t flags,
                                   std::uint16_t rawIndex,
                                   const UTF8STRING& colorName,
                                   const UTF8STRING& bookName) {
        vport.m_ambientColorCmc.present = true;
        vport.m_ambientColorCmc.method = method;
        vport.m_ambientColorCmc.flags = flags;
        vport.m_ambientColorCmc.rawIndex = rawIndex;
        vport.m_ambientColorCmc.colorName = colorName;
        vport.m_ambientColorCmc.bookName = bookName;
    }

    static void setViewAmbientCmc(DRW_View& view, std::uint8_t method,
                                  std::uint8_t flags,
                                  std::uint16_t rawIndex,
                                  const UTF8STRING& colorName,
                                  const UTF8STRING& bookName) {
        view.m_ambientColorCmc.present = true;
        view.m_ambientColorCmc.method = method;
        view.m_ambientColorCmc.flags = flags;
        view.m_ambientColorCmc.rawIndex = rawIndex;
        view.m_ambientColorCmc.colorName = colorName;
        view.m_ambientColorCmc.bookName = bookName;
    }

    static bool encodeView(DRW_View& view, DRW::Version version,
                           dwgBufferW* body, dwgBufferW* strings,
                           dwgBufferW* handles) {
        return view.encodeDwg(version, body, strings, handles);
    }
};

namespace {

struct TestContext {
    int failures {0};

    void expect(bool condition, const char* label) {
        if (!condition) {
            ++failures;
            std::cerr << "FAIL: " << label << '\n';
        }
    }
};

struct DxfObjectsRecordOrderEntry {
    std::string type;
    std::uint32_t handle {0};
    std::uint32_t owner {0};
    bool hasHandle {false};
    bool hasOwner {false};
};

bool readDxfObjectsRecordOrder(
        const std::filesystem::path& path, bool binary,
        std::vector<DxfObjectsRecordOrderEntry>& records);

class TestableLType final : public DRW_LType {
public:
    bool resolve() { return update(); }
    bool validDxf() const { return validateDxf(); }
};

class FixtureInterface final : public dx_iface {
public:
    bool captureSparseMaterialRaw{false};
    bool retainNamedObjectRoot{false};
    bool retainDictionaryRecords{false};
    std::vector<DRW_RawDxfObject> rawEntities;
    std::vector<DRW_RawDxfObject> rawObjects;
    std::vector<DRW_Class> classes;
    std::vector<DRW_Dictionary> dictionaries;
    std::vector<DRW_Material> materials;
    std::vector<DRW_XRecord> xrecords;
    std::vector<DRW_Block_Record> blockRecords;
    std::vector<DRW_Scale> scales;
    std::vector<DRW_DictionaryVar> dictionaryVars;
    std::vector<DRW_Group> groups;
    std::vector<DRW_GeoData> geoData;
    std::vector<DRW_PlotSettings> plotSettings;
    std::vector<DRW_Layout> layouts;

    bool wantsDxfSparseMaterialRawCapture() const noexcept override {
        return captureSparseMaterialRaw;
    }

    void addPlotSettings(const DRW_PlotSettings* value) override {
        if (value != nullptr)
            plotSettings.push_back(*value);
    }

    void addLayout(const DRW_Layout& value) override {
        layouts.push_back(value);
    }

    void addBlockRecord(const DRW_Block_Record& value) override {
        blockRecords.push_back(value);
    }

    void addRawDxfEntity(const DRW_RawDxfObject& value) override {
        rawEntities.push_back(value);
    }

    void addRawDxfObject(const DRW_RawDxfObject& value) override {
        rawObjects.push_back(value);
        dx_iface::addRawDxfObject(value);
    }

    void addDxfClass(const DRW_Class& value) override {
        classes.push_back(value);
    }

    void addDictionary(const DRW_Dictionary& value) override {
        dictionaries.push_back(value);
        if (retainDictionaryRecords)
            dx_iface::addDictionary(value);
    }

    // Exercise the backwards-compatible callback path used by consumers that
    // implement addDictionary() but know nothing about the NOD-specific hook.
    void addNamedObjectDictionary(const DRW_Dictionary& value) override {
        if (retainNamedObjectRoot)
            dx_iface::addNamedObjectDictionary(value);
        else
            DRW_Interface::addNamedObjectDictionary(value);
    }

    void addMaterial(const DRW_Material& value) override {
        materials.push_back(value);
    }

    void addXRecord(const DRW_XRecord& value) override {
        xrecords.push_back(value);
    }

    void addScale(const DRW_Scale& value) override {
        scales.push_back(value);
    }

    void addDictionaryVar(const DRW_DictionaryVar& value) override {
        dictionaryVars.push_back(value);
    }

    void addGroup(const DRW_Group& value) override {
        groups.push_back(value);
    }

    void addGeoData(const DRW_GeoData& value) override {
        geoData.push_back(value);
    }

    /// Point the writer at data that was just read, for a round trip.
    void attach(dx_data* data) {
        cData = data;
        currentBlock = data != nullptr ? data->mBlock : nullptr;
    }
};

class BlockEndIdentityExporter final : public dx_iface {
public:
    std::vector<std::uint32_t> sourceHandlesToWatch;
    std::map<std::uint32_t, std::uint32_t> emittedHandles;
    std::map<std::uint32_t, bool> sourceHandlesWritten;

    void writeBlocks() override {
        dx_iface::writeBlocks();
        if (dxfW == nullptr)
            return;
        const DRW_WritingContext* context = dxfW->getWritingContext();
        if (context == nullptr)
            return;
        for (const std::uint32_t sourceHandle : sourceHandlesToWatch) {
            const auto binding = context->sourceHandleToMintedMap.find(
                sourceHandle);
            if (binding != context->sourceHandleToMintedMap.end())
                emittedHandles[sourceHandle] = binding->second;
            sourceHandlesWritten[sourceHandle] =
                context->writtenSourceEntityHandles.count(sourceHandle) != 0;
        }
    }
};

class LayerCmcDwgInterface final : public dx_iface {
public:
    explicit LayerCmcDwgInterface(dwgRW* writer = nullptr)
        : writer_(writer) {
        cData = &data;
        currentBlock = data.mBlock;
    }

    dx_data data;

    bool layerWritesSucceeded() const noexcept { return layerWritesSucceeded_; }

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {}
    void writeLTypes() override {}
    void writeLayers() override {
        if (writer_ == nullptr)
            return;
        for (DRW_Layer& layer : data.layers)
            layerWritesSucceeded_ = writer_->addLayer(&layer)
                && layerWritesSucceeded_;
    }
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeObjects() override {}
    void writeAppId() override {}

private:
    dwgRW* writer_ {nullptr};
    bool layerWritesSucceeded_ {true};
};

class ViewVportCmcDwgInterface final : public dx_iface {
public:
    explicit ViewVportCmcDwgInterface(dwgRW* writer = nullptr)
        : writer_(writer) {
        cData = &data;
        currentBlock = data.mBlock;
    }

    dx_data data;

    bool tableWritesSucceeded() const noexcept { return tableWritesSucceeded_; }

    void addVport(const DRW_Vport& value) override {
        dx_iface::addVport(value);
    }

    void addView(const DRW_View& value) override {
        dx_iface::addView(value);
    }

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {
        if (writer_ == nullptr)
            return;
        for (DRW_Vport& value : data.VPorts)
            tableWritesSucceeded_ = writer_->addVport(&value)
                && tableWritesSucceeded_;
    }
    void writeViews() override {
        if (writer_ == nullptr)
            return;
        for (DRW_View& value : data.views)
            tableWritesSucceeded_ = writer_->addView(&value)
                && tableWritesSucceeded_;
    }
    void writeDimstyles() override {}
    void writeObjects() override {}
    void writeAppId() override {}

private:
    dwgRW* writer_ {nullptr};
    bool tableWritesSucceeded_ {true};
};

std::filesystem::path fixturePath(const char* name) {
#ifdef LIBDXFRW_DXF_FIXTURE_DIR
    return std::filesystem::path(LIBDXFRW_DXF_FIXTURE_DIR) / name;
#else
    return std::filesystem::path("tests/fixtures/dxf") / name;
#endif
}

bool importFixture(const char* name, FixtureInterface& interface_,
                   dx_data& data) {
    return interface_.fileImport(fixturePath(name).string(), &data, false);
}

bool importTemporaryDxf(const char* stem, const std::string& contents,
                        FixtureInterface& interface_, dx_data& data) {
    const std::filesystem::path temporary =
        std::filesystem::temp_directory_path()
        / (std::string("libdxfrw-") + stem + ".dxf");
    std::error_code error;
    std::filesystem::remove(temporary, error);
    {
        std::ofstream output(temporary, std::ios::binary);
        if (!output)
            return false;
        output << contents;
        if (!output)
            return false;
    }
    const bool imported = interface_.fileImport(temporary.string(), &data, false);
    std::filesystem::remove(temporary, error);
    return imported;
}

bool writeNodOrderControl(const std::filesystem::path& path, bool binary,
                          bool malformed, bool rootOwnerPresent,
                          bool extensionOwnerPresent,
                          bool nonDictionaryFirst = false) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion("AC1027", true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    const auto dictionary = [&string, &writer](const char* handle,
                                                const char* owner,
                                                bool ownerPresent,
                                                bool root) {
        return string(0, "DICTIONARY") && string(5, handle)
            && (!ownerPresent || string(330, owner))
            && string(100, "AcDbDictionary") && writer->writeInt16(280, 1)
            && writer->writeInt16(281, 1)
            && (!root || (string(3, "ACAD_LAYOUT")
                          && string(350, "500")))
            && (!root || (string(3, "TEST_ROOT") && string(350, "300")))
            && (root || (string(3, "TEST_EXTENSION") && string(350, "400")));
    };
    const auto placeholder = [&string](const char* handle, const char* owner,
                                       bool ownerPresent) {
        return string(0, "ACDBPLACEHOLDER") && string(5, handle)
            && (!ownerPresent || string(330, owner));
    };
    const auto layout = [&string, &writer]() {
        return string(0, "LAYOUT") && string(5, "200")
            && string(102, "{ACAD_REACTORS") && string(330, "500")
            && string(102, "}") && string(330, "500")
            && string(100, "AcDbPlotSettings") && string(1, "")
            && string(100, "AcDbLayout") && writer->writeInt16(71, 2)
            && string(1, "NOD_ORDER_LAYOUT") && string(330, "600");
    };
    const auto layoutDictionary = [&string, &writer]() {
        return string(0, "DICTIONARY") && string(5, "500")
            && string(330, "B0") && string(100, "AcDbDictionary")
            && writer->writeInt16(280, 1) && writer->writeInt16(281, 1)
            && string(3, "NOD_ORDER_LAYOUT") && string(350, "200");
    };
    bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, "AC1027")
        && string(0, "ENDSEC") && string(0, "SECTION")
        && string(2, "OBJECTS");
    if (malformed) {
        written = written && dictionary("3", "2", true, false)
            && dictionary("B0", "0", true, true);
    } else {
        if (nonDictionaryFirst)
            written = written && placeholder("1", nullptr, false);
        written = written
            && dictionary("B0", "0", rootOwnerPresent, true)
            && dictionary("3", "2", extensionOwnerPresent, false);
    }
    written = written && placeholder("2", nullptr, false)
        && placeholder("300", "B0", true)
        && placeholder("400", "3", true) && layoutDictionary() && layout()
        && string(0, "ENDSEC") && string(0, "EOF");
    return written && !writer->hasWriteError() && output.good();
}

bool writeVportShadePlotControl(const std::filesystem::path& path,
                                bool binary, bool includeMode, int mode,
                                bool includeHandle, const char* handle,
                                const char* version = "AC1027") {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion(version, true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, version)
        && string(0, "ENDSEC") && string(0, "SECTION")
        && string(2, "TABLES") && string(0, "TABLE")
        && string(2, "VPORT") && string(5, "8") && string(330, "0")
        && string(100, "AcDbSymbolTable") && writer->writeInt16(70, 1)
        && string(0, "VPORT") && string(5, "721") && string(330, "8")
        && string(100, "AcDbSymbolTableRecord")
        && string(100, "AcDbViewportTableRecord")
        && string(2, "*ACTIVE") && writer->writeInt16(70, 0);
    if (written && includeMode)
        written = writer->writeInt16(170, mode);
    if (written && includeHandle)
        written = string(333, handle);
    written = written && string(0, "ENDTAB") && string(0, "ENDSEC")
        && string(0, "EOF");
    return written && !writer->hasWriteError() && output.good();
}

bool writeVportSunControl(const std::filesystem::path& path, bool binary,
                         bool viewportOwner = false) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion("AC1027", true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, "AC1027")
        && string(0, "ENDSEC") && string(0, "SECTION")
        && string(2, "TABLES") && string(0, "TABLE")
        && string(2, "VPORT") && string(5, "8") && string(330, "0")
        && string(100, "AcDbSymbolTable") && writer->writeInt16(70, 1)
        && string(0, "VPORT") && string(5, "721") && string(330, "8")
        && string(100, "AcDbSymbolTableRecord")
        && string(100, "AcDbViewportTableRecord")
        && string(2, "*ACTIVE") && writer->writeInt16(70, 0)
        && (viewportOwner || string(361, "706"))
        && string(0, "ENDTAB") && string(0, "ENDSEC")
        && (!viewportOwner
            || (string(0, "SECTION") && string(2, "ENTITIES")
                && string(0, "VIEWPORT") && string(5, "720")
                && string(330, "1") && string(100, "AcDbEntity")
                && string(8, "0") && string(100, "AcDbViewport")
                && writer->writeDouble(10, 0.0)
                && writer->writeDouble(20, 0.0)
                && writer->writeDouble(40, 10.0)
                && writer->writeDouble(41, 8.0)
                && writer->writeInt16(68, -1)
                && writer->writeInt16(69, 1)
                && string(361, "706")
                && string(0, "ENDSEC")))
        && string(0, "SECTION") && string(2, "OBJECTS")
        && string(0, "SUN") && string(5, "706")
        && string(330, viewportOwner ? "720" : "721")
        && string(100, "AcDbObject") && string(100, "AcDbSun")
        && writer->writeInt32(90, 2) && writer->writeBool(290, true)
        && writer->writeInt16(63, 4) && writer->writeDouble(40, 1.25)
        && writer->writeBool(291, true) && writer->writeInt32(91, 2451545)
        && writer->writeInt32(92, 43200000)
        && writer->writeBool(292, false) && writer->writeInt16(70, 1)
        && writer->writeInt16(71, 1024) && writer->writeInt16(280, 2)
        && string(0, "ENDSEC") && string(0, "EOF");
    return written && !writer->hasWriteError() && output.good();
}

bool writeBackgroundSunCaptureControl(const std::filesystem::path& path,
                                      bool binary,
                                      bool includeSolidExtensionDictionary =
                                          false) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion("AC1027", true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, "AC1027")
        && string(0, "ENDSEC") && string(0, "SECTION")
        && string(2, "OBJECTS")
        && string(0, "DICTIONARY") && string(5, "B0")
        && string(330, "0") && string(100, "AcDbDictionary")
        && writer->writeInt16(280, 1) && writer->writeInt16(281, 1)
        && string(3, "ACAD_BACKGROUND") && string(350, "710")
        && string(0, "DICTIONARY") && string(5, "710")
        && string(330, "B0") && string(100, "AcDbDictionary")
        && writer->writeInt16(280, 1) && writer->writeInt16(281, 1)
        && string(3, "SolidBackground") && string(350, "700")
        && string(3, "GradientBackground") && string(350, "701")
        && string(3, "GroundPlaneBackground") && string(350, "702")
        && string(3, "ImageBackground") && string(350, "703")
        && string(3, "IblBackground") && string(350, "704")
        && string(3, "SkylightBackground") && string(350, "705")
        && string(0, "SOLIDBACKGROUND")
        && string(5, "700") && string(330, "710")
        && (!includeSolidExtensionDictionary
            || (string(102, "{ACAD_XDICTIONARY")
                && string(360, "720") && string(102, "}")))
        && string(100, "AcDbObject")
        && string(100, "AcDbSolidBackground")
        && writer->writeInt32(90, 1) && writer->writeInt32(90, 7)
        && string(0, "GRADIENTBACKGROUND")
        && string(5, "701") && string(330, "710")
        && string(100, "AcDbObject")
        && string(100, "AcDbGradientBackground")
        && writer->writeInt32(90, 1) && writer->writeInt32(90, 10)
        && writer->writeInt32(91, 11) && writer->writeInt32(92, 12)
        && writer->writeDouble(140, 0.5) && writer->writeDouble(141, 0.6)
        && writer->writeDouble(142, 0.7)
        && string(0, "GROUNDPLANEBACKGROUND")
        && string(5, "702") && string(330, "710")
        && string(100, "AcDbObject")
        && string(100, "AcDbGroundPlaneBackground")
        && writer->writeInt32(90, 1) && writer->writeInt32(90, 20)
        && writer->writeInt32(91, 21) && writer->writeInt32(92, 22)
        && writer->writeInt32(93, 23) && writer->writeInt32(94, 24)
        && writer->writeInt32(95, 25)
        && string(0, "IMAGEBACKGROUND")
        && string(5, "703") && string(330, "710")
        && string(100, "AcDbObject")
        && string(100, "AcDbImageBackground")
        && writer->writeInt32(90, 1)
        && writer->writeDouble(140, 1.1) && writer->writeDouble(141, 2.2)
        && writer->writeDouble(142, 3.3) && writer->writeDouble(143, 4.4)
        && string(300, "generated-image-background.png")
        && writer->writeBool(290, true) && writer->writeBool(291, true)
        && writer->writeBool(292, false)
        && string(0, "IBLBACKGROUND")
        && string(5, "704") && string(330, "710")
        && string(100, "AcDbObject")
        && string(100, "AcDbIBLBackground")
        && writer->writeInt32(90, 1) && writer->writeDouble(40, 1.5)
        && string(1, "generated-ibl") && writer->writeBool(290, true)
        && writer->writeBool(290, false)
        && string(340, "700")
        && string(0, "SKYLIGHTBACKGROUND")
        && string(5, "705") && string(330, "710")
        && string(100, "AcDbObject") && string(100, "AcDbSkyBackground")
        && writer->writeInt32(90, 1)
        && (!includeSolidExtensionDictionary
            || (string(0, "DICTIONARY") && string(5, "720")
                && string(330, "700") && string(100, "AcDbDictionary")
                && writer->writeInt16(280, 1)
                && writer->writeInt16(281, 1)
                && string(3, "CUSTOM") && string(350, "721")
                && string(0, "XRECORD") && string(5, "721")
                && string(330, "720") && string(100, "AcDbXrecord")
                && writer->writeInt16(280, 1)
                && string(1, "background-extension-payload")))
        && string(0, "SUN") && string(5, "706") && string(330, "712")
        && string(100, "AcDbObject") && string(100, "AcDbSun")
        && writer->writeInt32(90, 2) && writer->writeBool(290, true)
        && writer->writeInt16(63, 4) && writer->writeDouble(40, 1.25)
        && writer->writeBool(291, false) && writer->writeInt32(91, 2450000)
        && writer->writeInt32(92, 1000) && writer->writeBool(292, false)
        && writer->writeInt16(70, 0) && writer->writeInt16(71, 0)
        && writer->writeInt16(280, 0)
        && string(0, "ENDSEC") && string(0, "EOF");
    return written && !writer->hasWriteError() && output.good();
}

bool writeViewReferenceControl(const std::filesystem::path& path,
                               bool binary, int referenceCode,
                               const char* viewName,
                               bool includeSectionSettings = false,
                               const char* fileVersion = "AC1027") {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion(fileVersion, true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    const bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, fileVersion)
        && string(0, "ENDSEC") && string(0, "SECTION")
        && string(2, "TABLES") && string(0, "TABLE")
        && string(2, "VIEW") && string(5, "6") && string(330, "0")
        && string(100, "AcDbSymbolTable") && writer->writeInt16(70, 1)
        && string(0, "VIEW") && string(5, "660") && string(330, "6")
        && string(100, "AcDbSymbolTableRecord")
        && string(100, "AcDbViewTableRecord")
        && string(2, viewName) && writer->writeInt16(70, 0)
        && writer->writeInt16(72, 0)
        && writer->writeDouble(40, 10.0)
        && writer->writeDouble(41, 10.0)
        && string(referenceCode, "777")
        && string(0, "ENDTAB") && string(0, "ENDSEC")
        && (!includeSectionSettings
            || (string(0, "SECTION") && string(2, "OBJECTS")
                && string(0, "SECTIONMANAGER") && string(5, "789")
                && string(330, "C") && string(100, "AcDbObject")
                && string(100, "AcDbSectionManager")
                && writer->writeInt16(70, 0)
                && writer->writeInt32(90, 1)
                && string(330, "777")
                && string(0, "SECTIONSETTINGS") && string(5, "788")
                && string(330, "C") && string(100, "AcDbObject")
                && string(100, "AcDbSectionSettings")
                && writer->writeInt32(90, 0)
                && writer->writeInt32(91, 1)
                && string(1, "SectionTypeSettings")
                && writer->writeInt32(90, 1)
                && writer->writeInt32(91, 0)
                && writer->writeInt32(92, 1)
                && string(330, "777")
                && string(1, "")
                && writer->writeInt32(93, 1)
                && string(2, "SectionGeometrySettings")
                && writer->writeInt32(90, 1)
                && writer->writeInt32(91, 2)
                && writer->writeInt32(92, 3)
                && writer->writeInt16(63, 2)
                && string(8, "0")
                && string(6, "CONTINUOUS")
                && writer->writeDouble(40, 1.0)
                && string(1, "Normal")
                && writer->writeInt16(370, 25)
                && writer->writeInt16(70, 0)
                && writer->writeInt16(71, 0)
                && writer->writeInt16(72, 0)
                && string(2, "SOLID")
                && writer->writeDouble(41, 0.0)
                && writer->writeDouble(42, 0.0)
                && writer->writeDouble(43, 1.0)
                && string(3, "SectionGeometrySettingsEnd")
                && string(3, "SectionTypeSettingsEnd")
                && string(0, "ENDSEC")))
        && string(0, "EOF");
    return written && !writer->hasWriteError() && output.good();
}

bool writeVisualStyleRetentionControl(const std::filesystem::path& path,
                                      bool binary,
                                      bool includeVisualStyle = true,
                                      const char* styleHandle = "701",
                                      bool includeShadePlot = true,
                                      const char* shadePlotHandle = nullptr) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion("AC1027", true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    const auto dictionary = [&string, &writer, styleHandle](
                                                const char* handle,
                                                const char* owner,
                                                bool root,
                                                bool includeStyle) {
        return string(0, "DICTIONARY") && string(5, handle)
            && string(330, owner) && string(100, "AcDbDictionary")
            && writer->writeInt16(280, 1) && writer->writeInt16(281, 1)
            && (!root || !includeStyle
                || (string(3, "ACAD_VISUALSTYLE") && string(350, "700")))
            && (root || (string(3, "CustomStyle")
                         && string(350, styleHandle)));
    };
    const bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, "AC1027")
        && (!includeVisualStyle
            || (string(9, "$INTERFEREOBJVS") && string(345, styleHandle)
                && string(9, "$INTERFEREVPVS") && string(346, styleHandle)))
        && string(9, "$DRAGVS")
        && string(349, includeVisualStyle ? styleHandle : "0")
        && string(0, "ENDSEC") && string(0, "SECTION")
        && string(2, "TABLES") && string(0, "TABLE")
        && string(2, "VPORT") && string(5, "8") && string(330, "0")
        && string(100, "AcDbSymbolTable") && writer->writeInt16(70, 1)
        && string(0, "VPORT") && string(5, "721") && string(330, "8")
        && string(100, "AcDbSymbolTableRecord")
        && string(100, "AcDbViewportTableRecord")
        && string(2, "*ACTIVE") && writer->writeInt16(70, 0)
        && (!includeVisualStyle || string(348, styleHandle))
        && string(0, "ENDTAB") && string(0, "ENDSEC")
        && string(0, "SECTION")
        && string(2, "ENTITIES")
        && (!includeVisualStyle
            || (string(0, "VIEWPORT") && string(5, "720")
                && string(100, "AcDbEntity") && string(8, "0")
                && string(100, "AcDbViewport")
                && writer->writeDouble(40, 10.0)
                && writer->writeDouble(41, 10.0)
                && writer->writeInt16(170, includeShadePlot ? 4 : 0)
                && (!includeShadePlot || string(333,
                    shadePlotHandle != nullptr ? shadePlotHandle : styleHandle))))
        && string(0, "ENDSEC") && string(0, "SECTION")
        && string(2, "OBJECTS")
        && dictionary("B0", "0", true, includeVisualStyle)
        && (!includeVisualStyle
            || (dictionary("700", "B0", false, includeVisualStyle)
                && string(0, "VISUALSTYLE") && string(5, styleHandle)
                && string(330, "700") && string(100, "AcDbVisualStyle")
                && string(2, "CustomStyle") && writer->writeInt16(70, 24)
                && writer->writeInt16(71, 3) && writer->writeInt16(72, 2)
                && writer->writeInt16(73, 1) && writer->writeInt32(90, 1)
                && writer->writeDouble(40, 0.75) && writer->writeInt16(74, 1)
                && writer->writeInt32(91, 2)
                && writer->writeBool(291, false)))
        && string(0, "ENDSEC") && string(0, "EOF");
    return written && !writer->hasWriteError() && output.good();
}

// Authored parser/raw-carrier controls, not renderer-valid property profiles.
bool writeVisualStyleScopedControl(
        const std::filesystem::path& path, bool binary, const char* version,
        const std::vector<DRW_Variant>& body, bool complete = true) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) return false;
    if (binary) output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion(version, true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    const auto dictionary = [&string, &writer](const char* handle, const char* owner) {
        return string(0, "DICTIONARY") && string(5, handle)
            && string(330, owner) && string(100, "AcDbDictionary")
            && writer->writeInt16(280, 1) && writer->writeInt16(281, 1);
    };
    bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, version)
        && string(0, "ENDSEC") && string(0, "SECTION") && string(2, "OBJECTS")
        && dictionary("B0", "0")
        && string(3, "ACAD_VISUALSTYLE") && string(350, "700")
        && string(3, "LOCAL_SUFFIX") && string(350, "703")
        && dictionary("700", "B0")
        && string(3, "ScopedStyle") && string(350, "701")
        && string(3, "FollowingStyle") && string(350, "702")
        && string(0, "VISUALSTYLE") && string(5, "701") && string(330, "700");
    for (const auto& tag : body) {
        if (!written) break;
        const int code = tag.code();
        if (tag.type() == DRW_Variant::STRING)
            written = writer->writeString(code, tag.c_str());
        else if (code == 291)
            written = writer->writeBool(code, tag.i_val() != 0);
        else if (code == 70 || code == 176 || code == 177 || code == 62)
            written = writer->writeInt16(code, tag.i_val());
        else if (tag.type() == DRW_Variant::INTEGER)
            written = writer->writeInt32(code, tag.i_val());
        else
            return false;
    }
    if (complete) {
        written = written
            && string(0, "VISUALSTYLE") && string(5, "702") && string(330, "700")
            && string(100, "AcDbVisualStyle") && string(2, "FollowingStyle")
            && writer->writeInt16(70, 12)
            && string(0, "XRECORD") && string(5, "703") && string(330, "B0")
            && string(100, "AcDbXrecord") && writer->writeInt16(280, 1)
            && string(1, "SCOPED_STYLE_SUFFIX")
            && string(0, "ENDSEC") && string(0, "EOF");
    }
    return written && !writer->hasWriteError() && output.good();
}

bool writeGeoDataVersionControl(const std::filesystem::path& path, bool binary,
                                const char* targetVersion,
                                std::int32_t objectVersion,
                                std::vector<int>& expectedCodes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion(targetVersion, true);
    const auto string = [&writer, &expectedCodes](int code,
                                                  const std::string& value) {
        expectedCodes.push_back(code);
        return writer->writeString(code, value);
    };
    const auto integer = [&writer, &expectedCodes](int code, std::int32_t value) {
        expectedCodes.push_back(code);
        return writer->writeInt32(code, value);
    };
    const auto shortInteger = [&writer, &expectedCodes](int code, int value) {
        expectedCodes.push_back(code);
        return writer->writeInt16(code, value);
    };
    const auto real = [&writer, &expectedCodes](int code, double value) {
        expectedCodes.push_back(code);
        return writer->writeDouble(code, value);
    };
    const auto boolean = [&writer, &expectedCodes](int code, bool value) {
        expectedCodes.push_back(code);
        return writer->writeBool(code, value);
    };
    bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, targetVersion)
        && string(0, "ENDSEC") && string(0, "SECTION")
        && string(2, "OBJECTS");
    expectedCodes.clear();
    written = written && string(0, "GEODATA") && string(5, "700")
        && string(330, "2") && string(100, "AcDbGeoData")
        && integer(90, objectVersion) && string(330, "3")
        && shortInteger(70, 2)
        && real(10, 10.125) && real(20, 20.125) && real(30, 30.125)
        && real(11, 11.125) && real(21, 21.125) && real(31, 31.125);
    if (objectVersion == 1) {
        // Generated archival-grammar probe. Values deliberately distinguish
        // every code collision from the modern v2/v3 map.
        written = written
            && real(40, 40.125) && real(41, 41.125) && real(42, 42.125)
            && real(43, 43.125) && real(44, 44.125) && real(45, 45.125)
            && real(46, 46.125) && real(52, 52.125) && integer(91, 91)
            && integer(92, 1) && real(210, 210.125)
            && real(220, 220.125) && real(230, 230.125)
            && real(12, 12.125) && real(22, 22.125)
            && real(13, 13.125) && real(23, 23.125)
            && integer(96, 1) && integer(97, 1)
            && integer(98, 2) && integer(99, 3)
            && string(301, "legacy-coordinate-definition")
            && string(302, "legacy-georss")
            && string(303, "legacy-coordinate-description")
            && string(304, "legacy-datum")
            && string(305, "legacy-observation-tag")
            && string(306, "legacy-observation-to")
            && string(307, "legacy-observation-coverage")
            && string(3, "CIVIC3D_DATA_BEGIN")
            && boolean(292, true) && real(14, 14.125) && real(24, 24.125)
            && real(15, 15.125) && real(25, 25.125)
            && integer(93, 1) && integer(94, 94)
            && boolean(293, true) && real(16, 16.125) && real(26, 26.125)
            && real(17, 17.125) && real(27, 27.125)
            && real(54, 54.125) && real(140, 140.125)
            && integer(95, 2) && real(141, 141.125)
            && boolean(294, true) && real(142, 142.125)
            && real(143, 143.125) && string(4, "CIVIC3D_DATA_END")
            // Synthetic out-of-marker sentinels prove CIVIC-only groups do
            // not leak into the typed Civil profile after its terminator.
            && real(14, 914.125) && integer(95, 95) && real(141, 941.125);
    } else {
        written = written
            && real(40, 40.125) && real(41, 41.125)
            && integer(91, 91) && integer(92, 92)
            && real(210, 210.125) && real(220, 220.25)
            && real(230, 230.375) && real(12, 12.125)
            && real(22, 22.25) && integer(95, 2)
            && real(141, 141.125) && boolean(294, true)
            && real(142, 142.125) && real(143, 143.125)
            && string(301, "modern-coordinate-definition")
            && string(302, "modern-georss")
            && string(305, "modern-observation-tag")
            && string(306, "modern-observation-to")
            && string(307, "modern-observation-coverage")
            && integer(93, 1) && real(13, 13.125) && real(23, 23.25)
            && real(14, 14.125) && real(24, 24.25)
            && integer(96, 1) && integer(97, 1)
            && integer(98, 2) && integer(99, 3);
    }
    written = written && string(0, "ACDBPLACEHOLDER")
        && string(5, "701") && string(330, "2")
        && string(0, "ENDSEC") && string(0, "EOF");
    return written && !writer->hasWriteError() && output.good();
}

bool writeLayoutGraphControl(const std::filesystem::path& path, bool binary,
                             bool includeShadeTarget = false,
                             const char* styleHandle = "703",
                             int shadePlotMode = 4,
                             bool modelLayoutVportTarget = false,
                             bool includeLayerViewportOverrides = false,
                             std::uint8_t layerViewportOverrideProfileMask = 0x0Fu,
                             const char* fileVersion = "AC1027") {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion(fileVersion, true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    const auto integer = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const std::uint8_t layerOverrideMask = includeLayerViewportOverrides
        ? static_cast<std::uint8_t>(layerViewportOverrideProfileMask & 0x0Fu)
        : 0u;
    const auto blockRecord = [&string, &integer](const char* handle,
                                                  const char* name,
                                                  const char* layoutHandle) {
        return string(0, "BLOCK_RECORD") && string(5, handle)
            && string(330, "1") && string(100, "AcDbSymbolTableRecord")
            && string(100, "AcDbBlockTableRecord") && string(2, name)
            && integer(70, 0) && integer(280, 1) && integer(281, 0)
            && string(340, layoutHandle);
    };
    const auto layer = [&string, &integer, layerOverrideMask](
                           const char* handle, const char* name) {
        return string(0, "LAYER") && string(5, handle)
            && string(330, "2") && string(100, "AcDbSymbolTableRecord")
            && (!(layerOverrideMask != 0u
                    && std::string(name) == "FROZEN_TARGET")
                || (string(102, "{ACAD_XDICTIONARY")
                    && string(360, "B3") && string(102, "}")))
            && string(100, "AcDbLayerTableRecord") && string(2, name)
            && integer(70, 0) && integer(62, 7)
            && string(6, "CONTINUOUS");
    };
    const auto ucs = [&string, &integer, &writer](const char* handle,
                                                   const char* name,
                                                   double x, double y,
                                                   double z) {
        return string(0, "UCS") && string(5, handle)
            && string(330, "7") && string(100, "AcDbSymbolTableRecord")
            && string(100, "AcDbUCSTableRecord") && string(2, name)
            && integer(70, 0)
            && writer->writeDouble(10, x)
            && writer->writeDouble(20, y)
            && writer->writeDouble(30, z)
            && writer->writeDouble(11, 1.0)
            && writer->writeDouble(21, 0.0)
            && writer->writeDouble(31, 0.0)
            && writer->writeDouble(12, 0.0)
            && writer->writeDouble(22, 1.0)
            && writer->writeDouble(32, 0.0)
            && integer(71, 1)
            && writer->writeDouble(13, 0.0)
            && writer->writeDouble(23, 0.0)
            && writer->writeDouble(33, 0.0)
            && integer(79, 0) && writer->writeDouble(146, 0.0);
    };
    const auto vport = [&string, &integer](const char* handle,
                                            const char* name,
                                            const char* namedUcsHandle,
                                            const char* baseUcsHandle) {
        return string(0, "VPORT") && string(5, handle)
            && string(330, "8") && string(100, "AcDbSymbolTableRecord")
            && string(100, "AcDbViewportTableRecord") && string(2, name)
            && integer(70, 0) && integer(65, 1) && integer(79, 1)
            && string(345, namedUcsHandle) && string(346, baseUcsHandle);
    };
    const auto view = [&string, &integer](const char* handle,
                                           const char* name,
                                           const char* namedUcsHandle,
                                           const char* baseUcsHandle) {
        return string(0, "VIEW") && string(5, handle)
            && string(330, "6") && string(100, "AcDbSymbolTableRecord")
            && string(100, "AcDbViewTableRecord") && string(2, name)
            && integer(70, 0) && integer(72, 1) && integer(79, 1)
            && string(345, namedUcsHandle) && string(346, baseUcsHandle);
    };
    const auto layout = [&string, &integer](const char* handle,
                                             const char* name,
                                             const char* blockRecordHandle,
                                             int tabOrder,
                                             const char* viewportHandle = nullptr,
                                             const char* namedUcsHandle = nullptr,
                                             const char* baseUcsHandle = nullptr,
                                             const char* shadePlotHandle = nullptr,
                                             int orthoViewType = 0,
                                             int shadePlotMode = 0) {
        return string(0, "LAYOUT") && string(5, handle)
            && string(102, "{ACAD_REACTORS") && string(330, "500")
            && string(102, "}") && string(330, "500")
            && string(100, "AcDbPlotSettings") && string(1, "")
            && (shadePlotMode == 0 || integer(76, shadePlotMode))
            && string(100, "AcDbLayout") && integer(71, tabOrder)
            && integer(76, orthoViewType)
            && string(1, name) && string(330, blockRecordHandle)
            && (viewportHandle == nullptr || string(331, viewportHandle))
            && (namedUcsHandle == nullptr || string(345, namedUcsHandle))
            && (baseUcsHandle == nullptr || string(346, baseUcsHandle))
            && (shadePlotHandle == nullptr || string(333, shadePlotHandle));
    };
    const auto line = [&string, &integer, &writer](const char* handle,
                                          const char* ownerHandle,
                                          int space,
                                          double xOffset) {
        return string(0, "LINE") && string(5, handle)
            && string(330, ownerHandle) && string(100, "AcDbEntity")
            && integer(67, space) && string(8, "0")
            && string(100, "AcDbLine")
            && writer->writeDouble(10, xOffset)
            && writer->writeDouble(20, 0.0)
            && writer->writeDouble(11, xOffset + 1.0)
            && writer->writeDouble(21, 1.0);
    };
    const auto viewport = [&string, &integer, &writer](
            const char* handle, const char* ownerHandle,
            const char* frozenLayerHandle = nullptr,
            const char* clipBoundaryHandle = nullptr,
            const char* namedUcsHandle = nullptr,
            const char* baseUcsHandle = nullptr,
            int statusFlags = 0, int orthoUcsType = 0) {
        return string(0, "VIEWPORT") && string(5, handle)
            && string(330, ownerHandle) && string(100, "AcDbEntity")
            && integer(67, 1) && string(8, "0")
            && string(100, "AcDbViewport")
            && writer->writeDouble(10, 0.0)
            && writer->writeDouble(20, 0.0)
            && writer->writeDouble(40, 10.0)
            && writer->writeDouble(41, 8.0)
            && (frozenLayerHandle == nullptr
                || string(331, frozenLayerHandle))
            && (statusFlags == 0 || writer->writeInt32(90, statusFlags))
            && (clipBoundaryHandle == nullptr
                || string(340, clipBoundaryHandle))
            && (namedUcsHandle == nullptr || string(345, namedUcsHandle))
            && (baseUcsHandle == nullptr || string(346, baseUcsHandle))
            && (orthoUcsType == 0 || integer(79, orthoUcsType))
            && integer(68, -1) && integer(69, 1);
    };
    const auto blockDefinition = [&string, &integer, &writer, &line, &viewport](
                                                                const char* name,
                                                                const char* recordHandle,
                                                                const char* blockHandle,
                                                                const char* endHandle,
                                                                bool withPaperEntities) {
        return string(0, "BLOCK") && string(5, blockHandle)
            && string(330, recordHandle) && string(100, "AcDbEntity")
            && string(8, "0") && string(100, "AcDbBlockBegin")
            && string(2, name) && integer(70, 0)
            && writer->writeDouble(10, 0.0)
            && writer->writeDouble(20, 0.0)
            && writer->writeDouble(30, 0.0)
            && string(3, name) && string(1, "")
            && (!withPaperEntities
                || (line("711", "603", 1, 10.0)
                    && viewport("704", "603", nullptr, nullptr, nullptr,
                                nullptr, 0, 2)))
            && string(0, "ENDBLK") && string(5, endHandle)
            && string(330, recordHandle) && string(100, "AcDbEntity")
            && string(8, "0") && string(100, "AcDbBlockEnd");
    };
    const auto layerOverrideObjects = [&]() {
        if (layerOverrideMask == 0u)
            return true;
        bool emitted = string(0, "DICTIONARY") && string(5, "B3")
            && string(330, "640") && string(100, "AcDbDictionary")
            && integer(280, 1) && integer(281, 1);
        const auto entry = [&emitted, &string](std::uint8_t mask,
                                               std::uint8_t bit,
                                               const char* key,
                                               const char* handle) {
            if ((mask & bit) == 0u)
                return true;
            emitted = string(3, key) && string(360, handle) && emitted;
            return emitted;
        };
        emitted = entry(layerOverrideMask, 0x01u,
            "ADSK_XREC_LAYER_ALPHA_OVR", "751") && emitted;
        emitted = entry(layerOverrideMask, 0x02u,
            "ADSK_XREC_LAYER_COLOR_OVR", "752") && emitted;
        emitted = entry(layerOverrideMask, 0x04u,
            "ADSK_XREC_LAYER_LINETYPE_OVR", "753") && emitted;
        emitted = entry(layerOverrideMask, 0x08u,
            "ADSK_XREC_LAYER_LINEWT_OVR", "754") && emitted;
        if ((layerOverrideMask & 0x01u) != 0u)
            emitted = string(0, "XRECORD") && string(5, "751")
                && string(102, "{ACAD_REACTORS")
                && string(330, "B3") && string(102, "}")
                && string(330, "B3") && string(100, "AcDbXrecord")
                && integer(280, 1)
                && string(102, "{ADSK_LYR_ALPHA_OVERRIDE")
                && string(335, "700")
                && writer->writeInt32(440, 33554661)
                && string(102, "}") && emitted;
        if ((layerOverrideMask & 0x02u) != 0u)
            emitted = string(0, "XRECORD") && string(5, "752")
                && string(102, "{ACAD_REACTORS") && string(330, "B3")
                && string(102, "}") && string(330, "B3")
                && string(100, "AcDbXrecord") && integer(280, 1)
                && string(102, "{ADSK_LYR_COLOR_OVERRIDE")
                && string(335, "700")
                && writer->writeInt32(420, 16711680)
                && string(102, "}") && emitted;
        if ((layerOverrideMask & 0x04u) != 0u)
            emitted = string(0, "XRECORD") && string(5, "753")
                && string(102, "{ACAD_REACTORS") && string(330, "B3")
                && string(102, "}") && string(330, "B3")
                && string(100, "AcDbXrecord") && integer(280, 1)
                && string(102, "{ADSK_LYR_LINETYPE_OVERRIDE")
                && string(335, "700") && string(343, "642")
                && string(102, "}") && emitted;
        if ((layerOverrideMask & 0x08u) != 0u)
            emitted = string(0, "XRECORD") && string(5, "754")
                && string(102, "{ACAD_REACTORS") && string(330, "B3")
                && string(102, "}") && string(330, "B3")
                && string(100, "AcDbXrecord") && integer(280, 1)
                && string(102, "{ADSK_LYR_LINEWT_OVERRIDE")
                && string(335, "700") && writer->writeInt32(91, 13)
                && string(102, "}") && emitted;
        return emitted;
    };

    bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, fileVersion)
        && string(9, "$TILEMODE") && integer(70, 0)
        && string(9, "$CTAB") && string(1, "Sheet A")
        && string(0, "ENDSEC") && string(0, "SECTION")
        && string(2, "TABLES") && string(0, "TABLE")
        && string(2, "BLOCK_RECORD") && string(5, "1")
        && string(100, "AcDbSymbolTable") && integer(70, 3)
        && blockRecord("601", "*Paper_Space", "200")
        && blockRecord("602", "*Model_Space", "202")
        && blockRecord("603", "*Paper_Space0", "201")
        && string(0, "ENDTAB")
        && ((layerOverrideMask & 0x04u) == 0u
            || (string(0, "TABLE") && string(2, "LTYPE")
                && string(5, "3") && string(330, "0")
                && string(100, "AcDbSymbolTable") && integer(70, 1)
                && string(0, "LTYPE") && string(5, "642")
                && string(330, "3")
                && string(100, "AcDbSymbolTableRecord")
                && string(100, "AcDbLinetypeTableRecord")
                && string(2, "OVERRIDE_LTYPE") && integer(70, 0)
                && string(3, "viewport override control")
                && integer(72, 65) && integer(73, 2)
                && writer->writeDouble(40, 1.0)
                && writer->writeDouble(49, 0.5)
                && writer->writeDouble(49, -0.5)
                && string(0, "ENDTAB")))
        && string(0, "TABLE")
        && string(2, "LAYER") && string(5, "2") && string(330, "0")
        && string(100, "AcDbSymbolTable") && integer(70, 2)
        && layer("641", "0") && layer("640", "FROZEN_TARGET")
        && string(0, "ENDTAB") && string(0, "TABLE")
        && string(2, "VPORT") && string(5, "8") && string(330, "0")
        && string(100, "AcDbSymbolTable") && integer(70, 1)
        && vport("650", "UCS_REF_VPORT", "701", "702")
        && string(0, "ENDTAB") && string(0, "TABLE")
        && string(2, "VIEW") && string(5, "6") && string(330, "0")
        && string(100, "AcDbSymbolTable") && integer(70, 1)
        && view("660", "UCS_REF_VIEW", "701", "702")
        && string(0, "ENDTAB") && string(0, "TABLE")
        && string(2, "UCS") && string(5, "7")
        && string(330, "0") && string(100, "AcDbSymbolTable")
        && integer(70, 2)
        && ucs("701", "Sheet_UCS", 10.0, 20.0, 30.0)
        && ucs("702", "Base_UCS", 1.0, 2.0, 3.0)
        && string(0, "ENDTAB") && string(0, "ENDSEC")
        && string(0, "SECTION") && string(2, "BLOCKS")
        && blockDefinition("*Paper_Space", "601", "611", "612", false)
        && blockDefinition("*Model_Space", "602", "621", "622", false)
        && blockDefinition("*Paper_Space0", "603", "631", "632", true)
        && string(0, "ENDSEC")
        && string(0, "SECTION") && string(2, "ENTITIES")
        && line("712", "602", 0, 0.0)
        && line("710", "601", 1, 5.0)
        && viewport("700", "601", "640", "715", "701", "702",
                    0x10000, 1)
        && string(0, "CIRCLE") && string(5, "715")
        && string(330, "601") && string(100, "AcDbEntity")
        && integer(67, 1) && string(8, "0")
        && string(100, "AcDbCircle")
        && writer->writeDouble(10, 2.0) && writer->writeDouble(20, 3.0)
        && writer->writeDouble(30, 0.0) && writer->writeDouble(40, 5.0)
        && string(0, "ENDSEC")
        && string(0, "SECTION") && string(2, "OBJECTS")
        // The required root is first, but all graph targets deliberately cross
        // physical order: named LAYOUT objects precede their dictionary.
        && string(0, "DICTIONARY") && string(5, "B0")
        && string(330, "0") && string(100, "AcDbDictionary")
        && integer(280, 1) && integer(281, 1)
        && string(3, "ACAD_LAYOUT") && string(350, "500")
        && (!includeShadeTarget
            || (shadePlotMode == 4
                ? (string(3, "ACAD_VISUALSTYLE") && string(350, "510"))
                : shadePlotMode == 5
                    ? (string(3, "ACAD_RENDER_PLOT_SETTINGS")
                        && string(350, "510"))
                    : false))
        && layout("200", "Sheet A", "601", 1, "700", "701", "702",
                  includeShadeTarget ? styleHandle
                      : layerOverrideMask != 0u ? nullptr : "703", 1,
                  includeShadeTarget ? shadePlotMode : 0)
        && layout("201", "Sheet B", "603", 2, "704", nullptr, nullptr,
                  nullptr, 2)
        && layout("202", "Model", "602", 0,
                  modelLayoutVportTarget ? "650" : nullptr)
        && string(0, "DICTIONARY") && string(5, "500")
        && string(330, "B0") && string(100, "AcDbDictionary")
        && integer(280, 1) && integer(281, 1)
        && string(3, "Sheet A") && string(350, "200")
        && string(3, "Sheet B") && string(350, "201")
        && string(3, "Model") && string(350, "202")
        && (!includeShadeTarget
            || (string(0, "DICTIONARY") && string(5, "510")
                && string(330, "B0") && string(100, "AcDbDictionary")
                && integer(280, 1) && integer(281, 1)
                && (shadePlotMode == 4
                    ? (string(3, "CustomStyle")
                        && string(350, styleHandle)
                        && string(0, "VISUALSTYLE")
                        && string(5, styleHandle) && string(330, "510")
                        && string(100, "AcDbVisualStyle")
                        && string(2, "CustomStyle") && integer(70, 24)
                        && integer(71, 3) && integer(72, 2)
                        && integer(73, 1) && writer->writeInt32(90, 1)
                        && writer->writeDouble(40, 0.75) && integer(74, 1)
                        && writer->writeInt32(91, 2)
                        && writer->writeBool(291, false))
                    : shadePlotMode == 5
                        ? (string(3, "GENERATED_PRESET")
                            && string(350, styleHandle)
                            && string(0, "RAPIDRTRENDERSETTINGS")
                            && string(5, styleHandle) && string(330, "510")
                            && string(100, "AcDbObject")
                            && string(100, "AcDbRenderSettings")
                            && writer->writeInt32(90, 1)
                            && string(1, "GENERATED_PRESET")
                            && writer->writeBool(290, true)
                            && writer->writeBool(290, true)
                            && writer->writeBool(290, false)
                            && writer->writeBool(290, true)
                            && string(1, "")
                            && string(1, "generated render preset")
                            && writer->writeInt32(90, 3)
                            && writer->writeBool(290, true)
                            && string(100, "AcDbRapidRTRenderSettings")
                            && writer->writeInt32(90, 2)
                            && integer(70, 1) && integer(70, 2)
                            && writer->writeDouble(40, 5.0)
                            && writer->writeDouble(40, 5.0))
                        : false)))
        && layerOverrideObjects()
        && string(0, "ENDSEC") && string(0, "EOF");
    return written && !writer->hasWriteError() && output.good();
}

bool ucsTableRecordsOmitGroup345(const std::filesystem::path& path,
                                 bool binary, std::size_t expectedCount) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;
    std::unique_ptr<dxfReader> reader;
    if (binary) {
        input.seekg(22);
        reader = std::make_unique<dxfReaderBinary>(&input);
    } else {
        reader = std::make_unique<dxfReaderAscii>(&input);
    }

    std::vector<std::vector<int>> ucsCodes;
    std::vector<int>* currentUcs = nullptr;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string recordType = reader->getString();
            currentUcs = nullptr;
            if (recordType == "UCS") {
                ucsCodes.emplace_back();
                currentUcs = &ucsCodes.back();
            } else if (recordType == "EOF") {
                break;
            }
        }
        if (currentUcs != nullptr)
            currentUcs->push_back(code);
    }
    return ucsCodes.size() == expectedCount
        && std::all_of(ucsCodes.begin(), ucsCodes.end(),
                       [](const std::vector<int>& codes) {
                           return std::find(codes.begin(), codes.end(), 345)
                               == codes.end();
                       });
}
}
