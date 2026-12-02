// SPDX-License-Identifier: GPL-2.0-or-later
#include "intern/dwgreader27.h"
#include "intern/dwgwriter21.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwgutil.h"
#include "intern/dwgsafety.h"
#include "intern/dwg_fixed_handles.h"
#include "libdwgr.h"
#include "lc3_compat_check.cpp"
#include "dx_iface.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <iostream>
#include <atomic>
#include <cstdlib>
#include <new>
#include <memory>
#include <sstream>
#include <utility>

static std::atomic<int> failAfter{-1};
void* operator new(std::size_t n) {if(failAfter>=0 && failAfter--==0)throw std::bad_alloc();if(void* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void operator delete(void* p) noexcept {std::free(p);}
void operator delete(void* p,std::size_t) noexcept {std::free(p);}

// Optional producer control; mutations affect only this read's decoded
// OBJECTS allocation and do not alter the supplied DWG on disk.
class DwgReadObservationTestAccess {
public:
 static bool prepareProducerEed(dwgRW& facade, unsigned mutation) {
  auto* r=dynamic_cast<dwgReader18*>(facade.reader.get());if(!r || !r->objData)return false;
  const auto item=r->ObjectMap.find(0x30u);const auto section=r->sections.find(secEnum::OBJECTS);
  if(item==r->ObjectMap.end() || section==r->sections.end() || section->second.size>r->uncompSize)return false;
  dwgBuffer input(r->objData.get(),section->second.size,&r->decoder);DwgObjectFrame frame;
  if(!frame.readAt(input,DRW::AC1024,item->second.loc) || frame.body().size()!=60u || frame.objectDataBitSize()!=459u)return false;
  const auto crcAt=input.getPosition()-2u,bodyAt=crcAt-frame.body().size();
  dwgBuffer body(frame.body().data(),frame.body().size(),&r->decoder);
  if(body.getObjType(DRW::AC1024)!=19u || body.getHandle().ref64!=0x30u || body.getBitShort()!=13u)return false;
  const auto start=body.getPosition()*8u+body.getBitPos();const auto app=body.getHandle();
  if(!body.isGood() || app.rawCode!=5u || app.size!=1u || app.ref64!=0x2fu)return false;
  if(mutation){
   const auto target=static_cast<std::uint8_t>(mutation==1u?0x27u:0x7eu);
   const auto bit=bodyAt*8u+start+8u;
   for(unsigned i=0;i<8u;++i){const auto mask=static_cast<std::uint8_t>(0x80u>>((bit+i)%8u));auto& b=r->objData[(bit+i)/8u];b=(target&(0x80u>>i))?static_cast<std::uint8_t>(b|mask):static_cast<std::uint8_t>(b&~mask);}
   const auto crc=input.crc8(0xc0c1u,static_cast<std::int32_t>(item->second.loc),static_cast<std::int32_t>(crcAt));
   r->objData[crcAt]=static_cast<std::uint8_t>(crc);r->objData[crcAt+1u]=static_cast<std::uint8_t>(crc>>8u);
   DwgObjectFrame checked;if(!checked.readAt(input,DRW::AC1024,item->second.loc))return false;
  }
  return true;
 }
 static bool prepareWideMInsert(dwgRW& facade,bool mutate) {
  auto* r=dynamic_cast<dwgReader18*>(facade.reader.get());if(!r || !r->objData)return false;
  const auto source=r->ObjectMap.find(0x15fu);const auto section=r->sections.find(secEnum::OBJECTS);
  if(source==r->ObjectMap.end() || section==r->sections.end() || section->second.size>r->uncompSize)return false;
  dwgBuffer input(r->objData.get(),section->second.size,&r->decoder);DwgObjectFrame frame;
  if(!frame.readAt(input,DRW::AC1024,source->second.loc) || frame.body().size()!=44u || frame.objectDataBitSize()!=307u)return false;
  const auto crcAt=input.getPosition()-2u,bodyAt=crcAt-frame.body().size();
  dwgBuffer handles(frame.body().data(),frame.body().size(),&r->decoder);
  if(!handles.setPosition(307u/8u))return false;handles.setBitPos(307u%8u);
  const auto layer=handles.getHandle(),target=handles.getHandle();
  if(!handles.isGood() || layer.rawCode!=5u || layer.ref64!=0x27u
      || target.rawCode!=5u || target.size!=2u || target.ref64!=0x15bu)return false;
  if(mutate) {
   constexpr std::size_t bit=307u+16u+3u;
   r->objData[bodyAt+bit/8u]^=static_cast<std::uint8_t>(0x80u>>(bit%8u));
   const auto crc=input.crc8(0xc0c1u,static_cast<std::int32_t>(source->second.loc),static_cast<std::int32_t>(crcAt));
   r->objData[crcAt]=static_cast<std::uint8_t>(crc);r->objData[crcAt+1u]=static_cast<std::uint8_t>(crc>>8u);
   DwgObjectFrame verified;if(!verified.readAt(input,DRW::AC1024,source->second.loc))return false;
  }
  return true;
 }
 static bool prepare(dwgRW& facade,bool mutate,bool fillDiagnostics) {
  auto* r=dynamic_cast<dwgReader18*>(facade.reader.get());
  if(!r || !r->objData)return false;
  const auto source=r->ObjectMap.find(0x30u);
  const auto section=r->sections.find(secEnum::OBJECTS);
  if(source==r->ObjectMap.end() || section==r->sections.end()
      || section->second.size>r->uncompSize)return false;
  dwgBuffer input(r->objData.get(),section->second.size,&r->decoder);
  DwgObjectFrame frame;
  if(!frame.readAt(input,DRW::AC1024,source->second.loc)
      || frame.body().size()!=107u || frame.objectDataBitSize()!=801u)return false;
  const auto crcAt=input.getPosition()-2u, bodyAt=crcAt-frame.body().size();
  dwgBuffer handles(frame.body().data(),frame.body().size(),&r->decoder);
  if(!handles.setPosition(801u/8u))return false;
  handles.setBitPos(801u%8u);
  const auto layer=handles.getHandle(),style=handles.getHandle(),block=handles.getHandle();
  if(!handles.isGood() || layer.rawCode!=5u || layer.ref64!=0x27u
      || style.rawCode!=5u || style.ref64!=0x2fu
      || block.rawCode!=5u || block.ref64!=0x31u)return false;
  if(mutate){
   constexpr std::size_t bit=801u+32u+3u;
   r->objData[bodyAt+bit/8u]^=static_cast<std::uint8_t>(0x80u>>(bit%8u));
   const auto crc=input.crc8(0xc0c1,static_cast<std::int32_t>(source->second.loc),
                             static_cast<std::int32_t>(crcAt));
   r->objData[crcAt]=static_cast<std::uint8_t>(crc);
   r->objData[crcAt+1u]=static_cast<std::uint8_t>(crc>>8u);
   DwgObjectFrame verified;if(!verified.readAt(input,DRW::AC1024,source->second.loc))return false;
  }
  if(fillDiagnostics){
   for(std::size_t i=0;i<DwgReadObservationMaxRows;++i)
    r->recordIntegrityDiagnostic(DwgIntegritySeverity::Warning,DwgIntegrityAddressSpace::None,
      DwgIntegrityPhase::SectionParser,DwgIntegrityCheckKind::PageRange,-1,-1,nullptr);
  }
  return true;
 }
};

struct Reader final : dwgReader27 {
 explicit Reader(DRW::Version v=DRW::AC1027) : dwgReader27(std::unique_ptr<dwgBuffer>{},nullptr) {version=v;}
 using dwgReader::parseAttribs;
 using dwgReader::diagnoseMInsertBlockReference;
 using dwgReader::diagnoseTextStyleReference;
 using dwgReader::diagnoseSingleLineEedAppId;
 using dwgReader::diagnoseLinearDimensionBlockRole;
 using dwgReader::resolveLayerLineTypeReference;
 void addRow(DwgIntegritySeverity severity,const char* section=nullptr) {
  recordIntegrityDiagnostic(severity,DwgIntegrityAddressSpace::None,DwgIntegrityPhase::SectionParser,
    DwgIntegrityCheckKind::EntityLayerReference,-1,-1,section);
 }
};
template<class T> struct Entity : T {
 void setup(std::uint32_t layer,std::uint32_t ltype,unsigned flags) {
  this->handle=0x44;this->layerH.ref=layer;this->layerH.ref64=layer;
  this->layerH.rawCode=5;this->lTypeH.ref=ltype;this->lTypeH.ref64=ltype;
  this->lTypeH.rawCode=5;this->ltFlags=static_cast<std::uint8_t>(flags);
 }
 void wideLayer(std::uint64_t value) {this->layerH.ref64=value;this->layerH.ref=static_cast<std::uint32_t>(value);}
 void wideLtype(std::uint64_t value) {this->lTypeH.ref64=value;this->lTypeH.ref=static_cast<std::uint32_t>(value);}
 void roles(std::uint8_t layer,std::uint8_t ltype) {this->layerH.rawCode=layer;this->lTypeH.rawCode=ltype;}
 void relative() {this->layerH.code=7;this->layerH.rawCode=0x0a;this->lTypeH.code=7;this->lTypeH.rawCode=0x0a;}
};
static bool checkRow(const Reader& r,DwgIntegrityCheckKind kind,std::uint64_t target,DRW::Version version);
static bool checkRole(const Reader& r,DwgIntegrityCheckKind kind,std::uint8_t observed,DRW::Version version) {
 if(r.m_integrityDiagnostics.size()!=1u)return false;const auto& d=r.m_integrityDiagnostics.front();
 return d.kind==kind && d.severity==DwgIntegritySeverity::Error && d.phase==DwgIntegrityPhase::SectionParser
     && d.version==version && d.hasLogicalHandle && d.logicalHandle==0x44
     && d.hasExpected && d.expected==DRW::DwgHardPointer && d.hasObserved && d.observed==observed;
}
static bool minsertBlockDiagnostics() {
 Reader r(DRW::AC1024);
 auto* block=new DRW_Block_Record;block->handle=0x22u;block->name="Named";
 r.blockRecordmap.emplace(0x22u,block);
 const objHandle object(8u,0x44u,0x123u);
 dwgHandle h;h.size=1u;h.ref=h.ref64=0x22u;h.rawCode=DRW::DwgHardPointer;
 const auto inspect=[&] {r.diagnoseMInsertBlockReference(h,object,DwgIntegrityAddressSpace::DecodedBuffer);};
 inspect();if(!r.m_integrityDiagnostics.empty())return false;
 h.rawCode=DRW::DwgSoftPointer;inspect();
 if(!checkRole(r,DwgIntegrityCheckKind::MInsertBlockRecordHandleRole,4u,DRW::AC1024))return false;
 r.m_integrityDiagnostics.clear();h.rawCode=DRW::DwgHardPointer;h.ref=h.ref64=0x7eu;inspect();
 if(!checkRow(r,DwgIntegrityCheckKind::MInsertBlockRecordReference,0x7eu,DRW::AC1024))return false;
 r.m_integrityDiagnostics.clear();
 h.size=2u; h.ref=h.ref64=0x100u; h.rawCode=DRW::DwgSoftPointer; inspect();
 if(!checkRole(r,DwgIntegrityCheckKind::MInsertBlockRecordHandleRole,4u,DRW::AC1024))return false;
 r.m_integrityDiagnostics.clear();
 // Deliberately unqualified tokens do not gain new reporting in this slice.
 h.rawCode=DRW::DwgSoftPointer;h.size=2u;h.ref=h.ref64=0x7eu;inspect();
 h.size=3u;h.ref=h.ref64=0x100u;inspect();
 h.rawCode=DRW::DwgHardPointer;
 h.ref=h.ref64=0u;inspect();h.ref=h.ref64=0x7eu;h.size=2u;inspect();
 h.size=1u;h.ref64=0x10000007eull;inspect();h.ref64=h.ref;
 for(auto code:{0u,2u,3u,6u,8u,10u,12u}) {h.rawCode=static_cast<std::uint8_t>(code);inspect();}
 if(!r.m_integrityDiagnostics.empty())return false;
 Reader legacy(DRW::AC1021);h.rawCode=4u;
 legacy.diagnoseMInsertBlockReference(h,object,DwgIntegrityAddressSpace::DecodedBuffer);
 return legacy.m_integrityDiagnostics.empty();
}

static bool textStyleReferenceDiagnostics() {
 Reader reader(DRW::AC1024); const objHandle object(1u,0x44u,0x123u);
 auto* style=new DRW_Textstyle;style->handle=0x13u;style->name="STANDARD";
 reader.stylemap.emplace(0x13u,style);
 dwgHandle h;h.size=1u;h.ref=h.ref64=0x13u;h.rawCode=DRW::DwgHardPointer;
 const auto inspect=[&]{reader.diagnoseTextStyleReference(h,object,DwgIntegrityAddressSpace::DecodedBuffer);};
 inspect();if(!reader.m_integrityDiagnostics.empty())return false;
 h.ref=h.ref64=0x12u;inspect();
 if(!checkRow(reader,DwgIntegrityCheckKind::TextStyleReference,0x12u,DRW::AC1024))return false;
 const auto& row=reader.m_integrityDiagnostics.front();
 if(!row.hasFileOffset || row.fileOffset!=0x123u || row.offsetSpace!=DwgIntegrityAddressSpace::DecodedBuffer)return false;
 reader.m_integrityDiagnostics.clear();
 h.ref=h.ref64=0u;inspect();h.ref=h.ref64=0x12u;h.size=2u;inspect();h.size=1u;
 h.ref64=0x100000012ull;inspect();h.ref64=h.ref;
 for(auto code:{0u,2u,3u,4u,6u,8u,10u,12u}) {h.rawCode=static_cast<std::uint8_t>(code);inspect();}
 if(!reader.m_integrityDiagnostics.empty())return false;
 Reader other(DRW::AC1021);h.rawCode=DRW::DwgHardPointer;
 other.diagnoseTextStyleReference(h,object,DwgIntegrityAddressSpace::DecodedBuffer);
 if(!other.m_integrityDiagnostics.empty())return false;
 Reader full(DRW::AC1024);
 for(std::size_t i=0;i<dwgSafety::MaxIntegrityDiagnostics;++i)full.addRow(DwgIntegritySeverity::Warning);
 full.diagnoseTextStyleReference(h,object,DwgIntegrityAddressSpace::DecodedBuffer);
 return full.m_integrityDiagnostics.size()==dwgSafety::MaxIntegrityDiagnostics && full.m_integrityDiagnosticsDropped==1u;
}

static bool linearDimensionBlockRoleDiagnostics() {
 Reader reader(DRW::AC1024);const objHandle object(21u,0x44u,0x123u);
 dwgHandle h;h.size=1u;h.ref=h.ref64=0x31u;h.rawCode=DRW::DwgSoftPointer;
 const auto inspect=[&] {reader.diagnoseLinearDimensionBlockRole(h,object,DwgIntegrityAddressSpace::DecodedBuffer);};
 inspect();
 if(!checkRole(reader,DwgIntegrityCheckKind::DimensionBlockRecordHandleRole,4u,DRW::AC1024))return false;
 const auto& row=reader.m_integrityDiagnostics.front();
 if(!row.hasFileOffset || row.fileOffset!=0x123u || row.offsetSpace!=DwgIntegrityAddressSpace::DecodedBuffer)return false;
 reader.m_integrityDiagnostics.clear();
 h.rawCode=DRW::DwgHardPointer;inspect();
 h.rawCode=DRW::DwgSoftPointer;h.ref=h.ref64=0u;inspect();
 h.ref=h.ref64=0x31u;h.size=2u;inspect();h.size=1u;h.ref64=0x100000031ull;inspect();
 h.ref64=h.ref;
 for(auto code:{0u,2u,3u,6u,8u,10u,12u}) {h.rawCode=static_cast<std::uint8_t>(code);inspect();}
 if(!reader.m_integrityDiagnostics.empty())return false;
 Reader other(DRW::AC1021);h.rawCode=DRW::DwgSoftPointer;
 other.diagnoseLinearDimensionBlockRole(h,object,DwgIntegrityAddressSpace::DecodedBuffer);
 if(!other.m_integrityDiagnostics.empty())return false;
 Reader full(DRW::AC1024);
 for(std::size_t i=0;i<dwgSafety::MaxIntegrityDiagnostics;++i)full.addRow(DwgIntegritySeverity::Warning);
 full.diagnoseLinearDimensionBlockRole(h,object,DwgIntegrityAddressSpace::DecodedBuffer);
 return full.m_integrityDiagnostics.size()==dwgSafety::MaxIntegrityDiagnostics
     && full.m_integrityDiagnosticsDropped==1u;
}

static bool layerControls(DRW::Version version) {
 Reader r(version);
 auto* ltype=new DRW_LType;ltype->name="Continuous";r.ltypemap.emplace(0x22,ltype);
 DRW_Layer layer;layer.handle=0x44;layer.lTypeH.ref=0x22;layer.lTypeH.ref64=0x22;layer.lTypeH.rawCode=5;
 r.resolveLayerLineTypeReference(&layer);
 if(!r.m_integrityDiagnostics.empty()||layer.lineType!="Continuous")return false;
 layer.lTypeH.ref=0x7e;layer.lTypeH.ref64=0x7e;r.resolveLayerLineTypeReference(&layer);
 if(!checkRow(r,DwgIntegrityCheckKind::LayerLineTypeReference,0x7e,version))return false;
 r.m_integrityDiagnostics.clear();layer.lTypeH.ref=0x22u;layer.lTypeH.ref64=0x100000022ull;
 r.resolveLayerLineTypeReference(&layer);
 if(!checkRow(r,DwgIntegrityCheckKind::LayerLineTypeReference,0x100000022ull,version))return false;
 r.m_integrityDiagnostics.clear();layer.lTypeH.ref=0;layer.lTypeH.ref64=0x100000000ull;
 r.resolveLayerLineTypeReference(&layer);
 if(!checkRow(r,DwgIntegrityCheckKind::LayerLineTypeReference,0x100000000ull,version))return false;
 r.m_integrityDiagnostics.clear();layer.lTypeH.ref=0x22;layer.lTypeH.ref64=0x22;layer.lTypeH.rawCode=4;
 r.resolveLayerLineTypeReference(&layer);
 return checkRole(r,DwgIntegrityCheckKind::LayerLineTypeHandleRole,4,version);
}
static bool checkRow(const Reader& r,DwgIntegrityCheckKind kind,std::uint64_t target,DRW::Version version) {
 if(r.m_integrityDiagnostics.size()!=1u)return false;const auto& d=r.m_integrityDiagnostics.front();
 return d.kind==kind && d.severity==DwgIntegritySeverity::Error && d.phase==DwgIntegrityPhase::SectionParser
     && d.version==version && d.hasLogicalHandle && d.logicalHandle==0x44
     && d.hasExpected && d.expected==target && d.hasObserved && d.observed==0;
}
template<class T> bool controls(DRW::Version version) {
 Reader r(version);auto* layer=new DRW_Layer;layer->name="ValidLayer";r.layermap.emplace(0x11,layer);
 auto* ltype=new DRW_LType;ltype->name="ValidType";r.ltypemap.emplace(0x22,ltype);
 Entity<T> e;e.setup(0x11,0x22,3);r.parseAttribs(&e);
 if(!r.m_integrityDiagnostics.empty()||e.layer!="ValidLayer"||e.lineType!="ValidType")return false;
 e.setup(0x7e,0x22,3);r.parseAttribs(&e);if(!checkRow(r,DwgIntegrityCheckKind::EntityLayerReference,0x7e,version))return false;r.m_integrityDiagnostics.clear();
 e.setup(0x22,0x22,3);r.parseAttribs(&e);if(!checkRow(r,DwgIntegrityCheckKind::EntityLayerReference,0x22,version))return false;r.m_integrityDiagnostics.clear();
 e.setup(0x11,0x7e,3);r.parseAttribs(&e);if(!checkRow(r,DwgIntegrityCheckKind::EntityLineTypeReference,0x7e,version))return false;r.m_integrityDiagnostics.clear();
 e.setup(0x11,0x11,3);r.parseAttribs(&e);if(!checkRow(r,DwgIntegrityCheckKind::EntityLineTypeReference,0x11,version))return false;r.m_integrityDiagnostics.clear();
 e.setup(0x11,0x22,3);e.wideLayer(0x100000011ull);r.parseAttribs(&e);if(!checkRow(r,DwgIntegrityCheckKind::EntityLayerReference,0x100000011ull,version))return false;r.m_integrityDiagnostics.clear();
 e.setup(0,0x22,3);e.wideLayer(0x100000000ull);r.parseAttribs(&e);if(!checkRow(r,DwgIntegrityCheckKind::EntityLayerReference,0x100000000ull,version))return false;r.m_integrityDiagnostics.clear();
 e.setup(0x11,0x22,3);e.wideLtype(0x100000022ull);r.parseAttribs(&e);if(!checkRow(r,DwgIntegrityCheckKind::EntityLineTypeReference,0x100000022ull,version))return false;r.m_integrityDiagnostics.clear();
 e.setup(0x11,0,3);e.wideLtype(0x100000000ull);r.parseAttribs(&e);if(!checkRow(r,DwgIntegrityCheckKind::EntityLineTypeReference,0x100000000ull,version))return false;r.m_integrityDiagnostics.clear();
 e.setup(0x11,0x22,3);e.relative();r.parseAttribs(&e);
 if(r.m_integrityDiagnostics.size()!=2u)return false;
 if(r.m_integrityDiagnostics[0].kind!=DwgIntegrityCheckKind::EntityLineTypeHandleRole
    ||r.m_integrityDiagnostics[1].kind!=DwgIntegrityCheckKind::EntityLayerHandleRole)return false;
 r.m_integrityDiagnostics.clear();e.setup(0x11,0x22,3);e.roles(4,4);r.parseAttribs(&e);
 if(r.m_integrityDiagnostics.size()!=2u
    ||r.m_integrityDiagnostics[0].kind!=DwgIntegrityCheckKind::EntityLineTypeHandleRole
    ||r.m_integrityDiagnostics[1].kind!=DwgIntegrityCheckKind::EntityLayerHandleRole)return false;
 r.m_integrityDiagnostics.clear();
 for(unsigned flag : {0u,1u,2u}) { e.setup(0x11,0x7e,flag);e.wideLtype(0x100000022ull);r.parseAttribs(&e);if(!r.m_integrityDiagnostics.empty())return false; }
 e.setup(0,0,3);r.parseAttribs(&e);return r.m_integrityDiagnostics.empty();
}
namespace {
enum class DimstyleCase { Named, ExplicitCustom, ExplicitStandard, Unresolved, WrongKind,
                          WideZero, WideAlias, MissingName, InconsistentZero,
                          InconsistentAlias, LegacyLowOnly };

class ObservedDimension final : public DRW_DimAligned {
public:
    void setStyleReference(std::uint64_t target) {
        dimStyleH.code = DRW::DwgHardPointer;
        dimStyleH.rawCode = DRW::DwgHardPointer;
        dimStyleH.size = target > 0xFFFFFFFFull ? 5u : target > 0xFFu ? 2u : 1u;
        dimStyleH.ref = static_cast<std::uint32_t>(target);
        dimStyleH.ref64 = target;
    }
    void setRetainedStyleReference(std::uint64_t target) { dimStyleH.ref64 = target; }
    void clearStyleReference() { dimStyleH = {}; }
    dwgHandle styleReference() const { return dimStyleH; }
};

class DimensionStyleAuthor final : public LC3CompatCheck {
public:
    DimensionStyleAuthor(dwgRW& writer, DimstyleCase test) : output(writer), mode(test) {
        style.name = "REFERENCE_DIM";
        style.dimtxt = 0.75;
        dimension.setStyle(mode == DimstyleCase::MissingName ? "MISSING_DIM" : "reference_dim");
        dimension.setText("DIMSTYLE_CONTROL");
        dimension.setDef1Point({1., 2., 0.});
        dimension.setDef2Point({5., 2., 0.});
        dimension.setDimPoint({3., 4., 0.});
        dimension.setTextPoint({3., 5., 0.});
    }
    void writeDimstyles() override { registered = output.addDimstyle(&style); }
    void writeEntities() override {
        constexpr std::uint64_t wide = std::uint64_t{1} << 32u;
        if (mode == DimstyleCase::ExplicitCustom) dimension.setStyleReference(style.handle);
        else if (mode == DimstyleCase::ExplicitStandard)
            dimension.setStyleReference(DRW::DwgStandardDimstyleHandle);
        else if (mode == DimstyleCase::Unresolved) dimension.setStyleReference(0xBEEEu);
        else if (mode == DimstyleCase::WrongKind) dimension.setStyleReference(DRW::DwgLayer0Handle);
        else if (mode == DimstyleCase::WideZero) dimension.setStyleReference(wide);
        else if (mode == DimstyleCase::WideAlias) dimension.setStyleReference(wide | style.handle);
        else if (mode == DimstyleCase::InconsistentZero) dimension.setRetainedStyleReference(style.handle);
        else if (mode == DimstyleCase::InconsistentAlias) {
            dimension.setStyleReference(style.handle);
            dimension.setRetainedStyleReference(DRW::DwgStandardDimstyleHandle);
        } else if (mode == DimstyleCase::LegacyLowOnly) {
            dimension.setStyleReference(style.handle);
            dimension.setRetainedStyleReference(0u);
        }
        const auto before = dimension.styleReference();
        const auto name = dimension.getStyle();
        written = output.writeDimension(&dimension);
        const auto after = dimension.styleReference();
        unchanged = before.code == after.code && before.rawCode == after.rawCode
            && before.size == after.size && before.ref == after.ref && before.ref64 == after.ref64
            && name == dimension.getStyle();
    }
    void correct() {
        mode = DimstyleCase::Named;
        dimension.clearStyleReference();
    }
    dwgRW& output;
    DimstyleCase mode;
    ObservedDimension dimension;
    DRW_Dimstyle style;
    bool registered{false}, written{false}, unchanged{false};
};

class DimensionStyleReader final : public LC3CompatCheck {
public:
    void addDimAlign(const DRW_DimAligned* dimension) override {
        if (dimension != nullptr && dimension->getText() == "DIMSTYLE_CONTROL") {
            styleName = dimension->getStyle();
            ++dimensions;
        }
    }
    void addDimStyle(const DRW_Dimstyle& style) override {
        if (style.name == "REFERENCE_DIM" && style.dimtxt == 0.75)
            ++styles;
    }
    std::string styleName;
    unsigned dimensions{0}, styles{0};
};

bool checkDimensionStyleWrites(const std::filesystem::path& file, DRW::Version version) {
    for (const auto mode : {DimstyleCase::Named, DimstyleCase::ExplicitCustom,
                            DimstyleCase::ExplicitStandard, DimstyleCase::Unresolved,
                            DimstyleCase::WrongKind, DimstyleCase::WideZero,
                            DimstyleCase::WideAlias, DimstyleCase::MissingName,
                            DimstyleCase::InconsistentZero, DimstyleCase::InconsistentAlias,
                            DimstyleCase::LegacyLowOnly}) {
        const bool invalid = mode == DimstyleCase::WrongKind || mode == DimstyleCase::WideZero
            || mode == DimstyleCase::WideAlias || mode == DimstyleCase::InconsistentZero
            || mode == DimstyleCase::InconsistentAlias;
        const std::string sentinel = "preserve invalid DIMSTYLE destination";
        {
            std::ofstream prior(file, std::ios::binary | std::ios::trunc);
            if (!(prior << sentinel))
                return false;
        }
        dwgRW writer(file.string().c_str());
        DimensionStyleAuthor author(writer, mode);
        if (writer.write(&author, version, false) == invalid || author.written == invalid
            || !author.registered || !author.unchanged)
            return false;
        if (invalid) {
            {
                std::ifstream prior(file, std::ios::binary);
                if (std::string(std::istreambuf_iterator<char>(prior), {}) != sentinel)
                    return false;
            }
            author.correct();
            if (!writer.write(&author, version, false) || !author.written || !author.unchanged)
                return false;
        }
        dwgRW reader(file.string().c_str());
        DimensionStyleReader actual;
        if (!reader.read(&actual, false) || actual.dimensions != 1u || actual.styles != 1u)
            return false;
        const std::string expected = mode == DimstyleCase::Unresolved ? ""
            : mode == DimstyleCase::ExplicitStandard || mode == DimstyleCase::MissingName
                ? "STANDARD" : "REFERENCE_DIM";
        if (actual.styleName != expected)
            return false;
    }
    return true;
}
}

namespace {
class ViewUcsAuthor final : public LC3CompatCheck {
public:
    explicit ViewUcsAuthor(dwgRW& output, bool wide = false)
        : output(output), wide(wide) {}
    void writeViews() override {
        for (const auto* name : {"CENSUS_VIEW_1", "CENSUS_VIEW_2"}) {
            DRW_View view;
            view.name = name;
            view.size = {12., 14., 0.};
            view.viewDirectionFromTarget = {0., 0., 1.};
            view.lensLen = 50.;
            view.xrefBlockHandle.code = DRW::DwgHardPointer;
            if (wide)
                view.reactorHandles = {0x01000000u};
            view.setDwgCommonObjectState(wide ? 1 : 0, 1, false);
            registered = output.addView(&view) && registered;
        }
    }
    void writeUCSs() override {
        for (const auto* name : {"CENSUS_UCS_1", "CENSUS_UCS_2"}) {
            DRW_UCS ucs;
            ucs.name = name;
            ucs.origin = {3., 5., 7.};
            ucs.xAxisDirection = {1., 0., 0.};
            ucs.yAxisDirection = {0., 1., 0.};
            ucs.xrefBlockHandle.code = DRW::DwgHardPointer;
            if (wide)
                ucs.reactorHandles = {0x01000000u};
            ucs.setDwgCommonObjectState(wide ? 1 : 0, 1, false);
            registered = output.addUCS(&ucs) && registered;
        }
    }
    void writeEntities() override {
        DRW_Line line;
        if (wide)
            line.handle = 0x01000000u;
        line.basePoint = {21., 22., 0.};
        line.secPoint = {23., 24., 0.};
        registered = output.writeLine(&line) && registered;
    }
    dwgRW& output;
    bool wide;
    bool registered{true};
};

class ViewUcsReader final : public LC3CompatCheck {
public:
    void addView(const DRW_View& view) override {
        if (view.name == "CENSUS_VIEW_1" || view.name == "CENSUS_VIEW_2")
            ++views;
    }
    void addUCS(const DRW_UCS& ucs) override {
        if (ucs.name == "CENSUS_UCS_1" || ucs.name == "CENSUS_UCS_2")
            ++ucss;
    }
    void addLine(const DRW_Line& line) override {
        if (line.basePoint.x == 21.)
            ++lines;
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& frame) override {
        if (frame.m_recordName == "VIEW_CONTROL" || frame.m_recordName == "UCS_CONTROL")
            controls.push_back(frame);
        if (frame.m_resolvedType == DRW::DwgViewObjectType
            || frame.m_resolvedType == DRW::DwgUcsObjectType)
            members.push_back(frame);
    }
    bool complete() const {
        return views == 2u && ucss == 2u && lines == 1u
            && controls.size() == 2u && members.size() == 4u;
    }
    unsigned views{0}, ucss{0}, lines{0};
    std::vector<DRW_DwgFramePublication> controls;
    std::vector<DRW_DwgFramePublication> members;
};

template <typename Edit>
bool editAc1024HandleTail(std::vector<std::uint8_t>& bytes,
                         std::uint64_t offset, const Edit& edit) {
    // The generated AC1024 fixture has one uncompressed OBJECTS page.
    constexpr std::size_t page = 0x240u;
    std::array<std::uint8_t, 32> header{};
    constexpr std::size_t payload = page + header.size();
    if (bytes.size() < payload)
        return false;
    std::copy_n(bytes.data() + page, header.size(), header.begin());
    dwgCompressor::decrypt18Hdr(header.data(), header.size(), page);
    const auto getLong = [&header](std::size_t at) {
        std::uint32_t value = 0u;
        for (unsigned i = 0u; i < 4u; ++i)
            value |= static_cast<std::uint32_t>(header[at + i]) << (8u * i);
        return value;
    };
    const auto putLong = [&header](std::size_t at, std::uint32_t value) {
        for (unsigned i = 0u; i < 4u; ++i)
            header[at + i] = static_cast<std::uint8_t>(value >> (8u * i));
    };
    const auto size = getLong(8u);
    const auto priorHeader = getLong(24u), priorData = getLong(28u);
    putLong(24u, 0u);
    if (getLong(0u) != 0x4163043bu || getLong(12u) != size
        || size > bytes.size() - payload
        || dwgUtil::checksum18(0u, bytes.data() + payload, size) != priorData
        || dwgUtil::checksum18(priorData, header.data(), header.size()) != priorHeader)
        return false;

    auto* data = bytes.data() + payload;
    dwgBuffer objects(data, size);
    DwgObjectFrame frame;
    if (!frame.readAt(objects, DRW::AC1024, offset)
        || frame.objectDataBitSize() % 8u != 0u)
        return false;
    const auto crcAt = objects.getPosition() - 2u;
    const auto start = crcAt - frame.body().size();
    const auto tail = start + frame.objectDataBitSize() / 8u;
    if (!edit(data + tail, crcAt - tail))
        return false;
    const auto crc = objects.crc8(0xC0C1, static_cast<std::int32_t>(offset),
                                  static_cast<std::int32_t>(crcAt));
    data[crcAt] = static_cast<std::uint8_t>(crc);
    data[crcAt + 1u] = static_cast<std::uint8_t>(crc >> 8u);
    const auto checksum = dwgUtil::checksum18(0u, data, size);
    putLong(28u, checksum);
    putLong(24u, dwgUtil::checksum18(checksum, header.data(), header.size()));
    dwgCompressor::decrypt18Hdr(header.data(), header.size(), page);
    std::copy(header.begin(), header.end(), bytes.data() + page);
    return true;
}

std::vector<std::uint8_t> readControlDrawing(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), {}};
}

bool writeControlDrawing(const std::filesystem::path& path,
                         const std::vector<std::uint8_t>& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(output);
}

class LayerControlAuthor final : public LC3CompatCheck {
public:
    explicit LayerControlAuthor(dwgRW& output) : output(output) {}
    void writeLayers() override {
        DRW_Layer layer;
        layer.name = "CONTROL_LAYER";
        registered = output.addLayer(&layer);
    }
    void writeEntities() override {
        DRW_Line line;
        line.layer = "CONTROL_LAYER";
        line.basePoint = {21., 22., 0.};
        line.secPoint = {23., 24., 0.};
        registered = output.writeLine(&line) && registered;
    }
    dwgRW& output;
    bool registered{false};
};

class LayerControlReader final : public LC3CompatCheck {
public:
    void addLayer(const DRW_Layer& layer) override {
        if (layer.name == "0") ++zeroLayers;
        if (layer.name == "CONTROL_LAYER") {
            ++namedLayers;
            namedHandle = layer.handle;
        }
    }
    void addLine(const DRW_Line& line) override {
        if (line.layer == "CONTROL_LAYER" && line.basePoint.x == 21.
            && line.secPoint.y == 24.) ++lines;
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& frame) override {
        if (frame.m_resolvedType == DRW::DwgLayerControlObjectType)
            controls.push_back(frame);
        if (frame.m_resolvedType == DRW::DwgLayerObjectType)
            members.push_back(frame);
    }
    bool complete() const {
        return zeroLayers == 1u && namedLayers == 1u && lines == 1u
            && controls.size() == 1u && members.size() == 2u;
    }
    unsigned zeroLayers{0}, namedLayers{0}, lines{0};
    std::uint32_t namedHandle{0};
    std::vector<DRW_DwgFramePublication> controls;
    std::vector<DRW_DwgFramePublication> members;
};

class AppIdControlAuthor final : public LC3CompatCheck {
public:
    explicit AppIdControlAuthor(dwgRW& output) : output(output) {}
    void writeAppId() override {
        DRW_AppId application;
        application.name = "CONTROL_APP";
        registered = output.addAppId(&application);
    }
    void writeEntities() override {
        DRW_Line line;
        line.basePoint = {21., 22., 0.};
        line.secPoint = {23., 24., 0.};
        registered = output.writeLine(&line) && registered;
    }
    dwgRW& output;
    bool registered{false};
};

class AppIdControlReader final : public LC3CompatCheck {
public:
    void addAppId(const DRW_AppId& application) override {
        if (application.name == "ACAD") ++defaultApps;
        if (application.name == "CONTROL_APP") {
            ++namedApps;
            namedHandle = application.handle;
        }
    }
    void addLine(const DRW_Line& line) override {
        if (line.basePoint.x == 21. && line.secPoint.y == 24.) ++lines;
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& frame) override {
        if (frame.m_resolvedType == DRW::DwgAppIdControlObjectType)
            controls.push_back(frame);
        if (frame.m_resolvedType == DRW::DwgAppIdObjectType)
            members.push_back(frame);
    }
    bool complete() const {
        return defaultApps == 1u && namedApps == 1u && lines == 1u
            && controls.size() == 1u && members.size() == 2u;
    }
    unsigned defaultApps{0}, namedApps{0}, lines{0};
    std::uint32_t namedHandle{0};
    std::vector<DRW_DwgFramePublication> controls;
    std::vector<DRW_DwgFramePublication> members;
};

class TextStyleControlAuthor final : public LC3CompatCheck {
public:
    explicit TextStyleControlAuthor(dwgRW& output) : output(output) {}
    void writeTextstyles() override {
        DRW_Textstyle style;
        style.name = "CONTROL_STYLE";
        style.font = "romans.shx";
        registered = output.addTextstyle(&style);
    }
    void writeEntities() override {
        DRW_Line line;
        line.basePoint = {21., 22., 0.};
        line.secPoint = {23., 24., 0.};
        registered = output.writeLine(&line) && registered;
    }
    dwgRW& output;
    bool registered{false};
};

class TextStyleControlReader final : public LC3CompatCheck {
public:
    void addTextStyle(const DRW_Textstyle& style) override {
        if (style.handle == DRW::DwgStandardTextStyleHandle) ++standardStyles;
        if (style.name == "CONTROL_STYLE" && style.font == "romans.shx") {
            ++namedStyles;
            namedHandle = style.handle;
        }
    }
    void addLine(const DRW_Line& line) override {
        if (line.basePoint.x == 21. && line.secPoint.y == 24.) ++lines;
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& frame) override {
        if (frame.m_resolvedType == DRW::DwgStyleControlObjectType)
            controls.push_back(frame);
        if (frame.m_resolvedType == DRW::DwgStyleObjectType)
            members.push_back(frame);
    }
    bool complete() const {
        return standardStyles == 1u && namedStyles == 1u && lines == 1u
            && controls.size() == 1u && members.size() == 2u;
    }
    unsigned standardStyles{0}, namedStyles{0}, lines{0};
    std::uint32_t namedHandle{0};
    std::vector<DRW_DwgFramePublication> controls;
    std::vector<DRW_DwgFramePublication> members;
};

class DimstyleControlAuthor final : public LC3CompatCheck {
public:
    explicit DimstyleControlAuthor(dwgRW& output) : output(output) {}
    void writeDimstyles() override {
        DRW_Dimstyle style;
        style.name = "CONTROL_DIMSTYLE";
        style.dimtxt = 0.75;
        registered = output.addDimstyle(&style);
    }
    void writeEntities() override {
        DRW_Line line;
        line.basePoint = {21., 22., 0.};
        line.secPoint = {23., 24., 0.};
        registered = output.writeLine(&line) && registered;
    }
    dwgRW& output;
    bool registered{false};
};

class DimstyleControlReader final : public LC3CompatCheck {
public:
    void addDimStyle(const DRW_Dimstyle& style) override {
        if (style.handle == DRW::DwgStandardDimstyleHandle) ++standardStyles;
        if (style.name == "CONTROL_DIMSTYLE" && style.dimtxt == 0.75) {
            ++namedStyles;
            namedHandle = style.handle;
        }
    }
    void addLine(const DRW_Line& line) override {
        if (line.basePoint.x == 21. && line.secPoint.y == 24.) ++lines;
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& frame) override {
        if (frame.m_resolvedType == DRW::DwgDimStyleControlObjectType)
            controls.push_back(frame);
        if (frame.m_resolvedType == DRW::DwgDimStyleObjectType)
            members.push_back(frame);
    }
    bool complete() const {
        return standardStyles == 1u && namedStyles == 1u && lines == 1u
            && controls.size() == 1u && members.size() == 2u;
    }
    unsigned standardStyles{0}, namedStyles{0}, lines{0};
    std::uint32_t namedHandle{0};
    std::vector<DRW_DwgFramePublication> controls;
    std::vector<DRW_DwgFramePublication> members;
};

struct TableReferenceDescriptor {
    const char* controlName;
    const char* recordName;
    std::uint32_t control;
    std::uint32_t defaultMember;
    std::uint32_t otherControl;
};

constexpr TableReferenceDescriptor kLayerReferences{
    "LAYER_CONTROL", "LAYER", DRW::DwgLayerControlHandle,
    DRW::DwgLayer0Handle, DRW::DwgStyleControlHandle};
constexpr TableReferenceDescriptor kAppIdReferences{
    "APPID_CONTROL", "APPID", DRW::DwgAppIdControlHandle,
    DRW::DwgAcadAppIdHandle, DRW::DwgLayerControlHandle};
constexpr TableReferenceDescriptor kStyleReferences{
    "STYLE_CONTROL", "STYLE", DRW::DwgStyleControlHandle,
    DRW::DwgStandardTextStyleHandle, DRW::DwgLayerControlHandle};
constexpr TableReferenceDescriptor kDimstyleReferences{
    "DIMSTYLE_CONTROL", "DIMSTYLE", DRW::DwgDimstyleControlHandle,
    DRW::DwgStandardDimstyleHandle, DRW::DwgLayerControlHandle};

enum class TableReferenceCase { MembershipRole, OtherControl, EquivalentRelative };

template <typename ReferenceReader>
bool editAc1024TableReference(std::vector<std::uint8_t>& bytes,
                        const ReferenceReader& positive, TableReferenceCase mode,
                                const TableReferenceDescriptor& table) {
    const auto& control = positive.controls.front();
    const auto member = std::find_if(positive.members.begin(), positive.members.end(),
        [&positive](const auto& frame) { return frame.m_handle == positive.namedHandle; });
    if (member == positive.members.end() || member->m_handle <= control.m_handle
        || member->m_handle > 0xFFu || control.m_handle != table.control)
        return false;
    if (mode == TableReferenceCase::MembershipRole) {
        return editAc1024HandleTail(bytes, control.m_sourceOffset,
            [&](std::uint8_t* tail, std::size_t size) {
                if (size != 6u || tail[0] != 0x40u || tail[1] != 0x30u
                    || tail[2] != 0x21u || tail[3] != table.defaultMember
                    || tail[4] != 0x21u || tail[5] != member->m_handle)
                    return false;
                tail[4] = 0x41u;
                return true;
            });
    }
    return editAc1024HandleTail(bytes, member->m_sourceOffset,
        [&](std::uint8_t* tail, std::size_t size) {
            if (size < 2u || tail[0] != 0x41u || tail[1] != control.m_handle)
                return false;
            if (mode == TableReferenceCase::EquivalentRelative) {
                tail[0] = 0xC1u;
                tail[1] = static_cast<std::uint8_t>(member->m_handle - control.m_handle);
            } else {
                tail[1] = table.otherControl;
            }
            return true;
        });
}

template <typename ReferenceAuthor, typename ReferenceReader>
bool checkAc1024TableReferences(const std::filesystem::path& path,
                                const TableReferenceDescriptor& table) {
    dwgRW writer(path.string().c_str());
    ReferenceAuthor author(writer);
    if (!writer.write(&author, DRW::AC1024, false) || !author.registered)
        return false;
    dwgRW reader(path.string().c_str());
    ReferenceReader positive;
    if (!reader.read(&positive, false) || !positive.complete()
        || !reader.getIntegrityDiagnostics().empty()) return false;
    const auto valid = readControlDrawing(path);
    for (const auto mode : {TableReferenceCase::MembershipRole,
                            TableReferenceCase::OtherControl,
                            TableReferenceCase::EquivalentRelative}) {
        auto changed = valid;
        if (!editAc1024TableReference(changed, positive, mode, table) || !writeControlDrawing(path, changed))
            return false;
        ReferenceReader actual;
        if (!reader.read(&actual, false) || !actual.complete()) return false;
        const auto rows = reader.getIntegrityDiagnostics();
        if (mode == TableReferenceCase::EquivalentRelative) {
            if (!rows.empty()) return false;
        } else {
            if (rows.size() != 1u) return false;
            const bool role = mode == TableReferenceCase::MembershipRole;
            const auto expected = role ? static_cast<std::uint32_t>(DRW::DwgSoftOwnership)
                                       : table.control;
            const auto observed = role ? static_cast<std::uint32_t>(DRW::DwgSoftPointer)
                                       : table.otherControl;
            const auto& frames = role ? actual.controls : actual.members;
            const auto& row = rows.front();
            const auto frame = std::find_if(frames.begin(), frames.end(), [&](const auto& receipt) {
                return receipt.m_sourceOffset == row.fileOffset
                    && (!role ? receipt.m_handle == actual.namedHandle
                        : receipt.m_controlHandles == positive.controls.front().m_controlHandles);
            });
            if (row.kind != (role ? DwgIntegrityCheckKind::TableControlHandleRole
                                  : DwgIntegrityCheckKind::TableControlOwnerReference)
                || row.severity != DwgIntegritySeverity::Error || row.version != DRW::AC1024
                || row.offsetSpace != DwgIntegrityAddressSpace::DecodedBuffer
                || row.sectionName != (role ? table.controlName : table.recordName)
                || !row.hasFileOffset || !row.hasLogicalHandle || row.logicalHandle != actual.namedHandle
                || !row.hasExpected || row.expected != expected || !row.hasObserved || row.observed != observed
                || frame == frames.end()) return false;
        }
        ReferenceReader corrected;
        if (!writeControlDrawing(path, valid) || !reader.read(&corrected, false)
            || !corrected.complete() || !reader.getIntegrityDiagnostics().empty()) return false;
    }
    return true;
}

bool checkViewUcsControlRoles(const std::filesystem::path& path) {
    dwgRW writer(path.string().c_str());
    ViewUcsAuthor author(writer);
    if (!writer.write(&author, DRW::AC1024, false) || !author.registered)
        return false;
    dwgRW reader(path.string().c_str());
    ViewUcsReader baseline;
    if (!reader.read(&baseline, false) || !baseline.complete() || !reader.getIntegrityDiagnostics().empty())
        return false;
    const auto valid = readControlDrawing(path);
    for (const auto& control : baseline.controls) {
        auto changed = valid;
        const auto changeMemberRole = [&control](std::uint8_t* tail, std::size_t size) {
            if (control.m_controlHandles.size() != 2u || size != 6u
                || tail[0] != 0x40u || tail[1] != 0x30u
                || tail[2] != 0x21u || tail[3] != control.m_controlHandles.front()
                || tail[4] != 0x21u || tail[5] != control.m_controlHandles.back())
                return false;
            tail[4] = 0x41u;
            return true;
        };
        if (!editAc1024HandleTail(changed, control.m_sourceOffset, changeMemberRole)
            || !writeControlDrawing(path, changed))
            return false;
        ViewUcsReader actual;
        if (!reader.read(&actual, false) || !actual.complete())
            return false;
        const auto rows = reader.getIntegrityDiagnostics();
        if (rows.size() != 1u)
            return false;
        const auto& row = rows.front();
        if (row.kind != DwgIntegrityCheckKind::TableControlHandleRole
            || row.severity != DwgIntegritySeverity::Error
            || row.phase != DwgIntegrityPhase::SectionParser
            || row.offsetSpace != DwgIntegrityAddressSpace::DecodedBuffer
            || row.sectionName != control.m_recordName
            || !row.hasFileOffset || row.fileOffset != control.m_sourceOffset
            || !row.hasLogicalHandle || row.logicalHandle != control.m_controlHandles.back()
            || !row.hasExpected || row.expected != DRW::DwgSoftOwnership
            || !row.hasObserved || row.observed != DRW::DwgSoftPointer)
            return false;
        ViewUcsReader corrected;
        if (!writeControlDrawing(path, valid) || !reader.read(&corrected, false)
            || !corrected.complete() || !reader.getIntegrityDiagnostics().empty())
            return false;
    }
    return true;
}

bool checkViewUcsControlBacklinks(const std::filesystem::path& path, bool wide) {
    dwgRW writer(path.string().c_str());
    ViewUcsAuthor author(writer, wide);
    if (!writer.write(&author, DRW::AC1024, false) || !author.registered)
        return false;
    dwgRW reader(path.string().c_str());
    ViewUcsReader baseline;
    if (!reader.read(&baseline, false) || !baseline.complete() || !reader.getIntegrityDiagnostics().empty())
        return false;
    const auto valid = readControlDrawing(path);
    for (const auto& member : baseline.members) {
        const bool view = member.m_resolvedType == DRW::DwgViewObjectType;
        const auto expected = view ? DRW::DwgViewControlHandle : DRW::DwgUcsControlHandle;
        const auto other = view ? DRW::DwgUcsControlHandle : DRW::DwgViewControlHandle;
        for (const std::uint64_t observed : {wide ? (std::uint64_t{1} << 32u) | expected : other,
                                            wide ? (std::uint64_t{2} << 32u) | expected : 0xB7u}) {
            auto changed = valid;
            const auto edit = [wide, expected, observed](std::uint8_t* tail, std::size_t size) {
                if (size < 2u || tail[0] != 0x41u || tail[1] != expected)
                    return false;
                if (!wide) {
                    tail[1] = static_cast<std::uint8_t>(observed);
                    return true;
                }
                // Trade the four bytes of today's large reactor for the
                // backlink upper bytes. All other handle fields stay put.
                if (size < 7u || !std::equal(tail + 2u, tail + 7u,
                        std::array<std::uint8_t, 5>{{0x44u, 1u, 0u, 0u, 0u}}.begin()))
                    return false;
                tail[0] = 0x45u;
                for (unsigned i = 0u; i < 5u; ++i)
                    tail[1u + i] = static_cast<std::uint8_t>(observed >> (8u * (4u - i)));
                tail[6] = 0x40u;
                return true;
            };
            if (!editAc1024HandleTail(changed, member.m_sourceOffset, edit)
                || !writeControlDrawing(path, changed))
                return false;
            ViewUcsReader actual;
            if (!reader.read(&actual, false) || !actual.complete())
                return false;
            const auto rows = reader.getIntegrityDiagnostics();
            if (rows.size() != 1u)
                return false;
            const auto& row = rows.front();
            if (row.kind != DwgIntegrityCheckKind::TableControlOwnerReference
                || row.severity != DwgIntegritySeverity::Error
                || row.phase != DwgIntegrityPhase::SectionParser
                || row.offsetSpace != DwgIntegrityAddressSpace::DecodedBuffer
                || row.sectionName != (view ? "VIEW" : "UCS")
                || !row.hasFileOffset || row.fileOffset != member.m_sourceOffset
                || !row.hasLogicalHandle || row.logicalHandle != member.m_handle
                || !row.hasExpected || row.expected != expected
                || !row.hasObserved || row.observed != observed)
                return false;
            ViewUcsReader corrected;
            if (!writeControlDrawing(path, valid) || !reader.read(&corrected, false)
                || !corrected.complete() || !reader.getIntegrityDiagnostics().empty())
                return false;
        }
    }
    return true;
}

// Edit the R2007 decoded Objects stream before its writer seals the container.
// The RL endbit is not necessarily a byte boundary.
bool editR2007TableReference(dwgWriter21& writer, std::uint16_t type,
                             std::uint32_t source, std::uint32_t control,
                             bool memberRole) {
    auto& bytes = const_cast<std::vector<std::uint8_t>&>(writer.buffer());
    dwgBuffer objects(bytes.data(), bytes.size());
    for (std::size_t offset = 0u; offset + 8u < bytes.size(); ++offset) {
        DwgObjectFrame frame;
        if (!frame.readAt(objects, DRW::AC1021, offset)) continue;
        dwgBuffer body(frame.body().data(), frame.body().size());
        const auto recordType = body.getObjType(DRW::AC1021);
        const auto endbit = body.getRawLong32();
        const auto own = body.getHandle();
        if (!body.isGood() || recordType != type || own.ref64 != source) continue;
        if (endbit + (memberRole ? 48u : 16u) > frame.body().size() * 8u) return false;
        const auto crcAt = objects.getPosition() - 2u;
        const auto bodyAt = crcAt - frame.body().size();
        const auto tail = bodyAt * 8u + endbit;
        const auto byteAt = [&](std::size_t bit) {
            std::uint8_t value = 0u;
            for (unsigned i = 0u; i < 8u; ++i)
                value = static_cast<std::uint8_t>((value << 1u)
                    | ((bytes[(bit + i) / 8u] >> (7u - (bit + i) % 8u)) & 1u));
            return value;
        };
        if (memberRole) {
            if (byteAt(tail) != 0x40u || byteAt(tail + 8u) != 0x30u
                || byteAt(tail + 16u) != 0x21u || byteAt(tail + 32u) != 0x21u) return false;
        } else if (byteAt(tail) != 0x41u || byteAt(tail + 8u) != control) return false;
        const auto bit = tail + (memberRole ? 32u : 8u);
        const auto changed = memberRole ? 0x41u :
            (control == DRW::DwgViewControlHandle ? DRW::DwgUcsControlHandle : DRW::DwgViewControlHandle);
        for (unsigned i = 0u; i < 8u; ++i) {
            const auto mask = static_cast<std::uint8_t>(1u << (7u - (bit + i) % 8u));
            auto& target = bytes[(bit + i) / 8u];
            target = static_cast<std::uint8_t>((target & ~mask)
                | (((changed >> (7u - i)) & 1u) ? mask : 0u));
        }
        const auto crc = objects.crc8(0xC0C1u, static_cast<std::int32_t>(offset),
                                     static_cast<std::int32_t>(crcAt));
        bytes[crcAt] = static_cast<std::uint8_t>(crc);
        bytes[crcAt + 1u] = static_cast<std::uint8_t>(crc >> 8u);
        return true;
    }
    return false;
}

bool writeR2007ViewUcsDrawing(const std::filesystem::path& path, bool edit,
                               bool view = false, bool memberRole = false) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    DRW_Header header;
    dwgWriter21 writer(&output, &header);
    if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
        || !writer.writeDwgHeader() || !writer.writeDwgClasses()) return false;
    std::uint32_t viewHandle = 0u, ucsHandle = 0u;
    for (const auto suffix : {"1", "2"}) {
        DRW_View viewRecord;
        viewRecord.name = std::string("CENSUS_VIEW_") + suffix;
        viewRecord.size = {12., 14., 0.};
        viewRecord.viewDirectionFromTarget = {0., 0., 1.};
        viewRecord.lensLen = 50.;
        viewRecord.xrefBlockHandle.code = DRW::DwgHardPointer;
        viewRecord.setDwgCommonObjectState(0, 1, false);
        DRW_UCS ucsRecord;
        ucsRecord.name = std::string("CENSUS_UCS_") + suffix;
        ucsRecord.origin = {3., 5., 7.};
        ucsRecord.xAxisDirection = {1., 0., 0.};
        ucsRecord.yAxisDirection = {0., 1., 0.};
        ucsRecord.xrefBlockHandle.code = DRW::DwgHardPointer;
        ucsRecord.setDwgCommonObjectState(0, 1, false);
        if (!writer.addView(viewRecord) || !writer.addUcs(ucsRecord)) return false;
        viewHandle = viewRecord.handle;
        ucsHandle = ucsRecord.handle;
    }
    DRW_Line line;
    line.basePoint = {21., 22., 0.};
    line.secPoint = {23., 24., 0.};
    if (!writer.writeDwgObjects() || !writer.encodeEntity(&line)
        || !writer.emitDeferredBlockControl() || !writer.finalizeHeaderHandseed()) return false;
    if (edit) {
        const auto control = view ? DRW::DwgViewControlHandle : DRW::DwgUcsControlHandle;
        const auto type = memberRole ? (view ? DRW::DwgViewControlObjectType : DRW::DwgUcsControlObjectType)
                                     : (view ? DRW::DwgViewObjectType : DRW::DwgUcsObjectType);
        const auto source = memberRole ? control : (view ? viewHandle : ucsHandle);
        if (!editR2007TableReference(writer, type, source, control, memberRole)) return false;
    }
    return writer.writeDwgHandles() && writer.writeSecondHeader() && writer.finalize();
}

