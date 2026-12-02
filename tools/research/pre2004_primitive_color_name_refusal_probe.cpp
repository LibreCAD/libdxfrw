// SPDX-License-Identifier: GPL-2.0-or-later
// Generated direct/adapter controls only; no native source or renderer claim.
#include "../../tests/lc3_compat_check.cpp"
#include "dx_iface.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
namespace {
const std::string name="Palette$Blue", sentinel="prior destination bytes\n";
class P final:public DRW_Point{};class C final:public DRW_Circle{};class A final:public DRW_Arc{};
class Author final:public LC3CompatCheck {
public:
 Author(dxfRW& w,unsigned k,unsigned r):writer(w),kind(k),route(r) {
  for(DRW_Point* p:{&point,static_cast<DRW_Point*>(&pointSub),static_cast<DRW_Point*>(&circle),static_cast<DRW_Point*>(&circleSub),static_cast<DRW_Point*>(&arc),static_cast<DRW_Point*>(&arcSub)}) {p->basePoint={1.,2.,3.};p->color=3;p->color24=-1;}
  circle.radious=circleSub.radious=arc.radious=arcSub.radious=4.;arc.staangle=arcSub.staangle=0.25;arc.endangle=arcSub.endangle=1.25;
 }
 DRW_Point* selected() {if(kind==0)return route?&pointSub:&point;if(kind==1)return route>=2?static_cast<DRW_Point*>(&circleSub):static_cast<DRW_Point*>(&circle);return route>=3?static_cast<DRW_Point*>(&arcSub):static_cast<DRW_Point*>(&arc);}
 void writeEntities() override {
  if(kind==0)emitted=writer.writePoint(selected());
  else if(kind==1) {auto* p=static_cast<DRW_Circle*>(selected());emitted=(route%2)?writer.writePoint(p):writer.writeCircle(p);}
  else {auto* p=static_cast<DRW_Arc*>(selected());emitted=(route==1||route==4)?writer.writeCircle(p):(route==2||route==5)?writer.writePoint(p):writer.writeArc(p);}
 }
 bool finalizeDxfWrite() override {return emitted;}
 dxfRW& writer;unsigned kind,route;bool emitted=false;DRW_Point point;P pointSub;DRW_Circle circle;C circleSub;DRW_Arc arc;A arcSub;
};
class Reader final:public LC3CompatCheck {
public:
 void addPoint(const DRW_Point& p)override{capture(p,0);}
 void addCircle(const DRW_Circle& p)override{capture(p,1);valid=valid&&p.radious==4.;}
 void addArc(const DRW_Arc& p)override{capture(p,2);valid=valid&&p.radious==4.&&std::abs(p.staangle-0.25)<1e-10&&std::abs(p.endangle-1.25)<1e-10;}
 void capture(const DRW_Point& p,unsigned k){++count;kind=k;colorName=p.colorName;valid=p.color==3&&p.color24==-1&&p.basePoint.x==1.&&p.basePoint.y==2.&&p.basePoint.z==3.;}
 unsigned count=0,kind=3;bool valid=false;std::string colorName;
};
bool seed(const std::filesystem::path& p){std::ofstream f(p,std::ios::binary|std::ios::trunc);return f&&bool(f<<sentinel);}
bool preserved(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);return f&&std::string(std::istreambuf_iterator<char>(f),{})==sentinel;}
bool read(const std::filesystem::path& p,unsigned kind,const std::string& s){dxfRW f(p.string().c_str());Reader r;return f.read(&r,false)&&r.count==1u&&r.kind==kind&&r.valid&&r.colorName==s;}
bool intact(const DRW_Point& p,const std::string& s){return p.colorName==s&&p.color==3&&p.color24==-1&&p.basePoint.x==1.&&p.basePoint.y==2.&&p.basePoint.z==3.;}
const char* revision(unsigned i){return i==0?"r12":i==1?"r14":i==2?"r2000":"r2004";}
DRW::Version ver(unsigned i){return i==0?DRW::AC1009:i==1?DRW::AC1014:i==2?DRW::AC1015:DRW::AC1018;}
bool direct(const std::filesystem::path& root){
 for(unsigned kind=0;kind<3;++kind)for(unsigned route=0;route<(kind==0?2u:4u);++route)for(bool binary:{false,true})for(bool strictText:{false,true}){
  const auto prefix=std::string("direct-")+std::to_string(kind)+"-"+std::to_string(route)+"-"+std::to_string(binary)+"-"+std::to_string(strictText)+"-";
  const auto work=root/(prefix+"work.dxf");dxfRW w(work.string().c_str());if(strictText)w.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);Author a(w,kind,route);
  for(unsigned i=0;i<3;++i){a.selected()->colorName=name;a.emitted=false;const auto type=a.selected()->eType;const auto handle=a.selected()->handle;
   if(!seed(work)||w.write(&a,ver(i),binary)||a.emitted||!preserved(work)||!intact(*a.selected(),name)||a.selected()->eType!=type||a.selected()->handle!=handle)return false;
   a.selected()->colorName.clear();a.emitted=false;if(!w.write(&a,ver(i),binary)||!a.emitted||!intact(*a.selected(),"")||!read(work,kind,""))return false;
   std::filesystem::copy_file(work,root/(prefix+revision(i)+"-corrected.dxf"),std::filesystem::copy_options::overwrite_existing);
  }
  a.selected()->colorName=name;a.emitted=false;if(!w.write(&a,DRW::AC1018,binary)||!a.emitted||!intact(*a.selected(),name)||!read(work,kind,name))return false;
  std::filesystem::copy_file(work,root/(prefix+"r2004.dxf"),std::filesystem::copy_options::overwrite_existing);
 }
 return true;
}
bool adapter(const std::filesystem::path& root){
 for(unsigned kind=0;kind<3;++kind){
  const auto source=root/("source-"+std::to_string(kind)+".dxf");
  {std::ofstream f(source);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n0\n"<<(kind==0?"POINT":kind==1?"CIRCLE":"ARC")<<"\n100\nAcDbEntity\n8\n0\n62\n3\n430\nPalette$Blue\n100\n"<<(kind==0?"AcDbPoint":"AcDbCircle")<<"\n10\n1\n20\n2\n30\n3\n";if(kind)f<<"40\n4\n";if(kind==2)f<<"100\nAcDbArc\n50\n14.32394487827058\n51\n71.6197243913529\n";f<<"0\nENDSEC\n0\nEOF\n";if(!f)return false;}
  for(bool binary:{false,true})for(bool strict:{false,true})for(bool strictText:{false,true}){
   dx_iface codec;dx_data data;if(!codec.fileImport(source.string(),&data,false)||!data.mBlock||data.mBlock->ent.size()!=1u)return false;
   auto* p=dynamic_cast<DRW_Point*>(data.mBlock->ent.front());if(!p||!intact(*p,name))return false;
   auto policy=strictText?DRW::DxfTextWritePolicy::RequireLossless:DRW::DxfTextWritePolicy::Compatible;
   auto in=strict?dx_dxfSourceTextPolicy::RequireValidSource:dx_dxfSourceTextPolicy::Compatible;
   auto proxy=strict?dx_dxfProxyGraphicsPolicy::FailIfNotPreserved:dx_dxfProxyGraphicsPolicy::Compatible;
   auto complete=strict?dx_dwgReadCompletenessPolicy::RequireComplete:dx_dwgReadCompletenessPolicy::Legacy;
   const auto prefix=std::string("adapter-")+std::to_string(kind)+"-"+std::to_string(binary)+"-"+std::to_string(strict)+"-"+std::to_string(strictText)+"-";
   for(unsigned i=0;i<3;++i){const auto out=root/(prefix+revision(i)+"-corrected.dxf");if(!seed(out)||codec.fileExport(out.string(),ver(i),binary,&data,false,strict,in,policy,proxy,complete)||!preserved(out)||!intact(*p,name))return false;
    p->colorName.clear();if(!codec.fileExport(out.string(),ver(i),binary,&data,false,strict,in,policy,proxy,complete)||!read(out,kind,""))return false;p->colorName=name;
   }
   auto out=root/(prefix+"r2004.dxf");if(!codec.fileExport(out.string(),DRW::AC1018,binary,&data,false,strict,in,policy,proxy,complete)||!read(out,kind,name))return false;
  }
 }
 return true;
}
bool existingRoutes(const std::filesystem::path& root){
 for(bool binary:{false,true}) {
  auto work=root/(std::string("routing-")+std::to_string(binary)+".dxf");
  {
   dxfRW w(work.string().c_str());Author a(w,1u,0u);a.circle.colorName=name;a.circle.ltypeScale=2.;
   if(!seed(work)||w.write(&a,DRW::AC1009,binary)||a.emitted||!preserved(work)
      ||w.leftOut().count("CIRCLE (linetype scale or visibility is not preserved by this DXF writer)")!=1u)return false;
   a.circle.ltypeScale=1.;a.emitted=false;
   if(w.write(&a,DRW::AC1009,binary)||a.emitted||!preserved(work)
      ||w.leftOut().count("CIRCLE (color name is not preserved by this DXF writer)")!=1u)return false;
   a.circle.colorName.clear();a.emitted=false;
   if(!w.write(&a,DRW::AC1009,binary)||!a.emitted||!read(work,1u,""))return false;
  }
  for(unsigned route:{4u,5u}) {
   dxfRW w(work.string().c_str());Author a(w,2u,route);a.selected()->colorName=name;
   if(!seed(work)||w.write(&a,DRW::AC1018,binary)||a.emitted||!preserved(work)||!intact(*a.selected(),name))return false;
   a.route=3;a.emitted=false;if(!w.write(&a,DRW::AC1018,binary)||!a.emitted||!read(work,2,name))return false;
  }
  for(unsigned kind:{0u,1u}) {
   dxfRW w(work.string().c_str());Author a(w,kind,0u);const auto type=a.selected()->eType;
   a.selected()->eType=DRW::UNKNOWN;a.selected()->colorName=name;
   if(!seed(work)||w.write(&a,DRW::AC1018,binary)||a.emitted||!preserved(work))return false;
   a.selected()->eType=type;a.emitted=false;if(!w.write(&a,DRW::AC1018,binary)||!a.emitted||!read(work,kind,name))return false;
  }
 }
 return true;
}
}
int main(int argc,char** argv){if(argc!=2||!std::filesystem::is_directory(argv[1]))return 2;auto root=std::filesystem::path(argv[1]);if(!direct(root)){std::cerr<<"direct controls failed\n";return 1;}if(!adapter(root)){std::cerr<<"adapter controls failed\n";return 1;}if(!existingRoutes(root)){std::cerr<<"existing routes failed\n";return 1;}std::cout<<"PASS: selected direct/base/derived, adapter, subtype rejection, both policies/encodings, refusal/retry and AC1018 readback\n";}
