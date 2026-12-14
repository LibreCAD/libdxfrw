#line 1 "tests/table_content_dxf_tests.cpp"
#include "dx_iface.h"
#include "intern/dwgbufferw.h"
#include "intern/dxftablecontent.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfentitiessource.h"
#include "intern/dxfentitiesdelivery.h"
#include "intern/dxfobjectphysicalsource.h"
#include "intern/dxfidentitysource.h"
#include "intern/dxfrenderingsource.h"
#include "../test_scratch.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <map>
#include <new>
#include <sstream>
#include <stdexcept>

// Scoped only around immutable report inspection below. No source fixture,
// reader, callback or assertion is built while allocation failure is armed.
namespace {
long symbolAllocationsBeforeFailure=-1;
std::size_t symbolFailedAllocations=0u;
std::size_t symbolMaxSingleAllocation=0u;
std::size_t symbolLastFailedAllocationSize=0u;
struct SymbolLargeAllocationFailure {
    explicit SymbolLargeAllocationFailure(std::size_t maximum){symbolMaxSingleAllocation=maximum;}
    ~SymbolLargeAllocationFailure(){symbolMaxSingleAllocation=0u;}
};
struct SymbolAllocationFailure {
    explicit SymbolAllocationFailure(long count){symbolAllocationsBeforeFailure=count;}
    ~SymbolAllocationFailure(){symbolAllocationsBeforeFailure=-1;}
};
}
void* operator new(std::size_t size) {
    if(symbolAllocationsBeforeFailure==0||(symbolMaxSingleAllocation&&size>symbolMaxSingleAllocation)){++symbolFailedAllocations;symbolLastFailedAllocationSize=size;throw std::bad_alloc();}
    if(symbolAllocationsBeforeFailure>0)--symbolAllocationsBeforeFailure;
    if(void* value=std::malloc(size?size:1u))return value;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size){return ::operator new(size);}
void operator delete(void* value) noexcept {std::free(value);}
void operator delete[](void* value) noexcept {std::free(value);}
void operator delete(void* value,std::size_t) noexcept {std::free(value);}
void operator delete[](void* value,std::size_t) noexcept {std::free(value);}

class DxIfaceStandardDwgCaptureTestAccess {
public:
    static bool identityCaptureAllocation(dxfRW& reader,const DRW_DxfIdentitySource& source,long failAfter) {
        reader.beginDxfIdentityDelivery();
        {SymbolAllocationFailure failure(failAfter);reader.captureDxfIdentityDelivery(source);}
        const auto& ledger=reader.m_dxfIdentityDelivery;
        if(ledger.state.failed)return !ledger.state.captured&&!ledger.ticket&&ledger.source.sections.empty()
            &&ledger.source.records.empty()&&ledger.source.candidates.empty();
        return ledger.state.captured&&ledger.ticket&&ledger.source.candidates.size()==source.candidates.size();
    }
};

class DrwObjectEncodeTestAccess {
public:
    static void commonMask(DRW_TableEntry& row,std::uint8_t value){row.currCoordMask=value;}
    static bool appIdDxfValid(const DRW_AppId& row){return row.validateDxf();}
    static bool appIdNativeValid(const DRW_AppId& row){return row.validatePayloadFields();}
    static bool viewDxfValid(const DRW_View& row){return row.validateDxf();}
    static bool viewNativeValid(const DRW_View& row){return row.validatePayloadFields();}
    static bool ucsDxfValid(const DRW_UCS& row){return row.validateDxf();}
    static bool ucsNativeValid(const DRW_UCS& row){return row.validatePayloadFields();}
    static bool styleCode(DRW_Textstyle& row,int code,const std::unique_ptr<dxfReader>& reader){return row.parseCode(code,reader);}
    static void pendingDictionaryEntry(DRW_Dictionary& row) {row.m_pendingEntryName="unfinished";}
    static void nativeBlockLinks(DRW_Block_Record& row,unsigned field) {
        if(field==0u)row.block=1u;
        else if(field==1u)row.endBlock=1u;
        else if(field==2u)row.firstEH=1u;
        else if(field==3u)row.lastEH=1u;
        else row.entMap.push_back(1u);
    }
};

class DrwEntityEncodeTestAccess {
public:
    static std::size_t tableRetained(const DRW_Table& table){return table.m_dxfRetainedStringLease?table.m_dxfRetainedStringLease->bytes():0u;}
    static void tableState(DRW_Table& t,const dxfTable::SourceState& s) noexcept {
        t.m_dxfSubclass=static_cast<DRW_Table::DxfSubclass>(s.subclass);t.m_dxfRowsExpected=s.rows;t.m_dxfColumnsExpected=s.columns;
        t.m_dxfCurrentCell=s.currentCell;t.m_dxfRowHeightsRead=s.rowHeights;t.m_dxfColumnWidthsRead=s.columnWidths;t.m_dxfNextCell=s.nextCell;
        t.m_dxfInCellValue=s.inValue;t.m_dxfDataVersionRead=s.dataVersion;t.m_dxfTablePropertiesStarted=s.properties;t.m_dxfUnsupportedData=s.unsupported;
        t.m_dxfStructuredCellValue=s.structuredValue;t.m_dxfValueFields=s.valueFields;
        t.m_dxfAttributesExpected=s.attributesExpected;t.m_dxfAttributesRead=s.attributesRead;t.m_dxfAttributesContentIndex=s.attributesContent;
        t.m_dxfMergeSourceVersion=s.mergeVersion;t.m_dxfMergeCheckedCells=s.mergeChecked;t.m_dxfMergeCurrentFields=s.mergeFields;
        t.m_dxfMergeSourceKnown=s.mergeSourceKnown;t.m_dxfMergeFieldsInvalid=s.mergeInvalid;t.m_dxfMergeFinalized=s.mergeFinalized;
    }
    static auto tableCursor(const DRW_Table& t) noexcept {
        return std::make_tuple(static_cast<unsigned>(t.m_dxfSubclass),t.m_dxfRowsExpected,t.m_dxfColumnsExpected,
            t.m_dxfRowHeightsRead,t.m_dxfColumnWidthsRead,t.m_dxfNextCell,t.m_dxfCurrentCell,t.m_dxfInCellValue,
            t.m_dxfDataVersionRead,t.m_dxfTablePropertiesStarted,t.m_dxfUnsupportedData,t.m_dxfAttributesExpected,
            t.m_dxfAttributesRead,t.m_dxfAttributesContentIndex,t.m_dxfStructuredCellValue,t.m_dxfValueFields,
            t.m_dxfMergeSourceVersion,t.m_dxfMergeCheckedCells,t.m_dxfMergeCurrentFields,t.m_dxfMergeSourceKnown,
            t.m_dxfMergeFieldsInvalid,t.m_dxfMergeFinalized);
    }
};