bool checkR2007ViewUcsControl(const std::filesystem::path& path) {
    if (!writeR2007ViewUcsDrawing(path, false)) return false;
    const auto valid = readControlDrawing(path);
    dwgRW reader(path.string().c_str());
    ViewUcsReader baseline;
    if (!reader.read(&baseline, false) || !baseline.complete() || !reader.getIntegrityDiagnostics().empty())
        return false;
    for (const bool view : {false, true}) for (const bool memberRole : {false, true}) {
        if (!writeR2007ViewUcsDrawing(path, true, view, memberRole)) return false;
        ViewUcsReader actual;
        if (!reader.read(&actual, false) || !actual.complete()) return false;
        const auto rows = reader.getIntegrityDiagnostics();
        if (rows.size() != 1u) return false;
        const auto& row = rows.front();
        const auto kind = memberRole ? DwgIntegrityCheckKind::TableControlHandleRole
                                     : DwgIntegrityCheckKind::TableControlOwnerReference;
        const auto expected = memberRole ? DRW::DwgSoftOwnership
                                        : view ? DRW::DwgViewControlHandle : DRW::DwgUcsControlHandle;
        const auto observed = memberRole ? DRW::DwgSoftPointer
                                        : view ? DRW::DwgUcsControlHandle : DRW::DwgViewControlHandle;
        const auto section = memberRole ? (view ? "VIEW_CONTROL" : "UCS_CONTROL")
                                        : (view ? "VIEW" : "UCS");
        const auto& frames = memberRole ? actual.controls : actual.members;
        const auto publication = std::find_if(frames.begin(), frames.end(), [&](const auto& frame) {
            const bool matchesRecord = memberRole ? frame.m_recordName == section
                : frame.m_resolvedType == (view ? DRW::DwgViewObjectType : DRW::DwgUcsObjectType);
            return matchesRecord && frame.m_sourceOffset == row.fileOffset
                && (memberRole ? frame.m_controlHandles.back() : frame.m_handle) == row.logicalHandle;
        });
        if (row.kind != kind || row.severity != DwgIntegritySeverity::Error
            || row.version != DRW::AC1021 || row.offsetSpace != DwgIntegrityAddressSpace::DecodedBuffer
            || !row.hasLogicalHandle || !row.hasFileOffset || row.sectionName != section
            || !row.hasExpected || row.expected != expected || !row.hasObserved || row.observed != observed
            || publication == frames.end()) return false;
        ViewUcsReader corrected;
        if (!writeControlDrawing(path, valid) || !reader.read(&corrected, false)
            || !corrected.complete() || !reader.getIntegrityDiagnostics().empty()) return false;
    }
    return true;
}

}

