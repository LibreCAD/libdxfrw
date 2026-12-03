#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include <optional>
#include "intern/dwg_tablestyle_ac1018_candidate.h"
#include "intern/dwg_xrecord_verified_source.h"
#include "intern/dwgbufferw.h"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <new>
namespace fault {long left=-1;std::size_t count=0;bool active=false;}
void* operator new(std::size_t n){if(fault::active)++fault::count;if(fault::left==0){fault::left=-1;throw std::bad_alloc();}if(fault::left>0)--fault::left;if(auto p=std::malloc(n?n:1u))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p) noexcept{std::free(p);} void operator delete[](void* p) noexcept{std::free(p);}
void operator delete(void* p,std::size_t) noexcept{std::free(p);} void operator delete[](void* p,std::size_t) noexcept{std::free(p);}
namespace {
using DwgTableStyleAc1018Candidate::Result;
struct Options {std::uint8_t ownerRole=4u,reactorRole=4u,xdictRole=3u,textRole=5u;std::uint32_t self=0x6bu,owner=0x6au,table=0x9cu,xdict=0xdbu,text=0x11u;int adjustment=0;bool reverse=false,badColor=false,badName=false,legacy=false,r13=false;};
void handle(dwgBufferW& b,std::uint8_t role,std::uint32_t value){dwgHandle h;h.code=role;h.ref=value;b.putHandle(h);}
void color(dwgBufferW& b,std::uint32_t v){b.putBitShort(0u);b.putBitLong(static_cast<std::int32_t>(v));b.putRawChar8(0u);}
DRW_UnsupportedObject build(const Options& o={}) {
    dwgBufferW b;const auto version=o.legacy?(o.r13?DRW::AC1012:DRW::AC1014):DRW::AC1018;
    b.putObjType(version,505u);std::uint64_t end=0;if(!o.legacy){end=b.bitCount();b.putRawLong32(0u);}
    handle(b,0u,o.self);b.putBitShort(0u);if(o.legacy){end=b.bitCount();b.putRawLong32(0u);}
    b.putBitLong(o.legacy?1:2);if(!o.legacy)b.putBit(false);
    b.putBitShort(8u);for(const auto c:std::string(o.badName?"Standarx":"Standard"))b.putRawChar8(static_cast<std::uint8_t>(c));b.putBitShort(0u);b.putBitShort(0u);
    b.putBitDouble(o.legacy?0.06:1.5);b.putBitDouble(o.legacy?0.06:1.5);b.putBit(false);b.putBit(false);
    const double heights[]{4.5,6.0,4.5};const int align[]{2,5,5};
    for(std::size_t i=0;i<3u;++i){b.putBitDouble(heights[i]);b.putBitShort(align[i]);color(b,0xc1000000u);
        color(b,o.badColor && i==1u?0xc8000001u:0xc8000000u);b.putBit(false);
        for(int j=0;j<6;++j){b.putBitShort(65534u);b.putBit(true);color(b,0xc1000000u);}}
    const auto dataEnd=static_cast<std::uint32_t>(static_cast<std::int64_t>(b.bitCount())+o.adjustment);
    if(!o.legacy)b.patchRawLong32AtBit(end,dataEnd);
    handle(b,o.ownerRole,o.owner);handle(b,o.reactorRole,o.reverse?o.table:o.owner);
    if(!o.legacy)handle(b,4u,o.reverse?o.owner:o.table);handle(b,o.xdictRole,o.xdict);
    for(int i=0;i<3;++i)handle(b,o.textRole,o.text);
    b.alignToByte();DRW_UnsupportedObject r;r.m_version=version;r.m_objectType=505;
    r.m_handle=o.self;r.m_isCustomClass=r.m_hasClassDefinition=true;r.m_recordName="TABLESTYLE";r.m_className="AcDbTableStyle";
    r.m_rawBytes=b.data();if(o.legacy)for(unsigned i=0;i<32u;++i){const auto pos=end+i;const auto byte=static_cast<std::uint8_t>(dataEnd>>(8u*(i/8u)));
        const auto mask=static_cast<std::uint8_t>(0x80u>>(pos%8u));if(byte&(0x80u>>(i%8u)))r.m_rawBytes[pos/8u]|=mask;else r.m_rawBytes[pos/8u]&=static_cast<std::uint8_t>(~mask);}
    r.m_objectSize=static_cast<std::uint32_t>(r.m_rawBytes.size());return r;
}
DRW_TableStyle typed(const Options& o={}) {
    DRW_TableStyle t;t.handle=o.self;t.parentHandle=o.owner;t.xDictHandle=o.xdict;t.reactorHandles={o.owner};
    if(!o.legacy)t.reactorHandles.push_back(o.table);
    t.setDwgCommonObjectState(o.legacy?1:2,0u,false);t.m_name="Standard";t.m_horizontalCellMargin=t.m_verticalCellMargin=o.legacy?0.06:1.5;
    const double heights[]{4.5,6.0,4.5};const int align[]{2,5,5};
    for(std::size_t i=0;i<3u;++i){DRW_TableStyleRowStyle row;row.m_textStyleHandle=o.text;row.m_textHeight=heights[i];row.m_textAlignment=align[i];
        row.m_fillColor=256;row.m_textColorCmc.m_method=0xc1u;row.m_fillColorCmc.m_method=0xc8u;row.m_fillColorCmc.setRawDwgPackedValue(0xc8000000u);
        for(int j=0;j<6;++j){DRW_TableStyleBorder e;e.m_edgeFlags=1<<j;e.m_lineWeight=-2;e.m_visible=1;e.m_colorCmc.m_method=0xc1u;row.m_borders.push_back(e);}t.m_rowStyles.push_back(row);}return t;
}
bool clear(const Result& r){return !r.classNumber&&!r.handle&&!r.owner&&!r.tableReactor&&!r.xdictionary&&!r.dataEndBit&&!r.ownerStartBit&&!r.xdictionaryStartBit&&!r.handleEndBit&&r.textStyles==std::array<std::uint32_t,3>{};}
bool reject(const DRW_UnsupportedObject& r,const DRW_TableStyle& t){Result out;out.handle=1;return !DwgTableStyleAc1018Candidate::inspect(r,t,out)&&clear(out);}
bool valid(const Result& r){return r.classNumber==505u&&r.handle==0x6bu&&r.owner==0x6au&&r.tableReactor==0x9cu&&r.xdictionary==0xdbu&&r.dataEndBit==1920u&&r.ownerStartBit==1920u&&r.xdictionaryStartBit==1968u&&r.handleEndBit==2032u&&r.textStyles==std::array<std::uint32_t,3>{{0x11u,0x11u,0x11u}};}
bool generated(){auto raw=build();auto model=typed();Result result;if(!DwgTableStyleAc1018Candidate::inspect(raw,model,result)||!valid(result))return false;
    const auto original=raw.m_rawBytes;for(std::size_t n=0;n<original.size();++n){raw.m_rawBytes.assign(original.begin(),original.begin()+n);raw.m_objectSize=static_cast<std::uint32_t>(n);if(!reject(raw,model))return false;}
    raw=build();raw.m_className="Other";if(!reject(raw,model))return false;raw=build();raw.m_bodyBitSize=1u;if(!reject(raw,model))return false;
    raw=build();raw.m_isEntity=true;if(!reject(raw,model))return false;raw=build();raw.m_objectType=499;if(!reject(raw,model))return false;
    raw=build();raw.m_handle=0u;if(!reject(raw,model))return false;raw=build();raw.m_version=DRW::AC1021;if(!reject(raw,model))return false;
    raw=build();raw.m_hasDataStorage=true;if(!reject(raw,model))return false;raw=build();++raw.m_objectSize;if(!reject(raw,model))return false;
    raw=build();raw.m_rawBytes.push_back(0u);++raw.m_objectSize;if(!reject(raw,model))return false;
    Options o;o.ownerRole=5u;if(!reject(build(o),typed(o)))return false;o={};o.reactorRole=5u;if(!reject(build(o),typed(o)))return false;
    o={};o.xdictRole=4u;if(!reject(build(o),typed(o)))return false;o={};o.textRole=4u;if(!reject(build(o),typed(o)))return false;
    o={};o.reverse=true;if(!reject(build(o),typed(o)))return false;o={};o.badColor=true;if(!reject(build(o),typed(o)))return false;
    o={};o.badName=true;if(!reject(build(o),typed(o)))return false;o={};o.adjustment=-1;if(!reject(build(o),typed(o)))return false;
    o={};o.adjustment=1;if(!reject(build(o),typed(o)))return false;
    o={};o.table=0x6au;if(!reject(build(o),typed(o)))return false;o={};o.xdict=0u;if(!reject(build(o),typed(o)))return false;
    raw=build();model=typed();model.m_rowStyles[1].m_textHeight=4.5;if(!reject(raw,model))return false;
    model=typed();model.m_rowStyles[2].m_borders[5].m_visible=0;if(!reject(raw,model))return false;
    // This observer is a selected wire projection, not full typed equality.
    model=typed();model.m_rowStyles[0].m_textStyleName="unobserved";model.m_r24ClassVersion=7u;
    if(!DwgTableStyleAc1018Candidate::inspect(raw,model,result))return false;
    model=typed();model.reactorHandles[1]=0x77u;if(!reject(raw,model))return false;
    model=typed();model.m_rowStyles[1].m_fillColorCmc.setRawDwgPackedValue(0xc8000001u);if(!reject(raw,model))return false;
    model=typed();model.m_rowStyles[2].m_textStyleHandle=0x12u;if(!reject(raw,model))return false;
    model=typed();raw.m_commonHandleDataValidated=true;if(!reject(raw,model))return false;
    raw=build();raw.setCommonLinkEvidence(DRW_DwgCommonLinkEvidence::Validated);raw.m_parentHandle=0x6au;raw.m_numReactors=2;raw.m_reactorHandles={0x6au,0x9cu};raw.m_xDictHandle=0xdbu;raw.m_xDictFlag=0u;
    if(!DwgTableStyleAc1018Candidate::inspect(raw,model,result))return false;raw.m_xDictHandle=0xddu;if(!reject(raw,model))return false;
    o={};o.owner=0x16au;o.table=0x19cu;o.xdict=0x1dbu;o.text=0x111u;raw=build(o);model=typed(o);
    if(!DwgTableStyleAc1018Candidate::inspect(raw,model,result)||result.owner!=o.owner||result.tableReactor!=o.table||result.xdictionary!=o.xdict||result.textStyles[0]!=o.text)return false;
    raw=build();model=typed();fault::active=true;fault::count=0;bool ok=DwgTableStyleAc1018Candidate::inspect(raw,model,result);fault::active=false;auto count=fault::count;if(!ok||!valid(result)||count>32)return false;
    for(std::size_t i=0;i<count;++i){fault::left=static_cast<long>(i);result.handle=8u;ok=DwgTableStyleAc1018Candidate::inspect(raw,model,result);fault::left=-1;if(ok||!clear(result)||raw.m_rawBytes!=original||!DwgTableStyleAc1018Candidate::inspect(raw,model,result))return false;}
    std::cout<<"generated TABLESTYLE controls passed; allocation faults="<<count<<'\n';return true;}
class LegacyStyleCapture final:public LC3CompatCheck,public DwgVerifiedTableCandidateSink {
public:
    bool wantsVerifiedLegacyTableStyle() const noexcept override{return true;}
    bool wantsVerifiedTableCandidate(std::uint32_t id) const noexcept override{return id==0x5fu;}
    void verifiedTableCandidate(const DwgVerifiedTableCandidateTicket& ticket) noexcept override {
        if(typed && raw){Result result;if(DwgTableStyleAc1018Candidate::inspectLegacyFromTicket(ticket,*raw,*typed,result)
            && result.handle==0x5fu)++tickets;}
    }
    void addTableStyle(const DRW_TableStyle& value) override {if(value.handle==0x5fu){++models;typed=value;}}
    void addUnsupportedObject(const DRW_UnsupportedObject& value) override {if(value.m_handle==0x5fu){++frames;raw=value;}}
    unsigned models=0,frames=0,tickets=0;std::optional<DRW_TableStyle> typed;std::optional<DRW_UnsupportedObject> raw;
};
bool live(const char* path,bool r13){
    LegacyStyleCapture sink;dwgRW reader(path);
    if(!reader.read(&sink,false)||sink.models!=1u||sink.frames!=1u||!sink.typed||!sink.raw)return false;
    Result result;const bool ok=r13?DwgTableStyleAc1018Candidate::inspectAc1012(*sink.raw,*sink.typed,result)
        :DwgTableStyleAc1018Candidate::inspectAc1014(*sink.raw,*sink.typed,result);
    std::cout<<(r13?"AC1012":"AC1014")<<" actual TABLESTYLE raw/typed match="<<ok<<" sourceTickets="<<sink.tickets<<'\n';return ok && sink.tickets==1u;
}
bool legacy(bool r13,const char* path=nullptr){
    Options o;o.legacy=true;o.r13=r13;o.self=0x5fu;o.owner=0x15u;o.xdict=r13?0xbau:0xbcu;o.text=0x29u;
    auto raw=build(o);auto model=typed(o);if(path){std::ifstream in(path,std::ios::binary);if(!in)return false;
        raw.m_rawBytes.assign(std::istreambuf_iterator<char>(in),{});raw.m_objectSize=static_cast<std::uint32_t>(raw.m_rawBytes.size());}
    Result r;const auto check=[&](){return r13?DwgTableStyleAc1018Candidate::inspectAc1012(raw,model,r):DwgTableStyleAc1018Candidate::inspectAc1014(raw,model,r);};
    if(!check()||r.handle!=o.self||r.owner!=o.owner||r.xdictionary!=o.xdict||r.dataEndBit!=1919u||r.tableReactor)return false;
    const auto bytes=raw.m_rawBytes;for(std::size_t i=0;i<bytes.size();++i){raw.m_rawBytes.assign(bytes.begin(),bytes.begin()+i);raw.m_objectSize=static_cast<std::uint32_t>(i);r.handle=1;if(check()||!clear(r))return false;}
    const auto bad=[&](const Options& x){raw=build(x);r.handle=1;return !check()&&clear(r);};
    auto x=o;x.ownerRole=5;if(!bad(x))return false;x=o;x.reactorRole=5;if(!bad(x))return false;
    x=o;x.xdictRole=4;if(!bad(x))return false;x=o;x.textRole=4;if(!bad(x))return false;
    x=o;x.badColor=true;if(!bad(x))return false;x=o;x.badName=true;if(!bad(x))return false;
    x=o;x.adjustment=-1;if(!bad(x))return false;x=o;x.adjustment=1;if(!bad(x))return false;
    raw=build(o);model.m_verticalCellMargin=1.5;if(check()||!clear(r))return false;
    model=typed(o);if(!check())return false;
    if(DwgTableStyleAc1018Candidate::inspect(raw,model,r)||!clear(r))return false;
    return r13?!DwgTableStyleAc1018Candidate::inspectAc1014(raw,model,r)&&clear(r):!DwgTableStyleAc1018Candidate::inspectAc1012(raw,model,r)&&clear(r);
}
bool physical(const char* path){std::ifstream in(path,std::ios::binary);auto raw=build();raw.m_rawBytes.assign(std::istreambuf_iterator<char>(in),{});raw.m_objectSize=static_cast<std::uint32_t>(raw.m_rawBytes.size());Result r;
    if(!in||!DwgTableStyleAc1018Candidate::inspect(raw,typed(),r)||!valid(r))return false;
    std::cout<<"caller-supplied body and reconstructed typed profile matched; provenance not checked\n";return true;}
}
int main(int argc,char** argv){
    if(argc==3 && (std::string(argv[1])=="--r13-dwg" || std::string(argv[1])=="--r14-dwg"))return live(argv[2],std::string(argv[1])=="--r13-dwg")?0:1;
    if(argc==3 && (std::string(argv[1])=="--r13-body" || std::string(argv[1])=="--r14-body"))return legacy(std::string(argv[1])=="--r13-body",argv[2])?0:1;
    if(argc==3 && (std::string(argv[1])=="--emit-r13-reader-body" || std::string(argv[1])=="--emit-r14-reader-body")) {
        Options o;o.legacy=true;o.r13=std::string(argv[1])=="--emit-r13-reader-body";const auto r=build(o);
        std::ofstream out(argv[2],std::ios::binary);out.write(reinterpret_cast<const char*>(r.m_rawBytes.data()),static_cast<std::streamsize>(r.m_rawBytes.size()));return out?0:1;}
    if(argc==3 && std::string(argv[1])=="--emit-body") {const auto r=build();std::ofstream out(argv[2],std::ios::binary);out.write(reinterpret_cast<const char*>(r.m_rawBytes.data()),static_cast<std::streamsize>(r.m_rawBytes.size()));return out?0:1;}
    return argc>2||!generated()||!legacy(true)||!legacy(false)||(argc==2&&!physical(argv[1]))?1:0;
}
