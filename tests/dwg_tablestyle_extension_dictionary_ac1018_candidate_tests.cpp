#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include <optional>
#include <iostream>
#include "intern/dwg_tablestyle_extension_dictionary_ac1018_candidate.h"
#include "intern/dwg_xrecord_verified_source.h"
#include "intern/dwgbufferw.h"
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <new>
#include <string>
namespace fault {long remaining=-1;std::size_t count=0;bool active=false;}
void* operator new(std::size_t n){if(fault::active)++fault::count;if(fault::remaining==0){fault::remaining=-1;throw std::bad_alloc();}if(fault::remaining>0)--fault::remaining;if(void* p=std::malloc(n?n:1u))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}void operator delete(void* p) noexcept{std::free(p);}void operator delete[](void* p) noexcept{std::free(p);}void operator delete(void* p,std::size_t) noexcept{std::free(p);}void operator delete[](void* p,std::size_t) noexcept{std::free(p);}
namespace {
using namespace DwgTableStyleExtensionDictionaryAc1018Candidate;
struct Options{std::uint32_t self{0xdbu},owner{0x6bu},first{0xdcu},second{0xddu};std::uint8_t ownerRole{4u},firstRole{2u},secondRole{2u},xdictRole{3u};bool reverse{false},reserved{false},legacy{false},r13{false},xdict{false},modeZero{false};};
struct Fixture{DRW_UnsupportedObject raw;DRW_Dictionary typed;};
void handle(dwgBufferW& b,std::uint8_t role,std::uint32_t value){dwgHandle h;h.code=role;h.ref=value;b.putHandle(h);}
void text(dwgBufferW& b,const char* value){const std::string s(value);b.putBitShort(static_cast<std::uint16_t>(s.size()));for(auto c:s)b.putRawChar8(static_cast<std::uint8_t>(c));}
Fixture build(const Options& o={}) {
 Fixture f;dwgBufferW b;const auto version=o.legacy?(o.r13?DRW::AC1012:DRW::AC1014):DRW::AC1018;
 b.putObjType(version,42u);std::uint64_t end=0;if(!o.legacy){end=b.bitCount();b.putRawLong32(0u);}
 handle(b,0u,o.self);b.putBitShort(0u);if(o.legacy){end=b.bitCount();b.putRawLong32(0u);}
 b.putBitLong(0);if(!o.legacy)b.putBit(1u);if(o.reserved)b.put2Bits(3u);else b.putBitLong(2);
 if(!o.legacy)b.putBitShort(1u);if(!o.r13)b.putRawChar8(o.modeZero?0u:1u);const char* a="ACAD_XREC_ROUNDTRIP";const char* c="ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP";
 text(b,o.reverse?c:a);text(b,o.reverse?a:c);const auto dataEnd=static_cast<std::uint32_t>(b.bitCount());
 if(!o.legacy)b.patchRawLong32AtBit(end,dataEnd);
 handle(b,o.ownerRole,o.owner);if(o.legacy)handle(b,o.xdictRole,o.xdict?1u:0u);
 handle(b,o.firstRole,o.first);handle(b,o.secondRole,o.second);b.alignToByte();
 f.raw.m_version=version;f.raw.m_objectType=42;f.raw.m_handle=o.self;f.raw.m_rawBytes=b.data();
 if(o.legacy)for(unsigned i=0;i<32u;++i){const auto pos=end+i;const auto byte=static_cast<std::uint8_t>(dataEnd>>(8u*(i/8u)));
  const auto mask=static_cast<std::uint8_t>(0x80u>>(pos%8u));if(byte&(0x80u>>(i%8u)))f.raw.m_rawBytes[pos/8u]|=mask;else f.raw.m_rawBytes[pos/8u]&=static_cast<std::uint8_t>(~mask);}
 f.raw.m_objectSize=static_cast<std::uint32_t>(f.raw.m_rawBytes.size());
 f.typed.handle=o.self;f.typed.parentHandle=o.owner;f.typed.cloning=o.legacy?0:1;f.typed.hardOwner=o.r13?0:1;f.typed.setDwgCommonObjectState(0,o.legacy?0u:1u,false);
 f.typed.m_entries.push_back({o.reverse?c:a,o.first});f.typed.m_entries.push_back({o.reverse?a:c,o.second});return f;
}
bool refused(const Fixture& f){Result r;r.handle=1;return !inspect(f.raw,f.typed,r)&&!r.handle;}
class LegacySourceCapture final:public LC3CompatCheck,public DwgVerifiedTableCandidateSink {
public:
 explicit LegacySourceCapture(std::uint32_t value):id(value){}
 bool wantsVerifiedLegacyStyleDictionary() const noexcept override{return true;}
 std::uint32_t verifiedStyleExtensionDictionarySelection() const noexcept override{return id;}
 bool wantsVerifiedTableCandidate(std::uint32_t handle) const noexcept override{return handle==id;}
 void verifiedTableCandidate(const DwgVerifiedTableCandidateTicket& ticket) noexcept override {
  if(typed && raw){Result result;if(inspectLegacyFromTicket(ticket,*raw,*typed,result)&&result.handle==id)++tickets;}
 }
 void addDictionary(const DRW_Dictionary& value) override {if(value.handle==id){++models;typed=value;}}
 void addUnsupportedObject(const DRW_UnsupportedObject& value) override {if(value.m_handle==id){++frames;raw=value;}}
 std::uint32_t id;unsigned models=0,frames=0,tickets=0;std::optional<DRW_Dictionary> typed;std::optional<DRW_UnsupportedObject> raw;
};
bool live(const char* path,bool r13){
 LegacySourceCapture sink(r13?0xbau:0xbcu);dwgRW reader(path);
 if(!reader.read(&sink,false)||sink.models!=1u||sink.frames!=1u||!sink.typed||!sink.raw)return false;
 Result result;const bool ok=r13?inspectAc1012(*sink.raw,*sink.typed,result):inspectAc1014(*sink.raw,*sink.typed,result);
 std::cout<<(r13?"AC1012":"AC1014")<<" actual dictionary raw/typed match="<<ok<<" sourceTickets="<<sink.tickets<<'\n';return ok && sink.tickets==1u;
}
bool legacy(bool r13,const char* physical=nullptr) {
 Options o;o.legacy=true;o.r13=r13;o.self=r13?0xbau:0xbcu;o.owner=0x5fu;o.first=r13?0xbbu:0xbdu;o.second=r13?0xbcu:0xbeu;
 auto f=build(o);if(physical){std::ifstream in(physical,std::ios::binary);if(!in)return false;f.raw.m_rawBytes.assign(std::istreambuf_iterator<char>(in),{});f.raw.m_objectSize=static_cast<std::uint32_t>(f.raw.m_rawBytes.size());}
 const auto check=[&](Result& r){return r13?inspectAc1012(f.raw,f.typed,r):inspectAc1014(f.raw,f.typed,r);};Result r;
 if(!check(r)||r.handle!=o.self||r.owner!=o.owner||r.roundtrip!=o.first||r.cellStyleMap!=o.second
    ||r.dataEndBit!=(r13?588u:596u)||r.extensionEndBit-r.extensionStartBit!=8u)return false;
 const auto bytes=f.raw.m_rawBytes;for(std::size_t i=0;i<bytes.size();++i){f.raw.m_rawBytes.assign(bytes.begin(),bytes.begin()+i);f.raw.m_objectSize=static_cast<std::uint32_t>(i);r.handle=1;if(check(r)||r.handle)return false;}
 const auto bad=[&](const Options& x){f=build(x);r.handle=1;return !check(r)&&!r.handle;};
 auto x=o;x.ownerRole=5;if(!bad(x))return false;x=o;x.firstRole=3;if(!bad(x))return false;
 x=o;x.secondRole=5;if(!bad(x))return false;x=o;x.xdictRole=4;if(!bad(x))return false;
 x=o;x.xdict=true;if(!bad(x))return false;x=o;x.reverse=true;if(!bad(x))return false;
 if(!r13){x=o;x.modeZero=true;if(!bad(x))return false;}
 f=build(o);f.typed.parentHandle++;r.handle=1;if(check(r)||r.handle)return false;
 f=build(o);if(!check(r))return false;
 if(inspect(f.raw,f.typed,r)||r.handle)return false;
 return r13?!inspectAc1014(f.raw,f.typed,r)&&!r.handle:!inspectAc1012(f.raw,f.typed,r)&&!r.handle;
}
}
int main(int argc,char**argv){
 if(argc==3 && std::string(argv[1]).find("--emit-")==0){
  const std::string flag(argv[1]);Options o;
  if(flag.find("--emit-r13-")==0){o.legacy=true;o.r13=true;}
  else if(flag.find("--emit-r14-")==0)o.legacy=true;
  else if(flag.find("--emit-")!=0)return 2;
  if(flag.find("bad-role")!=std::string::npos)o.firstRole=3u;
  else if(flag.find("swapped")!=std::string::npos)std::swap(o.first,o.second);
  else if(flag.find("reversed")!=std::string::npos)o.reverse=true;
  else if(flag.find("body")==std::string::npos)return 2;
  const auto f=build(o);std::ofstream out(argv[2],std::ios::binary|std::ios::trunc);
  out.write(reinterpret_cast<const char*>(f.raw.m_rawBytes.data()),f.raw.m_rawBytes.size());return out?0:1;}
 if(argc==3 && (std::string(argv[1])=="--r13-dwg" || std::string(argv[1])=="--r14-dwg"))return live(argv[2],std::string(argv[1])=="--r13-dwg")?0:1;
 if(argc==3 && (std::string(argv[1])=="--r13-body" || std::string(argv[1])=="--r14-body"))return legacy(std::string(argv[1])=="--r13-body",argv[2])?0:1;
 if(argc!=1)return 2;if(!legacy(true)||!legacy(false))return 21;auto f=build();Result r;
 if(!inspect(f.raw,f.typed,r)||r.handle!=0xdbu||r.owner!=0x6bu||r.roundtrip!=0xdcu||r.cellStyleMap!=0xddu
    ||r.dataEndBit!=607u||r.ownerStartBit!=607u||r.roundtripStartBit!=623u||r.mapStartBit!=639u||r.mapEndBit!=655u)return 3;
 const auto original=f.raw.m_rawBytes;for(std::size_t i=0;i<original.size();++i){f.raw.m_rawBytes.assign(original.begin(),original.begin()+i);f.raw.m_objectSize=static_cast<std::uint32_t>(i);if(!refused(f))return 4;}
 Options o;o.ownerRole=3;if(!refused(build(o)))return 5;o={};o.firstRole=3;if(!refused(build(o)))return 6;o={};o.secondRole=5;if(!refused(build(o)))return 7;
 o={};o.reverse=true;if(!refused(build(o)))return 8;o={};o.reserved=true;if(!refused(build(o)))return 9;
 o={};o.first=o.second;if(!refused(build(o)))return 10;o={};o.first=o.owner;if(!refused(build(o)))return 11;
 f=build();std::swap(f.typed.m_entries[0],f.typed.m_entries[1]);if(!refused(f))return 12;
 f=build();f.typed.hardOwner=0;if(!refused(f))return 13;f=build();f.typed.parentHandle++;if(!refused(f))return 14;
 f=build();f.raw.m_rawBytes.resize(4097u);f.raw.m_objectSize=4097u;if(!refused(f))return 15;
 f=build();f.raw.m_rawBytes.back()|=1u;if(!refused(f))return 16;
 f=build();fault::count=0;fault::active=true;const bool good=inspect(f.raw,f.typed,r);fault::active=false;const auto count=fault::count;if(!good||!count)return 17;
 for(std::size_t i=0;i<count;++i){fault::remaining=static_cast<long>(i);if(!refused(f))return 18;fault::remaining=-1;if(!inspect(f.raw,f.typed,r))return 19;}
 return 0;
}