class ProducerDimensionSink final : public LC3CompatCheck {
public:
 ProducerDimensionSink(dwgRW& reader,bool mutate,bool fill) : reader(reader),mutate(mutate),fill(fill) {}
 void addLayer(const DRW_Layer&) override {
  if(!attempted){attempted=true;prepared=DwgReadObservationTestAccess::prepare(reader,mutate,fill);}
 }
 void addDimLinear(const DRW_DimLinear* value) override {
  if(value && value->handle==0x43u)++following;
  if(value && value->handle==0x30u){
   ++dimensions;
   auto* p=const_cast<DRW_DimLinear*>(value);
   if(p->getStyle()=="REFERENCE_DIM" && p->getName()=="*D0")++matching;
  }
 }
 void addUnsupportedObject(const DRW_UnsupportedObject& value) override {if(value.m_handle==0x30u)++raw;}
 void addDwgFramePublication(const DRW_DwgFramePublication& value) override {if(value.m_handle==0x30u)++published;}
 dwgRW& reader;bool mutate,fill,attempted=false,prepared=false;
 unsigned dimensions=0,matching=0,raw=0,published=0,following=0;
};

static bool producerDimensionControls(const char* path) {
 std::ifstream file(path,std::ios::binary);
 std::vector<std::uint8_t> original((std::istreambuf_iterator<char>(file)),{});
 if(!file || original.empty())return false;
 dwgRW reader("");
 for(bool ext:{false,true})for(int mode:{0,1,2}){
  ProducerDimensionSink sink(reader,mode!=0,mode==2);
  if(!reader.readBuffer(original.data(),original.size(),&sink,ext)
      || reader.getError()!=DRW::BAD_NONE || !sink.prepared
      || sink.dimensions!=1u || sink.matching!=1u || sink.raw!=0u || sink.published!=1u
      || sink.following!=1u)return false;
  unsigned count=0u;
  for(const auto& row:reader.getIntegrityDiagnostics()){
   if(row.kind!=DwgIntegrityCheckKind::DimensionBlockRecordHandleRole)continue;
   if(row.severity!=DwgIntegritySeverity::Error || !row.hasLogicalHandle || row.logicalHandle!=0x30u
       || !row.hasExpected || row.expected!=5u || !row.hasObserved || row.observed!=4u)return false;
   ++count;
  }
  if(count!=(mode ? 1u:0u))return false;
  if(mode==2 && reader.getReadObservations().integrity.extractionOmitted==0u)return false;
  ProducerDimensionSink retry(reader,false,false);
  if(!reader.readBuffer(original.data(),original.size(),&retry,ext)
      || !retry.prepared || retry.matching!=1u || retry.following!=1u)return false;
  for(const auto& row:reader.getIntegrityDiagnostics())
   if(row.kind==DwgIntegrityCheckKind::DimensionBlockRecordHandleRole)return false;
 }
 return true;
}

namespace {
class TargetText final : public DRW_Text {
public:
 void target(std::uint32_t value) { styleH.ref=value; styleH.ref64=value;
  styleH.code=DRW::DwgHardPointer; styleH.rawCode=DRW::DwgHardPointer; styleH.size=1u; }
};
class TextTargetAuthor final : public LC3CompatCheck {
public:
 TextTargetAuthor(dwgRW& writer, std::uint32_t target) : output(writer), reference(target) {}
 void writeEntities() override {
  TargetText text; text.target(reference); text.text="STYLE TARGET";
  text.basePoint={1.,2.,0.}; text.height=1.; written=output.writeText(&text);
  DRW_Line line; line.basePoint={0.,0.,0.}; line.secPoint={1.,1.,0.};
  written=output.writeLine(&line) && written;
 }
 bool finalizeDwgWrite() override { return written; }
 dwgRW& output; std::uint32_t reference; bool written=false;
};
class TextTargetSink final : public LC3CompatCheck {
public:
 void addText(const DRW_Text& text) override {
  if (text.text=="STYLE TARGET") { ++count; style=text.style; handle=text.handle; }
 }
 void addLine(const DRW_Line&) override { ++lines; }
 unsigned count=0, lines=0; std::uint32_t handle=0; std::string style;
};
bool textStyleTargetControls(const std::filesystem::path& file) {
 std::vector<std::vector<std::uint8_t>> sources;
 for (std::uint32_t target : {0x13u,0x12u,0x7eu}) {
  dwgRW writer(file.string().c_str()); TextTargetAuthor author(writer,target);
  if (!writer.write(&author,DRW::AC1024,true) || !author.written) return false;
  std::ifstream input(file,std::ios::binary);
  std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)),{});
  if (bytes.empty()) return false; sources.push_back(std::move(bytes));
 }
 for (bool ext : {false,true}) {
  dwgRW reader("unused.dwg");
  for (std::size_t index : {std::size_t(1),std::size_t(0),std::size_t(2),std::size_t(0)}) {
   TextTargetSink sink;
   if (!reader.readBuffer(sources[index].data(),sources[index].size(),&sink,ext)
       || sink.count!=1 || sink.lines!=1 || !sink.handle) return false;
   if ((index==0u && sink.style!="STANDARD") || (index!=0u && !sink.style.empty())) return false;
   unsigned matches=0;
   for (const auto& row : reader.getIntegrityDiagnostics())
    if (row.kind==DwgIntegrityCheckKind::TextStyleReference) {
     if (row.severity!=DwgIntegritySeverity::Error || !row.hasLogicalHandle
         || row.logicalHandle!=sink.handle || !row.hasExpected
         || row.expected!=(index==1u ? 0x12u : 0x7eu)) return false;
     ++matches;
    }
   if (matches!=(index==0u ? 0u : 1u)) return false;
  }
 }
 const auto output=file.string()+".dxf";
 struct OutputCleanup { std::string file; ~OutputCleanup() { std::error_code ec; std::filesystem::remove(file,ec); } } outputCleanup{output};
 const auto putSource=[&](std::size_t i) {
  std::ofstream stream(file,std::ios::binary|std::ios::trunc);
  stream.write(reinterpret_cast<const char*>(sources[i].data()),static_cast<std::streamsize>(sources[i].size()));
  return static_cast<bool>(stream);
 };
 for (auto policy : {dx_dwgReadCompletenessPolicy::RequireComplete,dx_dwgReadCompletenessPolicy::AllowPartial})
  for (bool binary : {false,true}) for (std::size_t index : {std::size_t(1),std::size_t(2)}) {
   dx_iface adapter; dx_data bad;
   { std::ofstream prior(output,std::ios::binary|std::ios::trunc); prior << "SENTINEL"; }
   if (!putSource(index) || !adapter.fileImport(file.string(),&bad,false)) return false;
   const auto& rows=bad.dwgReadOutcome.observations.integrity; bool seen=false;
   for (std::size_t i=0;i<rows.retained;++i)
    if (rows.rows[i].kind==DwgIntegrityCheckKind::TextStyleReference) seen=true;
   if (!seen || adapter.fileExport(output,DRW::AC1024,binary,&bad,false,true,
       dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,
       dx_dxfProxyGraphicsPolicy::Compatible,policy)) return false;
   { std::ifstream prior(output,std::ios::binary); std::string bytes((std::istreambuf_iterator<char>(prior)),{});
     if (bytes!="SENTINEL") return false; }
   dx_data good;
   if (!putSource(0u) || !adapter.fileImport(file.string(),&good,false)) return false;
   const auto& goodRows=good.dwgReadOutcome.observations.integrity;
   for (std::size_t i=0;i<goodRows.retained;++i)
    if (goodRows.rows[i].kind==DwgIntegrityCheckKind::TextStyleReference) return false;
   if (!adapter.fileExport(output,DRW::AC1024,binary,&good,false,true,
       dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,
       dx_dxfProxyGraphicsPolicy::Compatible,policy)) return false;
   dx_iface verifier; dx_data decoded;
   if (!verifier.fileImport(output,&decoded,false) || !decoded.mBlock) return false;
   unsigned verified=0;
   for (auto* entity : decoded.mBlock->ent) {
    const auto* text=dynamic_cast<const DRW_Text*>(entity);
    if (text && text->text=="STYLE TARGET" && text->style=="STANDARD") ++verified;
   }
   if (verified!=1u) return false;
  }
 return true;
}
}

namespace {
class WideMInsertAuthor final : public LC3CompatCheck {
public:
 explicit WideMInsertAuthor(dwgRW& writer) : output(writer) {}
 void writeBlocks() override {
  block=output.defineBlock("COUNT_BLOCK",DRW_Coord(),0);
  if(!block || !output.beginBlockContent(block))return;
  DRW_Line line;line.secPoint={1.,0.,0.};
  if(!output.writeLine(&line) || !output.endBlockContent())block=0;
 }
 void writeEntities() override {
  DRW_Insert insert;insert.name="COUNT_BLOCK";insert.blockRecH.ref=block;
  insert.colcount=4;insert.rowcount=3;insert.colspace=3.;insert.rowspace=2.;
  written=output.writeInsert(&insert);
  DRW_Line line;line.basePoint={4.,5.,0.};line.secPoint={6.,7.,0.};
  written=output.writeLine(&line) && written;
 }
 bool finalizeDwgWrite() override {return written;}
 bool finalizeDwgWriteStructure() override {return true;}
 dwgRW& output;std::uint32_t block=0;bool written=false;
};
class WideMInsertSink : public LC3CompatCheck {
public:
 void addInsert(const DRW_Insert& insert) override {
  if(insert.handle==0x104u){++inserts;valid=insert.name=="COUNT_BLOCK" && insert.colcount==4 && insert.rowcount==3;}
 }
 void addLine(const DRW_Line& line) override {if(line.handle==0x105u)++following;}
 void addUnsupportedObject(const DRW_UnsupportedObject& value) override {if(value.m_handle==0x104u)++raw;}
 void addDwgFramePublication(const DRW_DwgFramePublication& value) override {if(value.m_handle==0x104u)++published;}
 unsigned inserts=0,following=0,raw=0,published=0;bool valid=false;
};
static std::uint32_t wideRead32(const std::uint8_t* p) {
 return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1])<<8u)
  | (static_cast<std::uint32_t>(p[2])<<16u) | (static_cast<std::uint32_t>(p[3])<<24u);
}
static void widePut32(std::uint8_t* p,std::uint32_t value) {
 for(unsigned i=0;i<4u;++i)p[i]=static_cast<std::uint8_t>(value>>(8u*i));
}
static bool wideMInsertRoleControls(const std::filesystem::path& path,
                                    const std::filesystem::path* keep=nullptr) {
 dwgRW writer(path.string().c_str());
 for(std::uint32_t i=0x30u;i<=0xffu;++i)if(!writer.reserveHandle(i))return false;
 WideMInsertAuthor author(writer);
 if(!writer.write(&author,DRW::AC1024,true) || !author.written || author.block!=0x100u)return false;
 std::ifstream input(path,std::ios::binary);
 std::vector<std::uint8_t> good((std::istreambuf_iterator<char>(input)),{});
 constexpr std::size_t page=576u,payload=page+32u,payloadSize=29696u,frame=1005u,crcAt=1048u,roleAt=1045u;
 if(good.size()<payload+payloadSize || good[payload+roleAt]!=0x52u
    || good[payload+roleAt+1u]!=1u || good[payload+roleAt+2u]!=0u)return false;
 std::array<std::uint8_t,32> header{};const auto mask=0x4164536bu^static_cast<std::uint32_t>(page);
 for(unsigned i=0;i<32u;i+=4u)widePut32(header.data()+i,wideRead32(good.data()+page+i)^mask);
 if(wideRead32(header.data())!=0x4163043bu || wideRead32(header.data()+8u)!=payloadSize
    || wideRead32(header.data()+12u)!=payloadSize)return false;
 const auto oldHeader=wideRead32(header.data()+24u), oldPayload=wideRead32(header.data()+28u);
 if(dwgUtil::checksum18(0,good.data()+payload,payloadSize)!=oldPayload)return false;
 widePut32(header.data()+24u,0u);
 if(dwgUtil::checksum18(oldPayload,header.data(),header.size())!=oldHeader)return false;
 dwgBuffer crc(good.data()+payload,payloadSize);
 const auto oldCrc=crc.crc8(0xc0c1u,frame,crcAt);
 if(oldCrc!=(static_cast<unsigned>(good[payload+crcAt]) | (static_cast<unsigned>(good[payload+crcAt+1u])<<8u)))return false;
 auto bad=good;bad[payload+roleAt]=0x42u;
 dwgBuffer changedCrc(bad.data()+payload,payloadSize);const auto newCrc=changedCrc.crc8(0xc0c1u,frame,crcAt);
 bad[payload+crcAt]=static_cast<std::uint8_t>(newCrc);bad[payload+crcAt+1u]=static_cast<std::uint8_t>(newCrc>>8u);
 const auto newPayload=dwgUtil::checksum18(0,bad.data()+payload,payloadSize);
 widePut32(header.data()+28u,newPayload);widePut32(header.data()+24u,0u);
 const auto newHeader=dwgUtil::checksum18(newPayload,header.data(),header.size());widePut32(header.data()+24u,newHeader);
 for(unsigned i=0;i<32u;i+=4u)widePut32(bad.data()+page+i,wideRead32(header.data()+i)^mask);
 if(keep){
  std::filesystem::create_directories(*keep);
  for(const auto& item : {std::make_pair("original.dwg",&good),std::make_pair("role4.dwg",&bad)}) {
   std::ofstream stream(*keep/item.first,std::ios::binary|std::ios::trunc);
   stream.write(reinterpret_cast<const char*>(item.second->data()),static_cast<std::streamsize>(item.second->size()));
   if(!stream)return false;
  }
 }
 for(bool ext : {false,true}) {
  dwgRW reader("unused.dwg");
  for(bool negative : {true,false}) {
   WideMInsertSink sink;const auto& bytes=negative?bad:good;
   if(!reader.readBuffer(bytes.data(),bytes.size(),&sink,ext) || !sink.valid
       || sink.inserts!=1u || sink.following!=1u || sink.raw!=0u || sink.published!=1u)return false;
   unsigned found=0;
   for(const auto& row:reader.getIntegrityDiagnostics())if(row.kind==DwgIntegrityCheckKind::MInsertBlockRecordHandleRole){
    if(row.severity!=DwgIntegritySeverity::Error || !row.hasLogicalHandle || row.logicalHandle!=0x104u
       || !row.hasExpected || row.expected!=5u || !row.hasObserved || row.observed!=4u)return false;
    ++found;
   }
   if(found!=(negative?1u:0u))return false;
  }
 }
 const auto output=path.string()+".dxf";
 struct Cleanup {std::string path;~Cleanup(){std::error_code ec;std::filesystem::remove(path,ec);}} cleanup{output};
 auto put=[&](const auto& bytes){std::ofstream stream(path,std::ios::binary|std::ios::trunc);
  stream.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));return static_cast<bool>(stream);};
 for(auto policy:{dx_dwgReadCompletenessPolicy::RequireComplete,dx_dwgReadCompletenessPolicy::AllowPartial})
  for(bool binary:{false,true}) {
   dx_iface adapter;dx_data invalid;
   {std::ofstream prior(output,std::ios::binary|std::ios::trunc);prior<<"SENTINEL";}
   if(!put(bad) || !adapter.fileImport(path.string(),&invalid,false))return false;
   const auto& rows=invalid.dwgReadOutcome.observations.integrity;bool found=false;
   for(std::size_t i=0;i<rows.retained;++i)if(rows.rows[i].kind==DwgIntegrityCheckKind::MInsertBlockRecordHandleRole)found=true;
   if(!found || adapter.fileExport(output,DRW::AC1024,binary,&invalid,false,true,
      dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,
      dx_dxfProxyGraphicsPolicy::Compatible,policy))return false;
   {std::ifstream in(output,std::ios::binary);if(std::string(std::istreambuf_iterator<char>(in),{})!="SENTINEL")return false;}
   dx_data corrected;if(!put(good) || !adapter.fileImport(path.string(),&corrected,false))return false;
   const auto& goodRows=corrected.dwgReadOutcome.observations.integrity;
   for(std::size_t i=0;i<goodRows.retained;++i)
    if(goodRows.rows[i].kind==DwgIntegrityCheckKind::MInsertBlockRecordHandleRole)return false;
   if(!adapter.fileExport(output,DRW::AC1024,binary,&corrected,false,true,
      dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,
      dx_dxfProxyGraphicsPolicy::Compatible,policy))return false;
   dx_iface verifier;dx_data decoded;if(!verifier.fileImport(output,&decoded,false) || !decoded.mBlock)return false;
   unsigned matches=0;for(const auto* entity:decoded.mBlock->ent){const auto* insert=dynamic_cast<const DRW_Insert*>(entity);
    if(insert && insert->name=="COUNT_BLOCK" && insert->colcount==4 && insert->rowcount==3)++matches;}
   if(matches!=1u)return false;
  }
 return true;
}
}

namespace {
class WideProducerSink final : public LC3CompatCheck {
public:
 WideProducerSink(dwgRW& r,bool mutation):reader(r),mutate(mutation){}
 void addLayer(const DRW_Layer&) override {if(!attempted){attempted=true;prepared=DwgReadObservationTestAccess::prepareWideMInsert(reader,mutate);}}
 void addInsert(const DRW_Insert& insert) override {if(insert.handle==0x15fu){++inserts;valid=insert.name=="M_ARRAY" && insert.colcount==4 && insert.rowcount==3;}}
 void addLine(const DRW_Line& line)override{if(line.handle==0x161u)++following;}
 void addUnsupportedObject(const DRW_UnsupportedObject& value)override{if(value.m_handle==0x15fu)++raw;}
 void addDwgFramePublication(const DRW_DwgFramePublication& value)override{if(value.m_handle==0x15fu)++published;}
 dwgRW& reader;bool mutate,attempted=false,prepared=false,valid=false;unsigned inserts=0,following=0,raw=0,published=0;
};
bool wideProducerControls(const char* path) {
 std::ifstream file(path,std::ios::binary);std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(file)),{});
 if(!file || data.empty())return false;dwgRW reader("");
 for(bool ext:{false,true})for(bool negative:{false,true,false}) {
  WideProducerSink sink(reader,negative);
  if(!reader.readBuffer(data.data(),data.size(),&sink,ext) || !sink.prepared || !sink.valid
     || sink.inserts!=1u || sink.following!=1u || sink.raw!=0u || sink.published!=1u)return false;
  unsigned count=0;for(const auto& row:reader.getIntegrityDiagnostics())
   if(row.kind==DwgIntegrityCheckKind::MInsertBlockRecordHandleRole){
    if(row.severity!=DwgIntegritySeverity::Error || !row.hasLogicalHandle || row.logicalHandle!=0x15fu
       || !row.hasExpected || row.expected!=5u || !row.hasObserved || row.observed!=4u)return false;
    ++count;}
  if(count!=(negative?1u:0u))return false;
 }
 return true;
}
}