class DxIfaceTableSourceTestAccess {
public:
    static const auto& legacyIdentity(const dx_data& data){return data.m_tableDxfSource.legacyIdentityObservation;}
    static bool legacyIdentityFailed(const dx_data& data){return data.m_tableDxfSource.legacyIdentityCaptureFailed;}
    static std::size_t legacyIdentityBytes(const dx_data& data){return data.m_tableDxfSource.legacyIdentityBytes;}
    static std::size_t legacyIdentityWork(const dx_data& data){return data.m_tableDxfSource.legacyIdentityWork;}
    static void mutateLegacyIdentity(dx_data& data,unsigned which) {
        auto& s=data.m_tableDxfSource;
        auto& input=const_cast<dx_data::TableDxfSourceCapture::IdentityInput&>(*s.legacyIdentityObservation);
        if(which==0u)++data.importGeneration;
        else if(which==1u)++s.generation;
        else if(which==2u)s.contextFailed=true;
        else if(which==3u)++data.m_entitiesContainerIdentity.value;
        else if(which==4u)input.container=nullptr;
        else if(which==5u)input.generation++;
        else if(which==6u)s.legacyIdentityObservationOwner.reset();
        else if(which==7u)s.legacyIdentitySourceOwner.reset();
        else if(which==8u)const_cast<dx_data::TableDxfSourceCapture::EntitiesReadContext&>(*input.context).codecCodePage="BROKEN";
        else if(which==9u)s.legacyIdentityReadInput=nullptr;
    }
    static auto fullStyleSize(const dx_iface& writer){return std::make_pair(writer.m_dxfFullStyleState.sources.size(),writer.m_dxfFullStyleState.bytes);}
    static void fullStyleLimit(dx_iface& writer,std::size_t records,std::size_t bytes){writer.m_dxfFullStyleState.recordLimit=records;writer.m_dxfFullStyleState.byteLimit=bytes;}
    static bool fullStyleOutput(dx_iface& writer,const dxfRW::DxfObjectsWriteView& view,std::string_view section){return writer.inspectDxfFullStyles(view,section);}
    static bool fullStyleFinalize(const dx_iface& writer){return writer.finalizeDxfFullStyles();}
    static bool prepareFullStyle(dx_iface& writer,dx_data& data){writer.cData=&data;return writer.prepareDxfFullStyles(DRW::AC1027);}
    static bool replayFullStyle(dx_iface& writer,const dxfRW::DxfObjectsWriteView& view,std::string_view section){
        auto rows=writer.m_dxfFullStyleState.sources;auto providers=writer.m_dxfFullStyleState.providers;
        const auto sections=writer.m_dxfFullStyleState.sections;const auto count=writer.m_dxfFullStyleState.observedFields;
        writer.m_dxfFullStyleState.sections&=~(section=="BLOCKS"?1u:2u);writer.m_dxfFullStyleState.observedFields=0u;
        for(auto& row:writer.m_dxfFullStyleState.sources)if(row.blocks==(section=="BLOCKS"))row.inspected=false;
        const bool result=writer.inspectDxfFullStyles(view,section);
        writer.m_dxfFullStyleState.sources=std::move(rows);writer.m_dxfFullStyleState.providers=std::move(providers);
        writer.m_dxfFullStyleState.sections=sections;writer.m_dxfFullStyleState.observedFields=count;return result;
    }
    static bool fullStyleFast(const dx_iface& writer){return writer.m_dxfFullStyleState.sources.empty()&&writer.m_dxfFullStyleState.sections==0u&&writer.dxfW
        &&writer.dxfW->dxfWriteRecordHandleCount(writer.dxfW->remapEntityHandle(0xE801u))==0u;}
    static auto shadeSize(const dx_iface& writer){return std::make_pair(writer.m_dxfShadeConsumers.size(),writer.m_dxfShadeConsumerBytes);}
    static void shadeLimit(dx_iface& writer,std::size_t records,std::size_t bytes){writer.m_dxfShadeConsumerRecordLimit=records;writer.m_dxfShadeConsumerByteLimit=bytes;}
    static bool finalizeShade(const dx_iface& writer){return writer.finalizeDxfShadeConsumers();}
    static bool inactiveShadeOutput(const dx_iface& writer){
        if(!writer.dxfW)return false;
        // The source VIEWPORT must appear once; an inactive shade reference
        // must not cause an additional record under the same source handle.
        const auto count=writer.dxfW->dxfWriteRecordHandleCount(
            writer.dxfW->remapEntityHandle(0xE801u));
        if(count!=1u)std::cerr<<"inactive shade source viewport record count="<<count<<'\n';
        return count==1u;
    }
    static auto presetEditSize(const dx_iface& writer){return std::make_pair(writer.m_dxfRenderPresetSources.size(),writer.m_dxfRenderPresetBytes);}
    static void presetEditLimit(dx_iface& writer,std::size_t records,std::size_t bytes){writer.m_dxfRenderPresetRecordLimit=records;writer.m_dxfRenderPresetByteLimit=bytes;}
    static bool presetEditsUnchanged(const dx_iface& writer){return writer.hasUnchangedDxfRenderPresetSources();}
    static bool preparePresetEdits(dx_iface& writer,dx_data& data,bool binary){
        writer.cData=&data;writer.currentBlock=data.mBlock;
        writer.m_dxfRenderPresetSources.clear();writer.m_dxfRenderPresetBytes=0u;
        return writer.prepareDxfRenderPresetSources(data.sourceVersion,binary);
    }
    static bool presetOutput(dx_iface& writer,const dxfRW::DxfObjectsWriteView& view){return writer.inspectDxfRenderSettingsOutput(view);}
    static std::size_t presetDictionaryBytes(const dx_iface& writer){return writer.m_xrecordWriteSourceBytes;}
    static void presetDictionaryLimit(dx_iface& writer,std::size_t bytes){writer.m_xrecordWriteSourceByteLimit=bytes;}
    static bool presetTypedDirect(dx_iface& writer,dxfRW& codec){
        writer.dxfW=&codec;
        return writer.planDwgProxyEntityObjectIds();
    }
    static bool presetDirect(dx_iface& writer,dx_data& data,dxfRW& codec){
        writer.cData=&data;writer.currentBlock=data.mBlock;writer.dxfW=&codec;
        writer.m_extensionRenderSettingsHandles={0xEA02u};writer.m_extensionDictionaryHandles={0xEE00u,0xEE10u,0xEF00u};
        return writer.captureXrecordWriteSources() && writer.planDwgProxyEntityObjectIds();
    }
    using Ownership=dx_data::TableDxfSourceCapture::DependencyAudit::Ownership;
    using DependencyRow=dx_data::TableDxfSourceCapture::DependencyAudit::Row;
    static std::size_t emittedTables(const dx_iface& writer){return writer.m_emittedTableHandles.size();}
    static std::size_t tableSourceWork(const dx_data& data){return data.m_tableDxfSource.selectionWork;}
    static void markTableEmitted(dx_iface& writer,std::uint32_t handle){writer.m_emittedTableHandles.insert(handle);}
    static void limits(dx_data& data, std::size_t records, std::size_t groups,
                       std::size_t bytes, std::size_t work=4000000u) {
        auto& source=data.m_tableDxfSource;
        source.maxRecords=records; source.maxGroups=groups;
        source.maxBytes=bytes; source.maxWork=work;
    }
    static const DRW_Table& table(const dx_data& data) {return data.m_tableDxfSource.tables.begin()->second.typed;}
    static const DRW_RawDxfObject& rawTable(const dx_data& data) {return data.m_tableDxfSource.tables.begin()->second.raw;}
    static const DRW_TableContentObject& content(const dx_data& data) {return data.m_tableDxfSource.contents.begin()->second;}
    static const DRW_TableGeometry& geometry(const dx_data& data) {return data.m_tableDxfSource.geometries.begin()->second;}
    static const DRW_XRecord& wrapper(const dx_data& data) {return data.m_tableDxfSource.xrecords.begin()->second;}
    static const std::vector<dxfTableContent::Reference>& references(const dx_data& data) {
        return data.m_tableDxfSource.contentReferences.begin()->second;
    }
    static void proofLimit(dx_data& data,std::size_t limit) {data.m_tableDxfSource.maxContentProofWork=limit;}
    static void resourceLimits(dx_data& data,std::size_t records,std::size_t items,std::size_t bytes,std::size_t work) {
        auto& source=data.m_tableDxfSource;
        source.maxResourceRecords=records;source.maxResourceItems=items;
        source.maxResourceBytes=bytes;source.maxBindingWork=work;
    }
    static const DRW_TableEntry* resource(const dx_data& data,std::uint32_t handle) {
        return data.m_tableDxfSource.resources.at(handle).model.get();
    }
    static const auto& mapResource(const dx_data& data,std::uint32_t handle=0xC120u) {
        return data.m_tableDxfSource.resources.at(handle);
    }
    static const auto& resources(const dx_data& data) {return data.m_tableDxfSource.resources;}
    static auto& mutableResource(dx_data& data,std::uint32_t handle) {return data.m_tableDxfSource.resources.at(handle);}
    static auto& blockSource(dx_data& data,std::uint32_t block=0x30u) {return data.m_tableDxfSource.blockSources.at(block);}
    static const auto& blockSources(const dx_data& data) {return data.m_tableDxfSource.blockSources;}
    static const auto& entitiesSources(const dx_data& data) {return data.m_tableDxfSource.entitiesSources;}
    static auto& mutableEntitiesSources(dx_data& data) {return data.m_tableDxfSource.entitiesSources;}
    static const auto& entitiesDeliveries(const dx_data& data) {return data.m_tableDxfSource.entitiesDeliveries;}
    static auto& mutableEntitiesDeliveries(dx_data& data) {return data.m_tableDxfSource.entitiesDeliveries;}
    using EntitiesCompoundProof=dx_data::TableDxfSourceCapture::EntitiesCompoundProof;
    static const auto& entitiesAudits(const dx_data& data) {return data.m_tableDxfSource.entitiesCompoundAudits;}
    static auto& mutableEntitiesAudits(dx_data& data) {return data.m_tableDxfSource.entitiesCompoundAudits;}
    static void entitiesCompoundLimit(dx_data& data,unsigned which,std::size_t n) {
        auto& s=data.m_tableDxfSource;
        if(which==0u)s.maxEntitiesCompoundRecords=n;else if(which==1u)s.maxEntitiesCompoundBytes=n;else s.maxEntitiesCompoundWork=n;
    }
    // Replay only genuine successful-import snapshots, to isolate allocation
    // sites without arming an allocator across unrelated parser/consumer work.
    static void repeatEntitiesAudit(dx_iface& reader,dx_data& data) {
        auto& s=data.m_tableDxfSource;s.entitiesCompoundAudits.clear();s.entitiesCompoundOwners.clear();
        s.entitiesCompoundRecords=s.entitiesCompoundBytes=s.entitiesCompoundWork=0u;s.entitiesCompoundCaptureFailed=false;
        reader.finishEntitiesCompoundAudits(data);
    }
    static const auto& entitiesPending(const dx_data& data) {return data.m_tableDxfSource.entitiesPending;}
    static const auto& layoutInputs(const dx_data& data) {return data.m_tableDxfSource.layoutInputs;}
    static const auto& layoutAudits(const dx_data& data) {return data.m_tableDxfSource.layoutAudits;}
    static const auto& viewUcs(const dx_data& data){return data.m_tableDxfSource.viewUcsAudit;}
    static const auto& viewUcsInputs(const dx_data& data){return data.m_tableDxfSource.viewUcsInputs;}
    static void observeRendering(dx_iface& reader,const DRW_TableEntry* model,const DRW_RawDxfObject* raw){reader.observeRenderingInput(model,raw);}
    static const auto& renderingInputs(const dx_data& data){return data.m_tableDxfSource.renderingInputs;}
    static const auto& renderingPending(const dx_data& data){return data.m_tableDxfSource.renderingPending;}
    static const auto& renderingSources(const dx_data& data){return data.m_tableDxfSource.renderingSourceAudit;}
    static auto& mutableRenderingSources(dx_data& data){return data.m_tableDxfSource.renderingSourceAudit;}
    static void renderingSourceLimit(dx_data& data,bool work,std::size_t value){auto& s=data.m_tableDxfSource;if(work)s.maxRenderingSourceWork=value;else s.maxRenderingSourceBytes=value;}
    static void repeatRenderingSources(dx_iface& reader,dx_data& data){auto& s=data.m_tableDxfSource;s.renderingSourceAudit.reset();s.renderingSourceOwner.reset();
        s.renderingSourceBytes=s.renderingSourceWork=0u;s.renderingSourceFailed=s.renderingSourceLimited=false;reader.finishRenderingSources(data);}
    static void attemptRenderingSources(dx_iface& reader,dx_data& data){reader.finishRenderingSources(data);}
    static void unavailableRenderingReplay(dx_data& data,unsigned which){auto& s=data.m_tableDxfSource;s.renderingReplayFailed=which==1u;s.renderingReplayLimited=which==2u;}
    static void joinRenderingSources(dx_iface& reader,dx_data& data){auto& s=data.m_tableDxfSource;s.tableReferenceAudit.reset();s.tableReferenceOwner.reset();
        s.tableReferenceCaptureFailed=false;reader.finishTableReferences(data);repeatDependencies(reader,data);}
    static auto renderingReplayRow(const dx_data& data){auto row=data.m_tableDxfSource.renderingAudit->rows.begin()->second;
        row.replayedModel.reset();row.replayedState={};row.replayDecoded=row.modeledStateMatched=false;return row;}
    template<class Row>static void replayRendering(dx_iface& reader,dx_data& data,Row& row){reader.replayRenderingInput(data,row);}
    static void resetRenderingReplay(dx_data& data){auto& s=data.m_tableDxfSource;
        s.renderingReplayRecords=s.renderingReplayBytes=s.renderingReplayWork=0u;s.renderingReplayFailed=s.renderingReplayLimited=false;}
    static void repeatRenderingModels(dx_iface& reader,dx_data& data){auto& s=data.m_tableDxfSource;s.renderingAudit.reset();s.renderingAuditOwner.reset();
        s.renderingBytes=s.renderingInputBytes;s.renderingWork=s.renderingInputWork;resetRenderingReplay(data);reader.finishRenderingInputs(data);}
    static void observeViewUcs(dx_iface& reader,const DRW_TableEntry& model){reader.observeViewUcsSource(&model,nullptr);}
    static void viewUcsLimit(dx_data& data,unsigned which,std::size_t value){auto& s=data.m_tableDxfSource;
        if(which==0u)s.maxViewUcsRecords=value;else if(which==1u)s.maxViewUcsGroups=value;else if(which==2u)s.maxViewUcsBytes=value;else s.maxViewUcsWork=value;}
    static std::size_t viewUcsGroups(const dx_data& data){return data.m_tableDxfSource.viewUcsGroups;}
    static void repeatViewUcs(dx_iface& reader,dx_data& data){auto& s=data.m_tableDxfSource;s.viewUcsAudit.reset();s.viewUcsOwner.reset();s.viewUcsCaptureFailed=false;
        s.viewUcsBytes=s.viewUcsInputBytes;s.viewUcsWork=s.viewUcsInputWork;reader.finishViewUcsSources(data);}
    static void substituteViewUcs(dx_data& data,unsigned which,bool alias){auto& s=data.m_tableDxfSource;
        const auto change=[&](auto& p){using P=std::decay_t<decltype(p)>;if(alias)p=P(p.get(),[](const auto*){});else p=std::make_shared<const std::remove_const_t<typename P::element_type>>(*p);};
        if(which==0u)change(s.viewUcsAudit);else change(s.viewUcsInputs.at(0xE701u));}
    static void transplantViewUcs(dx_data& data,const dx_data& other,bool input){auto& s=data.m_tableDxfSource;const auto& o=other.m_tableDxfSource;
        if(input)s.viewUcsInputs.at(0xE701u)=o.viewUcsInputs.at(0xE701u);else s.viewUcsAudit=o.viewUcsAudit;}
    static auto& mutableLayoutAudits(dx_data& data) {return data.m_tableDxfSource.layoutAudits;}
    static void substituteLayoutDependencyInput(dx_data& data,bool alias){auto& p=data.m_tableDxfSource.layoutInputs.at(0xA0u).input;
        if(alias)p=std::decay_t<decltype(p)>(p.get(),[](const auto*){});else p=std::make_shared<const dx_data::TableDxfSourceCapture::LayoutInput>(*p);}
    static const dxfRW* readInput(const dx_data& data) {return data.m_tableDxfSource.entitiesReadInput;}
    static const auto& identityInput(const dx_data& data) {return data.m_tableDxfSource.identityInput;}
    static const auto& identityAudit(const dx_data& data) {return data.m_tableDxfSource.identityAudit;}
    static const auto& structuralInputs(const dx_data& data) {return data.m_tableDxfSource.structuralInputs;}
    static const auto& structuralAudits(const dx_data& data) {return data.m_tableDxfSource.structuralAudits;}
    static const auto& layoutRole(const dx_data& data) {return data.m_tableDxfSource.layoutRoleAudit;}
    static const auto& entitiesRole(const dx_data& data) {return data.m_tableDxfSource.entitiesRoleAudit;}
    static const auto& blockRole(const dx_data& data){return data.m_tableDxfSource.blockRoleAudit;}
    static const auto& tableInputs(const dx_data& data){return data.m_tableDxfSource.tableInputs;}
    static const auto& tableTypedInputs(const dx_data& data){return data.m_tableDxfSource.tableTypedInputs;}
    static const auto& tableBodies(const dx_data& data){return data.m_tableDxfSource.tableBodies;}
    static const auto& tableReferences(const dx_data& data){return data.m_tableDxfSource.tableReferenceAudit;}
    static const auto& dependencies(const dx_data& data){return data.m_tableDxfSource.dependencyAudit;}
    static const auto& plots(const dx_data& data){return data.m_tableDxfSource.plotSourceAudit;}
    static std::size_t plotGroups(const dx_data& data){return data.m_tableDxfSource.plotSourceGroups;}
    static bool adjacentPlotCaptureFailure(const dx_data& data){const auto& s=data.m_tableDxfSource;
        return data.dictionaryDefaultTypedCaptureFailed||data.rawDictionaryDefaultCaptureFailed||data.dictionaryDefaultImport.captureFailed
            ||s.resourceCaptureFailed||s.resourceProofCaptureFailed||s.resourceOriginCaptureFailed;}
    static void plotLimit(dx_data& data,unsigned which,std::size_t n){auto& s=data.m_tableDxfSource;
        if(which==0u)s.maxPlotSourceRecords=n;else if(which==1u)s.maxPlotSourceGroups=n;else if(which==2u)s.maxPlotSourceBytes=n;else s.maxPlotSourceWork=n;}
    static void substitutePlots(dx_data& data,bool alias){auto& p=data.m_tableDxfSource.plotSourceAudit;
        if(alias)p=std::decay_t<decltype(p)>(p.get(),[](const auto*){});else p=std::make_shared<const dx_data::TableDxfSourceCapture::PlotSourceAudit>(*p);}
    static void transplantPlots(dx_data& data,const dx_data& other){data.m_tableDxfSource.plotSourceAudit=other.m_tableDxfSource.plotSourceAudit;}
    template<class P> static void restorePlots(dx_data& data,const P& saved){data.m_tableDxfSource.plotSourceAudit=saved;}
    static const auto& plotInputs(const dx_data& data){return data.m_tableDxfSource.plotSourceInputs;}
    static void substitutePlotInput(dx_data& data,std::uint32_t id,bool alias){auto& p=data.m_tableDxfSource.plotSourceInputs.at(id);
        if(alias)p=std::decay_t<decltype(p)>(p.get(),[](const auto*){});else p=std::make_shared<const dx_data::TableDxfSourceCapture::PlotSourceInput>(*p);}
    template<class P> static void restorePlotInput(dx_data& data,std::uint32_t id,const P& saved){data.m_tableDxfSource.plotSourceInputs.at(id)=saved;}
    static void dependencyLimit(dx_data& data,unsigned which,std::size_t n){auto& s=data.m_tableDxfSource;if(which==0u)s.maxDependencyRows=n;else if(which==1u)s.maxDependencyBytes=n;else s.maxDependencyWork=n;}
    static void repeatDependencies(dx_iface& reader,dx_data& data){auto& s=data.m_tableDxfSource;s.dependencyAudit.reset();s.dependencyOwner.reset();s.dependencyBytes=s.dependencyWork=s.dependencyRowsReserved=0u;s.dependencyCaptureFailed=false;reader.finishDependencies(data);}
    template<class N> static const auto& dependencyGroups(const N& n){if(n.resource)return n.resource->input->raw->groups;if(n.structural)return n.structural->input->raw->groups;if(n.plot)return n.plot->input->raw->groups;if(n.layout)return n.layout->input->raw->groups;if(n.viewUcs)return n.viewUcs->input->raw->groups;
        if(n.entities){const auto& row=n.entities->rows.at(n.entityRow);return n.entities->scopes.at(row.section)->physical->records.at(row.record).groups;}
        if(n.blocks){const auto& row=n.blocks->rows.at(n.entityRow);const auto& scope=n.blocks->scopes.at(row.scope);
            if(row.endpoint)return (row.physical==scope.first?scope.origin->beginRaw:scope.origin->endRaw)->groups;
            return scope.origin->children->records.at(row.physical-scope.first-1u).groups;}
        const auto& t=*n.table;return t.source->inBlock?t.source->blockPhysical->records.at(t.first+n.tableRecord).groups:t.entitiesPhysical->records.at(t.first+n.tableRecord).groups;}
    static void substituteDependencies(dx_data& data,bool alias){auto& p=data.m_tableDxfSource.dependencyAudit;if(alias)p=std::decay_t<decltype(p)>(p.get(),[](const auto*){});else p=std::make_shared<const dx_data::TableDxfSourceCapture::DependencyAudit>(*p);}
    static void transplantDependencies(dx_data& data,const dx_data& other){data.m_tableDxfSource.dependencyAudit=other.m_tableDxfSource.dependencyAudit;}
    static void clearAdvisoryNames(dx_data& data){data.m_tableDxfSource.resourceNames.clear();}
    static const auto& resourceOrigins(const dx_data& data){return data.m_tableDxfSource.resourceOriginAudits;}
    static const auto& resourceOriginInputs(const dx_data& data){return data.m_tableDxfSource.resourceOriginInputs;}
    static bool resourcePendingEmpty(const dx_data& data){return data.m_tableDxfSource.resourceOriginPending.empty();}
    static void resourceOriginLimit(dx_data& data,unsigned which,std::size_t n) {
        auto& s=data.m_tableDxfSource;if(which==0u)s.maxResourceOriginRecords=n;else if(which==1u)s.maxResourceOriginBytes=n;else s.maxResourceOriginWork=n;
    }
    static void repeatResourceOrigins(dx_iface& reader,dx_data& data) {
        auto& s=data.m_tableDxfSource;s.resourceOriginAudits.clear();s.resourceOriginAuditOwners.clear();s.resourceOriginCaptureFailed=false;reader.finishResourceOrigins(data);
    }
    static void substituteResourceOrigin(dx_data& data,unsigned which,bool alias) {
        auto& s=data.m_tableDxfSource;const auto id=s.resourceOriginInputs.begin()->first;
        if(which==0u){auto& p=s.resourceOriginInputs.at(id);if(alias)p=std::decay_t<decltype(p)>(p.get(),[](const auto*){});else p=std::make_shared<std::decay_t<decltype(*p)>>(*p);}
        else {auto& p=s.resourceOriginAudits.at(id);if(alias)p=std::decay_t<decltype(p)>(p.get(),[](const auto*){});else p=std::make_shared<std::decay_t<decltype(*p)>>(*p);}
    }
    static void transplantResourceOrigins(dx_data& data,const dx_data& other) {
        data.m_tableDxfSource.resourceOriginInputs=other.m_tableDxfSource.resourceOriginInputs;
        data.m_tableDxfSource.resourceOriginInputOwners=other.m_tableDxfSource.resourceOriginInputOwners;
    }
    static void repeatTableReferences(dx_iface& reader,dx_data& data) {
        auto& s=data.m_tableDxfSource;s.tableReferenceAudit.reset();s.tableReferenceOwner.reset();s.tableReferenceBytes=s.tableReferenceWork=0u;s.tableReferenceCaptureFailed=false;
        reader.finishTableReferences(data);
    }
    static void tableReferenceLimit(dx_data& data,unsigned which,std::size_t n) {
        auto& s=data.m_tableDxfSource;if(which==0u)s.maxTableReferenceRows=n;else if(which==1u)s.maxTableReferenceBytes=n;else s.maxTableReferenceWork=n;
    }
    static void substituteTableReferences(dx_data& data,bool alias) {
        auto& p=data.m_tableDxfSource.tableReferenceAudit;
        if(alias)p=std::decay_t<decltype(p)>(p.get(),[](const auto*){});
        else p=std::make_shared<const dx_data::TableDxfSourceCapture::TableReferenceAudit>(*p);
    }
    static void transplantTableReferences(dx_data& data,const dx_data& other){data.m_tableDxfSource.tableReferenceAudit=other.m_tableDxfSource.tableReferenceAudit;}
    static void removeTableBody(dx_data& data){data.m_tableDxfSource.tableBodies.erase(0x501u);}
    static bool sameTableBody(const DRW_Table& a,const DRW_Table& b){return dx_iface::sameTableBodyModel(a,b,DRW::AC1032);}
    static void tableBodyLimit(dx_data& data,unsigned which,std::size_t n) {
        auto& s=data.m_tableDxfSource;if(which==0u)s.maxTableBodyRecords=n;else if(which==1u)s.maxTableBodyBytes=n;else s.maxTableBodyWork=n;
    }
    static void substituteTableBody(dx_data& data,bool alias) {
        auto& p=data.m_tableDxfSource.tableBodies.at(0x501u);
        if(alias)p=decltype(data.m_tableDxfSource.tableBodies)::mapped_type(p.get(),[](const auto*){});
        else p=std::make_shared<const dx_data::TableDxfSourceCapture::TableBody>(*p);
    }
    static void rebuildTableBodies(dx_iface& reader,dx_data& data) {
        auto& s=data.m_tableDxfSource;s.tableBodies.clear();s.tableBodyOwners.clear();s.tableBodyRecords=s.tableBodyBytes=s.tableBodyWork=0u;s.tableBodyCaptureFailed=false;
        reader.finishTableBodies(data);
    }
    static bool tablePendingEmpty(const dx_data& data){return data.m_tableDxfSource.tablePendingInputs.empty();}
    static void tableInputLimit(dx_data& data,unsigned which,std::size_t n) {
        auto& s=data.m_tableDxfSource;if(which==0u)s.maxTableInputRecords=n;else if(which==1u)s.maxTableInputBytes=n;else s.maxTableInputWork=n;
    }
    static void substituteTableInput(dx_data& data,bool typed,bool alias) {
        auto& s=data.m_tableDxfSource;auto& p=(typed?s.tableTypedInputs:s.tableInputs).at(0x501u);
        if(alias)p=decltype(s.tableInputs)::mapped_type(p.get(),[](const auto*){});
        else p=std::make_shared<const dx_data::TableDxfSourceCapture::TableInput>(*p);
    }
    static void transplantTableInput(dx_data& to,const dx_data& from){to.m_tableDxfSource.tableInputs=from.m_tableDxfSource.tableInputs;to.m_tableDxfSource.tableInputOwners=from.m_tableDxfSource.tableInputOwners;}
    static void substituteTableContext(dx_data& data,bool blocks,bool alias) {
        auto& s=data.m_tableDxfSource;auto& p=blocks?s.blockSources.at(0xF6u).context:s.entitiesDeliveries.front().context;
        using T=typename std::decay_t<decltype(p)>::element_type;
        if(alias)p=std::shared_ptr<T>(p.get(),[](const auto*){});else p=std::make_shared<T>(*p);
    }
    static std::array<std::size_t,3> attdefBodyUsage(const dx_data& data,bool blocks) {
        const auto& s=data.m_tableDxfSource;return blocks?std::array<std::size_t,3>{s.compoundBodyRecords,s.compoundBodyBytes,s.compoundBodyWork}
            :std::array<std::size_t,3>{s.entitiesCompoundRecords,s.entitiesCompoundBytes,s.entitiesCompoundWork};
    }
    static void attdefBodyLimit(dx_data& data,bool blocks,unsigned which,std::size_t n) {
        if(!blocks){entitiesCompoundLimit(data,which,n);return;}auto& s=data.m_tableDxfSource;
        if(which==0u)s.maxCompoundBodyRecords=n;else if(which==1u)s.maxCompoundBodyBytes=n;else s.maxCompoundBodyWork=n;
    }
    static void substituteAttdef(dx_data& data,std::uint32_t id,unsigned which,bool alias) {
        auto& r=data.m_tableDxfSource.resources.at(id);
        const auto change=[&](auto& p){using T=typename std::decay_t<decltype(p)>::element_type;
            if(alias)p=std::shared_ptr<T>(p.get(),[](const auto*){});else p=std::make_shared<T>(*p);};
        if(which==0u)change(r.attdefModel);
        if(which==1u)change(r.raw);
        if(which==2u)change(r.attdefReadContext);
        if(which==3u)change(r.attdefOrigin);
    }
    using BlockRoleReason=dx_data::TableDxfSourceCapture::BlockRoleAudit::Reason;
    static void blockRoleLimit(dx_data& data,bool work,std::size_t n){if(work)data.m_tableDxfSource.maxBlockRoleWork=n;else data.m_tableDxfSource.maxBlockRoleBytes=n;}
    static void repeatBlockRole(dx_iface& reader,dx_data& data){auto& s=data.m_tableDxfSource;s.blockRoleAudit.reset();s.blockRoleOwner.reset();s.blockRoleBytes=s.blockRoleWork=0u;s.blockRoleCaptureFailed=false;reader.finishBlockRoleAudit(data);}
    static void substituteBlockRole(dx_data& data,unsigned kind,bool alias){auto& s=data.m_tableDxfSource;
        const auto change=[&](auto& p){using T=typename std::decay_t<decltype(p)>::element_type;if(alias)p=std::shared_ptr<T>(p.get(),[](const auto*){});else p=std::make_shared<T>(*p);};
        if(kind==0u)change(s.blockRoleAudit);
        if(kind==1u)change(s.blockOriginAudits.at(0xF4u));
        if(kind==2u)change(s.blockSources.at(0xF4u).membership);
        if(kind==3u)change(s.blockSources.at(0xF4u).compoundBodies.begin()->second);
    }
    static void transplantBlockRole(dx_data& to,const dx_data& from){to.m_tableDxfSource.blockRoleAudit=from.m_tableDxfSource.blockRoleAudit;}
    using EntitiesRoleReason=dx_data::TableDxfSourceCapture::EntitiesRoleAudit::Reason;
    static void entitiesRoleLimit(dx_data& data,bool work,std::size_t n) {
        if(work)data.m_tableDxfSource.maxEntitiesRoleWork=n;else data.m_tableDxfSource.maxEntitiesRoleBytes=n;
    }
    static void repeatEntitiesRole(dx_iface& reader,dx_data& data) {
        auto& s=data.m_tableDxfSource;s.entitiesRoleAudit.reset();s.entitiesRoleOwner.reset();s.entitiesRoleBytes=s.entitiesRoleWork=0u;s.entitiesRoleCaptureFailed=false;
        reader.finishEntitiesRoleAudit(data);
    }
    static void substituteEntitiesRole(dx_data& data,bool alias) {
        auto& p=data.m_tableDxfSource.entitiesRoleAudit;
        if(alias)p=std::shared_ptr<const dx_data::TableDxfSourceCapture::EntitiesRoleAudit>(p.get(),[](const auto*){});
        else p=std::make_shared<const dx_data::TableDxfSourceCapture::EntitiesRoleAudit>(*p);
    }
    static void substituteEntitiesRoleBody(dx_data& data,bool alias) {
        auto& p=data.m_tableDxfSource.entitiesCompoundAudits.front();
        if(alias)p=std::shared_ptr<const dx_data::TableDxfSourceCapture::EntitiesCompoundAudit>(p.get(),[](const auto*){});
        else p=std::make_shared<const dx_data::TableDxfSourceCapture::EntitiesCompoundAudit>(*p);
    }
    static void layoutRoleLimit(dx_data& data,bool work,std::size_t n) {
        if(work)data.m_tableDxfSource.maxLayoutRoleWork=n;else data.m_tableDxfSource.maxLayoutRoleBytes=n;
    }
    static void repeatLayoutRole(dx_iface& reader,dx_data& data) {
        auto& s=data.m_tableDxfSource;s.layoutRoleAudit.reset();s.layoutRoleOwner.reset();s.layoutRoleBytes=s.layoutRoleWork=0u;s.layoutRoleCaptureFailed=false;
        reader.finishLayoutRoleAudit(data);
    }
    static void substituteLayoutRole(dx_data& data,bool alias) {
        auto& p=data.m_tableDxfSource.layoutRoleAudit;
        if(alias)p=std::shared_ptr<const dx_data::TableDxfSourceCapture::LayoutRoleAudit>(p.get(),[](const auto*){});
        else p=std::make_shared<const dx_data::TableDxfSourceCapture::LayoutRoleAudit>(*p);
    }
    static void structuralLimit(dx_data& data,unsigned which,std::size_t n) {
        auto& s=data.m_tableDxfSource;if(which==0u)s.maxStructuralRecords=n;else if(which==1u)s.maxStructuralBytes=n;else s.maxStructuralWork=n;
    }
    static void repeatStructuralAudit(dx_iface& reader,dx_data& data) {
        auto& s=data.m_tableDxfSource;s.structuralAudits.clear();s.structuralAuditOwners.clear();s.structuralCaptureFailed=false;
        reader.finishStructuralSourceAudits(data);
    }
    static void substituteStructural(dx_data& data,unsigned which) {
        auto& s=data.m_tableDxfSource;const auto h=s.structuralInputs.begin()->first;
        if(which==0u)s.structuralInputs.at(h)=std::make_shared<const dx_data::TableDxfSourceCapture::StructuralInput>(*s.structuralInputs.at(h));
        if(which==1u)s.structuralAudits.at(h)=std::make_shared<const dx_data::TableDxfSourceCapture::StructuralAudit>(*s.structuralAudits.at(h));
        if(which==2u) {auto& p=s.structuralInputs.at(h);p=std::shared_ptr<const dx_data::TableDxfSourceCapture::StructuralInput>(p.get(),[](const auto*){});}
        if(which==3u) {auto& p=s.structuralAudits.at(h);p=std::shared_ptr<const dx_data::TableDxfSourceCapture::StructuralAudit>(p.get(),[](const auto*){});}
    }
    static void identityLimit(dx_data& data,bool work,std::size_t n) {
        if(work)data.m_tableDxfSource.maxIdentityWork=n;else data.m_tableDxfSource.maxIdentityBytes=n;
    }
    static void repeatIdentityAudit(dx_iface& reader,dx_data& data) {
        auto& s=data.m_tableDxfSource;s.identityAudit.reset();s.identityAuditOwner.reset();s.identityCaptureFailed=false;
        reader.finishIdentitySourceAudit(data);
    }
    static void substituteIdentity(dx_data& data,unsigned which) {
        auto& s=data.m_tableDxfSource;
        if(which==0u)s.identityInput=std::make_shared<const dx_data::TableDxfSourceCapture::IdentityInput>(*s.identityInput);
        else if(which==1u)s.identityAudit=std::make_shared<const dx_data::TableDxfSourceCapture::IdentityAudit>(*s.identityAudit);
        else if(which==2u)s.identityInput=decltype(s.identityInput)(s.identityInput.get(),[](const auto*){});
        else s.identityAudit=decltype(s.identityAudit)(s.identityAudit.get(),[](const auto*){});
    }
    static void layoutLimits(dx_data& data,unsigned which,std::size_t n) {
        auto& s=data.m_tableDxfSource;
        if(which==0u)s.maxLayoutRecords=n;else if(which==1u)s.maxLayoutGroups=n;else if(which==2u)s.maxLayoutBytes=n;else s.maxLayoutWork=n;
    }
    static std::array<std::size_t,2> layoutAllowance(const dx_data& data) {return {data.m_tableDxfSource.layoutBytes,data.m_tableDxfSource.layoutWork};}
    static void repeatLayoutAudit(dx_iface& reader,dx_data& data,const std::array<std::size_t,2>& before) {
        auto& s=data.m_tableDxfSource;s.layoutAudits.clear();s.layoutAuditOwners.clear();s.layoutBytes=before[0];s.layoutWork=before[1];s.layoutCaptureFailed=false;
        reader.finishLayoutSourceAudits(data);
    }
    static bool entitiesDeliveryFailed(const dx_data& data) {return data.m_tableDxfSource.entitiesDeliveryCaptureFailed;}
    static std::uint64_t entitiesContainerId(const dx_data& data) {return data.m_entitiesContainerIdentity.value;}
    static bool entitiesIdentityCopyIsIndependent(const dx_data& data) {
        auto copy=data.m_entitiesContainerIdentity;const auto before=copy.value;copy=data.m_entitiesContainerIdentity;
        return before!=data.m_entitiesContainerIdentity.value&&copy.value==before;
    }
    static void entitiesDeliveryLimit(dx_data& data,unsigned which,std::size_t n) {
        auto& s=data.m_tableDxfSource;
        if(which==0u)s.maxEntitiesDeliveryScopes=n;else if(which==1u)s.maxEntitiesDeliveryDispatches=n;
        else if(which==2u)s.maxEntitiesDeliveryEvents=n;else if(which==3u)s.maxEntitiesDeliveryBytes=n;else s.maxEntitiesDeliveryWork=n;
    }
    static void entitiesLimit(dx_data& data,unsigned which,std::size_t n) {
        auto& s=data.m_tableDxfSource;
        if(which==0u)s.maxEntitiesSections=n;else if(which==1u)s.maxEntitiesRecords=n;
        else if(which==2u)s.maxEntitiesGroups=n;else if(which==3u)s.maxEntitiesBytes=n;else s.maxEntitiesWork=n;
    }
    static void blockBindingLimit(dx_data& data,std::size_t bytes) {data.m_tableDxfSource.maxBlockBindingBytes=bytes;}
    static void blockEndpointWorkLimit(dx_data& data,std::size_t work) {data.m_tableDxfSource.maxBlockSourceWork=work;}
    static bool blockEndpointWorkRefused(const dx_data& data) {
        const auto& s=data.m_tableDxfSource;
        return s.blockSourceCaptureFailed&&s.blockSourceWork>0u&&s.blockSourceWork<=s.maxBlockSourceWork;
    }
    static void copyBindingContext(dx_data& target,const dx_data& source) {
        target.m_tableDxfSource=source.m_tableDxfSource;target.importGeneration=source.importGeneration;
        target.sourceVersion=source.sourceVersion;target.sourceFormat=source.sourceFormat;target.dxfReadOutcome=source.dxfReadOutcome;
    }
    static auto inspectBlock(const dx_data& data,std::uint32_t record=0xB100u,std::uint32_t block=0x30u) {
        dx_iface::TableContentBindingReport report;report.state=dx_iface::inspectTableBlockSource(data,record,block,report);return report;
    }
    static bool provisionalAttdefs(const dx_data& data) {
        for(const auto handle:{0xD001u,0xD002u}) {
            const auto found=data.m_tableDxfSource.resources.find(handle);
            if(found==data.m_tableDxfSource.resources.end())return false;
            const auto& row=found->second;
            if(row.family!=dx_tableResourceFamily::AttributeDefinition||!row.raw||!row.attdefModel
                ||!row.attdefPairMatched||!row.attdefFieldsMatched||row.rawTypedMatched)return false;
        }
        return true;
    }
    static void resourceProofLimits(dx_data& data,std::size_t records,std::size_t groups,std::size_t bytes,std::size_t work) {
        auto& s=data.m_tableDxfSource;s.maxResourceProofRecords=records;s.maxResourceProofGroups=groups;
        s.maxResourceProofBytes=bytes;s.maxResourceProofWork=work;
    }
};

