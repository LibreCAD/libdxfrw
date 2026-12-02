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

int main(int argc,char** argv){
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