namespace {
class EedAliasAuthor final : public LC3CompatCheck {
public:
 EedAliasAuthor(dwgRW& writer,bool multi=false,unsigned repeat=1u) : output(writer),multiChunk(multi),repetitions(repeat) {}
 void writeAppId() override {
  DRW_AppId first;first.name="ACAD_12";if(!output.addAppId(&first))return;
  DRW_AppId second;second.name="ACAD_7E";apps=output.addAppId(&second);
 }
 void writeEntities() override {
  written=true;
  for(unsigned i=0;i<repetitions;++i){
   DRW_Line line;line.basePoint={1.,2.,0.};line.secPoint={3.,4.,0.};
   line.extData.push_back(std::make_shared<DRW_Variant>(1001,std::string("ACAD")));
   line.extData.push_back(std::make_shared<DRW_Variant>(1000,std::string("PROBE")));
   if(multiChunk) {
    line.extData.push_back(std::make_shared<DRW_Variant>(1001,std::string("ACAD_12")));
    line.extData.push_back(std::make_shared<DRW_Variant>(1000,std::string("SECOND")));
   }
   written=output.writeLine(&line) && written;
  }
  DRW_Line following;following.basePoint={5.,6.,0.};following.secPoint={7.,8.,0.};
  written=output.writeLine(&following) && written;
 }
 bool finalizeDwgWrite() override {return apps && written;}
 dwgRW& output;bool multiChunk=false,apps=false,written=false;unsigned repetitions=1u;
};
class EedAliasSink final : public LC3CompatCheck {
public:
 void addLine(const DRW_Line& line) override {
  if(line.handle==0x32u){++selected; if(!line.extData.empty() && line.extData[0] && line.extData[0]->c_str())app=line.extData[0]->c_str(); if(line.extData.size()>1u && line.extData[1] && line.extData[1]->c_str())payload=line.extData[1]->c_str();}
  if(line.handle==0x33u)++following;
 }
 void addUnsupportedObject(const DRW_UnsupportedObject& raw) override {if(raw.m_handle==0x32u)++rawCount;}
 void addDwgFramePublication(const DRW_DwgFramePublication& p) override {if(p.m_handle==0x32u)++frames;}
 unsigned selected=0,following=0,rawCount=0,frames=0;std::string app,payload;
};
class EedAllocationAdapter final : public dx_iface {
public:
 explicit EedAllocationAdapter(int index):allocationIndex(index){}
 void addLayer(const DRW_Layer& layer) override {
  dx_iface::addLayer(layer);
  if(!armed){armed=true;failAfter=allocationIndex;}
 }
 void addLine(const DRW_Line& line) override {
  dx_iface::addLine(line);
  if(line.handle==0x32u)++selected;
  if(line.handle==0x33u)++following;
 }
 int allocationIndex;bool armed=false;unsigned selected=0,following=0;
};
bool eedAliasControls(const std::filesystem::path& path,
                      const std::filesystem::path* keep=nullptr) {
 dwgRW writer(path.string().c_str()); EedAliasAuthor author(writer);
 if(!writer.write(&author,DRW::AC1024,true) || !author.apps || !author.written)return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
 std::vector<std::uint8_t> good;
 {std::ifstream input(path,std::ios::binary);good.assign(std::istreambuf_iterator<char>(input),{});}
 constexpr std::size_t page=576u,payload=page+32u,payloadSize=29696u,frame=949u,crcAt=1016u;
 if(good.size()<payload+payloadSize)return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
 std::array<std::uint8_t,32> header{};const auto mask=0x4164536bu^static_cast<std::uint32_t>(page);
 for(unsigned i=0;i<32u;i+=4u)widePut32(header.data()+i,wideRead32(good.data()+page+i)^mask);
 if(wideRead32(header.data())!=0x4163043bu || wideRead32(header.data()+8u)!=payloadSize || wideRead32(header.data()+12u)!=payloadSize)return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
 const auto originalHeader=wideRead32(header.data()+24u),originalPayload=wideRead32(header.data()+28u);
 if(dwgUtil::checksum18(0,good.data()+payload,payloadSize)!=originalPayload)return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
 widePut32(header.data()+24u,0u);if(dwgUtil::checksum18(originalPayload,header.data(),header.size())!=originalHeader)return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
 dwgBuffer source(good.data()+payload,payloadSize);DwgObjectFrame frameData;
 if(!frameData.readAt(source,DRW::AC1024,frame) || frameData.body().size()!=64u || frameData.objectDataBitSize()!=488u)return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
 const auto change=[&](std::uint8_t target,bool role4){
  auto result=good;const std::size_t bit=(payload+frame+3u+5u)*8u+4u;
  unsigned old=0;for(unsigned i=0;i<8u;++i)old=(old<<1u)|((result[(bit+i)/8u]>>(7u-(bit+i)%8u))&1u);
  if(old!=0x14u)return std::vector<std::uint8_t>{};
  for(unsigned i=0;i<8u;++i){const auto m=static_cast<std::uint8_t>(0x80u>>((bit+i)%8u));auto& b=result[(bit+i)/8u];b=(target&(0x80u>>i))?static_cast<std::uint8_t>(b|m):static_cast<std::uint8_t>(b&~m);}
  if(role4)result[payload+frame+3u+4u]^=1u;
  dwgBuffer crc(result.data()+payload,payloadSize);const auto updated=crc.crc8(0xc0c1u,frame,crcAt);
  result[payload+crcAt]=static_cast<std::uint8_t>(updated);result[payload+crcAt+1u]=static_cast<std::uint8_t>(updated>>8u);
  auto h=header;const auto dataCrc=dwgUtil::checksum18(0,result.data()+payload,payloadSize);
  widePut32(h.data()+28u,dataCrc);widePut32(h.data()+24u,0u);widePut32(h.data()+24u,dwgUtil::checksum18(dataCrc,h.data(),h.size()));
  for(unsigned i=0;i<32u;i+=4u)widePut32(result.data()+page+i,wideRead32(h.data()+i)^mask);
  return result;
 };
 const auto wrongKind=change(0x12u,false), missing=change(0x7eu,false),otherRole=change(0x14u,true);
 if(wrongKind.empty() || missing.empty() || otherRole.empty())return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
 if(keep) {
  std::error_code error;std::filesystem::create_directories(*keep,error);if(error)return false;
  for(const auto& item:{std::make_pair("original.dwg",static_cast<const std::vector<std::uint8_t>*>(&good)),std::make_pair("wrong-kind.dwg",&wrongKind),
                       std::make_pair("missing.dwg",&missing),std::make_pair("other-role.dwg",&otherRole)}) {
   std::ofstream file(*keep/item.first,std::ios::binary|std::ios::trunc);
   file.write(reinterpret_cast<const char*>(item.second->data()),static_cast<std::streamsize>(item.second->size()));
   if(!file)return false;
  }
 }
 for(bool ext:{false,true}) {
  dwgRW reader("unused.dwg");
  for(unsigned n:{1u,0u,2u,0u,3u}) {
   const auto& bytes=n==0u?good:n==1u?wrongKind:n==2u?missing:otherRole;
   EedAliasSink sink;if(!reader.readBuffer(bytes.data(),bytes.size(),&sink,ext)
     || sink.selected!=1u || sink.following!=1u || sink.rawCount || sink.frames!=1u || sink.payload!="PROBE")return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
   if(sink.app!=(n==1u?"ACAD_12":n==2u?"ACAD_7E":"ACAD"))return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
   unsigned found=0;for(const auto& row:reader.getIntegrityDiagnostics())if(row.kind==DwgIntegrityCheckKind::LineEedAppIdReference){
    if(row.severity!=DwgIntegritySeverity::Error || !row.hasLogicalHandle || row.logicalHandle!=0x32u
       || !row.hasExpected || row.expected!=(n==1u?0x12u:0x7eu))return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
    ++found;}
   if(found!=((n==1u || n==2u)?1u:0u))return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
  }
  // A corrupted frame must not publish the selected LINE; corrected same-reader retry succeeds.
  auto badCrc=good;badCrc[payload+frame+3u+5u]^=1u;EedAliasSink corrupt;
  (void)reader.readBuffer(badCrc.data(),badCrc.size(),&corrupt,ext);if(corrupt.selected)return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
  EedAliasSink retry;if(!reader.readBuffer(good.data(),good.size(),&retry,ext) || retry.selected!=1u || retry.app!="ACAD")return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
 }
 // Allocation failures in the optional replay must be accounted for, then
 // the same observer can issue the missing-reference diagnostic on retry.
 {dwgBuffer sourceBad(wrongKind.data()+payload,payloadSize);DwgObjectFrame badFrame;
  if(!badFrame.readAt(sourceBad,DRW::AC1024,frame))return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
  Reader observer(DRW::AC1024);const objHandle object(19u,0x32u,frame);
  failAfter=0;observer.diagnoseSingleLineEedAppId(badFrame,object,DwgIntegrityAddressSpace::DecodedBuffer);failAfter=-1;
  if(observer.m_integrityDiagnosticsDropped!=1u || !observer.m_integrityDiagnostics.empty())return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
  observer.diagnoseSingleLineEedAppId(badFrame,object,DwgIntegrityAddressSpace::DecodedBuffer);
  if(observer.m_integrityDiagnostics.size()!=1u || observer.m_integrityDiagnostics.front().kind!=DwgIntegrityCheckKind::LineEedAppIdReference || observer.m_integrityDiagnostics.front().logicalHandle!=0x32u || observer.m_integrityDiagnostics.front().expected!=0x12u)return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
 }
 const auto output=path.string()+".dxf";struct Cleanup {std::string path;~Cleanup(){std::error_code ec;std::filesystem::remove(path,ec);}} cleanup{output};
 const auto put=[&](const auto& bytes){std::ofstream out(path,std::ios::binary|std::ios::trunc);out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));return static_cast<bool>(out);};
 for(auto policy:{dx_dwgReadCompletenessPolicy::RequireComplete,dx_dwgReadCompletenessPolicy::AllowPartial})
  for(bool binary:{false,true})for(const auto* bytes:{&wrongKind,&missing}) {
   dx_iface adapter;dx_data bad;{std::ofstream prior(output,std::ios::binary|std::ios::trunc);prior<<"SENTINEL";}
   if(!put(*bytes) || !adapter.fileImport(path.string(),&bad,false))return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
   const auto& rows=bad.dwgReadOutcome.observations.integrity;bool found=false;
   for(std::size_t i=0;i<rows.retained;++i)if(rows.rows[i].kind==DwgIntegrityCheckKind::LineEedAppIdReference)found=true;
   if(!found || adapter.fileExport(output,DRW::AC1024,binary,&bad,false,true,dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,dx_dxfProxyGraphicsPolicy::Compatible,policy))return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
   {std::ifstream prior(output,std::ios::binary);if(std::string(std::istreambuf_iterator<char>(prior),{})!="SENTINEL")return (std::cerr << "EED failed line " << __LINE__ << "\n",false);}
   dx_data corrected;if(!put(good) || !adapter.fileImport(path.string(),&corrected,false))return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
   const auto& validRows=corrected.dwgReadOutcome.observations.integrity;
   for(std::size_t i=0;i<validRows.retained;++i)if(validRows.rows[i].kind==DwgIntegrityCheckKind::LineEedAppIdReference)return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
   if(!adapter.fileExport(output,DRW::AC1024,binary,&corrected,false,true,dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,dx_dxfProxyGraphicsPolicy::Compatible,policy))return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
   dx_iface verifier;dx_data decoded;if(!verifier.fileImport(output,&decoded,false) || !decoded.mBlock)return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
   unsigned matches=0;for(auto* entity:decoded.mBlock->ent){const auto* line=dynamic_cast<const DRW_Line*>(entity);
    if(line && !line->extData.empty() && line->extData[0] && line->extData[0]->c_str() && std::string(line->extData[0]->c_str())=="ACAD" && line->extData.size()>1u && line->extData[1] && line->extData[1]->c_str() && std::string(line->extData[1]->c_str())=="PROBE")++matches;}
   if(matches!=1u)return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
   if(keep) {
    const std::string name=std::string(policy==dx_dwgReadCompletenessPolicy::RequireComplete?"strict-":"partial-")
      +(binary?"binary-":"ascii-")+(bytes==&wrongKind?"wrong-kind":"missing")+"-corrected.dxf";
    std::error_code error;std::filesystem::copy_file(output,*keep/name,std::filesystem::copy_options::overwrite_existing,error);
    if(error)return false;
   }
  }
 const auto hasSelectedPayload=[](const dx_data& data,const char* expectedApp) {
  if(!data.mBlock)return false;
  for(const auto* entity:data.mBlock->ent) {
   const auto* line=dynamic_cast<const DRW_Line*>(entity);
   if(line && line->handle==0x32u && line->extData.size()>1u && line->extData[0] && line->extData[1]
      && line->extData[0]->c_str() && line->extData[1]->c_str()
      && std::string(line->extData[0]->c_str())==expectedApp && std::string(line->extData[1]->c_str())=="PROBE")return true;
  }
  return false;
 };
 // Locate an actual allocation failure in the replay during a public read.
 // Earlier unrelated failures do not qualify: both callbacks must survive,
 // the expected APPID row must be absent, and dropped evidence must be set.
 int replayFailure=-1;
 for(int index=0;index<768 && replayFailure<0;++index) {
  if(!put(wrongKind))return false;
  EedAllocationAdapter adapter(index);dx_data data;bool imported=false;
  try {imported=adapter.fileImport(path.string(),&data,false);} catch(...) {failAfter=-1;continue;}
  failAfter=-1;
  if(!imported || adapter.selected!=1u || adapter.following!=1u || !hasSelectedPayload(data,"ACAD_12"))continue;
  const auto& rows=data.dwgReadOutcome.observations.integrity;bool found=false;
  for(std::size_t i=0;i<rows.retained;++i)if(rows.rows[i].kind==DwgIntegrityCheckKind::LineEedAppIdReference)found=true;
  if(!found && rows.reportedUpstreamDropped>0u)replayFailure=index;
 }
 if(replayFailure<0)return false;
 for(auto policy:{dx_dwgReadCompletenessPolicy::RequireComplete,dx_dwgReadCompletenessPolicy::AllowPartial})
  for(bool binary:{false,true}) {
   if(!put(wrongKind))return false;
   EedAllocationAdapter adapter(replayFailure);dx_data data;bool imported=false;
   try {imported=adapter.fileImport(path.string(),&data,false);} catch(...) {failAfter=-1;return false;}
   failAfter=-1;
   if(!imported || adapter.selected!=1u || adapter.following!=1u || !hasSelectedPayload(data,"ACAD_12") || !data.dwgReadOutcome.observations.integrity.reportedUpstreamDropped)return false;
   const auto& rows=data.dwgReadOutcome.observations.integrity;
   for(std::size_t i=0;i<rows.retained;++i)if(rows.rows[i].kind==DwgIntegrityCheckKind::LineEedAppIdReference)return false;
   {std::ofstream prior(output,std::ios::binary|std::ios::trunc);prior<<"SENTINEL";}
   if(adapter.fileExport(output,DRW::AC1024,binary,&data,false,true,dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,dx_dxfProxyGraphicsPolicy::Compatible,policy))return false;
   {std::ifstream prior(output,std::ios::binary);if(std::string(std::istreambuf_iterator<char>(prior),{})!="SENTINEL")return false;}
   dx_data corrected;if(!put(good) || !adapter.fileImport(path.string(),&corrected,false))return false;
   if(!adapter.fileExport(output,DRW::AC1024,binary,&corrected,false,true,dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,dx_dxfProxyGraphicsPolicy::Compatible,policy))return false;
  }
 // Produce 17 real malformed LINE rows so the bounded 16-row public
 // observation omits the selected seventeenth diagnostic.
 {dwgRW manyWriter(path.string().c_str());EedAliasAuthor many(manyWriter,false,17u);
  if(!manyWriter.write(&many,DRW::AC1024,true))return false;
  std::vector<std::uint8_t> bytes;{std::ifstream in(path,std::ios::binary);bytes.assign(std::istreambuf_iterator<char>(in),{});}
  if(bytes.size()<payload+payloadSize)return false;std::size_t next=frame;
  for(unsigned n=0;n<17u;++n) {
   dwgBuffer cursor(bytes.data()+payload,payloadSize);DwgObjectFrame current;
   if(!current.readAt(cursor,DRW::AC1024,next))return false;
   const auto end=cursor.getPosition()-2u,body=end-current.body().size();dwgBuffer bodyCursor(current.body().data(),current.body().size());
   if(bodyCursor.getObjType(DRW::AC1024)!=19u || bodyCursor.getHandle().ref64!=0x32u+n || bodyCursor.getBitShort()!=13u)return false;
   const auto bit=(payload+body)*8u+bodyCursor.getPosition()*8u+bodyCursor.getBitPos()+8u;
   if(bodyCursor.getHandle().ref64!=0x14u)return false;
   for(unsigned i=0;i<8u;++i){const auto m=static_cast<std::uint8_t>(0x80u>>((bit+i)%8u));auto& b=bytes[(bit+i)/8u];b=(0x12u&(0x80u>>i))?static_cast<std::uint8_t>(b|m):static_cast<std::uint8_t>(b&~m);}
   dwgBuffer changed(bytes.data()+payload,payloadSize);const auto crc=changed.crc8(0xc0c1u,next,end);
   bytes[payload+end]=static_cast<std::uint8_t>(crc);bytes[payload+end+1u]=static_cast<std::uint8_t>(crc>>8u);next=end+2u;
  }
  auto h=header;const auto dataCrc=dwgUtil::checksum18(0,bytes.data()+payload,payloadSize);widePut32(h.data()+28u,dataCrc);widePut32(h.data()+24u,0u);widePut32(h.data()+24u,dwgUtil::checksum18(dataCrc,h.data(),h.size()));
  for(unsigned i=0;i<32u;i+=4u)widePut32(bytes.data()+page+i,wideRead32(h.data()+i)^mask);
  {dwgRW witness("");EedAliasSink sink;if(!witness.readBuffer(bytes.data(),bytes.size(),&sink,false))return false;
   unsigned count=0;bool target=false;for(const auto& row:witness.getIntegrityDiagnostics())
    if(row.kind==DwgIntegrityCheckKind::LineEedAppIdReference){++count;if(row.logicalHandle==0x42u)target=true;}
   if(count!=17u || !target || witness.getIntegrityDiagnosticsDropped()!=0u)return false;}
  for(auto policy:{dx_dwgReadCompletenessPolicy::RequireComplete,dx_dwgReadCompletenessPolicy::AllowPartial})for(bool binary:{false,true}) {
   if(!put(bytes))return false;dx_iface adapter;dx_data data;if(!adapter.fileImport(path.string(),&data,false))return false;
   const auto& rows=data.dwgReadOutcome.observations.integrity;
   if(rows.retained!=DwgReadObservationMaxRows || rows.extractionOmitted==0u)return false;
   for(std::size_t i=0;i<rows.retained;++i)if(rows.rows[i].kind==DwgIntegrityCheckKind::LineEedAppIdReference && rows.rows[i].logicalHandle==0x42u)return false;
   if(!data.mBlock)return false;unsigned lines=0;for(auto* entity:data.mBlock->ent)if(dynamic_cast<DRW_Line*>(entity))++lines;if(lines!=18u)return false;
   {std::ofstream prior(output,std::ios::binary|std::ios::trunc);prior<<"SENTINEL";}
   if(adapter.fileExport(output,DRW::AC1024,binary,&data,false,true,dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,dx_dxfProxyGraphicsPolicy::Compatible,policy))return false;
   {std::ifstream prior(output,std::ios::binary);if(std::string(std::istreambuf_iterator<char>(prior),{})!="SENTINEL")return false;}
   // Injected policy control derived from the real projection: make retained
   // rows benign and balance its counts, leaving omission as the sole reason.
   auto& projected=data.dwgReadOutcome.observations.integrity;
   for(std::size_t i=0;i<projected.retained;++i){projected.rows[i].kind=DwgIntegrityCheckKind::PageRange;projected.rows[i].severity=DwgIntegritySeverity::Warning;}
   projected.sourceRecorded=projected.retained;
   if(!projected.extractionOmitted || projected.reportedUpstreamDropped || projected.aggregateSaturated)return false;
   if(adapter.fileExport(output,DRW::AC1024,binary,&data,false,true,dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,dx_dxfProxyGraphicsPolicy::Compatible,policy))return false;
   {std::ifstream prior(output,std::ios::binary);if(std::string(std::istreambuf_iterator<char>(prior),{})!="SENTINEL")return false;}
   projected.extractionOmitted=0u;
   if(!adapter.fileExport(output,DRW::AC1024,binary,&data,false,true,dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,dx_dxfProxyGraphicsPolicy::Compatible,policy))return false;
   dx_data corrected;if(!put(good) || !adapter.fileImport(path.string(),&corrected,false))return false;
   if(!adapter.fileExport(output,DRW::AC1024,binary,&corrected,false,true,dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,dx_dxfProxyGraphicsPolicy::Compatible,policy))return false;
  }
 }
 // Multiple physical EED chunks are explicitly outside this observer.
 {dwgRW multiWriter(path.string().c_str());EedAliasAuthor multi(multiWriter,true);
  if(!multiWriter.write(&multi,DRW::AC1024,true))return (std::cerr << "EED failed line " << __LINE__ << "\n",false);
  std::vector<std::uint8_t> multiGood;{std::ifstream in(path,std::ios::binary);multiGood.assign(std::istreambuf_iterator<char>(in),{});}
  if(multiGood.size()<payload+payloadSize)return false;
  dwgBuffer multiInput(multiGood.data()+payload,payloadSize);DwgObjectFrame multiFrame;
  if(!multiFrame.readAt(multiInput,DRW::AC1024,frame))return false;
  const auto multiCrc=multiInput.getPosition()-2u,multiBody=multiCrc-multiFrame.body().size();
  auto multiBad=multiGood;const auto bit=(payload+multiBody+5u)*8u+4u;
  unsigned previous=0;for(unsigned i=0;i<8u;++i)previous=(previous<<1u)|((multiBad[(bit+i)/8u]>>(7u-(bit+i)%8u))&1u);
  if(previous!=0x14u)return false;
  for(unsigned i=0;i<8u;++i){const auto m=static_cast<std::uint8_t>(0x80u>>((bit+i)%8u));auto& b=multiBad[(bit+i)/8u];b=(0x12u&(0x80u>>i))?static_cast<std::uint8_t>(b|m):static_cast<std::uint8_t>(b&~m);}
  dwgBuffer crc(multiBad.data()+payload,payloadSize);const auto updated=crc.crc8(0xc0c1u,frame,multiCrc);
  multiBad[payload+multiCrc]=static_cast<std::uint8_t>(updated);multiBad[payload+multiCrc+1u]=static_cast<std::uint8_t>(updated>>8u);
  auto h=header;const auto dataCrc=dwgUtil::checksum18(0,multiBad.data()+payload,payloadSize);widePut32(h.data()+28u,dataCrc);widePut32(h.data()+24u,0u);widePut32(h.data()+24u,dwgUtil::checksum18(dataCrc,h.data(),h.size()));
  for(unsigned i=0;i<32u;i+=4u)widePut32(multiBad.data()+page+i,wideRead32(h.data()+i)^mask);
  for(bool ext:{false,true}){dwgRW reader("unused.dwg");for(bool bad:{false,true}){EedAliasSink sink;const auto& bytes=bad?multiBad:multiGood;
   if(!reader.readBuffer(bytes.data(),bytes.size(),&sink,ext) || sink.selected!=1u || sink.app!=(bad?"ACAD_12":"ACAD") || sink.payload!="PROBE")return false;
   for(const auto& row:reader.getIntegrityDiagnostics())if(row.kind==DwgIntegrityCheckKind::LineEedAppIdReference)return false;}}}
 return true;
}
}

namespace {
class ProducerEedSink final : public LC3CompatCheck {
public:
 ProducerEedSink(dwgRW& value,unsigned selected):reader(value),mutation(selected){}
 void addLayer(const DRW_Layer&) override {if(!attempted){attempted=true;prepared=DwgReadObservationTestAccess::prepareProducerEed(reader,mutation);}}
 void addLine(const DRW_Line& line) override {
  if(line.handle==0x30u){++selected;if(!line.extData.empty() && line.extData[0] && line.extData[0]->c_str())app=line.extData[0]->c_str();if(line.extData.size()>1u && line.extData[1] && line.extData[1]->c_str())payload=line.extData[1]->c_str();}
  if(line.handle==0x31u)++following;
 }
 void addUnsupportedObject(const DRW_UnsupportedObject& raw) override {if(raw.m_handle==0x30u)++rawCount;}
 void addDwgFramePublication(const DRW_DwgFramePublication& p) override {if(p.m_handle==0x30u)++frames;}
 dwgRW& reader;unsigned mutation;bool attempted=false,prepared=false;unsigned selected=0,following=0,rawCount=0,frames=0;std::string app,payload;
};
bool producerEedControls(const char* path) {
 std::ifstream file(path,std::ios::binary);std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(file)),{});
 if(!file || data.empty())return false;dwgRW reader("");
 for(bool ext:{false,true})for(unsigned mode:{0u,1u,0u,2u,0u}) {
  ProducerEedSink sink(reader,mode);
  if(!reader.readBuffer(data.data(),data.size(),&sink,ext) || !sink.prepared
     || sink.selected!=1u || sink.following!=1u || sink.rawCount || sink.frames!=1u || sink.payload!="PROBE")return false;
  if(sink.app!=(mode==1u?"ACAD_27":mode==2u?"ACAD_7E":"CUSTOMAPP"))return false;
  unsigned count=0;for(const auto& row:reader.getIntegrityDiagnostics())if(row.kind==DwgIntegrityCheckKind::LineEedAppIdReference){
   if(!row.hasLogicalHandle || row.logicalHandle!=0x30u || !row.hasExpected || row.expected!=(mode==1u?0x27u:0x7eu))return false;
   ++count;}
  if(count!=(mode?1u:0u))return false;
 }
 return true;
}
}

namespace {
class ProducerTextSink final : public LC3CompatCheck {
public:
 void addText(const DRW_Text& text) override {
  if (text.handle==0x20b5u) { ++selected; valid=text.text=="Scale" && text.style=="Roman"; }
 }
 void addUnsupportedObject(const DRW_UnsupportedObject& object) override {
  if (object.m_handle==0x20b5u) ++raw;
 }
 void addDwgFramePublication(const DRW_DwgFramePublication& publication) override {
  if (publication.m_handle==0x20b5u) ++frames;
 }
 unsigned selected=0,raw=0,frames=0; bool valid=false;
};
bool producerTextPositive(const char* path) {
 for (bool ext : {false,true}) {
  dwgRW reader(path); ProducerTextSink sink;
  if (!reader.read(&sink,ext) || sink.selected!=1u || !sink.valid || sink.raw!=0u || sink.frames!=1u) return false;
  for (const auto& row : reader.getIntegrityDiagnostics())
   if (row.kind==DwgIntegrityCheckKind::TextStyleReference && row.hasLogicalHandle && row.logicalHandle==0x20b5u) return false;
 }
 return true;
}
}

namespace {
class R12LineAuthor final : public LC3CompatCheck {
public:
 explicit R12LineAuthor(dxfRW& writer):output(writer) {line.basePoint={1.,2.,0.};line.secPoint={3.,4.,0.};line.lineType="BYBLOCK";}
 void writeEntities() override {written=output.writeLine(&line);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;DRW_Line line;bool written=false;
};
class R12CircleAuthor final : public LC3CompatCheck {
public:
 explicit R12CircleAuthor(dxfRW& writer):output(writer) {circle.radious=1.;circle.ltypeScale=2.5;circle.visible=false;}
 void writeEntities() override {written=output.writeCircle(&circle);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;DRW_Circle circle;bool written=false;
};
class R12CustomLine final : public DRW_Line {};
class R12CustomLineAuthor final : public LC3CompatCheck {
public:
 explicit R12CustomLineAuthor(dxfRW& writer):output(writer) {line.basePoint={1.,2.,0.};line.secPoint={3.,4.,0.};line.lineType="BYBLOCK";line.ltypeScale=2.5;line.visible=false;}
 void writeEntities() override {written=output.writeLine(&line);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;R12CustomLine line;bool written=false;
};
class R12TraceAuthor final : public LC3CompatCheck {
public:
 explicit R12TraceAuthor(dxfRW& writer):output(writer) {
  trace.secPoint={1.,0.,0.};trace.thirdPoint={1.,1.,0.};trace.fourPoint={0.,1.,0.};
  trace.ltypeScale=2.5;trace.visible=false;
 }
 void writeEntities() override {written=output.writeTrace(&trace);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;DRW_Trace trace;bool written=false;
};
class R12LineReader final : public LC3CompatCheck {
public:
 void addLine(const DRW_Line& value) override {++count;scale=value.ltypeScale;visible=value.visible;lineType=value.lineType;start=value.basePoint;end=value.secPoint;}
 unsigned count=0;double scale=0.;bool visible=false;std::string lineType;DRW_Coord start,end;
};
bool r12LineLossControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return (std::cerr << "R12 failed line " << __LINE__ << "\n",false);
 const auto path=directory/"line.dxf";const auto source=directory/"source.dxf";
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code ec;std::filesystem::remove_all(root,ec);}}} cleanup{directory,keep};
 const auto seed=[&] {std::ofstream file(path,std::ios::binary|std::ios::trunc);file<<"SENTINEL";return static_cast<bool>(file);};
 const auto preserved=[&] {std::ifstream file(path,std::ios::binary);return std::string(std::istreambuf_iterator<char>(file),{})=="SENTINEL";};
 const auto check=[&](const std::filesystem::path& file,double scale,bool visible) {
  dxfRW reader(file.string().c_str());R12LineReader sink;
  return reader.read(&sink,false) && sink.count==1u && sink.scale==scale && sink.visible==visible && sink.lineType=="BYBLOCK"
      && sink.start.x==1. && sink.start.y==2. && sink.start.z==0.
      && sink.end.x==3. && sink.end.y==4. && sink.end.z==0.;
 };
 const auto copy=[&](const std::filesystem::path& file,const std::string& name) {
  if(!keep)return true;std::error_code ec;std::filesystem::copy_file(file,directory/name,std::filesystem::copy_options::overwrite_existing,ec);return !ec;
 };
 for(bool binary:{false,true}) {
  dxfRW writer(path.string().c_str());R12LineAuthor author(writer);
  for(unsigned mode=1u;mode<=3u;++mode) {
   author.line.ltypeScale=(mode&1u)?2.5:1.;author.line.visible=(mode&2u)==0u;author.written=false;
   if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved())return (std::cerr << "R12 failed line " << __LINE__ << "\n",false);
   author.line.ltypeScale=1.;author.line.visible=true;author.written=false;
   if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(path,1.,true))return (std::cerr << "R12 failed line " << __LINE__ << "\n",false);
   if(!copy(path,std::string(binary?"binary":"ascii")+"-direct-corrected-"+std::to_string(mode)+".dxf"))return (std::cerr << "R12 failed line " << __LINE__ << "\n",false);
  }
  // Both fields remain representable and readable on R14 and R2000.
  for(auto version:{DRW::AC1014,DRW::AC1015})for(unsigned mode=1u;mode<=3u;++mode) {
   const double scale=(mode&1u)?2.5:1.;const bool visible=(mode&2u)==0u;
   author.line.ltypeScale=scale;author.line.visible=visible;author.written=false;
   if(!writer.write(&author,version,binary) || !author.written || !check(path,scale,visible))return (std::cerr << "R12 failed line " << __LINE__ << "\n",false);
   if(!copy(path,std::string(binary?"binary":"ascii")+(version==DRW::AC1014?"-r14":"-r2000")+"-direct-"+std::to_string(mode)+".dxf"))return (std::cerr << "R12 failed line " << __LINE__ << "\n",false);
  }
  // A default CIRCLE remains writable under the separate CIRCLE policy.
  dxfRW circleWriter(path.string().c_str());R12CircleAuthor circle(circleWriter);
  circle.circle.ltypeScale=1.;circle.circle.visible=true;
  if(!circleWriter.write(&circle,DRW::AC1009,binary) || !circle.written)return (std::cerr << "R12 failed line " << __LINE__ << "\n",false);
  dxfRW customWriter(path.string().c_str());R12CustomLineAuthor custom(customWriter);
  if(!seed() || customWriter.write(&custom,DRW::AC1009,binary) || custom.written || !preserved())return false;
  custom.line.ltypeScale=1.;custom.line.visible=true;custom.written=false;
  if(!customWriter.write(&custom,DRW::AC1009,binary) || !custom.written || !check(path,1.,true))return false;
  dxfRW traceWriter(path.string().c_str());R12TraceAuthor trace(traceWriter);
  if(!traceWriter.write(&trace,DRW::AC1009,binary) || !trace.written)return false;
 }
 {
  // A minimal AC1015 source isolates LINE fields from unrelated OBJECTS gates.
  std::ofstream file(source,std::ios::binary|std::ios::trunc);
  file << "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n"
          "0\nSECTION\n2\nENTITIES\n0\nLINE\n100\nAcDbEntity\n8\n0\n6\nBYBLOCK\n"
          "48\n2.5\n60\n1\n100\nAcDbLine\n10\n1.0\n20\n2.0\n30\n0.0\n"
          "11\n3.0\n21\n4.0\n31\n0.0\n0\nENDSEC\n0\nEOF\n";
  if(!file)return false;file.close();if(!check(source,2.5,false))return false;
 }
 for(bool binary:{false,true})for(unsigned mode=1u;mode<=3u;++mode) {
  dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock)return (std::cerr << "R12 failed line " << __LINE__ << "\n",false);
  DRW_Line* selected=nullptr;for(auto* ent:data.mBlock->ent)if(auto* line=dynamic_cast<DRW_Line*>(ent)) {if(selected)return (std::cerr << "R12 failed line " << __LINE__ << "\n",false);selected=line;}
  if(!selected)return (std::cerr << "R12 failed line " << __LINE__ << "\n",false);selected->ltypeScale=(mode&1u)?2.5:1.;selected->visible=(mode&2u)==0u;
  if(!seed() || adapter.fileExport(path.string(),DRW::AC1009,binary,&data,false) || !preserved())return (std::cerr << "R12 failed line " << __LINE__ << "\n",false);
  selected->ltypeScale=1.;selected->visible=true;
  if(!adapter.fileExport(path.string(),DRW::AC1009,binary,&data,false) || !check(path,1.,true))return (std::cerr << "R12 failed line " << __LINE__ << "\n",false);
  if(!copy(path,std::string(binary?"binary":"ascii")+"-adapter-corrected-"+std::to_string(mode)+".dxf"))return (std::cerr << "R12 failed line " << __LINE__ << "\n",false);
 }
 return true;
}
}

namespace {
class InfiniteGeometryReader final : public LC3CompatCheck {
public:
 void addRay(const DRW_Ray& value) override { verify(value,"RAY"); }
 void addXline(const DRW_Xline& value) override { verify(value,"XLINE"); }
 void addLine(const DRW_Line& value) override {
  ++count; kind="LINE"; valid=value.basePoint.x==1. && value.basePoint.y==2.
   && value.secPoint.x==4. && value.secPoint.y==6. && value.basePoint.z==0. && value.secPoint.z==0.;
 }
 void verify(const DRW_Line& value,const char* type) {
  ++count; kind=type; valid=value.basePoint.x==1. && value.basePoint.y==2.
   && value.basePoint.z==0. && value.secPoint.z==0.
   && std::fabs(value.secPoint.x-0.6)<1e-12 && std::fabs(value.secPoint.y-0.8)<1e-12;
 }
 unsigned count=0;std::string kind;bool valid=false;
};
bool r12InfiniteLossControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code ec;std::filesystem::remove_all(root,ec);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf";
 const auto check=[&](const char* kind) {
  dxfRW reader(output.string().c_str());InfiniteGeometryReader sink;
  return reader.read(&sink,false) && sink.count==1u && sink.kind==kind && sink.valid;
 };
 for(const std::string kind:{"RAY","XLINE"}) {
  const auto source=directory/(kind+"-source.dxf");
  {std::ofstream file(source,std::ios::binary|std::ios::trunc);
   file << "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n"
           "0\nSECTION\n2\nENTITIES\n0\n" << kind << "\n100\nAcDbEntity\n8\n0\n100\nAcDb"
        << (kind=="RAY"?"Ray":"Xline") << "\n10\n1\n20\n2\n30\n0\n11\n0.6\n21\n0.8\n31\n0\n0\nENDSEC\n0\nEOF\n";
   if(!file)return false;}
  for(bool binary:{false,true}) {
   dx_iface adapter;dx_data data;
   if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
   {std::ofstream file(output,std::ios::binary|std::ios::trunc);file<<"SENTINEL";if(!file)return false;}
   if(adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false))return false;
   {std::ifstream file(output,std::ios::binary);if(std::string(std::istreambuf_iterator<char>(file),{})!="SENTINEL")return false;}
   // The same adapter now retries with the unsupported source removed and an
   // explicitly authored finite LINE, rather than approximating it silently.
   auto it=data.mBlock->ent.begin();delete *it;
   auto* line=new DRW_Line();line->basePoint={1.,2.,0.};line->secPoint={4.,6.,0.};*it=line;
   if(!adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !check("LINE"))return false;
   if(keep) {std::error_code ec;std::filesystem::copy_file(output,directory/(kind+(binary?"-binary":"-ascii")+"-corrected.dxf"),std::filesystem::copy_options::overwrite_existing,ec);if(ec)return false;}
   dx_iface modernAdapter;dx_data modernData;
   if(!modernAdapter.fileImport(source.string(),&modernData,false))return false;
   for(auto version:{DRW::AC1014,DRW::AC1015}) {
    if(!modernAdapter.fileExport(output.string(),version,binary,&modernData,false) || !check(kind.c_str()))return false;
    if(keep) {std::error_code ec;std::filesystem::copy_file(output,directory/(kind+(binary?"-binary-":"-ascii-")+(version==DRW::AC1014?"r14":"r2000")+".dxf"),std::filesystem::copy_options::overwrite_existing,ec);if(ec)return false;}
   }
  }
 }
 return true;
}
}