namespace {
struct Tag {int code; std::string value;};
using Tags=std::vector<Tag>;
using libdxfrw_test::reserveTestScratch;
struct Probe final : dx_iface {
    std::vector<DRW_TableContentObject> content;
    std::vector<DRW_RawDxfObject> raw;
    unsigned unknown=0u;
    unsigned tableSources=0u, tableCallbacks=0u;
    unsigned mapCallbacks=0u, rawMapCallbacks=0u;
    bool optIn=true, forceOptIn=false, throwOnTable=false, mutateTable=false, paddedRaw=false;
    std::size_t largestTableSourceString=0u;
    std::function<void(DRW_TableContentObject&)> alterContent;
    std::function<void(DRW_RawDxfObject&)> alterContentRaw;
    std::function<void(DRW_CellStyleMap&)> alterMap;
    std::function<void(DRW_RawDxfObject&)> alterMapRaw;
    bool skipMapRaw=false,duplicateMapRaw=false;
    std::function<void(DRW_TableStyle&)> alterStyle;
    std::function<void(DRW_RawDxfObject&)> alterStyleRaw;
    bool skipStyleRaw=false,duplicateStyleRaw=false;
    bool keepMutableAliases=false;
    bool duplicateStyleCallback=false;
    bool symbolOptIn=true, forceSymbols=false, observeSymbols=false;
    bool skipSymbolRaw=false, duplicateSymbolRaw=false, throwSymbolRaw=false;
    std::uint32_t skipSymbolTypedHandle=0u;
    std::function<void(DRW_RawDxfObject&)> alterSymbolRaw;
    std::function<void(DRW_Textstyle&)> alterTextStyle;
    std::function<void(DRW_LType&)> alterLType;
    std::function<void(DRW_Field&)> alterField;
    std::function<void(DRW_DataLink&)> alterDataLink;
    std::function<void(DRW_RawDxfObject&)> alterAuxRaw;
    std::uint32_t skipAuxRaw=0u,duplicateAuxRaw=0u,skipAuxTyped=0u,duplicateAuxTyped=0u;
    std::uint32_t throwAuxTyped=0u;
    unsigned fieldCallbacks=0u,dataLinkCallbacks=0u;
    std::function<void(DRW_Dictionary&)> alterDictionary;
    std::function<void(DRW_XRecord&)> alterXRecord;
    std::function<void(DRW_RawDxfObject&)> alterSpineRaw;
    std::uint32_t skipSpineRaw=0u,duplicateSpineRaw=0u,skipSpineTyped=0u,duplicateSpineTyped=0u;
    bool rootOptIn=true,throwRootSource=false,wrongSpineThenOriginal=false;
    long rootSourceAllocation=-1;
    unsigned rootSources=0u;
    bool blockSourceOptIn=true,forceBlockSources=false,throwBlockSource=false,disableBlockSourceInCallback=false;
    std::uint32_t skipBlockSource=0u,duplicateBlockSource=0u,skipBlockTyped=0u,duplicateBlockTyped=0u;
    long blockSourceAllocation=-1,blockTypedAllocation=-1;
    std::function<void(DRW_RawDxfObject&)> alterBlockSource;
    std::function<void(DRW_Block_Record&)> alterBlockRecord;
    std::function<void(DRW_Polyline&)> alterPolyline;
    std::function<void(DRW_Insert&)> alterInsert;
    bool definitionOptIn=true,childrenOptIn=true,deliveryOptIn=true,prematureBound=false,inspectDuringChild=false;
    int throwChild=-1;
    unsigned blockSources=0u,blockTyped=0u;
    std::vector<std::string> blockEvents;
    std::vector<std::string> symbolEvents;
    std::shared_ptr<DRW_TableContentDxfMetadata> mutableAlias;
    std::shared_ptr<DRW_TableStyleContentFormat> mutableFormatAlias;
    void clear() { content.clear(); raw.clear(); symbolEvents.clear(); unknown=0u; }
    void addTableContent(const DRW_TableContentObject& value) override {
        auto copy=value;
        if (alterContent || keepMutableAliases) {
            auto metadata=std::make_shared<DRW_TableContentDxfMetadata>(*value.m_dxfMetadata);
            for (auto& row:metadata->m_rows) for (auto& cell:row.m_cells) for (auto& format:cell.m_contentFormats)
                if (format) {
                    auto mutableFormat=std::make_shared<DRW_TableStyleContentFormat>(*format);
                    if (keepMutableAliases) mutableFormatAlias=mutableFormat;
                    format=std::move(mutableFormat);
                }
            if (keepMutableAliases) mutableAlias=metadata;
            copy.m_dxfMetadata=std::move(metadata);
            if (alterContent) alterContent(copy);
        }
        content.push_back(copy); dx_iface::addTableContent(copy);
    }
    void addRawDxfObject(const DRW_RawDxfObject& value) override {
        if(value.name=="DICTIONARY"||value.name=="XRECORD") {
            if(value.handle==skipSpineRaw)return;
            if(wrongSpineThenOriginal){auto wrong=value;wrong.name="UNRECOGNIZED_RESOURCE";dx_iface::addRawDxfObject(wrong);}
            if(alterSpineRaw){auto copy=value;alterSpineRaw(copy);dx_iface::addRawDxfObject(copy);}else dx_iface::addRawDxfObject(value);
            if(value.handle==duplicateSpineRaw)dx_iface::addRawDxfObject(value);
            return;
        }
        if(value.name=="FIELD"||value.name=="ACDBFIELD"||value.name=="ACAD_FIELD"||value.name=="DATALINK") {
            if(skipAuxRaw&&value.handle==skipAuxRaw)return;
            if(alterAuxRaw){auto copy=value;alterAuxRaw(copy);dx_iface::addRawDxfObject(copy);}
            else dx_iface::addRawDxfObject(value);
            if(duplicateAuxRaw&&value.handle==duplicateAuxRaw)dx_iface::addRawDxfObject(value);
            return;
        }
        if(value.name=="TABLESTYLE") {
            if(skipStyleRaw)return;
            if(alterStyleRaw){auto copy=value;alterStyleRaw(copy);dx_iface::addRawDxfObject(copy);if(duplicateStyleRaw)dx_iface::addRawDxfObject(value);return;}
            if(duplicateStyleRaw)dx_iface::addRawDxfObject(value);
        }
        if (value.name=="CELLSTYLEMAP") ++rawMapCallbacks;
        if (value.name=="CELLSTYLEMAP") {
            if (skipMapRaw) return;
            if (alterMapRaw) {auto copy=value;alterMapRaw(copy);dx_iface::addRawDxfObject(copy);if(duplicateMapRaw)dx_iface::addRawDxfObject(value);return;}
            if (duplicateMapRaw) dx_iface::addRawDxfObject(value);
        }
        if ((value.name=="TABLECONTENT" || value.name=="aCdBtAbLeCoNtEnT") && alterContentRaw) {
            auto copy=value; alterContentRaw(copy); raw.push_back(copy); dx_iface::addRawDxfObject(copy); return;
        }
        if (value.name=="TABLECONTENT" || value.name=="aCdBtAbLeCoNtEnT") raw.push_back(value);
        dx_iface::addRawDxfObject(value);
    }
    void addCellStyleMap(const DRW_CellStyleMap& value) override {
        ++mapCallbacks;
        if(alterMap){auto copy=value;alterMap(copy);dx_iface::addCellStyleMap(copy);}
        else dx_iface::addCellStyleMap(value);
    }
    void addTableStyle(const DRW_TableStyle& value) override {
        if(alterStyle){auto copy=value;alterStyle(copy);dx_iface::addTableStyle(copy);}
        else dx_iface::addTableStyle(value);
    }
    void addUnmodeledDxfObject(const DRW_RawDxfObject& value) override {
        ++unknown; dx_iface::addUnmodeledDxfObject(value);
    }
    bool wantsDxfTableSource() const override {return optIn && (forceOptIn || dx_iface::wantsDxfTableSource());}
    void addDxfTableSource(const DRW_Table& table,const DRW_RawDxfObject& source) override {
        ++tableSources;
        for (const auto& group:source.groups) if (group.type()==DRW_Variant::STRING && group.content.s)
            largestTableSourceString=std::max(largestTableSourceString,group.content.s->size());
        if (paddedRaw) {
            auto padded=source;
            padded.groups.emplace_back(1,std::string("x\0",2u)+std::string(128u*1024u,'q'));
            padded.rawValues.emplace_back("x");
            dx_iface::addDxfTableSource(table,padded);
        } else dx_iface::addDxfTableSource(table,source);
        if (throwOnTable) throw std::runtime_error("injected source callback failure");
    }
    void addTable(const DRW_Table& table) override {
        ++tableCallbacks;
        if (mutateTable) const_cast<DRW_Table&>(table).name="mutated-after-source-capture";
        dx_iface::addTable(table);
    }
    void addTextStyle(const DRW_Textstyle& style) override {
        if(style.handle==skipSymbolTypedHandle && skipSymbolTypedHandle!=0u)return;
        if(observeSymbols)symbolEvents.push_back("typed:STYLE");
        if(alterTextStyle){auto copy=style;alterTextStyle(copy);dx_iface::addTextStyle(copy);}
        else dx_iface::addTextStyle(style);
        if (duplicateStyleCallback) dx_iface::addTextStyle(style);
    }
    void addLType(const DRW_LType& value) override {
        if(value.handle==skipSymbolTypedHandle && skipSymbolTypedHandle!=0u)return;
        if(observeSymbols)symbolEvents.push_back("typed:LTYPE");
        if(alterLType){auto copy=value;alterLType(copy);dx_iface::addLType(copy);}
        else dx_iface::addLType(value);
    }
    void addField(const DRW_Field& value) override {
        ++fieldCallbacks;if(skipAuxTyped&&value.handle==skipAuxTyped)return;
        if(alterField){auto copy=value;alterField(copy);dx_iface::addField(copy);}else dx_iface::addField(value);
        if(duplicateAuxTyped&&value.handle==duplicateAuxTyped)dx_iface::addField(value);
        if(throwAuxTyped&&value.handle==throwAuxTyped)throw std::runtime_error("injected FIELD callback exception");
    }
    void addDataLink(const DRW_DataLink& value) override {
        ++dataLinkCallbacks;if(skipAuxTyped&&value.handle==skipAuxTyped)return;
        if(alterDataLink){auto copy=value;alterDataLink(copy);dx_iface::addDataLink(copy);}else dx_iface::addDataLink(value);
        if(duplicateAuxTyped&&value.handle==duplicateAuxTyped)dx_iface::addDataLink(value);
        if(throwAuxTyped&&value.handle==throwAuxTyped)throw std::runtime_error("injected DATALINK callback exception");
    }
    bool wantsDxfSymbolSource() const override {
        return symbolOptIn && (forceSymbols || dx_iface::wantsDxfSymbolSource());
    }
    bool wantsDxfRootDictionarySource() const override {return rootOptIn&&dx_iface::wantsDxfRootDictionarySource();}
    bool wantsDxfBlockRecordSource() const override {return blockSourceOptIn&&(forceBlockSources||dx_iface::wantsDxfBlockRecordSource());}
    void addDxfBlockRecordSource(const DRW_Block_Record& row,const DRW_RawDxfObject& raw) override {
        ++blockSources;blockEvents.push_back("source:"+std::to_string(row.handle));
        if(disableBlockSourceInCallback)blockSourceOptIn=false;
        if(row.handle==skipBlockSource)return;
        if(alterBlockSource){auto copy=raw;alterBlockSource(copy);dx_iface::addDxfBlockRecordSource(row,copy);}
        else {SymbolAllocationFailure failure(blockSourceAllocation);dx_iface::addDxfBlockRecordSource(row,raw);}
        if(row.handle==duplicateBlockSource)dx_iface::addDxfBlockRecordSource(row,raw);
        if(throwBlockSource)throw std::runtime_error("injected BLOCK_RECORD source failure");
    }
    void addBlockRecord(const DRW_Block_Record& row) override {
        ++blockTyped;blockEvents.push_back("typed:"+std::to_string(row.handle));
        if(row.handle==skipBlockTyped)return;
        if(alterBlockRecord){auto copy=row;alterBlockRecord(copy);dx_iface::addBlockRecord(copy);}
        else {SymbolAllocationFailure failure(blockTypedAllocation);dx_iface::addBlockRecord(row);}
        if(row.handle==duplicateBlockTyped)dx_iface::addBlockRecord(row);
    }
    bool wantsDxfBlockSource() const override {return definitionOptIn&&dx_iface::wantsDxfBlockSource();}
    bool wantsDxfBlockChildrenSource() const override {return childrenOptIn&&dx_iface::wantsDxfBlockChildrenSource();}
    bool wantsDxfBlockDeliverySource() const override {return deliveryOptIn&&dx_iface::wantsDxfBlockDeliverySource();}
    void addPolyline(const DRW_Polyline& value) override {
        if(alterPolyline){auto copy=value;alterPolyline(copy);dx_iface::addPolyline(copy);}else dx_iface::addPolyline(value);
        if(inspectDuringChild&&dx_iface::tableContentBindingReport(*cData).state==dx_iface::TableBindingState::Bound)prematureBound=true;
        if(throwChild==0)throw std::runtime_error("block polyline callback fault");
    }
    void addInsert(const DRW_Insert& value) override {
        if(alterInsert){auto copy=value;alterInsert(copy);dx_iface::addInsert(copy);}else dx_iface::addInsert(value);
        if(inspectDuringChild&&dx_iface::tableContentBindingReport(*cData).state==dx_iface::TableBindingState::Bound)prematureBound=true;
        if(throwChild==1)throw std::runtime_error("block insert callback fault");
    }
    void addDxfRootDictionarySource(const DRW_Dictionary& row,const DRW_RawDxfObject& raw) override {
        ++rootSources;
        if(throwRootSource)throw std::runtime_error("injected root source failure");
        if(raw.handle==skipSpineRaw)return;
        if(alterSpineRaw){auto copy=raw;alterSpineRaw(copy);dx_iface::addDxfRootDictionarySource(row,copy);}
        else {SymbolAllocationFailure failure(rootSourceAllocation);dx_iface::addDxfRootDictionarySource(row,raw);}
        if(raw.handle==duplicateSpineRaw)dx_iface::addDxfRootDictionarySource(row,raw);
    }
    void dictionary(const DRW_Dictionary& row,bool root) {
        if(row.handle==skipSpineTyped)return;
        auto copy=row;if(alterDictionary)alterDictionary(copy);
        if(root)dx_iface::addNamedObjectDictionary(copy);else dx_iface::addDictionary(copy);
        if(row.handle==duplicateSpineTyped) {
            if(root)dx_iface::addNamedObjectDictionary(copy);else dx_iface::addDictionary(copy);
        }
    }
    void addNamedObjectDictionary(const DRW_Dictionary& row) override {dictionary(row,true);}
    void addDictionary(const DRW_Dictionary& row) override {dictionary(row,false);}
    void addXRecord(const DRW_XRecord& row) override {
        if(row.handle==skipSpineTyped)return;
        auto copy=row;if(alterXRecord)alterXRecord(copy);dx_iface::addXRecord(copy);
        if(row.handle==duplicateSpineTyped)dx_iface::addXRecord(copy);
    }
    void addDxfSymbolSource(const DRW_TableEntry& row,const DRW_RawDxfObject& source) override {
        if(observeSymbols)symbolEvents.push_back("raw:"+source.name);
        if(skipSymbolRaw)return;
        if(alterSymbolRaw){auto copy=source;alterSymbolRaw(copy);dx_iface::addDxfSymbolSource(row,copy);}
        else dx_iface::addDxfSymbolSource(row,source);
        if(duplicateSymbolRaw)dx_iface::addDxfSymbolSource(row,source);
        if(throwSymbolRaw)throw std::runtime_error("injected symbol source failure");
    }
};
void format(Tags& tags) {
    tags.insert(tags.end(),{{300,"CONTENTFORMAT"},{1,"CONTENTFORMAT_BEGIN"},{90,"3"},{91,"256"},
        {92,"4"},{93,"0"},{300,"fmt-é"},{40,"0.125"},{140,"2"},{94,"5"},{62,"0"},{420,"1193046"},
        {340,"C101"},{144,"3.25"},{309,"CONTENTFORMAT_END"}});
}
void style(Tags& tags,int kind,bool rich) {
    tags.insert(tags.end(),{{1,"TABLEFORMAT_BEGIN"},{90,std::to_string(kind)},{170,rich?"1":"0"}});
    if (rich) {
        tags.insert(tags.end(),{{91,"512"},{92,"32768"},{62,"257"},{93,"1"}}); format(tags);
        tags.insert(tags.end(),{{171,"1"},{301,"MARGIN"},{1,"CELLMARGIN_BEGIN"},{40,"1"},{40,"2"},
            {40,"3"},{40,"4"},{40,"5"},{40,"6"},{309,"CELLMARGIN_END"},{94,"1"},{95,"1"},
            {302,"GRIDFORMAT"},{1,"GRIDFORMAT_BEGIN"},{90,"63"},{91,"2"},{62,"7"},{92,"17"},
            {340,"C102"},{93,"1"},{40,"0.25"},{309,"GRIDFORMAT_END"}});
    }
    tags.push_back({309,"TABLEFORMAT_END"});
}
void custom(Tags& tags,int datum,bool checksum) {
    tags.insert(tags.end(),{{91,std::to_string(datum)},{301,"CUSTOMDATA"},{1,"DATAMAP_BEGIN"},{90,checksum?"1":"0"}});
    if (checksum) tags.insert(tags.end(),{{300,"CHECKSUM"},{301,"DATAMAP_VALUE"},{93,"2"},{90,"2"},
        {140,"1127"},{94,"0"},{300,""},{302,""},{304,"ACVALUE_END"}});
    tags.push_back({309,"DATAMAP_END"});
}
Tags source(const std::string& version,const std::string& type) {
    Tags tags{{0,"SECTION"},{2,"HEADER"},{9,"$ACADVER"},{1,version},{0,"ENDSEC"},{0,"SECTION"},{2,"OBJECTS"},
        {0,type},{5,"A0"},{330,"B0"},{100,"AcDbLinkedData"},{1,"Name-é"},{300,"Description"},
        {100,"AcDbLinkedTableData"},{90,"1"},{300,"COLUMN"},{1,"LINKEDTABLEDATACOLUMN_BEGIN"},{300,"Column-é"}};
    custom(tags,-11,true);
    tags.insert(tags.end(),{{309,"LINKEDTABLEDATACOLUMN_END"},{1,"FORMATTEDTABLEDATACOLUMN_BEGIN"},{300,"COLUMNTABLEFORMAT"}});
    style(tags,3,true);
    tags.insert(tags.end(),{{309,"FORMATTEDTABLEDATACOLUMN_END"},{1,"TABLECOLUMN_BEGIN"},{90,"1"},{40,"22.5"},
        {309,"TABLECOLUMN_END"},{91,"1"},{301,"ROW"},{1,"LINKEDTABLEDATAROW_BEGIN"},{90,"1"},
        {300,"CELL"},{1,"LINKEDTABLEDATACELL_BEGIN"},{90,"65"},{300,"Tooltip-é"}});
    custom(tags,-21,true);
    tags.insert(tags.end(),{{92,"1"},{340,"F001"},{93,"2"},{94,"3"},{96,"-5"},{95,"3"},
        {302,"CONTENT"},{1,"CELLCONTENT_BEGIN"},{90,"1"},{300,"VALUE"},{93,"6"},{90,"4"},
        {1,"TABLEFORMAT_END ^J text-é"},{94,"4"},{300,"%s"},{302,"shown-é"},{304,"ACVALUE_END"},
        {91,"0"},{309,"CELLCONTENT_END"},{1,"FORMATTEDCELLCONTENT_BEGIN"},{170,"1"}});
    format(tags);
    tags.insert(tags.end(),{{309,"FORMATTEDCELLCONTENT_END"},{302,"CONTENT"},{1,"CELLCONTENT_BEGIN"},
        {90,"2"},{340,"F100"},{91,"1"},{330,"D001"},{301,"attribute-one"},{92,"1"},
        {309,"CELLCONTENT_END"},{1,"FORMATTEDCELLCONTENT_BEGIN"},{170,"0"},{309,"FORMATTEDCELLCONTENT_END"},
        {302,"CONTENT"},{1,"CELLCONTENT_BEGIN"},{90,"4"},{340,"B100"},{91,"1"},{330,"D002"},
        {301,"attribute-two"},{92,"2"},{309,"CELLCONTENT_END"},{1,"FORMATTEDCELLCONTENT_BEGIN"},
        {170,"0"},{309,"FORMATTEDCELLCONTENT_END"},{309,"LINKEDTABLEDATACELL_END"},
        {1,"FORMATTEDTABLEDATACELL_BEGIN"},{300,"CELLTABLEFORMAT"}});
    style(tags,1,true);
    tags.insert(tags.end(),{{309,"FORMATTEDTABLEDATACELL_END"},{1,"TABLECELL_BEGIN"},{90,"101"},
        {91,"1"},{91,"3"},{40,"14.5"},{41,"6.25"},{94,"2"},{330,"A700"}});
    for (int i=0;i!=2;++i) tags.insert(tags.end(),{{10,std::to_string(i+1)},{20,"2"},{30,"3"},
        {11,"4"},{21,"5"},{31,"6"},{43,"7"},{44,"8"},{45,"9"},{46,"10"},{95,"-7"}});
    tags.push_back({309,"TABLECELL_END"}); custom(tags,-31,true);
    tags.insert(tags.end(),{{309,"LINKEDTABLEDATAROW_END"},{1,"FORMATTEDTABLEDATAROW_BEGIN"},{300,"ROWTABLEFORMAT"}});
    style(tags,2,false);
    tags.insert(tags.end(),{{309,"FORMATTEDTABLEDATAROW_END"},{1,"TABLEROW_BEGIN"},{90,"2"},{40,"8.5"},
        {309,"TABLEROW_END"},{92,"4660"},{100,"AcDbFormattedTableData"},{300,"TABLEFORMAT"}});
    style(tags,4,false);
    tags.insert(tags.end(),{{90,"1"},{91,"0"},{92,"0"},{93,"0"},{94,"0"},
        {100,"AcDbTableContent"},{340,"C100"},{0,"ENDSEC"},{0,"EOF"}});
    return tags;
}
bool write(const std::filesystem::path& path,const Tags& tags,bool binary) {
    std::ofstream out(path,std::ios::binary);
    const auto word=[&](std::uint64_t value,unsigned bytes) {for (unsigned i=0;i<bytes;++i) out.put(static_cast<char>(value>>(8u*i)));};
    if (binary) out.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    std::string recordName;
    for (const auto& tag:tags) {
        if (tag.code==0) recordName=tag.value;
        if (!binary) out<<tag.code<<'\n'<<tag.value<<'\n';
        else {
            word(static_cast<unsigned>(tag.code),2u);
            if ((tag.code>=90 && tag.code<=99) || (tag.code>=420 && tag.code<=429)
                || (tag.code>=440 && tag.code<=449) || tag.code==1071) word(static_cast<std::uint32_t>(std::stoll(tag.value)),4u);
            else if(tag.code>=160&&tag.code<=169)word(static_cast<std::uint64_t>(std::stoll(tag.value)),8u);
            else if (tag.code==310 || tag.code==1004) {
                out.put(static_cast<char>(tag.value.size()/2u));
                for (std::size_t i=0;i<tag.value.size();i+=2u)
                    out.put(static_cast<char>(std::stoul(tag.value.substr(i,2u),nullptr,16)));
            }
            else if ((tag.code>=60 && tag.code<=79) || tag.code==1070) word(static_cast<std::uint16_t>(std::stoi(tag.value)),2u);
            else if (tag.code>=170 && tag.code<=179) word(static_cast<std::uint16_t>(std::stoi(tag.value)),2u);
            else if ((recordName=="DICTIONARY" && (tag.code==280 || tag.code==281))
                     || (recordName=="XRECORD" && tag.code>=280 && tag.code<=289)) {
                const int value=std::stoi(tag.value);
                if (value<0 || value>255) return false;
                word(static_cast<std::uint8_t>(value),1u);
            }
            else if (tag.code>=270 && tag.code<=289) word(static_cast<std::uint16_t>(std::stoi(tag.value)),2u);
            else if (tag.code>=290 && tag.code<=299) word(static_cast<std::uint8_t>(std::stoi(tag.value)),1u);
            else if ((tag.code>=370 && tag.code<=389) || (tag.code>=400 && tag.code<=409)) word(static_cast<std::uint16_t>(std::stoi(tag.value)),2u);
            else if ((tag.code>=10 && tag.code<=59) || (tag.code>=110 && tag.code<=149)
                || (tag.code>=210 && tag.code<=239) || (tag.code>=1010 && tag.code<=1059)) {
                const double value=std::stod(tag.value); std::uint64_t bits=0u; std::memcpy(&bits,&value,8u); word(bits,8u);
            } else {out<<tag.value; out.put('\0');}
        }
    }
    return out.good();
}
bool binaryWidthControls(const std::filesystem::path& dir) {
    const Tags tags={{0,"DICTIONARY"},{280,"0"},{281,"1"},
                     {0,"XRECORD"},{280,"255"},{0,"ENDSEC"}};
    const auto path=dir/"binary-width-controls.dxf";
    if(!write(path,tags,true))return false;
    std::ifstream input(path,std::ios::binary);
    const std::string actual(std::istreambuf_iterator<char>(input),{});
    std::string expected("AutoCAD Binary DXF\r\n\x1a\0",22);
    const auto code=[&](std::uint16_t value) {
        expected.push_back(static_cast<char>(value));
        expected.push_back(static_cast<char>(value>>8u));
    };
    code(0);expected+="DICTIONARY";expected.push_back('\0');
    code(280);expected.push_back('\0');
    code(281);expected.push_back('\1');
    code(0);expected+="XRECORD";expected.push_back('\0');
    code(280);expected.push_back(static_cast<char>(255));
    code(0);expected+="ENDSEC";expected.push_back('\0');
    if(actual!=expected)return false;
    for(const auto value:{"-1","256"}) {
        Tags invalid={{0,"DICTIONARY"},{280,value}};
        if(write(dir/(std::string("invalid-width-")+value),invalid,true))return false;
    }
    return true;
}
std::size_t slot(const Tags& tags,int code,std::string_view text={}) {
    for (std::size_t i=0;i<tags.size();++i) if (tags[i].code==code && (text.empty() || tags[i].value==text)) return i;
    throw std::runtime_error("mutation slot missing");
}
bool expected(const Probe& p,bool binary) {
    if (p.content.size()!=1u || p.raw.size()!=1u || p.unknown!=0u) return false;
    const auto& o=p.content.front();
    if (!o.m_parseComplete || o.m_semanticContentComplete || !o.m_dxfMetadata || o.handle!=0xA0u || o.parentHandle!=0xB0u
        || o.m_content.m_name!="Name-é" || o.m_content.m_columns.size()!=1u || o.m_content.m_rows.size()!=1u
        || o.m_content.m_columns[0].m_width!=22.5 || o.m_content.m_rows[0].m_height!=8.5
        || o.m_content.m_tableStyleHandle!=0xC100u || o.m_content.m_mergedRanges.size()!=1u) return false;
    const auto& c=o.m_content.m_rows[0].m_cells[0]; const auto& m=*o.m_dxfMetadata;
    const std::string content=binary?"TABLEFORMAT_END ^J text-é":"TABLEFORMAT_END \n text-é";
    if (c.m_contents.size()!=3u || c.m_contents[0].m_text!=content || c.m_contents[0].m_value.m_valueString!="shown-é"
        || c.m_contents[1].m_handle!=0xF100u || c.m_contents[2].m_handle!=0xB100u
        || c.m_dataLinkHandle!=0xF001u || c.m_linkedDataUnknown!=-5 || c.m_linkedDataRowCount!=2
        || c.m_linkedDataColumnCount!=3 || c.m_attributes.size()!=2u || c.m_attributes[1].m_contentIndex!=2u
        || c.m_attributes[0].m_attdefHandle!=0xD001u || c.m_geometryHandle!=0xA700u) return false;
    if (m.m_linkedDataUnknown92!=4660 || m.m_columns[0].m_customData!=-11 || m.m_rows[0].m_scope.m_customData!=-31
        || m.m_rows[0].m_cells[0].m_scope.m_customData!=-21) return false;
    for (const auto* scope:{&m.m_columns[0],&m.m_rows[0].m_scope,&m.m_rows[0].m_cells[0].m_scope}) {
        if (scope->m_customItems.size()!=1u || scope->m_customItems[0].m_value.m_formatFlags!=2
            || scope->m_customItems[0].m_value.m_value.d_val()!=1127) return false;
    }
    const auto& cell=m.m_rows[0].m_cells[0];
    if (cell.m_geometry.size()!=2u || cell.m_geometry[1].m_topLeft.x!=2 || cell.m_geometry[1].m_topLeft.z!=3
        || cell.m_geometry[1].m_unknown!=-7 || cell.m_contentFormats.size()!=3u || !cell.m_contentFormats[0]
        || cell.m_contentFormats[1] || cell.m_contentFormats[0]->m_textStyleHandle!=0xC101u
        || cell.m_contentFormats[0]->m_contentColorCmc.m_rgb!=0x123456
        || cell.m_scope.m_style.m_marginVerticalSpacing!=6 || cell.m_scope.m_style.m_borders.size()!=1u
        || cell.m_scope.m_style.m_borders[0].m_lineTypeHandle!=0xC102u) return false;
    DRW_TableContentObject copy=o;
    if (copy.m_dxfMetadata!=o.m_dxfMetadata) return false;
    copy.m_semanticContentComplete=true;
    if (copy.validateDwgPayload(DRW::AC1021)) return false;
    struct Encoder : DRW_TableContentObject {using DRW_TableContentObject::encodeDwg;};
    Encoder encoder; static_cast<DRW_TableContentObject&>(encoder)=copy;
    dwgBufferW body,strings,handles; body.putRawChar8(0xA1); strings.putRawChar8(0xB2); handles.putRawChar8(0xC3);
    if (encoder.encodeDwg(DRW::AC1021,&body,&strings,&handles)
        || body.data()!=std::vector<std::uint8_t>{0xA1} || strings.data()!=std::vector<std::uint8_t>{0xB2}
        || handles.data()!=std::vector<std::uint8_t>{0xC3} || body.bitPos() || strings.bitPos() || handles.bitPos()) return false;
    copy.reset();
    return !copy.m_dxfMetadata && !copy.m_parseComplete && o.m_dxfMetadata!=nullptr;
}
// Exercise the TABLECONTENT decoder directly so malformed source lexemes
// reach its bounded parser rather than being filtered by a transport reader.
// The same reader is used for the invalid input and corrected retry.
bool tableContentHexControls(const DRW_RawDxfObject& source, int code,
                             const std::string& original) {
    auto raw = source;
    DRW_Variant* field = nullptr;
    for (auto& group : raw.groups) {
        if (group.code() == code && group.type() == DRW_Variant::STRING
            && group.content.s && *group.content.s == original) {
            field = &group;
            break;
        }
    }
    if (!field) return false;
    std::istringstream input;
    dxfReaderAscii reader(&input);
    reader.setVersion("AC1032", true);
    const std::vector<std::string> invalid = code == 330
        ? std::vector<std::string>{"", "+1", "-1", "0xD111", "D11Z", "100000000",
                                   "0000000000000D111"}
        : std::vector<std::string>{"01020G04", "0102030", "0102030400"};
    for (const auto& value : invalid) {
        *field->content.s = value;
        DRW_TableContentObject output;
        output.handle = 0x1234u;
        if (dxfTableContent::Decoder(raw, reader).decode(output)
            || output.handle != 0x1234u || output.m_parseComplete || output.m_dxfMetadata)
            return false;
        *field->content.s = original;
        if (!dxfTableContent::Decoder(raw, reader).decode(output)
            || !output.m_parseComplete || !output.m_dxfMetadata)
            return false;
    }
    *field->content.s = code == 330 ? "00000000ffffffff" : "aBcD0304";
    DRW_TableContentObject output;
    if (!dxfTableContent::Decoder(raw, reader).decode(output)) return false;
    const auto& cellValue = output.m_content.m_rows[0].m_cells[0].m_contents[0].m_value;
    return code == 330 ? cellValue.m_handle == 0xFFFFFFFFu
        : cellValue.m_rawData == std::vector<std::uint8_t>({0xAB,0xCD,3,4,5,6,7,8});
}

bool tests(const std::filesystem::path& dir) {
    if(!binaryWidthControls(dir)) {
        std::cerr<<"binary DICTIONARY/XRECORD byte widths or range guards\n";
        return false;
    }
    const auto path=dir/"source.dxf", output=dir/"output.dxf";
    const auto fail=[](const char* text) {std::cerr<<text<<'\n'; return false;};
    const std::vector<std::function<void(Tags&)>> faults{
        [](Tags& t){t[slot(t,90)].value="1001";}, [](Tags& t){t[slot(t,90)].value="-1";},
        [](Tags& t){t[slot(t,91,"1")].value="10001";},
        [](Tags& t){t[slot(t,1,"DATAMAP_BEGIN")].value="UNKNOWN_BEGIN";},
        [](Tags& t){t.erase(t.begin()+static_cast<std::ptrdiff_t>(slot(t,304)));},
        [](Tags& t){t[slot(t,95,"3")].value="10001";},
        [](Tags& t){t[slot(t,1,"TABLEFORMAT_END ^J text-é")-1u].value="128";},
        [](Tags& t){t[slot(t,1,"TABLEFORMAT_END ^J text-é")-2u].value="7";},
        [](Tags& t){t[slot(t,170,"1")].value="2";},
        [](Tags& t){t[slot(t,171)].value="2";},
        [](Tags& t){t[slot(t,94,"1")].value="7";},
        [](Tags& t){t[slot(t,340,"C101")].value="10000C101";},
        [](Tags& t){t[slot(t,330,"D001")].value="10000D001";},
        [](Tags& t){t.insert(t.end()-2,{100,"FutureSubclass"});},
        [](Tags& t){t[slot(t,309,"FORMATTEDTABLEDATACELL_END")].value="FORMATTEDTABLEDATAROW_END";},
        [](Tags& t){t[slot(t,340,"C100")-2u].value="1";},
        [](Tags& t){t[slot(t,100,"AcDbLinkedTableData")].value="AcDbFutureLinkedData";},
        [](Tags& t){t.insert(t.begin()+static_cast<std::ptrdiff_t>(slot(t,100)),{{102,"{ACAD_REACTORS"},{330,"AB"},{102,"}"}});}
    };
    unsigned routes=0u, fallbacks=0u, refusals=0u, values=0u;
    for (const auto* version:{"AC1021","AC1024","AC1027","AC1032"}) for (bool binary:{false,true})
        for (const auto* type:{"TABLECONTENT","aCdBtAbLeCoNtEnT"}) {
            const auto tags=source(version,type); Probe p; dx_data data;
            if (!write(path,tags,binary) || !p.fileImport(path.string(),&data,false) || !expected(p,binary))
                return fail("rich TABLECONTENT source projection differs");
            ++routes;
            for (const auto& mutate:faults) {
                auto broken=tags; mutate(broken); p.clear(); dx_data bad;
                if (!write(path,broken,binary) || !p.fileImport(path.string(),&bad,false)
                    || !p.content.empty() || p.raw.size()!=1u || p.unknown!=1u || !bad.standaloneTableContentPresent)
                    return fail("unmatched TABLECONTENT published partial fields or lost fallback");
                p.clear(); dx_data restored;
                if (!write(path,tags,binary) || !p.fileImport(path.string(),&restored,false) || !expected(p,binary)
                    || !bad.standaloneTableContentPresent) return fail("corrected TABLECONTENT import failed");
                ++fallbacks;
            }
            for (bool strict:{false,true}) {
                const std::string sentinel="PRESERVE_CONTENT_FAILURE";
                {std::ofstream out(output,std::ios::binary); out<<sentinel;}
                dx_iface exporter;
                if (exporter.fileExport(output.string(),DRW::AC1032,!binary,&data,false,strict))
                    return fail("rich TABLECONTENT source escaped output guard");
                std::ifstream in(output,std::ios::binary);
                if (std::string(std::istreambuf_iterator<char>(in),{})!=sentinel) return fail("failed export changed destination");
                dx_data clean; dx_iface author; author.cData=&clean; author.currentBlock=clean.mBlock;
                DRW_Line line; line.basePoint={1,2,3}; line.secPoint={4,5,6}; author.addLine(line);
                if (!exporter.fileExport(output.string(),DRW::AC1032,!binary,&clean,false,strict))
                    return fail("same exporter did not recover after rich-source refusal");
                dx_data readback; dx_iface actual;
                if (!actual.fileImport(output.string(),&readback,false) || readback.mBlock->ent.size()!=1u)
                    return fail("corrected output was not readable");
                const auto* readLine=dynamic_cast<const DRW_Line*>(readback.mBlock->ent.front());
                if (!readLine || readLine->basePoint.z!=3 || readLine->secPoint.z!=6 || !data.standaloneTableContentPresent)
                    return fail("corrected readback changed geometry or prior-container loss state");
                ++refusals;
            }
        }
    const std::vector<Tags> variants{
        {{93,"2"},{90,"0"},{91,"-3"}}, {{93,"2"},{90,"1"},{91,"-2147483648"}},
        {{93,"2"},{90,"2"},{140,"1.25"}}, {{93,"6"},{90,"4"},{1,"scalar-é"}},
        {{93,"2"},{90,"8"},{92,"8"},{310,"01020304"},{310,"05060708"}},
        {{93,"2"},{90,"16"},{92,"16"},{11,"1.25"},{21,"2.5"}},
        {{93,"2"},{90,"32"},{92,"24"},{11,"1.25"},{21,"2.5"},{31,"3.75"}},
        {{93,"2"},{90,"64"},{330,"D111"}}, {{93,"1"},{90,"512"}}, {{93,"3"},{90,"4"}}
    };
    for (bool binary:{false,true}) for (std::size_t i=0;i<variants.size();++i) {
        auto tags=source("AC1032","TABLECONTENT");
        const auto first=slot(tags,1,"TABLEFORMAT_END ^J text-é")-2u;
        std::size_t last=first; while (tags[last].code!=304) ++last;
        Tags replacement=variants[i];
        replacement.insert(replacement.end(),{{94,"0"},{300,""},{302,""},{304,"ACVALUE_END"}});
        tags.erase(tags.begin()+static_cast<std::ptrdiff_t>(first),tags.begin()+static_cast<std::ptrdiff_t>(last+1u));
        tags.insert(tags.begin()+static_cast<std::ptrdiff_t>(first),replacement.begin(),replacement.end());
        Probe p; dx_data data;
        if (!write(path,tags,binary) || !p.fileImport(path.string(),&data,false) || p.content.size()!=1u || p.unknown)
            return fail("primitive CAD value source failed");
        const auto& value=p.content[0].m_content.m_rows[0].m_cells[0].m_contents[0].m_value;
        if (value.m_formatFlags!=std::stoi(variants[i][0].value) || value.m_dataType!=std::stoi(variants[i][1].value)) return false;
        const bool correct=i==0?value.m_value.type()==DRW_Variant::INTEGER && value.m_value.i_val()==-3
            :i==1?value.m_value.type()==DRW_Variant::INTEGER && value.m_value.i_val()==(-2147483647-1)
            :i==2?value.m_value.type()==DRW_Variant::DOUBLE && value.m_value.d_val()==1.25
            :i==3?value.m_value.type()==DRW_Variant::STRING && *value.m_value.content.s=="scalar-é"
            :i==4?value.m_dataSize==8u && value.m_rawData==std::vector<std::uint8_t>({1,2,3,4,5,6,7,8})
            :i==5 || i==6?value.m_value.type()==DRW_Variant::COORD && value.m_value.content.v->x==1.25
                && value.m_value.content.v->y==2.5 && value.m_value.content.v->z==(i==5?0:3.75)
            :i==7?value.m_handle==0xD111u:value.m_value.type()==DRW_Variant::INVALID;
        if (!correct) return fail("primitive CAD value width/type/presence differs");
        if (i==4u && !tableContentHexControls(p.raw.front(),310,"01020304"))
            return fail("TABLECONTENT binary hex bounds/retry failed");
        if (i==7u && !tableContentHexControls(p.raw.front(),330,"D111"))
            return fail("TABLECONTENT handle hex bounds/retry failed");
        ++values;
    }
    auto tags=source("AC1032","TABLECONTENT"); tags[slot(tags,1,"Name-é")].value=std::string(16000u,'r');
    if (!write(path,tags,false)) return false;
    dxfRW reader(path.string().c_str()); reader.setDxfReadRetainedByteBudget(40000u);
    Probe probe; dx_data bounded; probe.cData=&bounded; probe.currentBlock=bounded.mBlock;
    if (reader.read(&probe,false) || !probe.content.empty() || !probe.raw.empty()) return fail("typed text budget published a partial cache");
    reader.setDxfReadRetainedByteBudget(2u*1024u*1024u); probe.clear(); dx_data restored;
    probe.cData=&restored; probe.currentBlock=restored.mBlock;
    if (!reader.read(&probe,false) || probe.content.size()!=1u || probe.content[0].m_content.m_name.size()!=16000u)
        return fail("retained-byte budget recovery failed");
    // A consumed raw body cannot turn a typed-node exhaustion into a successful
    // fallback callback. Both owners are part of the same read operation.
    reader.setDxfReadTypedVariantNodeBudget(1u); probe.clear(); dx_data nodeLimited;
    probe.cData=&nodeLimited; probe.currentBlock=nodeLimited.mBlock;
    if (reader.read(&probe,false) || !probe.content.empty() || !probe.raw.empty())
        return fail("typed-node exhaustion published a cache");
    reader.setDxfReadTypedVariantNodeBudget(100000u); probe.clear(); dx_data nodeRestored;
    probe.cData=&nodeRestored; probe.currentBlock=nodeRestored.mBlock;
    if (!reader.read(&probe,false) || probe.content.size()!=1u) return fail("typed-node budget retry failed");
    std::istringstream stream;
    dxfReaderAscii nodeReader(&stream); nodeReader.setVersion("AC1032",true);
    auto budget=std::make_shared<DxfReadRetainedBudget>(1024u*1024u);
    nodeReader.setRetainedByteBudget(budget); nodeReader.setTypedVariantNodeBudget(0u);
    DRW_TableContentObject unmatched;
    const bool matched=dxfTableContent::Decoder(probe.raw.front(),nodeReader).decode(unmatched);
    if (matched
        || !nodeReader.typedVariantNodeBudgetExceeded() || unmatched.m_parseComplete
        || unmatched.m_dxfMetadata || budget->used()!=0u)
        return fail("post-capture typed-node failure leaked metadata or retained-byte ownership");
    std::cout<<"TABLECONTENT: "<<routes<<" rich projections; "<<fallbacks<<" fallback/retry pairs; "
             <<refusals<<" atomic export refusals/readbacks; "<<values<<" primitive value routes; byte/node refusal/recovery\n";
    return routes==16u && fallbacks==288u && refusals==32u && values==20u;
}
// Autodesk's TABLE DXF description places group 177 on pre-2007 cells;
// the group-code type table assigns 170-179 two-byte integers. These locally
// authored inputs exercise representation only, not individual flag meaning.
void tableExportReuseDrawing(dx_iface& writer,dx_data& data,unsigned shape,bool block);
bool tableExportReadback(const std::filesystem::path& path,bool binary,unsigned shape,bool block);
bool tableRowAlignmentOverrideParseTests(const std::filesystem::path& dir) {
    const auto input = dir / "table-row-alignment-overrides.dxf";
    const auto fail = [](const std::string& why) {
        std::cerr << "TABLE row alignment: " << why << '\n';
        return false;
    };
    const auto source = [] {
        return Tags{{0,"SECTION"},{2,"HEADER"},{9,"$ACADVER"},{1,"AC1021"},
            {0,"ENDSEC"},{0,"SECTION"},{2,"ENTITIES"},
            {0,"ACAD_TABLE"},{5,"4F2"},{100,"AcDbEntity"},{8,"0"},
            {100,"AcDbBlockReference"},{2,"*T1"},{10,"1"},{20,"2"},
            {30,"3"},{100,"AcDbTable"},{90,"6"},{91,"1"},{92,"1"},
            {93,"8388607"},{94,"0"},{95,"131201"},{96,"65794"},
            {141,"8"},{142,"20"},{171,"1"},{172,"0"},
            {173,"0"},{174,"0"},{175,"1"},{176,"1"},{91,"15"},
            {170,"4"},{283,"1"},{63,"3"},{64,"4"},{1,"cell"},
            // The row override mask and complete cell sequence make these
            // trailing groups entity-level without requiring an unrelated
            // flow-direction property as a parser phase marker.
            {170,"2"},{170,"5"},{170,"8"},
            {7,"TABLE_TITLE"},{7,"TABLE_HEADER"},{7,"TABLE_DATA"},
            {140,"0"},{140,"2.5"},{140,"3.75"},
            {63,"256"},{63,"0"},{63,"3"},
            {64,"256"},{64,"0"},{64,"7"},
            {283,"0"},{283,"1"},{283,"0"},
            {274,"0"},{275,"-2"},{279,"211"},
            {285,"1"},{286,"0"},{288,"1"},
            {0,"ENDSEC"},{0,"EOF"}};
    };
    const auto import = [&](const Tags& tags, bool binary, dx_data& data) {
        if (!write(input, tags, binary))
            return false;
        Probe reader;
        return reader.fileImport(input.string(), &data, false)
            && reader.tableCallbacks == 1u;
    };
    const std::array<int, 3> expected{{2, 5, 8}};
    for (bool binary : {false, true}) {
        dx_data data;
        if (!import(source(), binary, data) || data.tables.size() != 1u)
            return fail("complete input did not produce one TABLE callback");
        const DRW_Table& table = data.tables.front();
        const auto colorIs = [](const DRW_DwgCmColor& color,
                                std::uint8_t method, std::uint16_t index) {
            return color.method == method && color.index == index
                && color.flags == 0u && color.rgb24 == -1
                && !color.hasRgbColor && color.colorName.empty()
                && color.bookName.empty();
        };
        if (table.m_tableOverrideFlags != 0x007FFFFFu
            || table.m_tableRowAlignmentOverrides != expected
            || table.m_tableRowHeightOverrides
                != std::array<double, 3>{{0.0, 2.5, 3.75}}
            || table.m_tableRowTextStyleNames
                != std::array<UTF8STRING, 3>{{"TABLE_TITLE", "TABLE_HEADER",
                                               "TABLE_DATA"}}
            || table.m_content.m_rows[0].m_cells[0].m_textAlignment != 4
            || !table.m_tableRowFillNone[0]
            || table.m_tableRowFillNone[1]
            || !table.m_tableRowFillNone[2]
            || !colorIs(table.m_tableRowTextColors[0], 0xC0u, 256u)
            || !colorIs(table.m_tableRowTextColors[1], 0xC1u, 0u)
            || !colorIs(table.m_tableRowTextColors[2], 0xC3u, 7u)
            || !colorIs(table.m_tableRowFillColors[0], 0xC0u, 256u)
            || !colorIs(table.m_tableRowFillColors[1], 0xC1u, 0u)
            || !colorIs(table.m_tableRowFillColors[2], 0xC3u, 3u)
            || table.m_borderLineweightOverrideFlags != 131201u
            || table.m_tableBorderLineweights
                != std::array<int, 18>{{0, 0, 0, 0, 0, 0, 0, 65534,
                    0, 0, 0, 0, 0, 0, 0, 0, 0, 211}}
            || table.m_borderVisibilityOverrideFlags != 65794u
            || table.m_tableBorderVisibilities
                != std::array<int, 18>{{0, 0, 0, 0, 0, 0, 0, 0,
                    1, 0, 0, 0, 0, 0, 0, 0, 0, 0}}
            || !table.m_hasTableBorderLineweightOverrides[0]
            || !table.m_hasTableBorderLineweightOverrides[7]
            || !table.m_hasTableBorderLineweightOverrides[17]
            || !table.m_hasTableBorderVisibilityOverrides[1]
            || !table.m_hasTableBorderVisibilityOverrides[8]
            || !table.m_hasTableBorderVisibilityOverrides[16]
            || !table.m_content.m_rows[0].m_cells[0].m_backgroundEnabled
            || table.m_content.m_rows[0].m_cells[0].m_textColorRgb != 4
            || table.m_content.m_rows[0].m_cells[0].m_fillColorRgb != 3
            || !table.m_semanticContentComplete)
            return fail("title/header/data order or completion state differs");

        for (const int mask : {1, 0x40000}) {
            Tags borderColorMask = source();
            const auto maskField = std::find_if(
                borderColorMask.begin(), borderColorMask.end(),
                [](const Tag& tag) { return tag.code == 94; });
            if (maskField == borderColorMask.end())
                return fail("border-color override mask field was not found");
            maskField->value = std::to_string(mask);
            dx_data incompleteColor;
            if (!import(borderColorMask, binary, incompleteColor)
                || incompleteColor.tables.size() != 1u
                || incompleteColor.tables.front().m_borderColorOverrideFlags
                    != static_cast<std::uint32_t>(mask)
                || incompleteColor.tables.front().m_semanticContentComplete)
                return fail("unmapped border-color mask was accepted as complete");
        }

        for (const int missingCode : {274, 275, 279, 285, 286, 288}) {
            Tags missing = source();
            const auto found = std::find_if(missing.begin(), missing.end(),
                [missingCode](const Tag& tag) { return tag.code == missingCode; });
            if (found == missing.end())
                return fail("border override control field was not found");
            missing.erase(found);
            dx_data incomplete;
            if (!import(missing, binary, incomplete)
                || incomplete.tables.size() != 1u
                || incomplete.tables.front().m_semanticContentComplete)
                return fail("missing selected border override was accepted as complete");
        }

        Tags invalidLineweight = source();
        const auto invalidWeight = std::find_if(
            invalidLineweight.begin(), invalidLineweight.end(),
            [](const Tag& tag) { return tag.code == 279; });
        if (invalidWeight == invalidLineweight.end())
            return fail("lineweight domain control field was not found");
        invalidWeight->value = "26";
        dx_data incompleteLineweight;
        if (!import(invalidLineweight, binary, incompleteLineweight)
            || incompleteLineweight.tables.size() != 1u
            || incompleteLineweight.tables.front().m_semanticContentComplete)
            return fail("out-of-enum TABLE lineweight was accepted as complete");

        Tags invalidCellLineweight = source();
        const auto cellText = std::find_if(
            invalidCellLineweight.begin(), invalidCellLineweight.end(),
            [](const Tag& tag) { return tag.code == 1 && tag.value == "cell"; });
        if (cellText == invalidCellLineweight.end())
            return fail("cell lineweight domain control anchor was not found");
        invalidCellLineweight.insert(cellText, Tag{279, "26"});
        dx_data incompleteCellLineweight;
        if (!import(invalidCellLineweight, binary, incompleteCellLineweight)
            || incompleteCellLineweight.tables.size() != 1u
            || incompleteCellLineweight.tables.front().m_semanticContentComplete)
            return fail("out-of-enum TABLE cell lineweight was accepted as complete");

        for (std::size_t missingIndex : {0u, 1u, 2u}) {
            Tags missing = source();
            std::size_t seen = 0u;
            for (auto it = missing.begin(); it != missing.end(); ++it) {
                if (it->code != 170)
                    continue;
                if (seen++ == missingIndex) {
                    missing.erase(it);
                    break;
                }
            }
            dx_data incomplete;
            if (!import(missing, binary, incomplete)
                || incomplete.tables.size() != 1u
                || incomplete.tables.front().m_semanticContentComplete)
                return fail("missing selected row alignment was accepted as complete");
        }

        for (std::size_t missingIndex : {0u, 1u, 2u}) {
            Tags missing = source();
            std::size_t seen = 0u;
            for (auto it = missing.begin(); it != missing.end(); ++it) {
                if (it->code != 7)
                    continue;
                if (seen++ == missingIndex) {
                    missing.erase(it);
                    break;
                }
            }
            dx_data incomplete;
            if (!import(missing, binary, incomplete)
                || incomplete.tables.size() != 1u
                || incomplete.tables.front().m_semanticContentComplete)
                return fail("missing selected row STYLE name was accepted as complete");
        }

        for (std::size_t missingIndex : {0u, 1u, 2u}) {
            Tags missing = source();
            std::size_t seen = 0u;
            for (auto it = missing.begin(); it != missing.end(); ++it) {
                if (it->code != 140)
                    continue;
                if (seen++ == missingIndex) {
                    missing.erase(it);
                    break;
                }
            }
            dx_data incomplete;
            if (!import(missing, binary, incomplete)
                || incomplete.tables.size() != 1u
                || incomplete.tables.front().m_semanticContentComplete)
                return fail("missing selected row height was accepted as complete");
        }

        Tags excess = source();
        const auto end = std::find_if(excess.rbegin(), excess.rend(),
            [](const Tag& tag) { return tag.code == 0 && tag.value == "ENDSEC"; });
        if (end == excess.rend())
            return fail("could not locate TABLE section end");
        excess.insert(end.base() - 1, Tag{170, "9"});
        dx_data incomplete;
        if (!import(excess, binary, incomplete)
            || incomplete.tables.size() != 1u
            || incomplete.tables.front().m_semanticContentComplete)
            return fail("excess row alignment was accepted as complete");

        Tags excessStyle = source();
        const auto styleEnd = std::find_if(excessStyle.rbegin(), excessStyle.rend(),
            [](const Tag& tag) { return tag.code == 0 && tag.value == "ENDSEC"; });
        if (styleEnd == excessStyle.rend())
            return fail("could not locate TABLE section end for excess STYLE");
        excessStyle.insert(styleEnd.base() - 1, Tag{7, "EXTRA_STYLE"});
        dx_data incompleteStyle;
        if (!import(excessStyle, binary, incompleteStyle)
            || incompleteStyle.tables.size() != 1u
            || incompleteStyle.tables.front().m_semanticContentComplete)
            return fail("excess row STYLE name was accepted as complete");

        Tags excessHeight = source();
        const auto heightEnd = std::find_if(excessHeight.rbegin(), excessHeight.rend(),
            [](const Tag& tag) { return tag.code == 0 && tag.value == "ENDSEC"; });
        if (heightEnd == excessHeight.rend())
            return fail("could not locate TABLE section end for excess height");
        excessHeight.insert(heightEnd.base() - 1, Tag{140, "4.5"});
        dx_data incompleteHeight;
        if (!import(excessHeight, binary, incompleteHeight)
            || incompleteHeight.tables.size() != 1u
            || incompleteHeight.tables.front().m_semanticContentComplete)
            return fail("excess row height was accepted as complete");

        for (const char* invalidValue : {"0", "10", "-1"}) {
            Tags invalid = source();
            auto selected = std::find_if(invalid.begin(), invalid.end(),
                [](const Tag& tag) { return tag.code == 170; });
            if (selected == invalid.end())
                return fail("could not locate selected alignment field");
            selected = std::find_if(std::next(selected), invalid.end(),
                [](const Tag& tag) { return tag.code == 170; });
            if (selected == invalid.end())
                return fail("could not locate selected table alignment field");
            selected->value = invalidValue;
            dx_data invalidData;
            if (!import(invalid, binary, invalidData)
                || invalidData.tables.size() != 1u
                || invalidData.tables.front().m_semanticContentComplete)
                return fail("invalid alignment enum was accepted as complete");
        }

        for (const int code : {63, 64, 283}) {
            Tags missing = source();
            std::size_t seen = 0u;
            for (auto it = missing.begin(); it != missing.end(); ++it) {
                if (it->code != code)
                    continue;
                if (seen++ == 1u) {
                    missing.erase(it);
                    break;
                }
            }
            dx_data incomplete;
            if (!import(missing, binary, incomplete)
                || incomplete.tables.size() != 1u
                || incomplete.tables.front().m_semanticContentComplete)
                return fail("missing selected row color/fill value was accepted as complete");
        }
        Tags invalidColor = source();
        std::size_t colorCode64Count = 0u;
        for (Tag& tag : invalidColor) {
            if (tag.code == 64 && colorCode64Count++ == 1u) {
                tag.value = "300";
                break;
            }
        }
        dx_data incompleteColor;
        if (!import(invalidColor, binary, incompleteColor)
            || incompleteColor.tables.size() != 1u
            || incompleteColor.tables.front().m_semanticContentComplete)
            return fail("unsupported row CMC index was accepted as complete");
        for (const Tag& companion : {Tag{420, "1193046"},
                                     Tag{430, "ColorBook$Entry"}}) {
            Tags unsupportedColor = source();
            auto tableTextColor = std::find_if(unsupportedColor.begin(),
                unsupportedColor.end(), [](const Tag& tag) {
                    return tag.code == 64;
                });
            if (tableTextColor == unsupportedColor.end())
                return fail("could not locate cell text color field");
            tableTextColor = std::find_if(std::next(tableTextColor),
                unsupportedColor.end(), [](const Tag& tag) {
                    return tag.code == 64;
                });
            if (tableTextColor == unsupportedColor.end())
                return fail("could not locate table text color field");
            unsupportedColor.insert(std::next(tableTextColor), companion);
            dx_data incompleteCompanion;
            if (!import(unsupportedColor, binary, incompleteCompanion)
                || incompleteCompanion.tables.size() != 1u
                || incompleteCompanion.tables.front().m_semanticContentComplete)
                return fail("unsupported row true/color-book CMC companion was accepted");
        }
    }
    return true;
}

void addLegacyMergeTableProvider(dx_iface&,dx_data&,const std::string&);

bool legacyTableOverride177Tests(const std::filesystem::path& dir) {
    const auto input=dir/"legacy-table.dxf", output=dir/"legacy-output.dxf";
    const auto fail=[](const std::string& why) {std::cerr<<"legacy 177: "<<why<<'\n';return false;};
    const auto sourceFor=[](const std::string& value) {
        return Tags{{0,"SECTION"},{2,"HEADER"},{9,"$ACADVER"},{1,"AC1018"},{0,"ENDSEC"},
            {0,"SECTION"},{2,"ENTITIES"},{0,"ACAD_TABLE"},{5,"4F2"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbBlockReference"},{2,"*T1"},
            {10,"1"},{20,"2"},{30,"3"},{100,"AcDbTable"},{90,"2"},{91,"1"},{92,"1"},
            {141,"8"},{142,"20"},{171,"1"},{177,value},
            {0,"ENDSEC"},{0,"EOF"}};
    };
    struct Sample {const char* value; std::uint32_t bits;};
    const Sample samples[]={{"-32768",0x8000u},{"-4384",0xeee0u},{"-1",0xffffu},
        {"0",0u},{"32767",0x7fffu},{"32768",0x8000u},{"61152",0xeee0u},{"65535",0xffffu}};
    unsigned imports=0u,refusals=0u,retries=0u,counterfactuals=0u;
    for(const auto& sample:samples) for(bool binary:{false,true}) {
        if(!write(input,sourceFor(sample.value),binary)) return fail("fixture write");
        Probe importer;dx_data data;
        if(!importer.fileImport(input.string(),&data,false))
            return fail(std::string("import ")+sample.value+" binary="+std::to_string(binary));
        if(data.sourceVersion!=DRW::AC1018 || data.tables.size()!=1u)
            return fail("source version or TABLE callback");
        const auto& table=data.tables.front();
        if(table.m_content.m_rows.size()!=1u || table.m_content.m_rows[0].m_cells.size()!=1u
            || table.m_content.m_rows[0].m_cells[0].m_overrideFlags!=sample.bits)
            return fail(std::string("cell bits ")+sample.value+" binary="+std::to_string(binary));
        ++imports;
        // A zero mask is already writable in the legacy target. Only nonzero
        // override patterns are unsupported by that writer's current grammar.
        if(sample.bits==0u)continue;
        for(bool outputBinary:{false,true}) for(bool strict:{false,true}) {
            {std::ofstream sentinel(output,std::ios::binary);sentinel<<"keep destination";}
            dx_iface exporter;
            if(exporter.fileExport(output.string(),data.sourceVersion,outputBinary,&data,false,strict))
                return fail("unqualified TABLE unexpectedly exported");
            std::ifstream saved(output,std::ios::binary);
            if(std::string(std::istreambuf_iterator<char>(saved),{})!="keep destination")
                return fail("refusal changed destination");
            if(data.tables.front().m_content.m_rows[0].m_cells[0].m_overrideFlags!=sample.bits)
                return fail("refusal changed caller model");
            ++refusals;
            dx_data clean;DRW_Line line;line.basePoint={1,2,3};line.secPoint={4,5,6};
            importer.cData=&clean;importer.currentBlock=clean.mBlock;importer.addLine(line);
            if(!exporter.fileExport(output.string(),data.sourceVersion,outputBinary,&clean,false,strict))
                return fail("same exporter retry");
            dx_iface verifier;dx_data restored;
            if(!verifier.fileImport(output.string(),&restored,false) || restored.mBlock->ent.size()!=1u)
                return fail("retry readback");
            const auto* parsed=dynamic_cast<const DRW_Line*>(restored.mBlock->ent.front());
            if(!parsed || parsed->basePoint.x!=1 || parsed->secPoint.z!=6)
                return fail("retry line mismatch");
            ++retries;

            // Isolate the mask from the minimal imported source's other
            // missing dependencies: this same fully authored TABLE exports
            // with zero, refuses the imported bits, then succeeds at zero.
            dx_data qualified;dx_iface qualifiedWriter;
            tableExportReuseDrawing(qualifiedWriter,qualified,0u,false);
            // The authored TABLE uses explicit parent 0x1f. Supply its
            // source BLOCK_RECORD so strict ownership resolution can map it.
            DRW_Block_Record modelSpace;modelSpace.handle=0x1fu;modelSpace.name="*Model_Space";
            qualified.blockRecords.push_back(modelSpace);
            addLegacyMergeTableProvider(qualifiedWriter,qualified,"*T500");
            auto& mask=qualified.tables.front().m_content.m_rows[0].m_cells[0].m_overrideFlags;
            if(mask!=0u || !qualifiedWriter.fileExport(output.string(),DRW::AC1018,outputBinary,&qualified,false,strict)
                || !tableExportReadback(output,outputBinary,0u,false))
                return fail("zero-mask TABLE baseline");
            mask=sample.bits;
            {std::ofstream sentinel(output,std::ios::binary);sentinel<<"keep destination";}
            if(qualifiedWriter.fileExport(output.string(),DRW::AC1018,outputBinary,&qualified,false,strict))
                return fail("nonzero-mask TABLE unexpectedly exported");
            std::ifstream blocked(output,std::ios::binary);
            if(std::string(std::istreambuf_iterator<char>(blocked),{})!="keep destination" || mask!=sample.bits)
                return fail("nonzero-mask refusal changed destination or caller");
            mask=0u;
            if(!qualifiedWriter.fileExport(output.string(),DRW::AC1018,outputBinary,&qualified,false,strict)
                || !tableExportReadback(output,outputBinary,0u,false))
                return fail("same TABLE corrected retry");
            ++counterfactuals;
        }
    }
    // ASCII can spell values outside the two-byte domain; binary cannot.
    // Failure must not poison the same import facade for a corrected source.
    for(const char* invalid:{"-32769","65536"}) {
        if(!write(input,sourceFor(invalid),false))return fail("invalid fixture write");
        Probe importer;dx_data rejected;
        if(importer.fileImport(input.string(),&rejected,false) || !rejected.tables.empty())
            return fail(std::string("out-of-range accepted: ")+invalid);
        if(!write(input,sourceFor("61152"),false))return fail("retry fixture write");
        dx_data corrected;
        if(!importer.fileImport(input.string(),&corrected,false) || corrected.tables.size()!=1u
            || corrected.tables.front().m_content.m_rows.size()!=1u
            || corrected.tables.front().m_content.m_rows[0].m_cells.size()!=1u
            || corrected.tables.front().m_content.m_rows[0].m_cells[0].m_overrideFlags!=0xeee0u)
            return fail("same importer corrected retry");
        ++retries;
    }
    std::cout<<"legacy TABLE 177 imports="<<imports<<" refusals="<<refusals<<" retries="<<retries
        <<" zero/nonzero/reset counterfactuals="<<counterfactuals<<'\n';
    return imports==16u && refusals==56u && retries==58u && counterfactuals==56u;
}

Tags compoundSource(const std::string& version,bool aliases) {
    Tags result{{0,"SECTION"},{2,"HEADER"},{9,"$ACADVER"},{1,version},{0,"ENDSEC"},
        {0,"SECTION"},{2,"ENTITIES"},{0,"ACAD_TABLE"},{5,"4F2"},
        {102,"{ACAD_XDICTIONARY"},{360,"B1"},{102,"}"},{330,"1F"},
        {100,"AcDbEntity"},{8,"0"},{100,"AcDbBlockReference"},{2,"*T1"},
        {10,"1"},{20,"2"},{30,"3"},{100,"AcDbTable"},{90,"2"},{91,"1"},{92,"1"},
        {0,"ENDSEC"},{0,"SECTION"},{2,"OBJECTS"},
        {0,"DICTIONARY"},{5,"C"},{330,"0"},{100,"AcDbDictionary"},{280,"0"},{281,"1"},
        {0,"DICTIONARY"},{5,"B1"},{330,"4F2"},{100,"AcDbDictionary"},{280,"1"},{281,"1"},
        {3,"ACAD_XREC_ROUNDTRIP"},{360,"B0"},
        {0,"XRECORD"},{5,"B0"},{102,"{ACAD_REACTORS"},{330,"B1"},{102,"}"},{330,"B1"},
        {100,"AcDbXrecord"},{280,"1"},{102,"ACAD_ROUNDTRIP_2008_TABLE_ENTITY"},
        {360,"A0"},{70,"2"},{90,"1"},{10,"0"},{20,"0"},{30,"0"},{90,"0"},{90,"19"},{361,"A1"}};
    const auto content=source(version,aliases?"aCdBtAbLeCoNtEnT":"TABLECONTENT");
    const auto begin=slot(content,0,aliases?"aCdBtAbLeCoNtEnT":"TABLECONTENT");
    result.insert(result.end(),content.begin()+static_cast<std::ptrdiff_t>(begin),content.end()-2);
    result.insert(result.end(),{{0,aliases?"aCdBtAbLeGeOmEtRy":"TABLEGEOMETRY"},{5,"A1"},{330,"B0"},
        {100,"AcDbTableGeometry"},{90,"1"},{91,"1"},{92,"1"},{93,"5"},{40,"22.5"},
        {41,"8.5"},{330,"A700"},{94,"1"},{10,"1"},{20,"2"},{30,"3"},
        {11,"4"},{21,"5"},{31,"6"},{43,"7"},{44,"8"},{45,"9"},{46,"10"},{95,"-7"},
        {0,"ENDSEC"},{0,"EOF"}});
    return result;
}

bool compoundTests(const std::filesystem::path& dir) {
    using State=dx_iface::TableSourceState;
    const auto path=dir/"compound.dxf",output=dir/"refused.dxf";
    const auto fail=[](const std::string& text) {std::cerr<<text<<'\n'; return false;};
    const std::vector<std::function<void(Tags&)>> faults{
        [](Tags& t){t[slot(t,360,"B1")].value="BAD";},
        [](Tags& t){t[slot(t,330,"4F2")].value="4F3";},
        [](Tags& t){t[slot(t,3,"ACAD_XREC_ROUNDTRIP")].value="UNKNOWN_KEY";},
        [](Tags& t){t[slot(t,360,"B0")].code=350;},
        [](Tags& t){t[slot(t,360,"B0")].value="A0";},
        [](Tags& t){t[slot(t,330,"B1")].value="4F2"; t[slot(t,330,"B1")].value="4F2";},
        [](Tags& t){t[slot(t,102,"ACAD_ROUNDTRIP_2008_TABLE_ENTITY")].value="UNKNOWN_TABLE_ENTITY";},
        [](Tags& t){t[slot(t,360,"A0")].code=340;},
        [](Tags& t){t[slot(t,361,"A1")].code=360;},
        [](Tags& t){t[slot(t,360,"A0")].value="A1"; t[slot(t,361,"A1")].value="A0";},
        [](Tags& t){t[slot(t,361,"A1")].value="A0";},
        [](Tags& t){t[slot(t,360,"A0")].value="0";},
        [](Tags& t){t[slot(t,361,"A1")].value="1000000A1";},
        [](Tags& t){t[slot(t,330,"B0")].value="B1";},
        [](Tags& t){t[slot(t,91,"1")].value="2";},
        [](Tags& t){t.insert(t.begin()+static_cast<std::ptrdiff_t>(slot(t,361,"A1")),{90,"123"});},
        [](Tags& t){const auto b=slot(t,0,"XRECORD"); const auto e=slot(t,0,"TABLECONTENT");
            Tags copy(t.begin()+static_cast<std::ptrdiff_t>(b),t.begin()+static_cast<std::ptrdiff_t>(e));
            t.insert(t.begin()+static_cast<std::ptrdiff_t>(e),copy.begin(),copy.end());},
        [](Tags& t){t[slot(t,5,"A1")].value="A0";},
        [](Tags& t){t[slot(t,5,"4F2")].value="1000004F2";},
        [](Tags& t){t[slot(t,330,"1F")].value="10000001F";},
        [](Tags& t){t[slot(t,330,"1F")].value="4F2";},
        [](Tags& t){t[slot(t,330,"1F")].value="A0";},
        [](Tags& t){t[slot(t,330,"1F")].value="0";},
        [](Tags& t){t[slot(t,309,"TABLECELL_END")].value="FUTURE_CELL_END";},
        [](Tags& t){const auto b=slot(t,0,"TABLECONTENT"); const auto e=slot(t,0,"TABLEGEOMETRY");
            t.erase(t.begin()+static_cast<std::ptrdiff_t>(b),t.begin()+static_cast<std::ptrdiff_t>(e));},
        [](Tags& t){const auto b=slot(t,0,"TABLEGEOMETRY");
            t.erase(t.begin()+static_cast<std::ptrdiff_t>(b),t.end()-2);},
        [](Tags& t){t.insert(t.end()-2,{{0,"DICTIONARY"},{5,"B2"},{330,"4F2"},
            {100,"AcDbDictionary"},{280,"1"},{281,"1"},{3,"ACAD_XREC_ROUNDTRIP"},{360,"B0"}});},
        [](Tags& t){t.erase(t.end()-2);}
    };
    unsigned routes=0u,negative=0u,refusals=0u,budgets=0u,extraRoutes=0u;
    std::size_t retained=0u,groups=0u,work=0u;
    for (const auto* version:{"AC1021","AC1024","AC1027","AC1032"})
    for (bool binary:{false,true}) for (bool aliases:{false,true}) {
        const Tags valid=compoundSource(version,aliases);
        if (!write(path,valid,binary)) return fail("could not author compound");
        Probe reader; dx_data data;
        if (!reader.fileImport(path.string(),&data,false)) return fail("valid compound import failed");
        const auto report=dx_iface::tableSourceReport(data);
        if (report.state!=State::StructurallyComplete || report.outputEligible || report.compounds!=1u
            || report.tables!=1u || report.contents!=1u || report.geometries!=1u || report.records!=10u
            || reader.tableSources!=1u || reader.tableCallbacks!=1u || data.tables.size()!=1u)
            return fail("compound correlation failed: state="+std::to_string(static_cast<int>(report.state))
                +" records="+std::to_string(report.records));
        retained=report.retainedBytes; groups=report.groups; work=report.examinedSlots;
        const auto& raw=DxIfaceTableSourceTestAccess::rawTable(data);
        const auto& content=DxIfaceTableSourceTestAccess::content(data);
        const auto& wrapper=DxIfaceTableSourceTestAccess::wrapper(data);
        const auto& geometry=DxIfaceTableSourceTestAccess::geometry(data);
        if (raw.name!="ACAD_TABLE" || raw.groups.size()!=16u || content.m_content.m_name!="Name-é"
            || !content.m_dxfMetadata || content.m_dxfMetadata->m_rows[0].m_cells[0].m_geometry.size()!=2u
            || wrapper.m_dataEntries.size()!=8u || wrapper.m_dataEntries[6].i_val()!=19
            || geometry.m_cells[0].m_contents[0].m_topLeft.z!=3)
            return fail("compound retained payload changed");
        ++routes;
        for (bool strict:{false,true}) {
            {std::ofstream sentinel(output,std::ios::binary); sentinel<<"keep destination";}
            dx_iface exporter;
            if (exporter.fileExport(output.string(),data.sourceVersion,binary,&data,false,strict))
                return fail("source correlation enabled unproved output");
            std::ifstream saved(output,std::ios::binary);
            if (std::string(std::istreambuf_iterator<char>(saved),{})!="keep destination")
                return fail("refusal replaced destination");
            dx_data clean; DRW_Line line; line.basePoint={1,2,3}; line.secPoint={4,5,6};
            reader.cData=&clean; reader.currentBlock=clean.mBlock; reader.addLine(line);
            if (!exporter.fileExport(output.string(),data.sourceVersion,binary,&clean,false,strict))
                return fail("same exporter retry failed");
            dx_iface verifier; dx_data restored;
            if (!verifier.fileImport(output.string(),&restored,false) || restored.mBlock->ent.size()!=1u)
                return fail("corrected output readback failed");
            const auto* parsed=dynamic_cast<const DRW_Line*>(restored.mBlock->ent.front());
            if (!parsed || parsed->basePoint.x!=1 || parsed->basePoint.y!=2 || parsed->basePoint.z!=3
                || parsed->secPoint.x!=4 || parsed->secPoint.y!=5 || parsed->secPoint.z!=6)
                return fail("retry LINE changed");
            ++refusals;
        }
        // Wrong-family and duplicate-record controls use canonical type names;
        // aliases are already independently covered by the positive routes.
        for (const auto& fault:faults) {
            Tags bad=compoundSource(version,false); fault(bad);
            if (!write(path,bad,binary)) return fail("could not author fault");
            dx_data rejected;
            (void)reader.fileImport(path.string(),&rejected,false);
            if (dx_iface::tableSourceReport(rejected).state==State::StructurallyComplete)
                return fail("malformed graph acquired structural readiness fault="+std::to_string(negative%faults.size()));
            if (!write(path,valid,binary)) return false;
            dx_data retry;
            if (!reader.fileImport(path.string(),&retry,false)
                || dx_iface::tableSourceReport(retry).state!=State::StructurallyComplete)
                return fail("same importer fresh-state retry failed");
            ++negative;
        }
        for (unsigned limit=0;limit!=5u;++limit) {
            dx_data limited;
            DxIfaceTableSourceTestAccess::limits(limited,limit==0u?9u:100000u,
                limit==1u?groups-1u:4000000u,limit==2u?retained-1u:64u*1024u*1024u,
                limit==3u?work-1u:4000000u);
            if (limit==4u) DxIfaceTableSourceTestAccess::limits(limited,10u,groups,retained,work);
            if (!reader.fileImport(path.string(),&limited,false)) return fail("capture budget made tolerant import fail");
            const auto state=dx_iface::tableSourceReport(limited).state;
            if (state!=(limit==4u?State::StructurallyComplete:limit==3u?State::WorkLimit:State::CaptureFailed))
                return fail("capture boundary mismatch limit="+std::to_string(limit)+" state="+std::to_string(static_cast<int>(state)));
            ++budgets;
        }
        // The same key belongs to other entity families, too. Such a
        // dictionary is a retained candidate, not another TABLE wrapper.
        Tags other=valid;
        other.insert(other.end()-2,{{0,"DICTIONARY"},{5,"B2"},{330,"33"},
            {100,"AcDbDictionary"},{280,"1"},{281,"1"},{3,"ACAD_XREC_ROUNDTRIP"},{360,"B3"},
            {0,"XRECORD"},{5,"B3"},{330,"B2"},{100,"AcDbXrecord"},{280,"1"},
            {102,"OTHER_ENTITY_ROUNDTRIP"},{70,"4"}});
        if (!write(path,other,binary)) return false;
        dx_data otherData;
        if (!reader.fileImport(path.string(),&otherData,false)
            || dx_iface::tableSourceReport(otherData).state!=State::StructurallyComplete
            || dx_iface::tableSourceReport(otherData).dictionaryCandidates!=2u)
            return fail("unrelated roundtrip dictionary confused table selection");
        ++extraRoutes;
        // OBJECTS before ENTITIES must correlate after the actual import,
        // rather than rely on whether the parent callback already happened.
        const auto entities=slot(valid,2,"ENTITIES")-1u, objects=slot(valid,2,"OBJECTS")-1u;
        Tags reordered(valid.begin(),valid.begin()+static_cast<std::ptrdiff_t>(entities));
        reordered.insert(reordered.end(),valid.begin()+static_cast<std::ptrdiff_t>(objects),valid.end()-1);
        reordered.insert(reordered.end(),valid.begin()+static_cast<std::ptrdiff_t>(entities),valid.begin()+static_cast<std::ptrdiff_t>(objects));
        reordered.push_back({0,"EOF"});
        if (!write(path,reordered,binary)) return false;
        dx_data reorderedData;
        if (!reader.fileImport(path.string(),&reorderedData,false)
            || dx_iface::tableSourceReport(reorderedData).state!=State::StructurallyComplete)
            return fail("source capture depended on section callback order");
        ++extraRoutes;
        Tags multiple=valid;
        Tags secondTable(valid.begin()+static_cast<std::ptrdiff_t>(entities+2u),valid.begin()+static_cast<std::ptrdiff_t>(objects-1u));
        Tags secondObjects(valid.begin()+static_cast<std::ptrdiff_t>(slot(valid,5,"B1")-1u),valid.end()-2);
        for (auto* tags:{&secondTable,&secondObjects}) for (auto& tag:*tags) {
            if (tag.code!=5 && tag.code!=330 && tag.code!=360 && tag.code!=361) continue;
            for (const auto& mapping:std::array<std::pair<const char*,const char*>,5>{{
                    {"4F2","4F3"},{"B1","B4"},{"B0","B5"},{"A0","A2"},{"A1","A3"}}})
                if (tag.value==mapping.first) {tag.value=mapping.second; break;}
        }
        multiple.insert(multiple.end()-2,secondObjects.begin(),secondObjects.end());
        multiple.insert(multiple.begin()+static_cast<std::ptrdiff_t>(objects-1u),secondTable.begin(),secondTable.end());
        if (!write(path,multiple,binary)) return false;
        dx_data multipleData;
        if (!reader.fileImport(path.string(),&multipleData,false)
            || dx_iface::tableSourceReport(multipleData).state!=State::StructurallyComplete
            || dx_iface::tableSourceReport(multipleData).compounds!=2u)
            return fail("multiple table compounds failed to correlate");
        ++extraRoutes;
        Tags attached=valid;
        attached.insert(attached.begin()+static_cast<std::ptrdiff_t>(objects-1u),{
            {0,"ATTRIB"},{5,"D0"},{330,"4F2"},{100,"AcDbEntity"},{8,"0"},{100,"AcDbText"},
            {10,"0"},{20,"0"},{30,"0"},{40,"1"},{1,"attribute"},{100,"AcDbAttribute"},{2,"tag"},{70,"0"},
            {0,"SEQEND"},{5,"D1"},{330,"4F2"},{100,"AcDbEntity"},{8,"0"}});
        if (!write(path,attached,binary)) return false;
        dx_data attachedData;
        if (!reader.fileImport(path.string(),&attachedData,false)
            || dx_iface::tableSourceReport(attachedData).state!=State::UnsupportedProfile
            || DxIfaceTableSourceTestAccess::rawTable(attachedData).groups.size()!=16u
            || DxIfaceTableSourceTestAccess::table(attachedData).attlist.size()!=1u
            || !DxIfaceTableSourceTestAccess::table(attachedData).seqEndEntity)
            return fail("parent raw capture claimed separate attribute/footer records");
        ++extraRoutes;
    }
    const auto valid=compoundSource("AC1032",false); if (!write(path,valid,false)) return false;
    Probe reader; dx_data accumulated;
    if (!reader.fileImport(path.string(),&accumulated,false) || !reader.fileImport(path.string(),&accumulated,false)
        || dx_iface::tableSourceReport(accumulated).state!=State::ContextMismatch)
        return fail("appended generations were qualified");
    dx_data fresh; if (!reader.fileImport(path.string(),&fresh,false)) return false;
    ++fresh.importGeneration;
    if (dx_iface::tableSourceReport(fresh).state!=State::ContextMismatch) return fail("edited generation was qualified");
    dx_data throwing; reader.throwOnTable=true;
    bool threw=false; try {(void)reader.fileImport(path.string(),&throwing,false);} catch (const std::runtime_error&) {threw=true;}
    if (!threw || dx_iface::tableSourceReport(throwing).state!=State::ImportFailed) return fail("callback unwind left open receipt");
    reader.throwOnTable=false; dx_data recovered;
    if (!reader.fileImport(path.string(),&recovered,false)
        || dx_iface::tableSourceReport(recovered).state!=State::StructurallyComplete) return fail("exception recovery failed");
    Probe legacy; legacy.optIn=false; dx_data legacyData;
    if (!legacy.fileImport(path.string(),&legacyData,false) || legacy.tableSources!=0u || legacy.tableCallbacks!=1u
        || legacyData.tables.size()!=1u || dx_iface::tableSourceReport(legacyData).state==State::StructurallyComplete)
        return fail("non-opt-in consumer path changed");
    Probe mutation; mutation.mutateTable=true; dx_data mutated;
    if (!mutation.fileImport(path.string(),&mutated,false)
        || DxIfaceTableSourceTestAccess::table(mutated).name!="*T1"
        || mutated.tables.front().name!="mutated-after-source-capture") return fail("source baseline followed typed callback mutation");
    mutation.content.front().m_content.m_name="edited consumer copy";
    mutation.content.front().m_content.m_rows[0].m_cells[0].m_contents[0].m_text="edited nested copy";
    mutation.content.front().m_dxfMetadata.reset();
    mutated.xRecords.front().m_dataEntries[6]=DRW_Variant(90,25);
    if (DxIfaceTableSourceTestAccess::content(mutated).m_content.m_name!="Name-é"
        || DxIfaceTableSourceTestAccess::content(mutated).m_content.m_rows[0].m_cells[0].m_contents[0].m_text!="TABLEFORMAT_END \n text-é"
        || !DxIfaceTableSourceTestAccess::content(mutated).m_dxfMetadata
        || DxIfaceTableSourceTestAccess::wrapper(mutated).m_dataEntries[6].i_val()!=19)
        return fail("owned baseline followed editable consumer payload");
    // No live-source/output equivalence is claimed by this structural report.
    if (dx_iface::tableSourceReport(mutated).state!=State::StructurallyComplete
        || dx_iface::tableSourceReport(mutated).outputEligible)
        return fail("frozen structural report was confused with live/output admission");
    dx_data direct; reader.cData=&direct; reader.currentBlock=direct.mBlock;
    reader.addDxfTableSource(DxIfaceTableSourceTestAccess::table(recovered),DxIfaceTableSourceTestAccess::rawTable(recovered));
    if (dx_iface::tableSourceReport(direct).state!=State::ContextMismatch) return fail("direct source callback fabricated import");
    Probe padded; padded.paddedRaw=true; dx_data byteLimited;
    DxIfaceTableSourceTestAccess::limits(byteLimited,100000u,4000000u,64u*1024u);
    if (!padded.fileImport(path.string(),&byteLimited,false)
        || dx_iface::tableSourceReport(byteLimited).state!=State::CaptureFailed
        || dx_iface::tableSourceReport(byteLimited).tables!=0u)
        return fail("adapter copied uncharged bytes beyond embedded NUL");
    dx_data scanLimited; DxIfaceTableSourceTestAccess::limits(scanLimited,100000u,4000000u,64u*1024u*1024u,8u);
    if (!reader.fileImport(path.string(),&scanLimited,false)
        || dx_iface::tableSourceReport(scanLimited).state!=State::CaptureFailed)
        return fail("candidate selection work was not cumulatively bounded");
    for (bool binary:{false,true}) {
        Tags parentOnly(valid.begin(),valid.begin()+static_cast<std::ptrdiff_t>(slot(valid,2,"OBJECTS")-1u));
        parentOnly.insert(parentOnly.end()-1,{300,std::string(100000u,'r')});
        parentOnly.push_back({0,"EOF"});
        if (!write(path,parentOnly,binary)) return false;
        Probe sourceProbe; sourceProbe.forceOptIn=true; dx_data limited;
        sourceProbe.cData=&limited; sourceProbe.currentBlock=limited.mBlock;
        // Leave room for the existing current-token + worst-case semantic
        // output reservation. Only the additional retained raw parent should
        // cross this boundary; ordinary token acquisition is not free.
        const std::size_t byteBudget=650000u;
        dxfRW publicReader(path.string().c_str()); publicReader.setDxfReadRetainedByteBudget(byteBudget);
        if (publicReader.read(&sourceProbe,false) || sourceProbe.tableSources!=0u || sourceProbe.tableCallbacks!=0u)
            return fail("raw TABLE budget published a partial parent callback");
        publicReader.setDxfReadRetainedByteBudget(2u*1024u*1024u); dx_data corrected;
        sourceProbe.cData=&corrected; sourceProbe.currentBlock=corrected.mBlock;
        if (!publicReader.read(&sourceProbe,false) || sourceProbe.tableSources!=1u || sourceProbe.tableCallbacks!=1u
            || sourceProbe.largestTableSourceString!=100000u)
            return fail("same public reader raw-parent budget retry failed");
        Probe noCopy; noCopy.optIn=false; dx_data typedOnly;
        noCopy.cData=&typedOnly; noCopy.currentBlock=typedOnly.mBlock;
        publicReader.setDxfReadRetainedByteBudget(byteBudget);
        const bool typedRead=publicReader.read(&noCopy,false);
        if (!typedRead || noCopy.tableSources!=0u || noCopy.tableCallbacks!=1u)
            return fail("non-opt-in callback boundary failed: binary="+std::to_string(binary)
                +" error="+std::to_string(publicReader.getError())+" source="+std::to_string(noCopy.tableSources)
                +" typed="+std::to_string(noCopy.tableCallbacks));
    }
    std::cout<<"TABLE compound: "<<routes<<" source routes; "<<negative<<" graph refusal/fresh-state retries; "
        <<refusals<<" atomic export refusals/LINE readbacks; "<<budgets<<" budget boundaries; "<<extraRoutes
        <<" candidate/order/multiple/attribute routes; generation/unwind/2D/frozen-source/NUL/selection controls\n";
    return routes==16u && negative==448u && refusals==32u && budgets==80u && extraRoutes==64u;
}

DRW_TableContentDxfMetadata& mutableMetadata(DRW_TableContentObject& o) {
    // Only called on freshly allocated mutable test companions, never on
    // the adapter's private const baseline or the library's original object.
    return *const_cast<DRW_TableContentDxfMetadata*>(o.m_dxfMetadata.get());
}

bool contentProofTests(const std::filesystem::path& dir) {
    using Kind=dxfTableContent::ReferenceKind;
    using State=dx_iface::TableSourceState;
    const auto path=dir/"proof.dxf";
    const auto fail=[](const std::string& text) {std::cerr<<text<<'\n';return false;};
    std::vector<std::function<void(DRW_TableContentObject&)>> faults;
#define OBJECT_INT(member) faults.emplace_back([](DRW_TableContentObject& o){++o.member;})
#define CORE_INT(member) faults.emplace_back([](DRW_TableContentObject& o){++o.m_content.member;})
#define CELL_INT(member) faults.emplace_back([](DRW_TableContentObject& o){++o.m_content.m_rows[0].m_cells[0].member;})
#define CELL_BOOL(member) faults.emplace_back([](DRW_TableContentObject& o){auto& v=o.m_content.m_rows[0].m_cells[0].member;v=!v;})
    OBJECT_INT(flags); OBJECT_INT(xDictHandle);
    CORE_INT(m_tableStyleHandle); CORE_INT(m_overrideStyleType);
    for (const auto& edit:std::vector<std::function<void(DRW_TableContentObject&)>>{
        [](auto& o){o.m_parseComplete=false;},[](auto& o){o.m_semanticContentComplete=true;},
        [](auto& o){o.name="injected";},[](auto& o){o.reactorHandles.push_back(1u);},
        [](auto& o){o.m_content.m_name+="changed";},[](auto& o){o.m_content.m_description+="changed";},
        [](auto& o){o.m_content.m_fieldHandles.push_back(5u);},[](auto& o){o.m_content.m_subrecordRanges.emplace_back();},
        [](auto& o){o.m_content.m_columns[0].m_name+="changed";},[](auto& o){++o.m_content.m_columns[0].m_width;},
        [](auto& o){++o.m_content.m_columns[0].m_styleId;},[](auto& o){++o.m_content.m_columns[0].m_overrideStyleType;},
        [](auto& o){++o.m_content.m_rows[0].m_height;},[](auto& o){++o.m_content.m_rows[0].m_styleId;},
        [](auto& o){++o.m_content.m_rows[0].m_overrideStyleType;},[](auto& o){++o.m_content.m_mergedRanges[0].m_rightColumn;},
        [](auto& o){o.m_content.m_rows[0].m_cells[0].m_toolTip+="changed";},
        [](auto& o){o.m_content.m_rows[0].m_cells[0].m_textStyleName+="changed";},
        [](auto& o){o.m_content.m_rows[0].m_cells[0].m_geometryTopLeft.x=-0.0;},
        [](auto& o){o.m_content.m_rows[0].m_cells[0].m_geometryCenter.z=1;},
        [](auto& o){++o.m_content.m_rows[0].m_cells[0].m_borders[5].m_lineWeight;},
        [](auto& o){o.m_content.m_rows[0].m_cells[0].m_borders[5].m_visible=false;},
        [](auto& o){++o.m_content.m_rows[0].m_cells[0].m_borders[5].m_colorRgb;},
        [](auto& o){++o.m_content.m_rows[0].m_cells[0].m_borders[5].m_colorMethod;},
        [](auto& o){++o.m_content.m_rows[0].m_cells[0].m_attributes[0].m_attdefHandle;},
        [](auto& o){++o.m_content.m_rows[0].m_cells[0].m_attributes[0].m_index;},
        [](auto& o){++o.m_content.m_rows[0].m_cells[0].m_attributes[0].m_contentIndex;},
        [](auto& o){o.m_content.m_rows[0].m_cells[0].m_attributes[0].m_text+="changed";},
        [](auto& o){++o.m_content.m_rows[0].m_cells[0].m_contents[0].m_type;},
        [](auto& o){++o.m_content.m_rows[0].m_cells[0].m_contents[0].m_handle;},
        [](auto& o){o.m_content.m_rows[0].m_cells[0].m_contents[0].m_text+="changed";},
        [](auto& o){o.m_dxfMetadata.reset();}}) faults.push_back(edit);
    CELL_INT(m_flags);CELL_INT(m_type);CELL_INT(m_edgeFlags);CELL_BOOL(m_isMerged);CELL_BOOL(m_autoFit);
    CELL_INT(m_mergedWidth);CELL_INT(m_mergedHeight);CELL_INT(m_rotation);CELL_INT(m_styleId);CELL_INT(m_overrideStyleType);
    CELL_INT(m_virtualEdgeFlags);CELL_INT(m_overrideFlags);CELL_INT(m_valueHandle);CELL_INT(m_textStyleHandle);
    CELL_INT(m_textStyleOverrideHandle);CELL_INT(m_blockHandle);CELL_BOOL(m_hasLinkedData);CELL_INT(m_dataLinkHandle);
    CELL_INT(m_linkedDataRowCount);CELL_INT(m_linkedDataColumnCount);CELL_INT(m_linkedDataUnknown);CELL_INT(m_blockScale);
    CELL_INT(m_width);CELL_INT(m_height);CELL_INT(m_geometryFlags);CELL_INT(m_geometryHandle);CELL_INT(m_geometryRecordFlags);
    CELL_INT(m_contentWidth);CELL_INT(m_contentHeight);CELL_INT(m_geometryWidth);CELL_INT(m_geometryHeight);
    CELL_INT(m_textColorRgb);CELL_INT(m_textColorMethod);CELL_INT(m_fillColorRgb);CELL_INT(m_fillColorMethod);
    CELL_BOOL(m_backgroundEnabled);CELL_INT(m_textAlignment);CELL_INT(m_textHeight);
#undef OBJECT_INT
#undef CORE_INT
#undef CELL_INT
#undef CELL_BOOL
    using Meta=DRW_TableContentDxfMetadata;
    const std::vector<std::function<void(Meta&)>> metadataFaults{
        [](auto& m){++m.m_linkedDataUnknown92;},[](auto& m){++m.m_columns[0].m_customData;},
        [](auto& m){m.m_columns[0].m_customItems[0].m_name+="changed";},
        [](auto& m){++m.m_rows[0].m_scope.m_customData;},[](auto& m){++m.m_rows[0].m_cells[0].m_scope.m_customData;},
        [](auto& m){++m.m_rows[0].m_cells[0].m_geometry[1].m_topLeft.z;},
        [](auto& m){++m.m_rows[0].m_cells[0].m_geometry[1].m_center.y;},
        [](auto& m){++m.m_rows[0].m_cells[0].m_geometry[1].m_contentWidth;},
        [](auto& m){++m.m_rows[0].m_cells[0].m_geometry[1].m_contentHeight;},
        [](auto& m){++m.m_rows[0].m_cells[0].m_geometry[1].m_width;},
        [](auto& m){++m.m_rows[0].m_cells[0].m_geometry[1].m_height;},
        [](auto& m){++m.m_rows[0].m_cells[0].m_geometry[1].m_unknown;},
        [](auto& m){m.m_rows[0].m_cells[0].m_contentFormats[0].reset();},
        [](auto& m){m.m_rows[0].m_cells[0].m_contentFormats[1]=std::make_shared<DRW_TableStyleContentFormat>();},
        [](auto& m){++m.m_tableStyle.m_type;},[](auto& m){m.m_rows[0].m_scope.m_customItems.clear();}
    };
    for (const auto& edit:metadataFaults) faults.emplace_back([edit](auto& o){edit(mutableMetadata(o));});
    const std::vector<std::function<void(DRW_CadValue&)>> valueFaults{
        [](auto& v){++v.m_formatFlags;},[](auto& v){++v.m_dataType;},[](auto& v){++v.m_dataSize;},
        [](auto& v){++v.m_unitType;},[](auto& v){v.m_value=DRW_Variant(91,1);},
        [](auto& v){v.m_formatString+="changed";},[](auto& v){v.m_valueString+="changed";},
        [](auto& v){++v.m_handle;},[](auto& v){v.m_rawData.push_back(7u);}
    };
    for (const auto& edit:valueFaults) {
        faults.emplace_back([edit](auto& o){edit(o.m_content.m_rows[0].m_cells[0].m_contents[0].m_value);});
        faults.emplace_back([edit](auto& o){edit(mutableMetadata(o).m_columns[0].m_customItems[0].m_value);});
    }
    const std::vector<std::function<void(DRW_TableStyleCellStyle&)>> styleFaults{
        [](auto& s){++s.m_type;},[](auto& s){s.m_hasData=!s.m_hasData;},
        [](auto& s){++s.m_propertyOverrideFlags;},[](auto& s){++s.m_mergeFlags;},
        [](auto& s){++s.m_backgroundColor;},[](auto& s){s.m_backgroundColorCmc.m_name="injected";},
        [](auto& s){++s.m_contentLayout;},[](auto& s){++s.m_marginOverrideFlags;},
        [](auto& s){++s.m_verticalMargin;},[](auto& s){++s.m_horizontalMargin;},
        [](auto& s){++s.m_bottomMargin;},[](auto& s){++s.m_rightMargin;},
        [](auto& s){++s.m_marginHorizontalSpacing;},[](auto& s){++s.m_marginVerticalSpacing;},
        [](auto& s){++s.m_id;},[](auto& s){++s.m_styleClass;},[](auto& s){s.m_name="injected";},
        [](auto& s){++s.m_borders[0].m_edgeFlags;},[](auto& s){++s.m_borders[0].m_propertyOverrideFlags;},
        [](auto& s){++s.m_borders[0].m_borderType;},[](auto& s){++s.m_borders[0].m_color;},
        [](auto& s){++s.m_borders[0].m_lineWeight;},[](auto& s){++s.m_borders[0].m_lineTypeHandle;},
        [](auto& s){s.m_borders[0].m_visible=0;},[](auto& s){++s.m_borders[0].m_doubleLineSpacing;},
        [](auto& s){s.m_borders[0].m_colorCmc.m_bookName="injected";}
    };
    for (const auto& edit:styleFaults) faults.emplace_back([edit](auto& o){edit(mutableMetadata(o).m_columns[0].m_style);});
    const std::vector<std::function<void(DRW_TableStyleContentFormat&)>> formatFaults{
        [](auto& f){++f.m_propertyOverrideFlags;},[](auto& f){++f.m_propertyFlags;},
        [](auto& f){++f.m_valueDataType;},[](auto& f){++f.m_valueUnitType;},
        [](auto& f){f.m_valueFormatString+="changed";},[](auto& f){++f.m_rotation;},
        [](auto& f){++f.m_blockScale;},[](auto& f){++f.m_cellAlignment;},[](auto& f){++f.m_contentColor;},
        [](auto& f){++f.m_textStyleHandle;},[](auto& f){++f.m_textHeight;},
        [](auto& f){++f.m_contentColorCmc.m_rgb;},[](auto& f){++f.m_contentColorCmc.m_method;},
        [](auto& f){++f.m_contentColorCmc.m_flags;},[](auto& f){++f.m_contentColorCmc.m_reservedIndex;},
        [](auto& f){f.m_contentColorCmc.m_name="injected";},[](auto& f){f.m_contentColorCmc.m_bookName="injected";}
    };
    for (const auto& edit:formatFaults) {
        faults.emplace_back([edit](auto& o){edit(mutableMetadata(o).m_columns[0].m_style.m_contentFormat);});
        faults.emplace_back([edit](auto& o){edit(*const_cast<DRW_TableStyleContentFormat*>(
            mutableMetadata(o).m_rows[0].m_cells[0].m_contentFormats[0].get()));});
    }
    unsigned routes=0u,mismatches=0u,wireFailures=0u,valueRoleRoutes=0u,primitiveRoutes=0u;
    for (const char* version:{"AC1021","AC1024","AC1027","AC1032"}) for (bool binary:{false,true}) {
        const auto valid=compoundSource(version,false); if (!write(path,valid,binary)) return false;
        Probe probe; dx_data baseline;
        if (!probe.fileImport(path.string(),&baseline,false)) return fail("proof source import failed");
        const auto report=dx_iface::tableSourceReport(baseline);
        if (report.state!=State::StructurallyComplete || report.contentRawMatches!=1u
            || report.nonnullUnknownContentReferences!=1u || report.outputEligible) return fail("canonical proof absent");
        const auto& refs=DxIfaceTableSourceTestAccess::references(baseline);
        std::array<unsigned,static_cast<std::size_t>(Kind::Count)> expected{{1,1,3,2,1,1,1,2,1,0,1,3}};
        if (refs.size()!=17u) return fail("reference roles missing");
        std::size_t previous=0u;
        for (std::size_t i=0;i<refs.size();++i) {
            const auto& r=refs[i];
            const auto& group=probe.raw[0].groups[r.groupIndex];
            if ((i && r.groupIndex<=previous) || group.code()!=r.code) return fail("role span order changed");
            previous=r.groupIndex;
            if (r.kind==Kind::LocalStyleId && (group.type()!=DRW_Variant::INTEGER
                    || group.i_val()!=static_cast<int>(r.value))) return fail("local style ID treated as handle");
        }
        for (std::size_t k=0;k<expected.size();++k)
            if (report.contentReferenceSlots[k]!=expected[k]) return fail("role census differs");
        std::size_t rawHandleSlots=0u;
        for (const auto& group:probe.raw[0].groups) if (isDxfHandleCode(group.code())) ++rawHandleSlots;
        if (rawHandleSlots+expected[static_cast<std::size_t>(Kind::LocalStyleId)]!=refs.size())
            return fail("admitted source has an unclassified handle slot");
        ++routes;
        for (const auto& edit:faults) {
            probe.alterContent=edit; dx_data rejected;
            if (!probe.fileImport(path.string(),&rejected,false)) return fail("typed mutation changed read outcome");
            const auto result=dx_iface::tableSourceReport(rejected);
            if (result.state!=State::RawTypedMismatch || result.contentRawMatches!=0u || result.outputEligible)
                return fail("typed mutation acquired source proof index="+std::to_string(mismatches%faults.size()));
            probe.alterContent={}; dx_data restored;
            if (!probe.fileImport(path.string(),&restored,false)
                || dx_iface::tableSourceReport(restored).state!=State::StructurallyComplete)
                return fail("canonical-source same-facade recovery failed");
            ++mismatches;
        }
        const std::vector<std::function<void(DRW_RawDxfObject&)>> wireFaults{
            [](auto& raw){raw.hasRawValues=!raw.hasRawValues;},
            [](auto& raw){raw.groups[3]=DRW_Variant(1,std::string("different name"));},
            [](auto& raw){raw.rawValues[3]="different physical spelling";},
            [](auto& raw){raw.rawValues[5]="1\n0\nEOF";},
            [](auto& raw){raw.groups.pop_back();raw.rawValues.pop_back();}
        };
        for (const auto& edit:wireFaults) {
            probe.alterContentRaw=edit; dx_data rejected;
            if (!probe.fileImport(path.string(),&rejected,false)
                || dx_iface::tableSourceReport(rejected).state!=State::RawTypedMismatch)
                return fail("raw/value or encoding mismatch acquired canonical proof");
            probe.alterContentRaw={}; ++wireFailures;
        }
        dx_data limited; DxIfaceTableSourceTestAccess::proofLimit(limited,report.contentProofSlots-1u);
        if (!probe.fileImport(path.string(),&limited,false)
            || dx_iface::tableSourceReport(limited).state!=State::CaptureFailed) return fail("proof-work cap bypassed");
        dx_data exact; DxIfaceTableSourceTestAccess::proofLimit(exact,report.contentProofSlots);
        if (!probe.fileImport(path.string(),&exact,false)
            || dx_iface::tableSourceReport(exact).state!=State::StructurallyComplete) return fail("exact proof-work boundary failed");
        for (unsigned mode=0u;mode<4u;++mode) {
            Tags variant=valid;
            if (mode==0u) {
                const auto start=slot(variant,0,"TABLECONTENT")+1u;
                for (const auto& r:refs) {
                    if (r.kind==Kind::Self || r.kind==Kind::Owner) continue;
                    if (variant[start+r.groupIndex].code!=r.code) return fail("reference span was not exact source slot");
                    variant[start+r.groupIndex].value="0";
                }
            } else {
                const auto valueStart=slot(variant,301,"DATAMAP_VALUE");
                variant[valueStart+2u].value="64";
                variant[valueStart+3u].code=330; variant[valueStart+3u].value=mode==1u?"F001":"0";
                if (mode==3u) {
                    variant[valueStart+1u].value="1";
                    variant.erase(variant.begin()+static_cast<std::ptrdiff_t>(valueStart+3u));
                }
            }
            if (!write(path,variant,binary)) return false;
            dx_data valueData;
            if (!probe.fileImport(path.string(),&valueData,false)) return fail("value role control import failed");
            const auto observed=dx_iface::tableSourceReport(valueData);
            if (observed.state!=State::StructurallyComplete
                || observed.contentReferenceSlots[static_cast<std::size_t>(Kind::ObjectId)]!=(mode==1u||mode==2u?1u:0u)
                || (mode==0u && observed.nonnullUnknownContentReferences!=0u))
                return fail("null/suppressed/ObjectID/local-ID role differs");
            ++valueRoleRoutes;
        }
        for (int type:{0,2,8,16,32}) {
            Tags primitive=valid;
            const auto valueSlot=slot(primitive,1,"TABLEFORMAT_END ^J text-é");
            primitive[valueSlot-2u].value="0"; primitive[valueSlot-1u].value=std::to_string(type);
            primitive.erase(primitive.begin()+static_cast<std::ptrdiff_t>(valueSlot));
            Tags payload;
            if (type==0) payload={{91,"-1234"}};
            else if (type==2) payload={{140,"-0.0"}};
            else if (type==8) payload={{92,"8"},{310,"010203AB04CD05EF"}};
            else if (type==16) payload={{92,"16"},{11,"1.25"},{21,"-2.5"}};
            else payload={{92,"24"},{11,"1.25"},{21,"-2.5"},{31,"3.75"}};
            primitive.insert(primitive.begin()+static_cast<std::ptrdiff_t>(valueSlot),payload.begin(),payload.end());
            if (!write(path,primitive,binary)) return false;
            dx_data primitiveData;
            if (!probe.fileImport(path.string(),&primitiveData,false)
                || dx_iface::tableSourceReport(primitiveData).state!=State::StructurallyComplete)
                return fail("primitive exact payload source proof failed type="+std::to_string(type));
            ++primitiveRoutes;
        }
    }
    if (!write(path,compoundSource("AC1032",false),false)) return false;
    Probe aliases; aliases.keepMutableAliases=true; dx_data frozen;
    if (!aliases.fileImport(path.string(),&frozen,false)) return false;
    aliases.mutableAlias->m_columns[0].m_customData=777;
    aliases.mutableAlias->m_rows[0].m_cells[0].m_geometry[0].m_topLeft.z=999;
    aliases.mutableFormatAlias->m_textStyleHandle=0xDEADu;
    const auto& retained=DxIfaceTableSourceTestAccess::content(frozen);
    if (retained.m_dxfMetadata.get()==aliases.mutableAlias.get()
        || retained.m_dxfMetadata->m_columns[0].m_customData!=-11
        || retained.m_dxfMetadata->m_rows[0].m_cells[0].m_geometry[0].m_topLeft.z!=3
        || retained.m_dxfMetadata->m_rows[0].m_cells[0].m_contentFormats[0]->m_textStyleHandle!=0xC101u
        || dx_iface::tableSourceReport(frozen).state!=State::StructurallyComplete)
        return fail("mutable metadata/format alias changed the frozen source proof");
    struct RejectingSink final : dxfTableContent::ReferenceSink {
        unsigned accepted=0u;
        bool add(const dxfTableContent::Reference&) override {if (accepted==2u)return false; ++accepted;return true;}
    } sink;
    std::istringstream stream; dxfReaderAscii decoder(&stream); decoder.setVersion("AC1032",true);
    auto budget=std::make_shared<DxfReadRetainedBudget>(64u*1024u*1024u); decoder.setRetainedByteBudget(budget);
    DRW_TableContentObject unpublished; bool decoded=false;
    {dxfTableContent::Decoder source(aliases.raw[0],decoder,&sink);decoded=source.decode(unpublished);}
    if (decoded || sink.accepted!=2u || unpublished.m_parseComplete || unpublished.m_dxfMetadata || budget->used()!=0u)
        return fail("failed reference observer published partial source or leaked text lease");
    std::cout<<"TABLECONTENT source proof: "<<routes<<" exact role routes; "<<faults.size()<<" typed fault kinds; "
        <<mismatches<<" mutation/restoration pairs; "<<wireFailures<<" raw/encoding refusals; "<<valueRoleRoutes
        <<" null/ObjectID/suppressed/local-ID routes; "<<primitiveRoutes
        <<" primitive payload routes; exact work boundaries; mutable-alias and observer rollback\n";
    return routes==8u && mismatches==faults.size()*routes && wireFailures==40u && valueRoleRoutes==32u && primitiveRoutes==40u;
}

Tags bindingSource(const std::string& version) {
    Tags tags=compoundSource(version,false);
    tags[slot(tags,330,"A700")].value="0"; // do not guess the unknown content geometry role
    const Tags tables{{0,"SECTION"},{2,"TABLES"},
        {0,"TABLE"},{2,"BLOCK_RECORD"},{5,"10"},{330,"0"},{100,"AcDbSymbolTable"},{70,"3"},
        {0,"BLOCK_RECORD"},{5,"1F"},{330,"10"},{100,"AcDbSymbolTableRecord"},{100,"AcDbBlockTableRecord"},{2,"*Model_Space"},{70,"0"},
        {0,"BLOCK_RECORD"},{5,"B100"},{330,"10"},{100,"AcDbSymbolTableRecord"},{100,"AcDbBlockTableRecord"},{2,"TABLE-BLOCK"},{70,"0"},
        {0,"BLOCK_RECORD"},{5,"B200"},{330,"10"},{100,"AcDbSymbolTableRecord"},{100,"AcDbBlockTableRecord"},{2,"*T1"},{70,"0"},{0,"ENDTAB"},
        {0,"TABLE"},{2,"STYLE"},{5,"20"},{330,"0"},{100,"AcDbSymbolTable"},{70,"1"},
        {0,"STYLE"},{5,"C101"},{330,"20"},{100,"AcDbSymbolTableRecord"},{100,"AcDbTextStyleTableRecord"},
        {2,"TableFont-é"},{70,"0"},{40,"0"},{41,"1"},{50,"0"},{71,"0"},{42,"1"},{3,"txt"},{4,""},{0,"ENDTAB"},
        {0,"TABLE"},{2,"LTYPE"},{5,"21"},{330,"0"},{100,"AcDbSymbolTable"},{70,"1"},
        {0,"LTYPE"},{5,"C102"},{330,"21"},{100,"AcDbSymbolTableRecord"},{100,"AcDbLinetypeTableRecord"},
        {2,"TABLE-LTYPE"},{70,"0"},{3,"binding line type"},{72,"65"},{73,"0"},{40,"0"},{0,"ENDTAB"},{0,"ENDSEC"}};
    tags.insert(tags.begin()+static_cast<std::ptrdiff_t>(slot(tags,2,"ENTITIES")-1u),tables.begin(),tables.end());
    Tags blocks{{0,"SECTION"},{2,"BLOCKS"},{0,"BLOCK"},{5,"30"},{330,"B100"},
        {100,"AcDbEntity"},{8,"0"},{100,"AcDbBlockBegin"},{2,"TABLE-BLOCK"},{70,"0"},
        {10,"0"},{20,"0"},{30,"0"},{3,"TABLE-BLOCK"},{1,""}};
    for (const auto* handle:{"D001","D002"}) blocks.insert(blocks.end(),{
        {0,"ATTDEF"},{5,handle},{330,"B100"},{100,"AcDbEntity"},{8,"0"},{100,"AcDbText"},
        {10,"0"},{20,"0"},{30,"0"},{40,"1"},{1,"default"},{100,"AcDbAttributeDefinition"},
        {2,handle},{3,"prompt"},{70,"0"}});
    blocks.insert(blocks.end(),{{0,"ENDBLK"},{5,"31"},{330,"B100"},{100,"AcDbEntity"},{8,"0"},{100,"AcDbBlockEnd"},
        {0,"BLOCK"},{5,"32"},{330,"B200"},{100,"AcDbEntity"},{8,"0"},{100,"AcDbBlockBegin"},
        {2,"*T1"},{70,"0"},{10,"0"},{20,"0"},{30,"0"},{3,"*T1"},{1,""},
        {0,"ENDBLK"},{5,"33"},{330,"B200"},{100,"AcDbEntity"},{8,"0"},{100,"AcDbBlockEnd"},{0,"ENDSEC"}});
    tags.insert(tags.begin()+static_cast<std::ptrdiff_t>(slot(tags,2,"ENTITIES")-1u),blocks.begin(),blocks.end());
    tags.insert(tags.begin()+static_cast<std::ptrdiff_t>(slot(tags,5,"B1")-1u),{{3,"ACAD_TABLESTYLE"},{350,"C130"}});
    Tags objects{{0,"DICTIONARY"},{5,"C130"},{330,"C"},{100,"AcDbDictionary"},{280,"1"},{281,"1"},
        {3,"binding-table-style"},{360,"C100"},
        {0,"TABLESTYLE"},{5,"C100"},{102,"{ACAD_XDICTIONARY"},{360,"C110"},{102,"}"},{330,"C130"},
        {100,"AcDbTableStyle"},{280,"0"},{3,"binding style description"},{70,"0"},{71,"0"},
        {40,"1"},{41,"1"},{280,"0"},{281,"0"},
        {0,"DICTIONARY"},{5,"C110"},{330,"C100"},{100,"AcDbDictionary"},{280,"1"},{281,"1"},
        {3,"ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP"},{360,"C120"},
        {0,"CELLSTYLEMAP"},{5,"C120"},{330,"C110"},{100,"AcDbCellStyleMap"},{90,"3"}};
    for (int id:{1,2,101}) {
        objects.push_back({300,"CELLSTYLE"});style(objects,1,false);
        objects.insert(objects.end(),{{1,"CELLSTYLE_BEGIN"},{90,std::to_string(id)},{91,"1"},
            {300,"local-"+std::to_string(id)},{309,"CELLSTYLE_END"}});
    }
    objects.insert(objects.end(),{{0,"FIELD"},{5,"F100"},{330,"A0"},{100,"AcDbField"},{1,"AcExpr"},
        {2,"1+1"},{90,"0"},{93,"0"},{97,"0"},
        {0,"DATALINK"},{5,"F001"},{330,"C"},{100,"AcDbDataLink"},{1,"EXCEL"},
        {300,"binding data link"},{301,"tooltip"},{302,"local.xlsx"},{90,"0"},{91,"0"},{92,"0"},{93,"0"},{94,"0"}});
    tags.insert(tags.end()-2,objects.begin(),objects.end());
    return tags;
}

bool bindingTests(const std::filesystem::path& dir) {
    using State=dx_iface::TableBindingState;
    const auto path=dir/"binding.dxf";
    const auto fail=[](const std::string& text){std::cerr<<text<<'\n';return false;};
    const auto eraseRecord=[](Tags& tags,const std::string& handle) {
        const auto begin=slot(tags,5,handle)-1u;
        auto end=begin+1u;while(end<tags.size() && tags[end].code!=0)++end;
        tags.erase(tags.begin()+static_cast<std::ptrdiff_t>(begin),tags.begin()+static_cast<std::ptrdiff_t>(end));
    };
    const auto mapId=[](Tags& tags,int oldId,int newId) {
        for(std::size_t i=0;i+1u<tags.size();++i)
            if(tags[i].code==1 && tags[i].value=="CELLSTYLE_BEGIN" && tags[i+1u].value==std::to_string(oldId)) {
                tags[i+1u].value=std::to_string(newId);return;
            }
        throw std::runtime_error("missing map ID");
    };
    const auto newStyle=[](Tags& tags,const std::string& handle,const std::string& name) {
        const auto begin=slot(tags,0,"STYLE");auto end=begin+1u;while(tags[end].code!=0)++end;
        Tags copy(tags.begin()+static_cast<std::ptrdiff_t>(begin),tags.begin()+static_cast<std::ptrdiff_t>(end));
        for(auto& tag:copy){if(tag.code==5)tag.value=handle;if(tag.code==2)tag.value=name;}
        tags.insert(tags.begin()+static_cast<std::ptrdiff_t>(end),copy.begin(),copy.end());
    };
    const std::vector<std::pair<std::function<void(Tags&)>,State>> faults{
        {[eraseRecord](auto& t){eraseRecord(t,"C101");},State::MissingTarget},
        {[eraseRecord](auto& t){eraseRecord(t,"C102");},State::MissingTarget},
        {[eraseRecord](auto& t){eraseRecord(t,"C100");},State::MissingTarget},
        {[eraseRecord](auto& t){eraseRecord(t,"C120");},State::MissingTarget},
        {[eraseRecord](auto& t){eraseRecord(t,"F100");},State::MissingTarget},
        {[eraseRecord](auto& t){eraseRecord(t,"F001");},State::MissingTarget},
        {[eraseRecord](auto& t){eraseRecord(t,"D002");},State::MissingTarget},
        {[](auto& t){t[slot(t,340,"C101")].value="C102";},State::WrongFamily},
        {[](auto& t){t[slot(t,340,"C102")].value="C101";},State::WrongFamily},
        {[](auto& t){t[slot(t,340,"C100")].value="C101";},State::WrongFamily},
        {[](auto& t){t[slot(t,340,"F100")].value="F001";},State::WrongFamily},
        {[](auto& t){t[slot(t,340,"B100")].value="C101";},State::WrongFamily},
        {[](auto& t){t[slot(t,330,"D002")].value="C101";},State::WrongFamily},
        {[](auto& t){t[slot(t,340,"F001")].value="F100";},State::WrongFamily},
        {[](auto& t){t[slot(t,330,"1F")].value="C101";},State::WrongFamily},
        {[](auto& t){t[slot(t,360,"C120")].value="C101";},State::WrongFamily},
        {[](auto& t){t[slot(t,3,"ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP")].value="WRONG_KEY";},State::InvalidNamespace},
        {[](auto& t){t[slot(t,330,"C100")].value="B1";},State::InvalidNamespace},
        {[](auto& t){const auto i=slot(t,5,"C120");t[i+1u].value="B1";},State::InvalidNamespace},
        {[mapId](auto& t){mapId(t,101,102);},State::InvalidNamespace},
        {[mapId,newStyle](auto& t){mapId(t,101,102);newStyle(t,"65","object-not-local-id");},State::InvalidNamespace},
        {[newStyle](auto& t){newStyle(t,"C103","tablefont-é");},State::AmbiguousIdentity},
        // Original ATTDEF/enclosing-owner proof now fails before role lookup.
        {[](auto& t){const auto i=slot(t,5,"D002");t[i+1u].value="B200";},State::ResourceProofMissing},
        {[](auto& t){t[slot(t,5,"C101")].value="C102";},State::SourceNotReady}, // duplicate physical self identity
        {[](auto& t){const auto begin=slot(t,1,"TABLECELL_BEGIN");t[begin+7u].value="C101";},State::UnknownRole},
        {[](auto& t){t[slot(t,340,"F100")].value="0";},State::MissingTarget},
        {[](auto& t){t[slot(t,340,"F001")].value="0";},State::MissingTarget},
        {[](auto& t){t[slot(t,340,"B100")].value="0";},State::MissingTarget},
        {[](auto& t){t[slot(t,340,"C100")].value="0";},State::MissingTarget},
        {[](auto& t){const auto i=slot(t,360,"C120")+1u;
            t.insert(t.begin()+static_cast<std::ptrdiff_t>(i),{{3,"ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP"},{360,"C120"}});},State::InvalidNamespace}
    };
    unsigned routes=0u,negative=0u,boundaries=0u,variants=0u,refusals=0u;
    for (const char* version:{"AC1021","AC1024","AC1027","AC1032"}) for (bool binary:{false,true}) {
        const auto valid=bindingSource(version);
        if (!write(path,valid,binary)) return false;
        Probe probe;dx_data data;
        if (!probe.fileImport(path.string(),&data,false)) return fail("binding source import failed");
        const auto report=dx_iface::tableContentBindingReport(data);
        if (report.state!=State::Bound || report.outputEligible || report.localStyleUses!=3u)
            return fail("source bindings failed: state="+std::to_string(static_cast<int>(report.state))
                +" first="+std::to_string(report.firstHandle)+" resources="+std::to_string(report.resourceRecords));
        ++routes;
        for(std::size_t index=0;index<faults.size();++index) {
            auto bad=valid;faults[index].first(bad);
            if(!write(path,bad,binary))return false;
            dx_data rejected;(void)probe.fileImport(path.string(),&rejected,false);
            const auto failed=dx_iface::tableContentBindingReport(rejected);
            if(failed.state!=faults[index].second || failed.outputEligible)
                return fail("binding fault index="+std::to_string(index)+" state="+std::to_string(static_cast<int>(failed.state))
                    +" expected="+std::to_string(static_cast<int>(faults[index].second)));
            if(!write(path,valid,binary))return false;
            dx_data corrected;
            if(!probe.fileImport(path.string(),&corrected,false)
                ||dx_iface::tableContentBindingReport(corrected).state!=State::Bound) return fail("binding same-facade retry failed");
            ++negative;
        }
        for(unsigned limit=0;limit<8u;++limit) {
            dx_data limited;
            DxIfaceTableSourceTestAccess::resourceLimits(limited,
                limit==0u?report.resourceRecords-1u:limit==4u?report.resourceRecords:100000u,
                limit==1u?report.resourceItems-1u:limit==5u?report.resourceItems:4000000u,
                limit==2u?report.retainedBytes-1u:limit==6u?report.retainedBytes:64u*1024u*1024u,
                limit==3u?report.examinedSlots-1u:limit==7u?report.examinedSlots:4000000u);
            if(!probe.fileImport(path.string(),&limited,false))return fail("optional resource budget changed import outcome");
            const auto observed=dx_iface::tableContentBindingReport(limited);
            if(observed.state!=(limit<3u?State::CaptureFailed:limit==3u?State::WorkLimit:State::Bound))
                return fail("resource boundary failed index="+std::to_string(limit));
            ++boundaries;
        }
        for(unsigned mode=0;mode<5u;++mode) {
            auto varied=valid;
            if(mode==0u)varied[slot(varied,360,"C120")].code=350;
            if(mode==1u)newStyle(varied,"65","object-not-local-id");
            if(mode==2u) {
                const auto begin=slot(varied,301,"DATAMAP_VALUE");varied[begin+2u].value="64";
                varied[begin+3u]={330,"F001"};
            }
            if(mode==3u) {
                // Explicit null format/linetype references retain slots and inheritance.
                varied[slot(varied,340,"C101")].value="0";varied[slot(varied,340,"C102")].value="0";
            }
            if(mode==4u) {
                const int id=std::string(version)=="AC1021"?3:4;
                const auto cell=slot(varied,1,"TABLECELL_BEGIN");varied[cell+1u].value=std::to_string(id);
                mapId(varied,101,id);
            }
            if(!write(path,varied,binary))return false;
            dx_data variant;
            if(!probe.fileImport(path.string(),&variant,false)
                ||dx_iface::tableContentBindingReport(variant).state!=State::Bound) return fail("positive namespace variant failed mode="+std::to_string(mode));
            ++variants;
        }
        if(!write(path,valid,binary))return false;
        dx_data frozen;if(!probe.fileImport(path.string(),&frozen,false))return false;
        const auto* style=dynamic_cast<const DRW_Textstyle*>(DxIfaceTableSourceTestAccess::resource(frozen,0xC101u));
        frozen.textStyles.front().name="edited live style";frozen.cellStyleMaps.front().m_cellStyles[0].m_id=999;
        frozen.dictionaries.back().parentHandle=0u;
        if(!style||style->name!="TableFont-é"||dx_iface::tableContentBindingReport(frozen).state!=State::Bound)
            return fail("editable state changed frozen resource identities");
        for(bool strict:{false,true}) {
            const auto output=dir/"binding-refused.dxf";{std::ofstream out(output);out<<"keep";}
            dx_iface exporter;
            if(exporter.fileExport(output.string(),data.sourceVersion,binary,&data,false,strict))return fail("binding certificate enabled output");
            std::ifstream old(output);if(std::string(std::istreambuf_iterator<char>(old),{})!="keep")return fail("binding refusal replaced destination");
            dx_data clean;dx_iface author;author.cData=&clean;author.currentBlock=clean.mBlock;
            DRW_Line line;line.basePoint={1,2,3};line.secPoint={4,5,6};author.addLine(line);
            if(!exporter.fileExport(output.string(),data.sourceVersion,binary,&clean,false,strict))
                return fail("binding refusal poisoned same-exporter retry");
            dx_data readback;dx_iface reader;
            if(!reader.fileImport(output.string(),&readback,false)||readback.mBlock->ent.size()!=1u)
                return fail("binding refusal retry readback failed");
            const auto* actual=dynamic_cast<const DRW_Line*>(readback.mBlock->ent.front());
            if(!actual||actual->basePoint.z!=3||actual->secPoint.z!=6)
                return fail("binding refusal retry changed line coordinates");
            ++refusals;
        }
    }
    if(!write(path,bindingSource("AC1032"),false))return false;
    Probe duplicate;duplicate.duplicateStyleCallback=true;dx_data repeated;
    if(!duplicate.fileImport(path.string(),&repeated,false)
        ||dx_iface::tableContentBindingReport(repeated).state!=State::CaptureFailed) return fail("duplicate callback resource IDs were qualified");
    duplicate.duplicateStyleCallback=false;dx_data clean;
    if(!duplicate.fileImport(path.string(),&clean,false)||dx_iface::tableContentBindingReport(clean).state!=State::Bound)return fail("duplicate callback recovery failed");
    if(!duplicate.fileImport(path.string(),&clean,false)
        ||dx_iface::tableContentBindingReport(clean).state!=State::SourceNotReady)return fail("appended generation acquired resource bindings");
    std::cout<<"TABLECONTENT binding: "<<routes<<" resource routes; "<<negative<<" fault/retry pairs; "
        <<boundaries<<" boundaries; "<<variants<<" positive variants; "<<refusals<<" destination-preserving refusals; frozen/duplicate/generation controls\n";
    return routes==8u&&negative==faults.size()*routes&&boundaries==64u&&variants==40u&&refusals==16u;
}

#include "../table_block_binding_controls.h"
#include "../table_block_name_controls.h"
#include "../entities_source_controls.h"
#include "../entities_delivery_controls.h"
#include "../entities_origin_controls.h"
#include "../entities_compound_controls.h"
#include "../entities_primary_controls.h"
#include "../layout_source_controls.h"
#include "../identity_source_controls.h"
#include "../structural_source_controls.h"
#include "../dictionary_role_controls.h"
#include "../entities_role_controls.h"
#include "../block_role_controls.h"
#include "../attdef_role_controls.h"
#include "../table_block_source_controls.h"
#include "../table_input_controls.h"
#include "../table_body_controls.h"
#include "../table_profile_controls.h"
#include "../table_value_scope_controls.h"
#include "../table_export_reuse_controls.h"
#include "../table_legacy_height_controls.h"
}