namespace {
class CircleColorReader final : public LC3CompatCheck {
public:
 void addCircle(const DRW_Circle& circle) override {
  ++count; color=circle.color; rgb=circle.color24;
  geometry=circle.basePoint.x==1. && circle.basePoint.y==2.
   && circle.basePoint.z==3. && circle.radious==4.;
 }
 unsigned count=0;int color=-1;int rgb=-2;bool geometry=false;
};
bool circleColorControls(const std::filesystem::path& directory,bool keep) {
 std::error_code ec;std::filesystem::create_directories(directory,ec);if(ec)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf";
 const auto check=[&](int rgb) {
  dxfRW reader(output.string().c_str());CircleColorReader sink;
  return reader.read(&sink,false) && sink.count==1u && sink.color==3 && sink.rgb==rgb && sink.geometry;
 };
 const auto copy=[&](const std::string& name) {
  if(!keep)return true;std::error_code e;
  std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;
 };
 for(const int rgb:{0,0x336699}) {
  const std::string label=rgb==0?"black":"rgb";
  const auto source=directory/(label+"-source.dxf");
  {std::ofstream file(source,std::ios::binary|std::ios::trunc);
   file << "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n0\nENDSEC\n"
           "0\nSECTION\n2\nENTITIES\n0\nCIRCLE\n100\nAcDbEntity\n8\n0\n62\n3\n420\n"
        << rgb << "\n100\nAcDbCircle\n10\n1\n20\n2\n30\n3\n40\n4\n0\nENDSEC\n0\nEOF\n";
   if(!file)return false;}
  for(bool binary:{false,true}) {
   const std::string prefix=label+(binary?"-binary-":"-ascii-");
   for(const auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    dx_iface adapter;dx_data data;
    if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
    auto* circle=dynamic_cast<DRW_Circle*>(data.mBlock->ent.front());
    if(!circle || circle->eType!=DRW::CIRCLE || circle->color!=3 || circle->color24!=rgb)return false;
    {std::ofstream file(output,std::ios::binary|std::ios::trunc);file<<"SENTINEL";if(!file)return false;}
    if(adapter.fileExport(output.string(),version,binary,&data,false))return false;
    {std::ifstream file(output,std::ios::binary);if(std::string(std::istreambuf_iterator<char>(file),{})!="SENTINEL")return false;}
    circle->color24=-1;
    if(!adapter.fileExport(output.string(),version,binary,&data,false) || !check(-1))return false;
    if(!copy(prefix+(version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000")+"-corrected.dxf"))return false;
   }
   // Modern output must retain both the explicit RGB (including black zero)
   // and the separately modeled ACI, with all selected geometry unchanged.
   for(const auto version:{DRW::AC1018,DRW::AC1024}) {
    dx_iface adapter;dx_data data;
    if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
    if(!adapter.fileExport(output.string(),version,binary,&data,false) || !check(rgb))return false;
    if(!copy(prefix+(version==DRW::AC1018?"r2004":"r2010")+".dxf"))return false;
   }
  }
 }
 return true;
}
}

namespace {
class PointTransparencyReader final : public LC3CompatCheck {
public:
 void addPoint(const DRW_Point& point) override {
  ++count; alpha=point.transparency;
  geometry=point.basePoint.x==1. && point.basePoint.y==2. && point.basePoint.z==3.;
 }
 unsigned count=0;int alpha=-2;bool geometry=false;
};
bool pointTransparencyControls(const std::filesystem::path& directory,bool keep) {
 std::error_code ec;std::filesystem::create_directories(directory,ec);if(ec)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf";
 const auto check=[&](int alpha) {
  dxfRW reader(output.string().c_str());PointTransparencyReader sink;
  return reader.read(&sink,false) && sink.count==1u && sink.alpha==alpha && sink.geometry;
 };
 const auto copy=[&](const std::string& name) {
  if(!keep)return true;std::error_code e;
  std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;
 };
 for(const int mode:{0,1,2,3,4}) {
  const std::string label=mode==0?"alpha0":mode==1?"alpha128":mode==2?"alpha255":mode==3?"byblock":"bylayer";
  const int dxfAlpha=mode==0?0x02000000:mode==1?0x02000080:mode==2?0x020000ff:mode==3?0x01000000:0;
  const int internal=mode<3?(0x03000000 | (dxfAlpha & 0xff)):dxfAlpha;
  const auto source=directory/(label+"-source.dxf");
  {std::ofstream file(source,std::ios::binary|std::ios::trunc);
   file << "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1024\n0\nENDSEC\n"
           "0\nSECTION\n2\nENTITIES\n0\nPOINT\n100\nAcDbEntity\n8\n0\n";
   if(mode!=4)file << "440\n" << dxfAlpha << "\n";
   file << "100\nAcDbPoint\n10\n1\n20\n2\n30\n3\n0\nENDSEC\n0\nEOF\n";
   if(!file)return false;}
  for(bool binary:{false,true}) {
   const std::string prefix=label+(binary?"-binary-":"-ascii-");
   for(const auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    dx_iface adapter;dx_data data;
    if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
    auto* point=dynamic_cast<DRW_Point*>(data.mBlock->ent.front());
    if(!point || point->eType!=DRW::POINT || point->transparency!=internal)return false;
    if(mode<3) {
     {std::ofstream file(output,std::ios::binary|std::ios::trunc);file<<"SENTINEL";if(!file)return false;}
     if(adapter.fileExport(output.string(),version,binary,&data,false))return false;
     {std::ifstream file(output,std::ios::binary);if(std::string(std::istreambuf_iterator<char>(file),{})!="SENTINEL")return false;}
     point->transparency=0;
    }
    // For ByBlock the historical old-version output omits the carrier; this
    // test preserves existing behavior without claiming its semantics.
    if(!adapter.fileExport(output.string(),version,binary,&data,false) || !check(0))return false;
    if(!copy(prefix+(version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000")+(mode<3?"-corrected.dxf":"-existing.dxf")))return false;
   }
   dx_iface adapter;dx_data data;
   if(!adapter.fileImport(source.string(),&data,false))return false;
   if(!adapter.fileExport(output.string(),DRW::AC1024,binary,&data,false) || !check(internal))return false;
   if(!copy(prefix+"r2010.dxf"))return false;
  }
 }
 return true;
}
}

namespace {
class FaceShadowReader final : public LC3CompatCheck {
public:
 void add3dFace(const DRW_3Dface& face) override {
  ++count; mode=static_cast<int>(face.shadow);
  geometry=face.basePoint.x==1. && face.basePoint.y==2. && face.basePoint.z==3.
   && face.secPoint.x==4. && face.secPoint.y==5. && face.secPoint.z==6.
   && face.thirdPoint.x==7. && face.thirdPoint.y==8. && face.thirdPoint.z==9.
   && face.fourPoint.x==10. && face.fourPoint.y==11. && face.fourPoint.z==12.
   && face.invisibleflag==5;
 }
 unsigned count=0;int mode=-1;bool geometry=false;
};
bool faceShadowControls(const std::filesystem::path& directory,bool keep) {
 std::error_code ec;std::filesystem::create_directories(directory,ec);if(ec)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf";
 const auto check=[&](int mode) {dxfRW reader(output.string().c_str());FaceShadowReader sink;
  return reader.read(&sink,false) && sink.count==1u && sink.mode==mode && sink.geometry;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;
  std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 for(int mode:{0,1,2,3}) {
  const auto source=directory/("mode"+std::to_string(mode)+"-source.dxf");
  {std::ofstream file(source,std::ios::binary|std::ios::trunc);
   file << "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1021\n0\nENDSEC\n"
           "0\nSECTION\n2\nENTITIES\n0\n3DFACE\n100\nAcDbEntity\n8\n0\n";
   if(mode!=0)file << "284\n" << mode << "\n";
   file << "100\nAcDbFace\n10\n1\n20\n2\n30\n3\n11\n4\n21\n5\n31\n6\n"
           "12\n7\n22\n8\n32\n9\n13\n10\n23\n11\n33\n12\n70\n5\n0\nENDSEC\n0\nEOF\n";
   if(!file)return false;}
  for(bool binary:{false,true}) {
   const std::string prefix="mode"+std::to_string(mode)+(binary?"-binary-":"-ascii-");
   for(const auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015,DRW::AC1018}) {
    dx_iface adapter;dx_data data;
    if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
    auto* face=dynamic_cast<DRW_3Dface*>(data.mBlock->ent.front());
    if(!face || face->eType!=DRW::E3DFACE || static_cast<int>(face->shadow)!=mode)return false;
    if(mode!=0) {
     {std::ofstream file(output,std::ios::binary|std::ios::trunc);file<<"SENTINEL";if(!file)return false;}
     if(adapter.fileExport(output.string(),version,binary,&data,false))return false;
     {std::ifstream file(output,std::ios::binary);if(std::string(std::istreambuf_iterator<char>(file),{})!="SENTINEL")return false;}
     face->shadow=DRW::CastAndReceieveShadows;
    }
    if(!adapter.fileExport(output.string(),version,binary,&data,false) || !check(0))return false;
    const char* revision=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":version==DRW::AC1015?"r2000":"r2004";
    if(!copy(prefix+revision+(mode?"-corrected.dxf":"-default.dxf")))return false;
   }
   dx_iface adapter;dx_data data;
   if(!adapter.fileImport(source.string(),&data,false))return false;
   if(!adapter.fileExport(output.string(),DRW::AC1021,binary,&data,false) || !check(mode))return false;
   if(!copy(prefix+"r2007.dxf"))return false;
  }
 }
 return true;
}
}

namespace {
class WeightPolyline final : public DRW_LWPolyline {};
class WeightPolylineAuthor final : public LC3CompatCheck {
public:
 explicit WeightPolylineAuthor(dxfRW& writer, bool derived):output(writer), useDerived(derived) {
  for(auto* p : {&plain, static_cast<DRW_LWPolyline*>(&custom)}) {
   auto a=p->addVertex(); a->x=1.; a->y=2.;
   auto b=p->addVertex(); b->x=3.; b->y=4.;
  }
 }
 DRW_LWPolyline* selected() { DRW_Entity* base=useDerived ? static_cast<DRW_Entity*>(&custom) : &plain; return dynamic_cast<DRW_LWPolyline*>(base); }
 void writeEntities() override { written=output.writeLWPolyline(selected()); }
 bool finalizeDxfWrite() override { return written; }
 dxfRW& output; bool useDerived; DRW_LWPolyline plain; WeightPolyline custom; bool written=false;
};
class WeightPolylineReader final : public LC3CompatCheck {
public:
 void addLWPolyline(const DRW_LWPolyline& value) override {
  ++count; weight=DRW_LW_Conv::lineWidth2dxfInt(value.lWeight);
  geometry=value.vertlist.size()==2u && value.vertlist[0] && value.vertlist[1]
      && value.vertlist[0]->x==1. && value.vertlist[0]->y==2.
      && value.vertlist[1]->x==3. && value.vertlist[1]->y==4.;
 }
 unsigned count=0; int weight=0; bool geometry=false;
};
bool r14PolylineWeightControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](int weight) {dxfRW reader(output.string().c_str());WeightPolylineReader sink;return reader.read(&sink,false) && sink.count==1u && sink.weight==weight && sink.geometry;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 for(bool binary:{false,true}) for(bool derived:{false,true}) {
  dxfRW writer(output.string().c_str());WeightPolylineAuthor author(writer,derived);
  author.selected()->lWeight=DRW_LW_Conv::width09;
  if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved())return false;
  for(const auto weight:{DRW_LW_Conv::width00,DRW_LW_Conv::width09,DRW_LW_Conv::width23}) {
   const int value=DRW_LW_Conv::lineWidth2dxfInt(weight);author.selected()->lWeight=weight;author.written=false;
   if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved())return false;
   author.selected()->lWeight=DRW_LW_Conv::widthByLayer;author.written=false;
   if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(-1))return false;
   if(!copy(std::string(binary?"binary":"ascii")+(derived?"-derived-":"-direct-")+std::to_string(value)+"-corrected.dxf"))return false;
   author.selected()->lWeight=weight;author.written=false;
   if(!writer.write(&author,DRW::AC1015,binary) || !author.written || !check(value))return false;
   if(!copy(std::string(binary?"binary":"ascii")+(derived?"-derived-":"-direct-")+std::to_string(value)+"-r2000.dxf"))return false;
  }
  for(const auto sentinel:{DRW_LW_Conv::widthByLayer,DRW_LW_Conv::widthByBlock,DRW_LW_Conv::widthDefault}) {
   author.selected()->lWeight=sentinel;author.written=false;
   if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(-1))return false;
   author.written=false;
   if(!writer.write(&author,DRW::AC1015,binary) || !author.written || !check(DRW_LW_Conv::lineWidth2dxfInt(sentinel)))return false;
  }
  R12CircleAuthor circle(writer);circle.circle.lWeight=DRW_LW_Conv::widthByLayer;
  if(!writer.write(&circle,DRW::AC1014,binary) || !circle.written)return false;
 }
 for(int weight:{0,35,211}) {
  const auto source=directory/("source-"+std::to_string(weight)+".dxf");
  {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n"
   "0\nSECTION\n2\nENTITIES\n0\nLWPOLYLINE\n100\nAcDbEntity\n8\n0\n370\n"<<weight<<"\n100\nAcDbPolyline\n90\n2\n70\n0\n10\n1\n20\n2\n10\n3\n20\n4\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
  for(bool binary:{false,true}) {
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
   auto* poly=dynamic_cast<DRW_LWPolyline*>(data.mBlock->ent.front());
   if(!poly || DRW_LW_Conv::lineWidth2dxfInt(poly->lWeight)!=weight)return false;
   if(!seed() || adapter.fileExport(output.string(),DRW::AC1014,binary,&data,false) || !preserved())return false;
   poly->lWeight=DRW_LW_Conv::widthByLayer;
   if(!adapter.fileExport(output.string(),DRW::AC1014,binary,&data,false) || !check(-1))return false;
   if(!copy(std::string(binary?"binary":"ascii")+"-adapter-"+std::to_string(weight)+"-corrected.dxf"))return false;
   poly->lWeight=DRW_LW_Conv::dxfInt2lineWidth(weight);
   if(!adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false) || !check(weight))return false;
   if(!copy(std::string(binary?"binary":"ascii")+"-adapter-"+std::to_string(weight)+"-r2000.dxf"))return false;
  }
 }
 // R14 historically omits all three negative sentinels; preserve that
 // behavior without claiming that their original distinctions survive.
 for(int sentinel:{-1,-2,-3}) {
  const auto source=directory/("sentinel-"+std::to_string(sentinel)+".dxf");
  {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n"
   "0\nSECTION\n2\nENTITIES\n0\nLWPOLYLINE\n100\nAcDbEntity\n8\n0\n370\n"<<sentinel<<"\n100\nAcDbPolyline\n90\n2\n70\n0\n10\n1\n20\n2\n10\n3\n20\n4\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
  for(bool binary:{false,true}) {
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
   auto* poly=dynamic_cast<DRW_LWPolyline*>(data.mBlock->ent.front());
   if(!poly || DRW_LW_Conv::lineWidth2dxfInt(poly->lWeight)!=sentinel)return false;
   if(!adapter.fileExport(output.string(),DRW::AC1014,binary,&data,false) || !check(-1))return false;
   if(!adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false) || !check(sentinel))return false;
  }
 }
 return true;
}
}

namespace {
class CustomColorArc final : public DRW_Arc {};
class ColorArcAuthor final : public LC3CompatCheck {
public:
 ColorArcAuthor(dxfRW& writer,unsigned mode):output(writer),route(mode) {
  for(auto* a:{&arc,static_cast<DRW_Arc*>(&derived)}) {
   a->basePoint={1.,2.,3.};a->radious=4.;a->staangle=std::acos(-1.)/4.;
   a->endangle=5.*std::acos(-1.)/6.;a->color=3;
  }
 }
 DRW_Arc* selected() { return route>=2u ? static_cast<DRW_Arc*>(&derived) : &arc; }
 void writeEntities() override {
  if(route==1u || route==3u) {DRW_Circle* base=selected();written=output.writeCircle(base);}
  else written=output.writeArc(selected());
 }
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;unsigned route;DRW_Arc arc;CustomColorArc derived;bool written=false;
};
class ColorArcReader final : public LC3CompatCheck {
public:
 void addArc(const DRW_Arc& arc) override {
  ++count;color=arc.color;rgb=arc.color24;
  geometry=arc.basePoint.x==1. && arc.basePoint.y==2. && arc.basePoint.z==3.
   && arc.radious==4. && std::fabs(arc.staangle-std::acos(-1.)/4.)<1e-10
   && std::fabs(arc.endangle-5.*std::acos(-1.)/6.)<1e-10;
 }
 unsigned count=0;int color=0,rgb=-2;bool geometry=false;
};
bool oldArcTrueColorControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](int rgb) {dxfRW reader(output.string().c_str());ColorArcReader sink;return reader.read(&sink,false) && sink.count==1u && sink.color==3 && sink.rgb==rgb && sink.geometry;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 for(int rgb:{0,0x336699}) {
  const auto source=directory/(rgb==0?"black-source.dxf":"rgb-source.dxf");
  {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n0\nENDSEC\n"
   "0\nSECTION\n2\nENTITIES\n0\nARC\n100\nAcDbEntity\n8\n0\n62\n3\n420\n"<<rgb<<"\n100\nAcDbCircle\n10\n1\n20\n2\n30\n3\n40\n4\n100\nAcDbArc\n50\n45\n51\n150\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
  for(bool binary:{false,true}) {
   const std::string prefix=std::string(rgb==0?"black":"rgb")+(binary?"-binary-":"-ascii-");
   for(unsigned route=0;route<3u;++route) {
    dxfRW writer(output.string().c_str());ColorArcAuthor author(writer,route);
    for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
     author.selected()->color24=rgb;author.written=false;
     if(!seed() || writer.write(&author,version,binary) || author.written || !preserved())return false;
     author.selected()->color24=-1;author.written=false;
     if(!writer.write(&author,version,binary) || !author.written || !check(-1))return false;
     const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
     if(!copy(prefix+"direct"+std::to_string(route)+"-"+rev+"-corrected.dxf"))return false;
    }
    author.selected()->color24=rgb;author.written=false;
    if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(rgb))return false;
    if(!copy(prefix+"direct"+std::to_string(route)+"-r2004.dxf"))return false;
    if(route==0u) {
     // The ARC writer still emits ARC if its public tag was changed; ensure
     // that tag mutation cannot bypass the selected truecolor refusal.
     author.arc.eType=DRW::LINE;author.arc.color24=rgb;author.written=false;
     if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved())return false;
     author.arc.eType=DRW::ARC;author.arc.color24=-1;author.written=false;
     if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(-1))return false;
    }
    if(route==2u) {
     // Preserve writeCircle's existing derived-subtype refusal, then retry
     // the same writer via its actual ARC entry point.
     author.route=3u;author.derived.color24=-1;author.written=false;
     if(!seed() || writer.write(&author,DRW::AC1018,binary) || author.written || !preserved())return false;
     author.route=2u;author.written=false;
     if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(-1))return false;
    }
   }
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
    auto* arc=dynamic_cast<DRW_Arc*>(data.mBlock->ent.front());
    if(!arc || arc->eType!=DRW::ARC || arc->color!=3 || arc->color24!=rgb)return false;
    if(!seed() || adapter.fileExport(output.string(),version,binary,&data,false) || !preserved())return false;
    arc->color24=-1;
    if(!adapter.fileExport(output.string(),version,binary,&data,false) || !check(-1))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
    if(!copy(prefix+"adapter-"+rev+"-corrected.dxf"))return false;
   }
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false))return false;
   if(!adapter.fileExport(output.string(),DRW::AC1018,binary,&data,false) || !check(rgb))return false;
   if(!copy(prefix+"adapter-r2004.dxf"))return false;
   // LINE now has its own truecolor refusal; ARC coverage retains its retry.
   dxfRW other(output.string().c_str());R12LineAuthor line(other);line.line.color24=rgb;
   if(!seed() || other.write(&line,DRW::AC1014,binary) || line.written || !preserved())return false;
   line.line.color24=-1;line.written=false;
   if(!other.write(&line,DRW::AC1014,binary) || !line.written)return false;
  }
 }
 return true;
}
}

namespace {
class CustomVisibilityText final : public DRW_Text {};
class VisibilityTextAuthor final : public LC3CompatCheck {
public:
 VisibilityTextAuthor(dxfRW& writer,unsigned mode):output(writer),route(mode) {
  for(auto* value:{&text,static_cast<DRW_Text*>(&derived)}) {
   value->basePoint={1.,2.,0.};value->height=2.5;value->text="HIDDEN";
  }
 }
 DRW_Text* selected() {return route>=3u ? static_cast<DRW_Text*>(&derived) : &text;}
 void writeEntities() override {
  if(route==1u || route==4u) {DRW_Line* base=selected();written=output.writeLine(base);}
  else if(route==2u || route==5u) {DRW_Point* base=selected();written=output.writePoint(base);}
  else written=output.writeText(selected());
 }
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;unsigned route;DRW_Text text;CustomVisibilityText derived;bool written=false;
};
class VisibilityTextReader final : public LC3CompatCheck {
public:
 void addText(const DRW_Text& value) override {
  ++count;visible=value.visible;
  geometry=value.text=="HIDDEN" && value.basePoint.x==1. && value.basePoint.y==2.
   && value.basePoint.z==0. && value.height==2.5;
 }
 unsigned count=0;bool visible=false,geometry=false;
};
bool r12TextVisibilityControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](bool visible) {dxfRW reader(output.string().c_str());VisibilityTextReader sink;return reader.read(&sink,false) && sink.count==1u && sink.visible==visible && sink.geometry;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 const auto source=directory/"source.dxf";
 {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n"
  "0\nSECTION\n2\nENTITIES\n0\nTEXT\n100\nAcDbEntity\n8\n0\n60\n1\n100\nAcDbText\n10\n1\n20\n2\n30\n0\n40\n2.5\n1\nHIDDEN\n50\n0\n7\nSTANDARD\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
 for(bool binary:{false,true}) {
  const std::string prefix=binary?"binary-":"ascii-";
  for(unsigned route=0;route<4u;++route) {
   dxfRW writer(output.string().c_str());VisibilityTextAuthor author(writer,route);
   author.selected()->visible=false;author.written=false;
   if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved())return false;
   author.selected()->visible=true;author.written=false;
   if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(true))return false;
   if(!copy(prefix+"direct"+std::to_string(route)+"-r12-corrected.dxf"))return false;
   for(auto version:{DRW::AC1014,DRW::AC1015})for(bool visible:{false,true}) {
    author.selected()->visible=visible;author.written=false;
    if(!writer.write(&author,version,binary) || !author.written || !check(visible))return false;
    if(!copy(prefix+"direct"+std::to_string(route)+(version==DRW::AC1014?"-r14-":"-r2000-")+(visible?"visible.dxf":"hidden.dxf")))return false;
   }
   if(route==0u) {
    // Preserve writeText's existing public-tag mismatch refusal and retry.
    author.text.eType=DRW::LINE;author.text.visible=true;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved())return false;
    author.text.eType=DRW::TEXT;author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(true))return false;
   }
   if(route==3u) {
    // The existing inherited LINE dispatch rejects further-derived TEXT;
    // preserve that behavior and retry the same writer via writeText.
    author.route=4u;author.derived.visible=true;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved())return false;
    author.route=3u;author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(true))return false;
   }
  }
  dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
  auto* text=dynamic_cast<DRW_Text*>(data.mBlock->ent.front());if(!text || text->eType!=DRW::TEXT || text->visible)return false;
  if(!seed() || adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !preserved())return false;
  text->visible=true;
  if(!adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !check(true))return false;
  if(!copy(prefix+"adapter-r12-corrected.dxf"))return false;
  for(auto version:{DRW::AC1014,DRW::AC1015})for(bool visible:{false,true}) {
   text->visible=visible;if(!adapter.fileExport(output.string(),version,binary,&data,false) || !check(visible))return false;
   if(!copy(prefix+"adapter"+(version==DRW::AC1014?"-r14-":"-r2000-")+(visible?"visible.dxf":"hidden.dxf")))return false;
  }
  // A default CIRCLE remains writable under the separate CIRCLE policy.
  dxfRW other(output.string().c_str());R12CircleAuthor circle(other);circle.circle.ltypeScale=1.;circle.circle.visible=true;
  if(!other.write(&circle,DRW::AC1009,binary) || !circle.written)return false;
 }
 return true;
}
}

namespace {
// Compare every public scalar/string and coordinate modeled by these TEXT
// samples; sidecar containers must be empty both before and after refusal.
bool sameScaleTextCallerState(const DRW_Text& a,const DRW_Text& b) {
 const auto coord=[](const DRW_Coord& x,const DRW_Coord& y) {return x.x==y.x && x.y==y.y && x.z==y.z;};
 const auto handle=[](const dwgHandle& x,const dwgHandle& y) {return x.code==y.code && x.size==y.size && x.rawCode==y.rawCode && x.ref==y.ref && x.ref64==y.ref64;};
 return a.eType==b.eType && a.handle==b.handle && a.parentHandle==b.parentHandle
  && a.space==b.space && a.layer==b.layer && a.lineType==b.lineType && a.material==b.material
  && a.color==b.color && a.lWeight==b.lWeight && a.ltypeScale==b.ltypeScale && a.visible==b.visible
  && a.numProxyGraph==b.numProxyGraph && a.proxyGraphics==b.proxyGraphics
  && a.color24==b.color24 && a.colorName==b.colorName && a.transparency==b.transparency
  && a.plotStyle==b.plotStyle && a.shadow==b.shadow && a.shadowHandle==b.shadowHandle
  && a.fullVisualStyleHandle==b.fullVisualStyleHandle && a.faceVisualStyleHandle==b.faceVisualStyleHandle
  && a.edgeVisualStyleHandle==b.edgeVisualStyleHandle && a.xDictHandle==b.xDictHandle
  && a.hasDataStorageRecord==b.hasDataStorageRecord && a.dataStorageHandle==b.dataStorageHandle
  && a.dataStorageHandleKey==b.dataStorageHandleKey && a.dataStorageData==b.dataStorageData
  && a.dataStorageSegmentIndex==b.dataStorageSegmentIndex && a.dataStorageSchemaIndex==b.dataStorageSchemaIndex
  && a.hasDataStoragePayloadMarker==b.hasDataStoragePayloadMarker
  && a.dataStoragePayloadMarkerOffset==b.dataStoragePayloadMarkerOffset
  && a.dataStoragePayloadMarkerLength==b.dataStoragePayloadMarkerLength
  && a.dataStoragePayloadMarkerSection==b.dataStoragePayloadMarkerSection
  && a.hasDataStorageBinaryData()==b.hasDataStorageBinaryData() && a.haveExtrusion==b.haveExtrusion
  && a.dwgReactorCount()==b.dwgReactorCount() && a.dwgXDictionaryFlag()==b.dwgXDictionaryFlag()
  && a.hasDwgCommonLinkTail()==b.hasDwgCommonLinkTail() && a.dwgLayerHandle()==b.dwgLayerHandle()
  && a.dwgLayerHandle64()==b.dwgLayerHandle64() && a.dwgLayerHandleRole()==b.dwgLayerHandleRole()
  && a.dwgLinetypeHandle()==b.dwgLinetypeHandle() && a.hasDwgAcDbColorHandle()==b.hasDwgAcDbColorHandle()
  && a.dwgAcDbColorHandle()==b.dwgAcDbColorHandle() && coord(a.basePoint,b.basePoint)
  && coord(a.secPoint,b.secPoint) && coord(a.extPoint,b.extPoint)
  && a.thickness==b.thickness && a.xAxisAngle==b.xAxisAngle && a.height==b.height
  && a.text==b.text && a.angle==b.angle && a.widthscale==b.widthscale && a.oblique==b.oblique
  && a.style==b.style && a.textgen==b.textgen && a.alignH==b.alignH && a.alignV==b.alignV
  && handle(a.styleH,b.styleH) && a.appData.empty() && b.appData.empty()
  && a.extData.empty() && b.extData.empty() && a.reactorHandles.empty() && b.reactorHandles.empty()
  && a.pendingAppIdResolutions.empty() && b.pendingAppIdResolutions.empty()
  && a.pendingLayerRefResolutions.empty() && b.pendingLayerRefResolutions.empty();
}
class ScaleTextReader final : public LC3CompatCheck {
public:
 void addText(const DRW_Text& value) override {
  ++count;scale=value.ltypeScale;visible=value.visible;
  geometry=value.text=="HIDDEN" && value.basePoint.x==1. && value.basePoint.y==2.
   && value.basePoint.z==0. && value.height==2.5;
 }
 unsigned count=0;double scale=0.;bool visible=false,geometry=false;
};
bool r12TextLinetypeScaleControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf",source=directory/"source.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return f && std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](double scale) {dxfRW reader(output.string().c_str());ScaleTextReader sink;return reader.read(&sink,false) && sink.count==1u && sink.visible && sink.geometry && sink.scale==scale;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n"
  "0\nSECTION\n2\nENTITIES\n0\nTEXT\n100\nAcDbEntity\n8\n0\n48\n2.5\n100\nAcDbText\n10\n1\n20\n2\n30\n0\n40\n2.5\n1\nHIDDEN\n50\n0\n7\nSTANDARD\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
 for(bool binary:{false,true}) for(bool lossless:{false,true}) {
  const std::string prefix=std::string(binary?"binary-":"ascii-")+(lossless?"lossless-":"compatible-");
  for(unsigned route=0;route<4u;++route) {
   dxfRW writer(output.string().c_str());
   if(lossless)writer.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
   VisibilityTextAuthor author(writer,route);auto* text=author.selected();
   text->ltypeScale=2.5;author.written=false;const DRW_Text original=*text;
   if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved()
      || !sameScaleTextCallerState(*text,original)) return false;
   text->ltypeScale=1.;author.written=false;
   if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(1.))return false;
   if(!copy(prefix+"direct"+std::to_string(route)+"-r12-corrected.dxf"))return false;
   for(auto version:{DRW::AC1014,DRW::AC1015}) {
    text->ltypeScale=2.5;author.written=false;
    if(!writer.write(&author,version,binary) || !author.written || !check(2.5))return false;
    if(!copy(prefix+"direct"+std::to_string(route)+(version==DRW::AC1014?"-r14.dxf":"-r2000.dxf")))return false;
   }
   if(route==0u) {
    text->eType=DRW::LINE;text->ltypeScale=1.;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved())return false;
    text->eType=DRW::TEXT;author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(1.))return false;
    // Preserve the separate pre-existing invisibility refusal and retry.
    text->visible=false;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved())return false;
    text->visible=true;author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(1.))return false;
   }
   if(route==3u) {
    // Further-derived TEXT is rejected through LINE/POINT, even at scale 1.
    text->ltypeScale=1.;author.route=4u;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved())return false;
    author.route=3u;author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(1.))return false;
   }
  }
  for(bool strict:{false,true}) {
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
   auto* text=dynamic_cast<DRW_Text*>(data.mBlock->ent.front());
   if(!text || text->eType!=DRW::TEXT || !text->visible || text->ltypeScale!=2.5)return false;
   const auto textPolicy=lossless?DRW::DxfTextWritePolicy::RequireLossless:DRW::DxfTextWritePolicy::Compatible;
   const auto sourcePolicy=strict?dx_dxfSourceTextPolicy::RequireValidSource:dx_dxfSourceTextPolicy::Compatible;
   const auto proxyPolicy=strict?dx_dxfProxyGraphicsPolicy::FailIfNotPreserved:dx_dxfProxyGraphicsPolicy::Compatible;
   const auto completeness=strict?dx_dwgReadCompletenessPolicy::RequireComplete:dx_dwgReadCompletenessPolicy::Legacy;
   const auto write=[&](DRW::Version version) {return adapter.fileExport(output.string(),version,binary,&data,false,strict,sourcePolicy,textPolicy,proxyPolicy,completeness);};
   const DRW_Text original=*text;
   if(!seed() || write(DRW::AC1009) || !preserved() || !sameScaleTextCallerState(*text,original))return false;
   text->ltypeScale=1.;if(!write(DRW::AC1009) || !check(1.))return false;
   const std::string adapterPrefix=prefix+(strict?"adapter-strict-":"adapter-compatible-");
   if(!copy(adapterPrefix+"r12-corrected.dxf"))return false;
   for(auto version:{DRW::AC1014,DRW::AC1015}) {
    text->ltypeScale=2.5;if(!write(version) || !check(2.5))return false;
    if(!copy(adapterPrefix+(version==DRW::AC1014?"r14.dxf":"r2000.dxf")))return false;
   }
  }
 }
 return true;
}

class ColorNameTextReader final : public LC3CompatCheck {
public:
 void addText(const DRW_Text& value) override {
  ++count;name=value.colorName;
  geometry=value.text=="HIDDEN" && value.basePoint.x==1. && value.basePoint.y==2.
   && value.basePoint.z==0. && value.height==2.5 && value.style=="STANDARD";
 }
 unsigned count=0;std::string name;bool geometry=false;
};
bool oldTextColorNameControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf",source=directory/"source.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return f && std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](const std::string& name) {dxfRW reader(output.string().c_str());ColorNameTextReader sink;return reader.read(&sink,false) && sink.count==1u && sink.geometry && sink.name==name;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 const std::string name="ExampleBook$Amber";
 {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n0\nENDSEC\n"
  "0\nSECTION\n2\nENTITIES\n0\nTEXT\n100\nAcDbEntity\n8\n0\n430\nExampleBook$Amber\n100\nAcDbText\n10\n1\n20\n2\n30\n0\n40\n2.5\n1\nHIDDEN\n50\n0\n7\nSTANDARD\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
 for(bool binary:{false,true}) for(bool lossless:{false,true}) {
  const std::string prefix=std::string(binary?"binary-":"ascii-")+(lossless?"lossless-":"compatible-");
  for(unsigned route=0;route<4u;++route) {
   dxfRW writer(output.string().c_str());if(lossless)writer.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
   VisibilityTextAuthor author(writer,route);auto* text=author.selected();
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    text->colorName=name;author.written=false;const DRW_Text before=*text;
    if(!seed() || writer.write(&author,version,binary) || author.written || !preserved()
       || !sameScaleTextCallerState(*text,before)
       || writer.leftOut().count("TEXT (color name is not preserved by this DXF writer)")!=1u)return false;
    text->colorName.clear();author.written=false;
    if(!writer.write(&author,version,binary) || !author.written || !check(""))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
    if(!copy(prefix+"direct"+std::to_string(route)+"-"+rev+"-corrected.dxf"))return false;
   }
   text->colorName=name;author.written=false;
   if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(name))return false;
   if(!copy(prefix+"direct"+std::to_string(route)+"-r2004.dxf"))return false;
   if(route==0u) {
    text->colorName=name;text->visible=false;text->ltypeScale=2.5;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || !preserved()
       || writer.leftOut().count("TEXT (visibility is not preserved by this DXF writer)")!=1u)return false;
    text->visible=true;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || !preserved()
       || writer.leftOut().count("TEXT (linetype scale is not preserved by this DXF writer)")!=1u)return false;
    text->ltypeScale=1.;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || !preserved()
       || writer.leftOut().count("TEXT (color name is not preserved by this DXF writer)")!=1u)return false;
    text->colorName.clear();author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(""))return false;
    text->eType=DRW::LINE;text->colorName=name;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved())return false;
    text->eType=DRW::TEXT;text->colorName.clear();author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(""))return false;
   }
   if(route==3u) for(unsigned baseRoute:{4u,5u}) {
    text->colorName.clear();author.route=baseRoute;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved())return false;
    author.route=3u;author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(""))return false;
   }
  }
  for(bool strict:{false,true}) {
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
   auto* text=dynamic_cast<DRW_Text*>(data.mBlock->ent.front());if(!text || text->eType!=DRW::TEXT || text->colorName!=name)return false;
   const auto textPolicy=lossless?DRW::DxfTextWritePolicy::RequireLossless:DRW::DxfTextWritePolicy::Compatible;
   const auto sourcePolicy=strict?dx_dxfSourceTextPolicy::RequireValidSource:dx_dxfSourceTextPolicy::Compatible;
   const auto proxyPolicy=strict?dx_dxfProxyGraphicsPolicy::FailIfNotPreserved:dx_dxfProxyGraphicsPolicy::Compatible;
   const auto completeness=strict?dx_dwgReadCompletenessPolicy::RequireComplete:dx_dwgReadCompletenessPolicy::Legacy;
   const auto write=[&](DRW::Version version) {return adapter.fileExport(output.string(),version,binary,&data,false,strict,sourcePolicy,textPolicy,proxyPolicy,completeness);};
   const std::string adapterPrefix=prefix+(strict?"adapter-strict-":"adapter-compatible-");
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    text->colorName=name;const DRW_Text before=*text;
    if(!seed() || write(version) || !preserved() || !sameScaleTextCallerState(*text,before))return false;
    text->colorName.clear();if(!write(version) || !check(""))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
    if(!copy(adapterPrefix+rev+"-corrected.dxf"))return false;
   }
   text->colorName=name;if(!write(DRW::AC1018) || !check(name))return false;
   if(!copy(adapterPrefix+"r2004.dxf"))return false;
  }
 }
 return true;
}

class AppearanceTextReader final : public LC3CompatCheck {
public:
 void addText(const DRW_Text& value) override {
  ++count; color24=value.color24; transparency=value.transparency; weight=value.lWeight;
  geometry=value.text=="HIDDEN" && value.basePoint.x==1. && value.basePoint.y==2.
   && value.basePoint.z==0. && value.height==2.5 && value.style=="STANDARD";
 }
 unsigned count=0;int color24=-1,transparency=DRW::Opaque;
 DRW_LW_Conv::lineWidth weight=DRW_LW_Conv::widthByLayer;bool geometry=false;
};
bool legacyTextAppearanceControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf",source=directory/"source.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return f && std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 const auto set=[](DRW_Text& text,unsigned field,bool enabled) {
  if(field==0u)text.color24=enabled?0x1276ab:-1;
  if(field==1u)text.transparency=enabled?0x03000080:DRW::Opaque;
  if(field==2u)text.lWeight=enabled?DRW_LW_Conv::width07:DRW_LW_Conv::widthByLayer;
 };
 const auto check=[&](unsigned field,bool enabled) {
  dxfRW reader(output.string().c_str());AppearanceTextReader sink;
  if(!reader.read(&sink,false) || sink.count!=1u || !sink.geometry)return false;
  return field==0u?sink.color24==(enabled?0x1276ab:-1):field==1u?sink.transparency==(enabled?0x03000080:DRW::Opaque):sink.weight==(enabled?DRW_LW_Conv::width07:DRW_LW_Conv::widthByLayer);
 };
 const char* reasons[]={"TEXT (truecolor is not preserved by this DXF writer)","TEXT (explicit transparency is not retained for this DXF target)","TEXT (lineweight is not preserved by this DXF writer)"};
 for(unsigned field=0;field<3u;++field) for(bool binary:{false,true}) for(bool lossless:{false,true}) {
  const std::string prefix=std::to_string(field)+"-"+(binary?"binary-":"ascii-")+(lossless?"lossless-":"compatible-");
  {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n0\nTEXT\n100\nAcDbEntity\n8\n0\n";
   if(field==0u)f<<"420\n1210027\n";else if(field==1u)f<<"440\n33554560\n";else f<<"370\n25\n";
   f<<"100\nAcDbText\n10\n1\n20\n2\n30\n0\n40\n2.5\n1\nHIDDEN\n50\n0\n7\nSTANDARD\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
  for(unsigned route=0;route<4u;++route) {
   dxfRW writer(output.string().c_str());if(lossless)writer.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
   VisibilityTextAuthor author(writer,route);auto* text=author.selected();
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    set(*text,field,true);author.written=false;const DRW_Text before=*text;const bool reject=field!=2u || version!=DRW::AC1015;
    if(!seed())return false;
    const bool ok=writer.write(&author,version,binary);
    if(reject) {
     if(ok || author.written || !preserved() || !sameScaleTextCallerState(*text,before) || writer.leftOut().count(reasons[field])!=1u)return false;
     set(*text,field,false);author.written=false;if(!writer.write(&author,version,binary) || !author.written || !check(field,false))return false;
    } else if(!ok || !author.written || !check(field,true))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
    if(!copy(prefix+"direct"+std::to_string(route)+"-"+rev+".dxf"))return false;
   }
   set(*text,field,true);author.written=false;if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(field,true))return false;
   if(!copy(prefix+"direct"+std::to_string(route)+"-r2004.dxf"))return false;
   if(route==0u) {
    text->eType=DRW::LINE;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved()
       || writer.leftOut().count("TEXT (runtime type and entity tag disagree or subtype is not supported)")!=1u)return false;
    text->eType=DRW::TEXT;set(*text,field,false);author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(field,false))return false;
   }
   if(route==3u) for(unsigned baseRoute:{4u,5u}) {
    set(*text,field,true);author.route=baseRoute;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved()
       || writer.leftOut().count("LINE (runtime type and entity tag disagree or subtype is not supported)")!=1u)return false;
    author.route=3u;set(*text,field,false);author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(field,false))return false;
   }
   if(field==0u && route==0u) {
    text->visible=false;text->ltypeScale=2.5;text->colorName="ExampleBook$Amber";text->color24=0x1276ab;text->transparency=0x03000080;text->lWeight=DRW_LW_Conv::width07;
    const auto fails=[&](const char* reason) {author.written=false;const DRW_Text before=*text;return seed() && !writer.write(&author,DRW::AC1009,binary) && !author.written && preserved() && sameScaleTextCallerState(*text,before) && writer.leftOut().count(reason)==1u;};
    if(!fails("TEXT (visibility is not preserved by this DXF writer)"))return false;
    text->visible=true;
    if(!fails("TEXT (linetype scale is not preserved by this DXF writer)"))return false;
    text->ltypeScale=1.;
    if(!fails("TEXT (color name is not preserved by this DXF writer)"))return false;
    text->colorName.clear();
    if(!fails(reasons[0]))return false;
    text->color24=-1;
    if(!fails(reasons[1]))return false;
    text->transparency=DRW::Opaque;
    if(!fails(reasons[2]))return false;
    text->lWeight=DRW_LW_Conv::widthByLayer;author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(0u,false))return false;
   }
  }
  for(bool strict:{false,true}) {
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
   auto* text=dynamic_cast<DRW_Text*>(data.mBlock->ent.front());if(!text || text->eType!=DRW::TEXT)return false;
   const auto textPolicy=lossless?DRW::DxfTextWritePolicy::RequireLossless:DRW::DxfTextWritePolicy::Compatible;
   const auto sourcePolicy=strict?dx_dxfSourceTextPolicy::RequireValidSource:dx_dxfSourceTextPolicy::Compatible;
   const auto proxyPolicy=strict?dx_dxfProxyGraphicsPolicy::FailIfNotPreserved:dx_dxfProxyGraphicsPolicy::Compatible;
   const auto completeness=strict?dx_dwgReadCompletenessPolicy::RequireComplete:dx_dwgReadCompletenessPolicy::Legacy;
   const auto write=[&](DRW::Version version) {return adapter.fileExport(output.string(),version,binary,&data,false,strict,sourcePolicy,textPolicy,proxyPolicy,completeness);};
   const std::string adapterPrefix=prefix+(strict?"adapter-strict-":"adapter-compatible-");
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    set(*text,field,true);const DRW_Text before=*text;const bool reject=field!=2u || version!=DRW::AC1015;
    if(!seed())return false;
    const bool ok=write(version);
    if(reject) {if(ok || !preserved() || !sameScaleTextCallerState(*text,before))return false;set(*text,field,false);if(!write(version) || !check(field,false))return false;}
    else if(!ok || !check(field,true))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";if(!copy(adapterPrefix+rev+".dxf"))return false;
   }
   set(*text,field,true);if(!write(DRW::AC1018) || !check(field,true) || !copy(adapterPrefix+"r2004.dxf"))return false;
  }
 }
 return true;
}

class ShadowTextReader final : public LC3CompatCheck {
public:
 void addText(const DRW_Text& value) override {
  ++count;shadow=value.shadow;
  geometry=value.text=="HIDDEN" && value.basePoint.x==1. && value.basePoint.y==2.
   && value.basePoint.z==0. && value.height==2.5 && value.style=="STANDARD";
 }
 unsigned count=0;DRW::ShadowMode shadow=DRW::CastAndReceieveShadows;bool geometry=false;
};
bool oldTextShadowControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf",source=directory/"source.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return f && std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 const auto check=[&](DRW::ShadowMode expected) {dxfRW reader(output.string().c_str());ShadowTextReader sink;return reader.read(&sink,false) && sink.count==1u && sink.geometry && sink.shadow==expected;};
 for(auto mode:{DRW::CastShadows,DRW::ReceiveShadows,DRW::IgnoreShadows})for(bool binary:{false,true})for(bool lossless:{false,true}) {
  const std::string prefix=std::to_string(static_cast<int>(mode))+"-"+(binary?"binary-":"ascii-")+(lossless?"lossless-":"compatible-");
  {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1021\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n0\nTEXT\n100\nAcDbEntity\n8\n0\n284\n"<<static_cast<int>(mode)<<"\n100\nAcDbText\n10\n1\n20\n2\n30\n0\n40\n2.5\n1\nHIDDEN\n50\n0\n7\nSTANDARD\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
  for(unsigned route=0;route<4u;++route) {
   dxfRW writer(output.string().c_str());if(lossless)writer.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
   VisibilityTextAuthor author(writer,route);auto* text=author.selected();
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015,DRW::AC1018}) {
    text->shadow=mode;author.written=false;const DRW_Text before=*text;
    if(!seed() || writer.write(&author,version,binary) || author.written || !preserved() || !sameScaleTextCallerState(*text,before)
       || writer.leftOut().count("TEXT (shadow mode is not retained for this DXF target)")!=1u)return false;
    text->shadow=DRW::CastAndReceieveShadows;author.written=false;
    if(!writer.write(&author,version,binary) || !author.written || !check(DRW::CastAndReceieveShadows))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":version==DRW::AC1015?"r2000":"r2004";
    if(!copy(prefix+"direct"+std::to_string(route)+"-"+rev+".dxf"))return false;
   }
   text->shadow=mode;author.written=false;if(!writer.write(&author,DRW::AC1021,binary) || !author.written || !check(mode))return false;
   if(!copy(prefix+"direct"+std::to_string(route)+"-r2007.dxf"))return false;
   if(route==0u) {
    text->eType=DRW::LINE;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved()
       || writer.leftOut().count("TEXT (runtime type and entity tag disagree or subtype is not supported)")!=1u)return false;
    text->eType=DRW::TEXT;text->shadow=DRW::CastAndReceieveShadows;author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(DRW::CastAndReceieveShadows))return false;
   }
   if(route==3u)for(unsigned baseRoute:{4u,5u}) {
    text->shadow=mode;author.route=baseRoute;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved()
       || writer.leftOut().count("LINE (runtime type and entity tag disagree or subtype is not supported)")!=1u)return false;
    author.route=3u;text->shadow=DRW::CastAndReceieveShadows;author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(DRW::CastAndReceieveShadows))return false;
   }
   if(route==0u && mode==DRW::CastShadows) {
    text->visible=false;text->ltypeScale=2.5;text->colorName="ExampleBook$Amber";text->color24=0x1276ab;text->transparency=0x03000080;text->lWeight=DRW_LW_Conv::width07;text->shadow=mode;
    const auto fails=[&](const char* reason) {author.written=false;const DRW_Text before=*text;return seed() && !writer.write(&author,DRW::AC1009,binary) && !author.written && preserved() && sameScaleTextCallerState(*text,before) && writer.leftOut().count(reason)==1u;};
    if(!fails("TEXT (visibility is not preserved by this DXF writer)"))return false;
    text->visible=true;
    if(!fails("TEXT (linetype scale is not preserved by this DXF writer)"))return false;
    text->ltypeScale=1.;
    if(!fails("TEXT (color name is not preserved by this DXF writer)"))return false;
    text->colorName.clear();
    if(!fails("TEXT (truecolor is not preserved by this DXF writer)"))return false;
    text->color24=-1;
    if(!fails("TEXT (explicit transparency is not retained for this DXF target)"))return false;
    text->transparency=DRW::Opaque;
    if(!fails("TEXT (lineweight is not preserved by this DXF writer)"))return false;
    text->lWeight=DRW_LW_Conv::widthByLayer;
    if(!fails("TEXT (shadow mode is not retained for this DXF target)"))return false;
    text->shadow=DRW::CastAndReceieveShadows;author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(DRW::CastAndReceieveShadows))return false;
   }
  }
  for(bool strict:{false,true}) {
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
   auto* text=dynamic_cast<DRW_Text*>(data.mBlock->ent.front());if(!text || text->eType!=DRW::TEXT || text->shadow!=mode || text->shadowHandle!=0)return false;
   const auto textPolicy=lossless?DRW::DxfTextWritePolicy::RequireLossless:DRW::DxfTextWritePolicy::Compatible;
   const auto sourcePolicy=strict?dx_dxfSourceTextPolicy::RequireValidSource:dx_dxfSourceTextPolicy::Compatible;
   const auto proxyPolicy=strict?dx_dxfProxyGraphicsPolicy::FailIfNotPreserved:dx_dxfProxyGraphicsPolicy::Compatible;
   const auto completeness=strict?dx_dwgReadCompletenessPolicy::RequireComplete:dx_dwgReadCompletenessPolicy::Legacy;
   const auto write=[&](DRW::Version version) {return adapter.fileExport(output.string(),version,binary,&data,false,strict,sourcePolicy,textPolicy,proxyPolicy,completeness);};
   const std::string adapterPrefix=prefix+(strict?"adapter-strict-":"adapter-compatible-");
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015,DRW::AC1018}) {
    text->shadow=mode;const DRW_Text before=*text;
    if(!seed() || write(version) || !preserved() || !sameScaleTextCallerState(*text,before))return false;
    text->shadow=DRW::CastAndReceieveShadows;if(!write(version) || !check(DRW::CastAndReceieveShadows))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":version==DRW::AC1015?"r2000":"r2004";
    if(!copy(adapterPrefix+rev+".dxf"))return false;
   }
   text->shadow=mode;if(!write(DRW::AC1021) || !check(mode) || !copy(adapterPrefix+"r2007.dxf"))return false;
  }
 }
 return true;
}

}

namespace {
class CustomColorPoint final : public DRW_Point {};
class ColorPointAuthor final : public LC3CompatCheck {
public:
 ColorPointAuthor(dxfRW& writer,unsigned mode):output(writer),route(mode) {
  for(auto* p:{&point,static_cast<DRW_Point*>(&derived)}) {p->basePoint={1.,2.,3.};p->color=3;}
 }
 DRW_Point* selected() {return route==2u ? static_cast<DRW_Point*>(&derived) : &point;}
 void writeEntities() override {
  if(route==1u) {DRW_Entity* base=selected();written=output.writePoint(dynamic_cast<DRW_Point*>(base));}
  else written=output.writePoint(selected());
 }
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;unsigned route;DRW_Point point;CustomColorPoint derived;bool written=false;
};
class ColorPointReader final : public LC3CompatCheck {
public:
 void addPoint(const DRW_Point& point) override {
  ++count;color=point.color;rgb=point.color24;
  geometry=point.basePoint.x==1. && point.basePoint.y==2. && point.basePoint.z==3.;
 }
 unsigned count=0;int color=0,rgb=-2;bool geometry=false;
};
class PointLineDispatchAuthor final : public LC3CompatCheck {
public:
 explicit PointLineDispatchAuthor(dxfRW& writer):output(writer) {line.basePoint={1.,2.,0.};line.secPoint={3.,4.,0.};}
 void writeEntities() override {DRW_Point* base=&line;written=output.writePoint(base);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;DRW_Line line;bool written=false;
};
bool oldPointTrueColorControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](int rgb) {dxfRW reader(output.string().c_str());ColorPointReader sink;return reader.read(&sink,false) && sink.count==1u && sink.color==3 && sink.rgb==rgb && sink.geometry;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 for(int rgb:{0,0x336699}) {
  const auto source=directory/(rgb==0?"black-source.dxf":"rgb-source.dxf");
  {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n0\nENDSEC\n"
   "0\nSECTION\n2\nENTITIES\n0\nPOINT\n100\nAcDbEntity\n8\n0\n62\n3\n420\n"<<rgb<<"\n100\nAcDbPoint\n10\n1\n20\n2\n30\n3\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
  for(bool binary:{false,true}) {
   const std::string prefix=std::string(rgb==0?"black":"rgb")+(binary?"-binary-":"-ascii-");
   for(unsigned route=0;route<3u;++route) {
    dxfRW writer(output.string().c_str());ColorPointAuthor author(writer,route);
    for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
     author.selected()->color24=rgb;author.written=false;
     if(!seed() || writer.write(&author,version,binary) || author.written || !preserved())return false;
     author.selected()->color24=-1;author.written=false;
     if(!writer.write(&author,version,binary) || !author.written || !check(-1))return false;
     const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
     if(!copy(prefix+"direct"+std::to_string(route)+"-"+rev+"-corrected.dxf"))return false;
    }
    author.selected()->color24=rgb;author.written=false;
    if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(rgb))return false;
    if(!copy(prefix+"direct"+std::to_string(route)+"-r2004.dxf"))return false;
    if(route==0u) {
     // Preserve the existing public-tag mismatch refusal and corrected retry.
     author.point.eType=DRW::ARC;author.point.color24=-1;author.written=false;
     if(!seed() || writer.write(&author,DRW::AC1018,binary) || author.written || !preserved())return false;
     author.point.eType=DRW::POINT;author.written=false;
     if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(-1))return false;
    }
   }
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
    auto* point=dynamic_cast<DRW_Point*>(data.mBlock->ent.front());
    if(!point || point->eType!=DRW::POINT || point->color!=3 || point->color24!=rgb)return false;
    if(!seed() || adapter.fileExport(output.string(),version,binary,&data,false) || !preserved())return false;
    point->color24=-1;
    if(!adapter.fileExport(output.string(),version,binary,&data,false) || !check(-1))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
    if(!copy(prefix+"adapter-"+rev+"-corrected.dxf"))return false;
   }
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false))return false;
   if(!adapter.fileExport(output.string(),DRW::AC1018,binary,&data,false) || !check(rgb))return false;
   if(!copy(prefix+"adapter-r2004.dxf"))return false;
   // A LINE sent through its POINT base reaches LINE's truecolor refusal.
   dxfRW other(output.string().c_str());PointLineDispatchAuthor line(other);line.line.color24=rgb;
   if(!seed() || other.write(&line,DRW::AC1014,binary) || line.written || !preserved())return false;
   line.line.color24=-1;line.written=false;
   if(!other.write(&line,DRW::AC1014,binary) || !line.written)return false;
  }
 }
 return true;
}
}

namespace {
class CustomLossInsert final : public DRW_Insert {};
class InsertLossAuthor final : public LC3CompatCheck {
public:
 InsertLossAuthor(dxfRW& writer,unsigned selectedRoute):output(writer),route(selectedRoute) {
  for(auto* value:{&plain,static_cast<DRW_Insert*>(&derived)}) {
   value->name="INSERT_CONTROL";value->basePoint={10.,20.,30.};
   value->handle=0x320;auto attribute=std::make_shared<DRW_Attrib>();
   attribute->handle=0x321;attribute->tag="LABEL";attribute->text="VALUE";attribute->height=1.;
   value->attlist.push_back(attribute);value->seqEndEntity=std::make_shared<DRW_SeqEnd>();value->seqEndEntity->handle=0x322;
  }
 }
 DRW_Insert* selected() {return route>=2u?static_cast<DRW_Insert*>(&derived):&plain;}
 void writeBlockRecords() override {blockRecordWritten=output.writeBlockRecord("INSERT_CONTROL");}
 void writeBlocks() override {DRW_Block block;block.name="INSERT_CONTROL";blockWritten=output.writeBlock(&block) && output.writeBlockEnd();}
 void writeEntities() override {written=(route==1u || route==3u)?output.writePoint(selected()):output.writeInsert(selected());}
 bool finalizeDxfWrite() override {return written && blockWritten;}
 dxfRW& output;unsigned route;DRW_Insert plain;CustomLossInsert derived;bool written=false,blockWritten=false,blockRecordWritten=false;
};
class InsertLossReader final : public LC3CompatCheck {
public:
 void addInsert(const DRW_Insert& value) override {++count;scale=value.ltypeScale;visible=value.visible;geometry=value.name=="INSERT_CONTROL" && value.basePoint.x==10. && value.basePoint.y==20. && value.basePoint.z==30.;children=value.attlist.size()==1u && value.attlist.front() && value.attlist.front()->tag=="LABEL" && value.attlist.front()->text=="VALUE" && value.seqEndEntity!=nullptr;}
 unsigned count=0;double scale=0.;bool visible=false,geometry=false,children=false;
};
class TableAsInsertAuthor final : public LC3CompatCheck {
public:
 explicit TableAsInsertAuthor(dxfRW& writer):output(writer) {
  table.name="CONTROL";table.ltypeScale=2.5;table.visible=false;
 }
 void writeEntities() override {written=output.writeInsert(&table);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;DRW_Table table;bool written=false;
};
bool r12InsertLossControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf",source=directory/"source.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](double scale,bool visible) {dxfRW reader(output.string().c_str());InsertLossReader sink;return reader.read(&sink,false) && sink.count==1u && sink.scale==scale && sink.visible==visible && sink.geometry && sink.children;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 {const auto full=directory/"full-source.dxf";dxfRW writer(full.string().c_str());InsertLossAuthor author(writer,0u);
  if(!writer.write(&author,DRW::AC1015,false) || !author.written || !author.blockWritten)return false;
  std::ifstream input(full);std::ofstream stripped(source);std::string code,value;bool skip=false,section=false;stripped<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n";
  while(std::getline(input,code) && std::getline(input,value)) {
   const int group=std::stoi(code);
   if(group==0 && value=="SECTION") {section=true;continue;}
   if(section) {if(group!=2)return false;skip=value!="BLOCKS" && value!="ENTITIES";section=false;if(!skip)stripped<<"0\nSECTION\n2\n"<<value<<'\n';continue;}
   if(group==0 && value=="ENDSEC" && skip) {skip=false;continue;}
   if(!skip)stripped<<code<<'\n'<<value<<'\n';
  }
  if(!input.eof() || !stripped)return false;}

 for(bool binary:{false,true}) {
  const std::string prefix=binary?"binary-":"ascii-";
  // DRW_Table inherits DRW_Insert. Preserve its existing direct writeInsert
  // behavior; this is not a TABLE-fidelity qualification.
  {dxfRW tableWriter(output.string().c_str());TableAsInsertAuthor table(tableWriter);
   if(!tableWriter.write(&table,DRW::AC1009,binary) || !table.written)return false;}
  for(unsigned route=0;route<3u;++route) {
   dxfRW writer(output.string().c_str());InsertLossAuthor author(writer,route);auto* insert=author.selected();
   if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(1.,true))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
   if(!copy(prefix+"direct"+std::to_string(route)+"-r12-default.dxf"))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
   for(unsigned mode=1u;mode<=3u;++mode) {
    insert->ltypeScale=(mode&1u)?2.5:1.;insert->visible=(mode&2u)==0u;author.written=false;
    const auto ih=insert->handle,ah=insert->attlist.front()->handle,sh=insert->seqEndEntity->handle;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved()
       || insert->handle!=ih || insert->attlist.front()->handle!=ah || insert->seqEndEntity->handle!=sh)return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
    insert->ltypeScale=1.;insert->visible=true;author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(1.,true))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
    if(!copy(prefix+"direct"+std::to_string(route)+"-r12-corrected-"+std::to_string(mode)+".dxf"))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
   }
   if(route==1u) {
    insert->eType=DRW::POINT;insert->ltypeScale=1.;insert->visible=true;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1015,binary) || author.written || !preserved())return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
    insert->eType=DRW::INSERT;author.written=false;
    if(!writer.write(&author,DRW::AC1015,binary) || !author.written || !check(1.,true))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
   }
   if(route==2u) {
    // Preserve POINT's existing refusal for further-derived INSERTs, then
    // retry the same writer through the admitted direct INSERT entry.
    author.route=3u;insert->ltypeScale=1.;insert->visible=true;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1015,binary) || author.written || !preserved())return false;
    author.route=2u;author.written=false;
    if(!writer.write(&author,DRW::AC1015,binary) || !author.written || !check(1.,true))return false;
   }
   for(auto version:{DRW::AC1014,DRW::AC1015})for(unsigned mode=0u;mode<=3u;++mode) {
    const double scale=(mode&1u)?2.5:1.;const bool visible=(mode&2u)==0u;
    insert->ltypeScale=scale;insert->visible=visible;author.written=false;
    if(!writer.write(&author,version,binary) || !author.written || !check(scale,visible))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
    if(!copy(prefix+"direct"+std::to_string(route)+(version==DRW::AC1014?"-r14-":"-r2000-")+std::to_string(mode)+".dxf"))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
   }
  }
  dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock)return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
  DRW_Insert* insert=nullptr;for(auto* entity:data.mBlock->ent)if(auto* value=dynamic_cast<DRW_Insert*>(entity)){if(insert)return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);insert=value;}if(!insert)return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
  if(insert->attlist.size()!=1u || !insert->attlist.front() || !insert->seqEndEntity)return false;
  if(!adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !check(1.,true))return false;
  if(!copy(prefix+"adapter-r12-default.dxf"))return false;
  for(unsigned mode=1u;mode<=3u;++mode) {
   insert->ltypeScale=(mode&1u)?2.5:1.;insert->visible=(mode&2u)==0u;
   const auto ih=insert->handle,ah=insert->attlist.front()->handle,sh=insert->seqEndEntity->handle;
   if(!seed() || adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !preserved()
      || insert->handle!=ih || insert->attlist.front()->handle!=ah || insert->seqEndEntity->handle!=sh)return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
   insert->ltypeScale=1.;insert->visible=true;
   if(!adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !check(1.,true))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
   if(!copy(prefix+"adapter-r12-corrected-"+std::to_string(mode)+".dxf"))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
  }
  for(auto version:{DRW::AC1014,DRW::AC1015})for(unsigned mode=0u;mode<=3u;++mode) {
   const double scale=(mode&1u)?2.5:1.;const bool visible=(mode&2u)==0u;insert->ltypeScale=scale;insert->visible=visible;
   if(!adapter.fileExport(output.string(),version,binary,&data,false) || !check(scale,visible))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
   if(!copy(prefix+"adapter"+(version==DRW::AC1014?"-r14-":"-r2000-")+std::to_string(mode)+".dxf"))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
  }
 }
 return true;
}
}

namespace {
class CustomColorLine final : public DRW_Line {};
class ColorLineAuthor final : public LC3CompatCheck {
public:
 ColorLineAuthor(dxfRW& writer,unsigned mode):output(writer),route(mode) {
  for(auto* line:{&plain,static_cast<DRW_Line*>(&derived)}) {
   line->basePoint={1.,2.,3.};line->secPoint={4.,5.,6.};line->color=3;
  }
 }
 DRW_Line* selected() {return route>=2u?static_cast<DRW_Line*>(&derived):&plain;}
 void writeEntities() override {
  if(route==1u || route==3u) {DRW_Point* base=selected();written=output.writePoint(base);}
  else written=output.writeLine(selected());
 }
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;unsigned route;DRW_Line plain;CustomColorLine derived;bool written=false;
};
class ColorLineReader final : public LC3CompatCheck {
public:
 void addLine(const DRW_Line& line) override {
  ++count;color=line.color;rgb=line.color24;name=line.colorName;
  geometry=line.basePoint.x==1. && line.basePoint.y==2. && line.basePoint.z==3.
   && line.secPoint.x==4. && line.secPoint.y==5. && line.secPoint.z==6.;
 }
 unsigned count=0;int color=0,rgb=-2;bool geometry=false;std::string name;
};
bool oldLineColorNameControls(const std::filesystem::path& directory) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;~Cleanup(){std::error_code e;std::filesystem::remove_all(root,e);}} cleanup{directory};
 const auto output=directory/"output.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](const std::string& name) {dxfRW reader(output.string().c_str());ColorLineReader sink;
  return reader.read(&sink,false) && sink.count==1u && sink.color==3 && sink.rgb==-1 && sink.geometry && sink.name==name;};
 const auto same=[&](const DRW_Line& a,const DRW_Line& b) {
  const auto coord=[](const DRW_Coord& x,const DRW_Coord& y) {return x.x==y.x && x.y==y.y && x.z==y.z;};
  const auto& ap=a.proxyGraphicsProvenance();const auto& bp=b.proxyGraphicsProvenance();
  return a.eType==b.eType && a.handle==b.handle && a.parentHandle==b.parentHandle && a.space==b.space
   && a.layer==b.layer && a.lineType==b.lineType && a.material==b.material && a.color==b.color
   && a.lWeight==b.lWeight && a.ltypeScale==b.ltypeScale && a.visible==b.visible
   && a.numProxyGraph==b.numProxyGraph && a.proxyGraphics==b.proxyGraphics
   && ap.origin==bp.origin && ap.encoding==bp.encoding && ap.sourceVersion==bp.sourceVersion
   && ap.sourceCodePage==bp.sourceCodePage && ap.countCode==bp.countCode
   && ap.declaredByteCount==bp.declaredByteCount && ap.replayAuthorized==bp.replayAuthorized
   && ap.resourceIndicesRemappedForDxf==bp.resourceIndicesRemappedForDxf
   && a.color24==b.color24 && a.colorName==b.colorName && a.transparency==b.transparency
   && a.plotStyle==b.plotStyle && a.shadow==b.shadow && a.shadowHandle==b.shadowHandle
   && a.fullVisualStyleHandle==b.fullVisualStyleHandle && a.faceVisualStyleHandle==b.faceVisualStyleHandle
   && a.edgeVisualStyleHandle==b.edgeVisualStyleHandle && a.reactorHandles==b.reactorHandles
   && a.xDictHandle==b.xDictHandle && a.haveExtrusion==b.haveExtrusion
   && a.hasDataStorageRecord==b.hasDataStorageRecord && a.dataStorageHandle==b.dataStorageHandle
   && a.dataStorageHandleKey==b.dataStorageHandleKey && a.dataStorageData==b.dataStorageData
   && a.dataStorageSegmentIndex==b.dataStorageSegmentIndex && a.dataStorageSchemaIndex==b.dataStorageSchemaIndex
   && a.hasDataStoragePayloadMarker==b.hasDataStoragePayloadMarker
   && a.dataStoragePayloadMarkerOffset==b.dataStoragePayloadMarkerOffset
   && a.dataStoragePayloadMarkerLength==b.dataStoragePayloadMarkerLength
   && a.dataStoragePayloadMarkerSection==b.dataStoragePayloadMarkerSection
   && a.hasDataStorageBinaryData()==b.hasDataStorageBinaryData() && a.dwgReactorCount()==b.dwgReactorCount()
   && a.dwgXDictionaryFlag()==b.dwgXDictionaryFlag() && a.hasDwgCommonLinkTail()==b.hasDwgCommonLinkTail()
   && a.dwgLayerHandle()==b.dwgLayerHandle() && a.dwgLayerHandle64()==b.dwgLayerHandle64()
   && a.dwgLayerHandleRole()==b.dwgLayerHandleRole() && a.dwgLinetypeHandle()==b.dwgLinetypeHandle()
   && a.hasDwgAcDbColorHandle()==b.hasDwgAcDbColorHandle() && a.dwgAcDbColorHandle()==b.dwgAcDbColorHandle()
   && a.appData.empty() && b.appData.empty() && a.extData.empty() && b.extData.empty()
   && a.pendingAppIdResolutions.empty() && b.pendingAppIdResolutions.empty()
   && a.pendingLayerRefResolutions.empty() && b.pendingLayerRefResolutions.empty()
   && coord(a.basePoint,b.basePoint) && coord(a.secPoint,b.secPoint) && coord(a.extPoint,b.extPoint)
   && a.thickness==b.thickness && a.xAxisAngle==b.xAxisAngle;
 };
 for(bool binary:{false,true}) {
  dxfRW writer(output.string().c_str());ColorLineAuthor author(writer,0u);
  for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
   author.plain.colorName="Palette$Blue";author.written=false;
   const DRW_Line before=author.plain;
   if(!seed() || writer.write(&author,version,binary) || author.written || !preserved()
      || !same(author.plain,before))return false;
   author.plain.colorName.clear();author.written=false;
   if(!writer.write(&author,version,binary) || !author.written || !check(""))return false;
  }
  author.plain.colorName="Palette$Blue";author.written=false;
  if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check("Palette$Blue"))return false;
 }
 return true;
}
class RoutedColorLineSubtypeAuthor final : public LC3CompatCheck {
public:
 RoutedColorLineSubtypeAuthor(dxfRW& writer,bool threeD,int rgb):output(writer),isThreeD(threeD) {
  ray.basePoint={1.,2.,0.};ray.secPoint={0.6,0.8,0.};ray.color24=rgb;
  line3d.basePoint={1.,2.,3.};line3d.secPoint={4.,5.,6.};line3d.color24=rgb;
 }
 void writeEntities() override {DRW_Line* base=isThreeD?static_cast<DRW_Line*>(&line3d):static_cast<DRW_Line*>(&ray);written=output.writeLine(base);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;bool isThreeD;DRW_Ray ray;DRW_3DLine line3d;bool written=false;
};
class RoutedColorLineSubtypeReader final : public LC3CompatCheck {
public:
 void addRay(const DRW_Ray& ray) override {
  ++rays;rayGeometry=ray.basePoint.x==1. && ray.basePoint.y==2.
   && std::fabs(ray.secPoint.x-0.6)<1e-10 && std::fabs(ray.secPoint.y-0.8)<1e-10;
 }
 void add3DLine(const DRW_3DLine& line) override {
  ++lines3d;lineGeometry=line.basePoint.x==1. && line.basePoint.y==2. && line.basePoint.z==3.
   && line.secPoint.x==4. && line.secPoint.y==5. && line.secPoint.z==6.;
 }
 unsigned rays=0,lines3d=0;bool rayGeometry=false,lineGeometry=false;
};
bool oldLineTrueColorControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](int rgb) {dxfRW reader(output.string().c_str());ColorLineReader sink;return reader.read(&sink,false) && sink.count==1u && sink.color==3 && sink.rgb==rgb && sink.geometry;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 for(int rgb:{0,0x336699}) {
  const auto source=directory/(rgb==0?"black-source.dxf":"rgb-source.dxf");
  {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n0\nENDSEC\n"
   "0\nSECTION\n2\nENTITIES\n0\nLINE\n100\nAcDbEntity\n8\n0\n62\n3\n420\n"<<rgb<<"\n100\nAcDbLine\n10\n1\n20\n2\n30\n3\n11\n4\n21\n5\n31\n6\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
  for(bool binary:{false,true}) {
   const std::string prefix=std::string(rgb==0?"black":"rgb")+(binary?"-binary-":"-ascii-");
   for(unsigned route=0;route<4u;++route) {
    dxfRW writer(output.string().c_str());ColorLineAuthor author(writer,route);
    for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
     author.selected()->color24=rgb;author.written=false;
     if(!seed() || writer.write(&author,version,binary) || author.written || !preserved())return false;
     author.selected()->color24=-1;author.written=false;
     if(!writer.write(&author,version,binary) || !author.written || !check(-1))return false;
     const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
     if(!copy(prefix+"direct"+std::to_string(route)+"-"+rev+"-corrected.dxf"))return false;
    }
    author.selected()->color24=rgb;author.written=false;
    if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(rgb))return false;
    if(!copy(prefix+"direct"+std::to_string(route)+"-r2004.dxf"))return false;
    if(route==0u) {
     author.plain.eType=DRW::POINT;author.plain.color24=-1;author.written=false;
     if(!seed() || writer.write(&author,DRW::AC1018,binary) || author.written || !preserved())return false;
     author.plain.eType=DRW::LINE;author.written=false;
     if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(-1))return false;
    }
   }
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
    auto* line=dynamic_cast<DRW_Line*>(data.mBlock->ent.front());
    if(!line || line->eType!=DRW::LINE || line->color!=3 || line->color24!=rgb)return false;
    if(!seed() || adapter.fileExport(output.string(),version,binary,&data,false) || !preserved())return false;
    line->color24=-1;
    if(!adapter.fileExport(output.string(),version,binary,&data,false) || !check(-1))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
    if(!copy(prefix+"adapter-"+rev+"-corrected.dxf"))return false;
   }
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false))return false;
   if(!adapter.fileExport(output.string(),DRW::AC1018,binary,&data,false) || !check(rgb))return false;
   if(!copy(prefix+"adapter-r2004.dxf"))return false;
   // These exact derived entities keep their established, separate writers.
   dxfRW rayWriter(output.string().c_str());RoutedColorLineSubtypeAuthor ray(rayWriter,false,rgb);
   if(!rayWriter.write(&ray,DRW::AC1014,binary) || !ray.written)return false;
   {dxfRW reader(output.string().c_str());RoutedColorLineSubtypeReader sink;
    if(!reader.read(&sink,false) || sink.rays!=1u || sink.lines3d!=0u || !sink.rayGeometry)return false;}
   dxfRW line3dWriter(output.string().c_str());RoutedColorLineSubtypeAuthor line3d(line3dWriter,true,rgb);
   if(!line3dWriter.write(&line3d,DRW::AC1015,binary) || !line3d.written)return false;
   {dxfRW reader(output.string().c_str());RoutedColorLineSubtypeReader sink;
    if(!reader.read(&sink,false) || sink.rays!=0u || sink.lines3d!=1u || !sink.lineGeometry)return false;}
  }
 }
 return true;
}
}

namespace {
class R12DerivedCircle final : public DRW_Circle {};
class R12CircleLossAuthor final : public LC3CompatCheck {
public:
 R12CircleLossAuthor(dxfRW& out,unsigned mode):output(out),route(mode) {
  for(auto* c:{&circle,static_cast<DRW_Circle*>(&derived)}) {c->basePoint={1.,2.,3.};c->radious=4.;}
 }
 DRW_Circle* selected() {return route>=2u?static_cast<DRW_Circle*>(&derived):&circle;}
 void writeEntities() override {if(route%2u) {DRW_Point* p=selected();written=output.writePoint(p);} else written=output.writeCircle(selected());}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;unsigned route;DRW_Circle circle;R12DerivedCircle derived;bool written=false;
};
class R12CircleLossReader final : public LC3CompatCheck {
public:
 void addCircle(const DRW_Circle& c) override {++count;scale=c.ltypeScale;visible=c.visible;geometry=c.basePoint.x==1. && c.basePoint.y==2. && c.basePoint.z==3. && c.radious==4.;}
 void addArc(const DRW_Arc& a) override {++arcs;arcGeometry=a.radious==4. && a.basePoint.x==1.;}
 unsigned count=0,arcs=0;double scale=0.;bool visible=false,geometry=false,arcGeometry=false;
};
class R12ArcRouteAuthor final : public LC3CompatCheck {
public:
 R12ArcRouteAuthor(dxfRW& out,bool viaPoint):output(out),point(viaPoint) {arc.basePoint={1.,2.,3.};arc.radious=4.;arc.staangle=0.;arc.endangle=1.;arc.ltypeScale=2.5;arc.visible=false;}
 void writeEntities() override {if(point){DRW_Point* p=&arc;written=output.writePoint(p);} else {DRW_Circle* c=&arc;written=output.writeCircle(c);}}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;bool point;DRW_Arc arc;bool written=false;
};
bool r12CircleLossControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf",source=directory/"source.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](double scale,bool visible) {dxfRW reader(output.string().c_str());R12CircleLossReader sink;return reader.read(&sink,false) && sink.count==1u && sink.arcs==0u && sink.geometry && sink.scale==scale && sink.visible==visible;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n"
 "0\nSECTION\n2\nENTITIES\n0\nCIRCLE\n100\nAcDbEntity\n8\n0\n48\n2.5\n60\n1\n100\nAcDbCircle\n10\n1\n20\n2\n30\n3\n40\n4\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
 for(bool binary:{false,true}) {
  const std::string prefix=binary?"binary-":"ascii-";
  for(unsigned route=0;route<4u;++route) {
   dxfRW writer(output.string().c_str());R12CircleLossAuthor author(writer,route);
   if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(1.,true))return false;
   if(route==0u) {
    author.circle.eType=DRW::POINT;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1015,binary) || author.written || !preserved())return false;
    author.circle.eType=DRW::CIRCLE;author.written=false;
    if(!writer.write(&author,DRW::AC1015,binary) || !author.written || !check(1.,true))return false;
   }
   for(unsigned mode=1;mode<=3u;++mode) {
    author.selected()->ltypeScale=(mode&1u)?2.5:1.;author.selected()->visible=(mode&2u)==0u;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved())return (std::cerr<<"CIRCLE refusal line "<<__LINE__<<'\n',false);
    author.selected()->ltypeScale=1.;author.selected()->visible=true;author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(1.,true))return (std::cerr<<"CIRCLE retry line "<<__LINE__<<'\n',false);
    if(!copy(prefix+"direct"+std::to_string(route)+"-r12-"+std::to_string(mode)+".dxf"))return false;
    for(auto version:{DRW::AC1014,DRW::AC1015}) {
     const double scale=(mode&1u)?2.5:1.;const bool visible=(mode&2u)==0u;
     author.selected()->ltypeScale=scale;author.selected()->visible=visible;author.written=false;
     if(!writer.write(&author,version,binary) || !author.written || !check(scale,visible))return (std::cerr<<"CIRCLE modern line "<<__LINE__<<'\n',false);
     if(!copy(prefix+"direct"+std::to_string(route)+(version==DRW::AC1014?"-r14-":"-r2000-")+std::to_string(mode)+".dxf"))return false;
    }
   }
  }
  for(unsigned mode=1;mode<=3u;++mode) {
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
   auto* c=dynamic_cast<DRW_Circle*>(data.mBlock->ent.front());if(!c || c->eType!=DRW::CIRCLE)return false;
   c->ltypeScale=(mode&1u)?2.5:1.;c->visible=(mode&2u)==0u;
   if(!seed() || adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !preserved())return false;
   c->ltypeScale=1.;c->visible=true;
   if(!adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !check(1.,true))return false;
   if(!copy(prefix+"adapter-r12-"+std::to_string(mode)+".dxf"))return false;
   for(auto version:{DRW::AC1014,DRW::AC1015}) {
    const double scale=(mode&1u)?2.5:1.;const bool visible=(mode&2u)==0u;c->ltypeScale=scale;c->visible=visible;
    if(!adapter.fileExport(output.string(),version,binary,&data,false) || !check(scale,visible))return false;
    if(!copy(prefix+"adapter"+(version==DRW::AC1014?"-r14-":"-r2000-")+std::to_string(mode)+".dxf"))return false;
   }
  }
  // The exact ARC route remains separate; its existing nondefault-field loss
  // is outside the selected CIRCLE policy and remains unqualified.
  for(bool point:{false,true}) {dxfRW writer(output.string().c_str());R12ArcRouteAuthor arc(writer,point);
   if(!writer.write(&arc,DRW::AC1009,binary) || !arc.written)return false;
   dxfRW reader(output.string().c_str());R12CircleLossReader sink;
   if(!reader.read(&sink,false) || sink.arcs!=1u || sink.count!=0u || !sink.arcGeometry)return false;
  }
 }
 return true;
}
}

namespace {
class R12DerivedPolyline final : public DRW_Polyline {};
class R12PolylineLossAuthor final : public LC3CompatCheck {
public:
 R12PolylineLossAuthor(dxfRW& out,unsigned mode):output(out),route(mode) {
  for(auto* p:{&poly,static_cast<DRW_Polyline*>(&derived)}) {
   p->handle=0xb100u;p->addVertex(DRW_Vertex(1.,2.,0.,0.));p->addVertex(DRW_Vertex(4.,5.,0.,0.));
   p->vertlist[0]->handle=0xb101u;p->vertlist[1]->handle=0xb102u;
   p->seqEndEntity=std::make_shared<DRW_SeqEnd>();p->seqEndEntity->handle=0xb103u;
  }
 }
 DRW_Polyline* selected(){return route>=2u?static_cast<DRW_Polyline*>(&derived):&poly;}
 bool unchanged() {auto* p=selected();return p->handle==0xb100u && p->vertlist.size()==2u && p->vertlist[0]->handle==0xb101u && p->vertlist[1]->handle==0xb102u && p->seqEndEntity && p->seqEndEntity->handle==0xb103u;}
 void writeEntities() override {if(route%2u){DRW_Point* point=selected();written=output.writePoint(point);}else written=output.writePolyline(selected());}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;unsigned route;DRW_Polyline poly;R12DerivedPolyline derived;bool written=false;
};
class R12PolylineLossReader final : public LC3CompatCheck {
public:
 void addPolyline(const DRW_Polyline& p) override {++count;scale=p.ltypeScale;visible=p.visible;flags=p.flags;vertices=p.vertlist.size();footer=static_cast<bool>(p.seqEndEntity);geometry=p.flags==0 && p.vertlist.size()==2u && p.vertlist[0] && p.vertlist[1] && p.vertlist[0]->basePoint.x==1. && p.vertlist[0]->basePoint.y==2. && p.vertlist[1]->basePoint.x==4. && p.vertlist[1]->basePoint.y==5.;}
 unsigned count=0;std::size_t vertices=0;int flags=0;double scale=0.;bool visible=false,geometry=false,footer=false;
};
class R12PolylineEllipseAuthor final : public LC3CompatCheck {
public:
 R12PolylineEllipseAuthor(dxfRW& out,bool tilted,bool nondefault):output(out) {
  ellipse.basePoint={1.,2.,tilted?3.:0.};ellipse.secPoint={4.,0.,0.};ellipse.ratio=.5;ellipse.staparam=0.;ellipse.endparam=1.;
  if(nondefault){ellipse.ltypeScale=2.5;ellipse.visible=false;}
 }
 void writeEntities() override {written=output.writeEllipse(&ellipse);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;DRW_Ellipse ellipse;bool written=false;
};
bool r12PolylineLossControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf",source=directory/"source.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](double scale,bool visible) {dxfRW reader(output.string().c_str());R12PolylineLossReader sink;return reader.read(&sink,false) && sink.count==1u && sink.geometry && sink.footer && sink.scale==scale && sink.visible==visible;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n"
 "0\nSECTION\n2\nENTITIES\n0\nPOLYLINE\n5\nB100\n100\nAcDbEntity\n8\n0\n48\n2.5\n60\n1\n100\nAcDb2dPolyline\n66\n1\n10\n0\n20\n0\n30\n0\n70\n0\n"
 "0\nVERTEX\n5\nB101\n100\nAcDbEntity\n8\n0\n100\nAcDbVertex\n100\nAcDb2dVertex\n10\n1\n20\n2\n30\n0\n70\n0\n"
 "0\nVERTEX\n5\nB102\n100\nAcDbEntity\n8\n0\n100\nAcDbVertex\n100\nAcDb2dVertex\n10\n4\n20\n5\n30\n0\n70\n0\n0\nSEQEND\n5\nB103\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
 for(bool binary:{false,true}) {
  const std::string prefix=binary?"binary-":"ascii-";
  for(unsigned route=0;route<3u;++route) {
   dxfRW writer(output.string().c_str());R12PolylineLossAuthor author(writer,route);
   if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !author.unchanged() || !check(1.,true))return (std::cerr<<"POLYLINE default "<<__LINE__<<'\n',false);
   for(unsigned mode=1;mode<=3u;++mode) {
    author.selected()->ltypeScale=(mode&1u)?2.5:1.;author.selected()->visible=(mode&2u)==0u;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved() || !author.unchanged())return (std::cerr<<"POLYLINE refuse "<<__LINE__<<'\n',false);
    author.selected()->ltypeScale=1.;author.selected()->visible=true;author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !author.unchanged() || !check(1.,true))return (std::cerr<<"POLYLINE retry "<<__LINE__<<'\n',false);
    if(!copy(prefix+"direct"+std::to_string(route)+"-r12-"+std::to_string(mode)+".dxf"))return false;
    for(auto version:{DRW::AC1014,DRW::AC1015}) {
     const double scale=(mode&1u)?2.5:1.;const bool visible=(mode&2u)==0u;
     author.selected()->ltypeScale=scale;author.selected()->visible=visible;author.written=false;
     if(!writer.write(&author,version,binary) || !author.written || !author.unchanged() || !check(scale,visible))return (std::cerr<<"POLYLINE modern "<<__LINE__<<'\n',false);
     if(!copy(prefix+"direct"+std::to_string(route)+(version==DRW::AC1014?"-r14-":"-r2000-")+std::to_string(mode)+".dxf"))return false;
    }
   }
   if(route==0u) {
    author.poly.eType=DRW::LINE;author.poly.ltypeScale=2.5;author.poly.visible=true;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved() || !author.unchanged())return false;
    author.poly.ltypeScale=1.;author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !author.unchanged() || !check(1.,true))return false;
   }
  }
  // Caller-derived polyline through POINT remains unsupported by pre-existing dispatch.
  {dxfRW writer(output.string().c_str());R12PolylineLossAuthor author(writer,3u);
   if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved() || !author.unchanged())return false;
   author.route=2u;author.written=false;if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !author.unchanged() || !check(1.,true))return false;}
  for(unsigned mode=1;mode<=3u;++mode) {
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
   auto* p=dynamic_cast<DRW_Polyline*>(data.mBlock->ent.front());if(!p || p->eType!=DRW::POLYLINE || p->vertlist.size()!=2u || !p->seqEndEntity
      || p->handle!=0xb100u || p->vertlist[0]->handle!=0xb101u || p->vertlist[1]->handle!=0xb102u
      || p->seqEndEntity->handle!=0xb103u)return (std::cerr<<"POLYLINE adapter handles "<<__LINE__<<'\n',false);
   const auto parent=p->handle,v0=p->vertlist[0]->handle,v1=p->vertlist[1]->handle,seq=p->seqEndEntity?p->seqEndEntity->handle:0u;
   const auto unchanged=[&]{return p->handle==parent && p->vertlist[0]->handle==v0 && p->vertlist[1]->handle==v1 && (p->seqEndEntity?p->seqEndEntity->handle:0u)==seq;};
   p->ltypeScale=(mode&1u)?2.5:1.;p->visible=(mode&2u)==0u;
   if(!seed() || adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !preserved() || !unchanged())return false;
   p->ltypeScale=1.;p->visible=true;if(!adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !unchanged() || !check(1.,true))return false;
   if(!copy(prefix+"adapter-r12-"+std::to_string(mode)+".dxf"))return false;
   for(auto version:{DRW::AC1014,DRW::AC1015}) {
    const double scale=(mode&1u)?2.5:1.;const bool visible=(mode&2u)==0u;p->ltypeScale=scale;p->visible=visible;
    if(!adapter.fileExport(output.string(),version,binary,&data,false) || !unchanged() || !check(scale,visible))return false;
    if(!copy(prefix+"adapter"+(version==DRW::AC1014?"-r14-":"-r2000-")+std::to_string(mode)+".dxf"))return false;
   }
  }
  // Default closed and 3D classic POLYLINE topology still writes on R12.
  for(int flags:{1,8}) {dxfRW writer(output.string().c_str());R12PolylineLossAuthor author(writer,0u);
   author.poly.flags=flags;if(flags==8)for(auto& v:author.poly.vertlist)v->flags=32;
   if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !author.unchanged())return false;
   dxfRW reader(output.string().c_str());R12PolylineLossReader sink;
   if(!reader.read(&sink,false) || sink.count!=1u || sink.flags!=flags || sink.vertices!=2u || !sink.footer)return false;
  }
  // Existing ellipse fallback behavior is unchanged; its property fidelity is unqualified.
  for(bool tilted:{false,true})for(bool nondefault:{false,true}) {dxfRW writer(output.string().c_str());R12PolylineEllipseAuthor ellipse(writer,tilted,nondefault);
   if(!writer.write(&ellipse,DRW::AC1009,binary) || !ellipse.written)return false;}
 }
 return true;
}
}

namespace {
class PrimitiveNameAuthor final : public LC3CompatCheck {
public:
 PrimitiveNameAuthor(dxfRW& w,unsigned k):writer(w),kind(k) {
  for(DRW_Point* p:{&point,static_cast<DRW_Point*>(&circle),static_cast<DRW_Point*>(&arc)})
   {p->basePoint={1.,2.,3.};p->color=3;p->color24=-1;}
  circle.radious=4.;arc.radious=4.;arc.staangle=0.25;arc.endangle=1.25;
 }
 DRW_Point& selected(){return kind==0u?point:kind==1u?static_cast<DRW_Point&>(circle):static_cast<DRW_Point&>(arc);}
 void writeEntities() override {written=kind==0u?writer.writePoint(&point):kind==1u?writer.writeCircle(&circle):writer.writeArc(&arc);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& writer;unsigned kind;bool written=false;DRW_Point point;DRW_Circle circle;DRW_Arc arc;
};
class PrimitiveNameReader final : public LC3CompatCheck {
public:
 void addPoint(const DRW_Point& p) override {capture(p,0u);}
 void addCircle(const DRW_Circle& p) override {capture(p,1u);geometry=geometry && p.radious==4.;}
 void addArc(const DRW_Arc& p) override {capture(p,2u);geometry=geometry && p.radious==4.
  && std::fabs(p.staangle-0.25)<1e-10 && std::fabs(p.endangle-1.25)<1e-10;}
 void capture(const DRW_Point& p,unsigned k){++count;kind=k;name=p.colorName;
  geometry=p.color==3 && p.color24==-1 && p.basePoint.x==1. && p.basePoint.y==2. && p.basePoint.z==3.;}
 unsigned count=0,kind=3;bool geometry=false;std::string name;
};
bool oldPrimitiveColorNameControls(const std::filesystem::path& directory) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;~Cleanup(){std::error_code e;std::filesystem::remove_all(root,e);}} cleanup{directory};
 const auto output=directory/"output.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](unsigned kind,const std::string& name) {dxfRW reader(output.string().c_str());PrimitiveNameReader sink;
  return reader.read(&sink,false) && sink.count==1u && sink.kind==kind && sink.geometry && sink.name==name;};
 for(bool binary:{false,true}) for(unsigned kind=0;kind<3u;++kind) {
  dxfRW writer(output.string().c_str());PrimitiveNameAuthor author(writer,kind);
  for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
   auto& p=author.selected();p.colorName="Palette$Blue";author.written=false;
   const auto oldType=p.eType;const auto oldHandle=p.handle;const auto oldLayer=p.layer;const auto oldLineType=p.lineType;
   if(!seed() || writer.write(&author,version,binary) || author.written || !preserved()
      || p.eType!=oldType || p.handle!=oldHandle || p.layer!=oldLayer || p.lineType!=oldLineType
      || p.colorName!="Palette$Blue" || p.color!=3 || p.color24!=-1
      || p.basePoint.x!=1. || p.basePoint.y!=2. || p.basePoint.z!=3.
      || author.circle.radious!=4. || author.arc.radious!=4.
      || author.arc.staangle!=0.25 || author.arc.endangle!=1.25)return false;
   p.colorName.clear();author.written=false;
   if(!writer.write(&author,version,binary) || !author.written || !check(kind,""))return false;
  }
  author.selected().colorName="Palette$Blue";author.written=false;
  if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(kind,"Palette$Blue"))return false;
  if(kind==1u) {
   // Preserve R12 diagnostic precedence when both scale and color name would be lost.
   author.circle.ltypeScale=2.5;author.circle.colorName="Palette$Blue";author.written=false;
   if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved()
      || writer.leftOut().count("CIRCLE (linetype scale or visibility is not preserved by this DXF writer)")!=1u
      || writer.leftOut().count("CIRCLE (color name is not preserved by this DXF writer)")!=0u)return false;
   author.circle.ltypeScale=1.;author.written=false;
   if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved()
      || writer.leftOut().count("CIRCLE (color name is not preserved by this DXF writer)")!=1u)return false;
   author.circle.colorName.clear();author.written=false;
   if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(kind,""))return false;
  }
 }
 return true;
}

class PrimitiveAlphaAuthor final : public LC3CompatCheck {
public:
 PrimitiveAlphaAuthor(dxfRW& w,unsigned k):writer(w),kind(k) {
  for(DRW_Point* p:{static_cast<DRW_Point*>(&line),static_cast<DRW_Point*>(&circle),static_cast<DRW_Point*>(&arc)})
   {p->basePoint={1.,2.,3.};p->color=3;}
  line.secPoint={4.,5.,6.};circle.radious=arc.radious=4.;arc.staangle=0.25;arc.endangle=1.25;
 }
 DRW_Point& selected(){return kind==0u?static_cast<DRW_Point&>(line):kind==1u?static_cast<DRW_Point&>(circle):static_cast<DRW_Point&>(arc);}
 void writeEntities() override {written=kind==0u?writer.writeLine(&line):kind==1u?writer.writeCircle(&circle):writer.writeArc(&arc);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& writer;unsigned kind;bool written=false;DRW_Line line;DRW_Circle circle;DRW_Arc arc;
};
class PrimitiveAlphaReader final : public LC3CompatCheck {
public:
 void addLine(const DRW_Line& p) override {capture(p,0u);geometry=geometry && p.secPoint.x==4. && p.secPoint.y==5. && p.secPoint.z==6.;}
 void addCircle(const DRW_Circle& p) override {capture(p,1u);geometry=geometry && p.radious==4.;}
 void addArc(const DRW_Arc& p) override {capture(p,2u);geometry=geometry && p.radious==4.
  && std::fabs(p.staangle-0.25)<1e-10 && std::fabs(p.endangle-1.25)<1e-10;}
 void capture(const DRW_Point& p,unsigned k){++count;kind=k;alpha=p.transparency;weight=DRW_LW_Conv::lineWidth2dxfInt(p.lWeight);
  geometry=p.color==3 && p.basePoint.x==1. && p.basePoint.y==2. && p.basePoint.z==3.;}
 unsigned count=0,kind=3;int alpha=-2,weight=-4;bool geometry=false;
};
bool oldPrimitiveAlphaControls(const std::filesystem::path& directory) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;~Cleanup(){std::error_code e;std::filesystem::remove_all(root,e);}} cleanup{directory};
 const auto output=directory/"output.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](unsigned kind,int alpha) {dxfRW reader(output.string().c_str());PrimitiveAlphaReader sink;
  return reader.read(&sink,false) && sink.count==1u && sink.kind==kind && sink.geometry && sink.alpha==alpha;};
 for(bool binary:{false,true}) for(unsigned kind=0;kind<3u;++kind) {
  dxfRW writer(output.string().c_str());PrimitiveAlphaAuthor author(writer,kind);
  for(int alpha:{0x02000000,0x02000080,0x020000ff,0x03000000,0x03000080,0x030000ff,-1}) {
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    auto& p=author.selected();p.transparency=alpha;author.written=false;
    const auto type=p.eType;const auto handle=p.handle;const auto layer=p.layer;const auto lineType=p.lineType;
    if(!seed() || writer.write(&author,version,binary) || author.written || !preserved()
       || p.eType!=type || p.handle!=handle || p.layer!=layer || p.lineType!=lineType
       || p.transparency!=alpha || p.color!=3 || p.basePoint.x!=1. || p.basePoint.y!=2. || p.basePoint.z!=3.
       || author.line.secPoint.x!=4. || author.line.secPoint.y!=5. || author.line.secPoint.z!=6.
       || author.circle.radious!=4. || author.arc.radious!=4. || author.arc.staangle!=0.25 || author.arc.endangle!=1.25)return false;
    p.transparency=DRW::Opaque;author.written=false;
    if(!writer.write(&author,version,binary) || !author.written || !check(kind,0))return false;
   }
   author.selected().transparency=alpha;author.written=false;
   const int decoded=0x03000000 | (alpha==-1?0:(alpha&0xff));
   if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(kind,decoded))return false;
  }
  for(int inherited:{0,0x01000000}) {
   author.selected().transparency=inherited;author.written=false;
   if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(kind,0))return false;
  }
  auto& p=author.selected();p.transparency=0x03000080;p.colorName="Palette$Blue";author.written=false;
  const std::string label=kind==0u?"LINE":kind==1u?"CIRCLE":"ARC";
  if(!seed() || writer.write(&author,DRW::AC1015,binary) || author.written || !preserved()
     || writer.leftOut().count(label+" (color name is not preserved by this DXF writer)")!=1u)return false;
  p.colorName.clear();p.color24=0;author.written=false;
  const std::string truecolorReason=kind==1u?"DXF before R2004 cannot represent truecolor":"truecolor is not preserved by this DXF writer";
  if(writer.write(&author,DRW::AC1015,binary) || author.written || !preserved()
     || writer.leftOut().count(label+" ("+truecolorReason+")")!=1u)return false;
  p.color24=-1;author.written=false;
  if(writer.write(&author,DRW::AC1015,binary) || author.written || !preserved()
     || writer.leftOut().count(label+" (explicit transparency is not retained for this DXF target)")!=1u)return false;
  if(kind!=2u) {
   p.ltypeScale=2.5;author.written=false;
   const std::string scaleReason=kind==0u?"R12 cannot represent nondefault linetype scale or visibility":"linetype scale or visibility is not preserved by this DXF writer";
   if(writer.write(&author,DRW::AC1009,binary) || author.written || !preserved()
      || writer.leftOut().count(label+" ("+scaleReason+")")!=1u)return false;
   p.ltypeScale=1.;
  }
  p.transparency=0;author.written=false;
  if(!writer.write(&author,DRW::AC1015,binary) || !author.written || !check(kind,0))return false;
 }
 return true;
}

bool oldPrimitiveLineweightControls(const std::filesystem::path& directory) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;~Cleanup(){std::error_code e;std::filesystem::remove_all(root,e);}} cleanup{directory};
 const auto output=directory/"output.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](unsigned kind,int weight) {dxfRW reader(output.string().c_str());PrimitiveAlphaReader sink;
  return reader.read(&sink,false) && sink.count==1u && sink.kind==kind && sink.geometry && sink.weight==weight;};
 for(bool binary:{false,true}) for(unsigned kind=0;kind<3u;++kind) {
  dxfRW writer(output.string().c_str());PrimitiveAlphaAuthor author(writer,kind);auto& p=author.selected();
  for(int index=0;index<=23;++index) {
   const auto weight=static_cast<DRW_LW_Conv::lineWidth>(index);const int dxfWeight=DRW_LW_Conv::lineWidth2dxfInt(weight);
   for(auto version:{DRW::AC1009,DRW::AC1014}) {
    p.lWeight=weight;author.written=false;const auto type=p.eType;const auto handle=p.handle;
    if(!seed() || writer.write(&author,version,binary) || author.written || !preserved()
       || p.eType!=type || p.handle!=handle || p.lWeight!=weight || p.color!=3
       || p.basePoint.x!=1. || p.basePoint.y!=2. || p.basePoint.z!=3.
       || author.line.secPoint.x!=4. || author.line.secPoint.y!=5. || author.line.secPoint.z!=6.
       || author.circle.radious!=4. || author.arc.radious!=4. || author.arc.staangle!=0.25 || author.arc.endangle!=1.25)return false;
    p.lWeight=DRW_LW_Conv::widthByLayer;author.written=false;
    if(!writer.write(&author,version,binary) || !author.written || !check(kind,-1))return false;
   }
   p.lWeight=weight;author.written=false;
   if(!writer.write(&author,DRW::AC1015,binary) || !author.written || !check(kind,dxfWeight))return false;
  }
  for(auto weight:{DRW_LW_Conv::widthByLayer,DRW_LW_Conv::widthByBlock,DRW_LW_Conv::widthDefault}) {
   p.lWeight=weight;author.written=false;
   if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(kind,-1))return false;
  }
  const std::string label=kind==0u?"LINE":kind==1u?"CIRCLE":"ARC";
  p.lWeight=DRW_LW_Conv::width09;p.transparency=0x03000080;p.colorName="Palette$Blue";p.color24=0;author.written=false;
  const std::string truecolorReason=kind==1u?"DXF before R2004 cannot represent truecolor":"truecolor is not preserved by this DXF writer";
  if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved()
     || writer.leftOut().count(label+" ("+truecolorReason+")")!=1u)return false;
  p.color24=-1;author.written=false;
  if(writer.write(&author,DRW::AC1014,binary) || author.written || !preserved()
     || writer.leftOut().count(label+" (color name is not preserved by this DXF writer)")!=1u)return false;
  p.colorName.clear();author.written=false;
  if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved()
     || writer.leftOut().count(label+" (explicit transparency is not retained for this DXF target)")!=1u)return false;
  p.transparency=0;author.written=false;
  if(writer.write(&author,DRW::AC1014,binary) || author.written || !preserved()
     || writer.leftOut().count(label+" (lineweight is not preserved by this DXF writer)")!=1u)return false;
  if(kind!=2u) {
   p.ltypeScale=2.5;author.written=false;
   const std::string scaleReason=kind==0u?"R12 cannot represent nondefault linetype scale or visibility":"linetype scale or visibility is not preserved by this DXF writer";
   if(writer.write(&author,DRW::AC1009,binary) || author.written || !preserved()
      || writer.leftOut().count(label+" ("+scaleReason+")")!=1u)return false;
   p.ltypeScale=1.;
  }
  p.lWeight=DRW_LW_Conv::widthByLayer;author.written=false;
  if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(kind,-1))return false;
 }
 return true;
}
}

int main(int argc,char** argv){
 if(argc==3 && std::string(argv[1])=="--keep-r12-polyline-loss") return r12PolylineLossControls(argv[2],true)?0:1;
 if(argc==3 && std::string(argv[1])=="--keep-r12-circle-loss") return r12CircleLossControls(argv[2],true)?0:1;
 if(argc==3 && std::string(argv[1])=="--keep-old-line-truecolor") {
  const bool passed=oldLineTrueColorControls(argv[2],true);
  std::cout << "LINE truecolor refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-r12-insert-loss") {
  return r12InsertLossControls(argv[2],true)?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-old-point-truecolor") {
  const bool passed=oldPointTrueColorControls(argv[2],true);
  std::cout << "POINT truecolor refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-old-text-shadow") return oldTextShadowControls(argv[2],true)?0:1;
 if(argc==3 && std::string(argv[1])=="--keep-legacy-text-appearance") return legacyTextAppearanceControls(argv[2],true)?0:1;
 if(argc==3 && std::string(argv[1])=="--keep-old-text-color-name") return oldTextColorNameControls(argv[2],true)?0:1;
 if(argc==3 && std::string(argv[1])=="--keep-r12-text-scale") {
  const bool passed=r12TextLinetypeScaleControls(argv[2],true);
  std::cout << "R12 TEXT linetype-scale refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-r12-text-visibility") {
  const bool passed=r12TextVisibilityControls(argv[2],true);
  std::cout << "R12 TEXT visibility refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-old-arc-truecolor") {
  const bool passed=oldArcTrueColorControls(argv[2],true);
  std::cout << "ARC truecolor refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-r14-polyline-weight") {
  const bool passed=r14PolylineWeightControls(argv[2],true);
  std::cout << "R14 LWPOLYLINE lineweight refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-face-shadow") {
  const bool passed=faceShadowControls(argv[2],true);
  std::cout << "3DFACE shadow refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-point-transparency") {
  const bool passed=pointTransparencyControls(argv[2],true);
  std::cout << "POINT transparency refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-circle-color") {
  const bool passed=circleColorControls(argv[2],true);
  std::cout << "CIRCLE truecolor refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-r12-infinite-loss") {
  const bool passed=r12InfiniteLossControls(argv[2],true);
  std::cout << "R12 infinite-line loss refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-r12-line-loss") {
  const bool passed=r12LineLossControls(argv[2],true);
  std::cout << "R12 LINE loss refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-line-eed-appid") {
  const std::filesystem::path directory(argv[2]);std::error_code error;
  std::filesystem::create_directories(directory,error);if(error)return 1;
  const auto working=directory/"working.dwg";
  const bool passed=eedAliasControls(working,&directory);
  std::filesystem::remove(working,error);
  std::cout << "Generated AC1024 LINE EED APPID: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--oda-line-eed-appid") {
  const bool passed=producerEedControls(argv[2]);std::cout << "ODA AC1024 LINE EED APPID: " << (passed?"PASS":"FAIL") << '\n';return passed?0:1;
 }

 if(argc==3 && std::string(argv[1])=="--keep-wide-minsert") {
  const std::filesystem::path directory(argv[2]);
  std::filesystem::create_directories(directory);
  const bool passed=wideMInsertRoleControls(directory/"working.dwg",&directory);
  std::error_code ignored;std::filesystem::remove(directory/"working.dwg",ignored);
  std::cout << "Generated AC1024 wide MINSERT role and retry: " << (passed ? "PASS" : "FAIL") << '\n';
  return passed ? 0 : 1;
 }
 if(argc==3 && std::string(argv[1])=="--oda-wide-minsert") {
  const bool passed=wideProducerControls(argv[2]);
  std::cout << "ODA AC1024 wide MINSERT role and retry: " << (passed ? "PASS" : "FAIL") << '\n';
  return passed ? 0 : 1;
 }

 if(argc==3 && std::string(argv[1])=="--producer-text-style") {
  const bool passed=producerTextPositive(argv[2]);
  std::cout << "AC1024 producer TEXT style positive: " << (passed ? "PASS" : "FAIL") << '\n';
  return passed ? 0 : 1;
 }

 if(argc==3 && std::string(argv[1])=="--oda-linear-dim-block") {
  const bool passed=producerDimensionControls(argv[2]);
  std::cout << "ODA AC1024 LINEAR DIMENSION block role and retry: "
            << (passed ? "PASS" : "FAIL") << '\n';
  return passed ? 0 : 1;
 }
 if(argc!=1)return 2;
 if(!textStyleReferenceDiagnostics()) {std::cerr << "TEXT style reference diagnostics failed\n";return 16;}
 if(!linearDimensionBlockRoleDiagnostics()) {std::cerr << "DIMENSION block role diagnostics failed\n";return 14;}
 if(!minsertBlockDiagnostics()) {std::cerr << "MINSERT block diagnostics failed\n";return 13;}
 const auto dimensionFile = std::filesystem::temp_directory_path() / ("libdxfrw-dimension-style-"
     + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".dwg");
 struct Cleanup {
     std::filesystem::path file;
     ~Cleanup() { std::error_code ignored; std::filesystem::remove(file, ignored); }
 } cleanup{dimensionFile};
 if (!faceShadowControls(dimensionFile.string()+"-face-shadow",false)) { std::cerr << "3DFACE shadow controls failed\n"; return 23; }
 if (!pointTransparencyControls(dimensionFile.string()+"-point-transparency",false)) { std::cerr << "POINT transparency controls failed\n"; return 22; }
 if (!oldLineTrueColorControls(dimensionFile.string()+"-line-truecolor",false)) { std::cerr << "LINE truecolor controls failed\n"; return 27; }
 if (!oldLineColorNameControls(dimensionFile.string()+"-line-color-name")) { std::cerr << "LINE color-name controls failed\n"; return 29; }
 if (!oldPrimitiveColorNameControls(dimensionFile.string()+"-primitive-color-name")) { std::cerr << "POINT/CIRCLE/ARC color-name controls failed\n"; return 30; }
 if (!oldPrimitiveAlphaControls(dimensionFile.string()+"-primitive-alpha")) { std::cerr << "LINE/CIRCLE/ARC alpha controls failed\n"; return 31; }
 if (!oldPrimitiveLineweightControls(dimensionFile.string()+"-primitive-lineweight")) { std::cerr << "LINE/CIRCLE/ARC lineweight controls failed\n"; return 32; }
 if (!r12InsertLossControls(dimensionFile.string()+"-r12-insert",false)) { std::cerr << "R12 INSERT loss controls failed\n"; return 26; }
 if (!oldPointTrueColorControls(dimensionFile.string()+"-point-truecolor",false)) { std::cerr << "POINT truecolor controls failed\n"; return 25; }
 if (!oldTextShadowControls(dimensionFile.string()+"-old-text-shadow",false)) { std::cerr << "TEXT shadow-mode controls failed\n"; return 35; }
 if (!legacyTextAppearanceControls(dimensionFile.string()+"-legacy-text-appearance",false)) { std::cerr << "TEXT legacy appearance controls failed\n"; return 34; }
 if (!oldTextColorNameControls(dimensionFile.string()+"-old-text-color-name",false)) { std::cerr << "TEXT color-name controls failed\n"; return 33; }
 if (!r12TextLinetypeScaleControls(dimensionFile.string()+"-r12-text-scale",false)) { std::cerr << "R12 TEXT linetype-scale controls failed\n"; return 29; }
 if (!r12TextVisibilityControls(dimensionFile.string()+"-r12-text-visibility",false)) { std::cerr << "R12 TEXT visibility controls failed\n"; return 24; }
 if (!oldArcTrueColorControls(dimensionFile.string()+"-arc-truecolor",false)) { std::cerr << "ARC truecolor controls failed\n"; return 23; }
 if (!r14PolylineWeightControls(dimensionFile.string()+"-r14-polyline-weight",false)) { std::cerr << "R14 LWPOLYLINE lineweight controls failed\n"; return 22; }
 if (!circleColorControls(dimensionFile.string()+"-circle-color",false)) { std::cerr << "CIRCLE truecolor controls failed\n"; return 21; }
 if (!r12InfiniteLossControls(dimensionFile.string()+"-r12-infinite",false)) { std::cerr << "R12 infinite-line loss controls failed\n"; return 20; }
 if (!r12PolylineLossControls(dimensionFile.string()+"-r12-polyline",false)) { std::cerr << "R12 POLYLINE loss controls failed\n"; return 28; }
 if (!r12CircleLossControls(dimensionFile.string()+"-r12-circle",false)) { std::cerr << "R12 CIRCLE loss controls failed\n"; return 26; }
 if (!r12LineLossControls(dimensionFile.string()+"-r12-line",false)) { std::cerr << "R12 LINE loss controls failed\n"; return 19; }
 if (!eedAliasControls(dimensionFile)) { std::cerr << "LINE EED APPID alias controls failed\n"; return 18; }
 if (!wideMInsertRoleControls(dimensionFile)) { std::cerr << "wide MINSERT role controls failed\n"; return 17; }
 if (!textStyleTargetControls(dimensionFile)) { std::cerr << "TEXT style target controls failed\n"; return 15; }
 for(const auto version : {DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) {
 if(!controls<DRW_Point>(version) || !controls<DRW_Line>(version) || !controls<DRW_Arc>(version) || !controls<DRW_Circle>(version)
    || !controls<DRW_Ellipse>(version) || !controls<DRW_Solid>(version) || !controls<DRW_Trace>(version) || !controls<DRW_3Dface>(version)
    || !controls<DRW_Block>(version) || !controls<DRW_Insert>(version) || !controls<DRW_Attrib>(version) || !controls<DRW_Attdef>(version)
    || !controls<DRW_Vertex>(version) || !controls<DRW_SeqEnd>(version) || !controls<DRW_Polyline>(version)
    || !controls<DRW_LWPolyline>(version) || !controls<DRW_Spline>(version) || !controls<DRW_Hatch>(version)
    || !controls<DRW_Text>(version) || !controls<DRW_MText>(version) || !controls<DRW_DimLinear>(version) || !controls<DRW_DimRadial>(version)
    || !layerControls(version))return 1;
    if (!checkDimensionStyleWrites(dimensionFile, version)) {
        std::cerr << "DIMENSION style write/retry failed at DWG version " << version << '\n';
        return 5;
    }
 }

 if (!checkViewUcsControlRoles(dimensionFile)) {
    std::cerr << "AC1024 VIEW/UCS control roles and retry failed\n";
    return 6;
 }
 if (!checkViewUcsControlBacklinks(dimensionFile, false)
     || !checkViewUcsControlBacklinks(dimensionFile, true)) {
    std::cerr << "AC1024 VIEW/UCS control backlinks and retry failed\n";
    return 7;
 }
 if (!checkR2007ViewUcsControl(dimensionFile)) {
    std::cerr << "AC1021 VIEW/UCS control references and retry failed\n";
    return 8;
 }
 if (!checkAc1024TableReferences<LayerControlAuthor, LayerControlReader>(dimensionFile, kLayerReferences)) {
    std::cerr << "AC1024 LAYER control references and retry failed\n";
    return 9;
 }
 if (!checkAc1024TableReferences<AppIdControlAuthor, AppIdControlReader>(dimensionFile, kAppIdReferences)) {
    std::cerr << "AC1024 APPID control references and retry failed\n";
    return 10;
 }
 if (!checkAc1024TableReferences<TextStyleControlAuthor, TextStyleControlReader>(dimensionFile, kStyleReferences)) {
    std::cerr << "AC1024 STYLE control references and retry failed\n";
    return 11;
 }
 if (!checkAc1024TableReferences<DimstyleControlAuthor, DimstyleControlReader>(dimensionFile, kDimstyleReferences)) {
    std::cerr << "AC1024 DIMSTYLE control references and retry failed\n";
    return 12;
 }
 Reader reader;Entity<DRW_Line> line;line.setup(0x7e,0,0);
 for(std::size_t i=0;i<dwgSafety::MaxIntegrityDiagnostics;++i)reader.addRow(DwgIntegritySeverity::Warning);
 reader.parseAttribs(&line);
 if(reader.m_integrityDiagnostics.size()!=dwgSafety::MaxIntegrityDiagnostics || reader.m_integrityDiagnosticsDropped!=1u)return 2;
 Reader vectorFailure;failAfter=0;vectorFailure.parseAttribs(&line);failAfter=-1;
 if(!vectorFailure.m_integrityDiagnostics.empty() || vectorFailure.m_integrityDiagnosticsDropped!=1u)return 3;
 Reader constructionFailure;failAfter=0;
 constructionFailure.addRow(DwgIntegritySeverity::Error,"an intentionally long section name that cannot fit small string storage");failAfter=-1;
 if(!constructionFailure.m_integrityDiagnostics.empty() || constructionFailure.m_integrityDiagnosticsDropped!=1u)return 4;
 return 0;
}
