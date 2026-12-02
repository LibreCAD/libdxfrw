// SPDX-License-Identifier: GPL-2.0-or-later
// Generated direct/adapter controls; no native producer or rendering claim.
#include "../../tests/lc3_compat_check.cpp"
#include "dx_iface.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
namespace {
const std::string sentinel="prior destination bytes\n";

class L final:public DRW_Line{};class C final:public DRW_Circle{};class A final:public DRW_Arc{};
class Author final:public LC3CompatCheck {
public:
 Author(dxfRW& w,unsigned k,unsigned r):writer(w),kind(k),route(r){
  for(DRW_Point* p:{static_cast<DRW_Point*>(&line),static_cast<DRW_Point*>(&lineSub),static_cast<DRW_Point*>(&circle),static_cast<DRW_Point*>(&circleSub),static_cast<DRW_Point*>(&arc),static_cast<DRW_Point*>(&arcSub)}){p->basePoint={1.,2.,3.};p->color=3;}
  line.secPoint=lineSub.secPoint={4.,5.,6.};circle.radious=circleSub.radious=arc.radious=arcSub.radious=4.;arc.staangle=arcSub.staangle=.25;arc.endangle=arcSub.endangle=1.25;
 }
 DRW_Point* selected(){if(kind==0)return route>=2?static_cast<DRW_Point*>(&lineSub):static_cast<DRW_Point*>(&line);if(kind==1)return route>=2?static_cast<DRW_Point*>(&circleSub):static_cast<DRW_Point*>(&circle);return route>=3?static_cast<DRW_Point*>(&arcSub):static_cast<DRW_Point*>(&arc);}
 void writeEntities()override{
  if(kind==0){auto* p=static_cast<DRW_Line*>(selected());written=route%2?writer.writePoint(p):writer.writeLine(p);}
  else if(kind==1){auto* p=static_cast<DRW_Circle*>(selected());written=route%2?writer.writePoint(p):writer.writeCircle(p);}
  else{auto* p=static_cast<DRW_Arc*>(selected());written=(route==1||route==4)?writer.writeCircle(p):(route==2||route==5)?writer.writePoint(p):writer.writeArc(p);}
 }
 bool finalizeDxfWrite()override{return written;}
 dxfRW& writer;unsigned kind,route;bool written=false;DRW_Line line;L lineSub;DRW_Circle circle;C circleSub;DRW_Arc arc;A arcSub;
};
class Reader final:public LC3CompatCheck {
public:
 void addLine(const DRW_Line& p)override{capture(p,0);valid=valid&&p.secPoint.x==4.&&p.secPoint.y==5.&&p.secPoint.z==6.;}
 void addCircle(const DRW_Circle& p)override{capture(p,1);valid=valid&&p.radious==4.;}
 void addArc(const DRW_Arc& p)override{capture(p,2);valid=valid&&p.radious==4.&&std::fabs(p.staangle-.25)<1e-10&&std::fabs(p.endangle-1.25)<1e-10;}
 void capture(const DRW_Point& p,unsigned k){++count;kind=k;alpha=static_cast<int>(p.lWeight);valid=p.color==3&&p.basePoint.x==1.&&p.basePoint.y==2.&&p.basePoint.z==3.;}
 unsigned count=0,kind=3;int alpha=-2;bool valid=false;
};
bool seed(const std::filesystem::path& p){std::ofstream f(p,std::ios::binary|std::ios::trunc);return f&&bool(f<<sentinel);}
bool preserved(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);return f&&std::string(std::istreambuf_iterator<char>(f),{})==sentinel;}
bool read(const std::filesystem::path& p,unsigned kind,int alpha){dxfRW f(p.string().c_str());Reader r;return f.read(&r,false)&&r.count==1u&&r.kind==kind&&r.valid&&r.alpha==alpha;}
bool intact(const DRW_Point& p,int alpha){return static_cast<int>(p.lWeight)==alpha&&p.color==3&&p.basePoint.x==1.&&p.basePoint.y==2.&&p.basePoint.z==3.;}
const char* revision(unsigned i){return i==0?"r12":i==1?"r14":i==2?"r2000":"r2004";}
DRW::Version ver(unsigned i){return i==0?DRW::AC1009:i==1?DRW::AC1014:i==2?DRW::AC1015:DRW::AC1018;}
bool direct(const std::filesystem::path& root){
 for(unsigned kind=0;kind<3;++kind)for(unsigned route=0;route<4;++route)for(unsigned sample=0;sample<24;++sample)for(bool binary:{false,true})for(bool strictText:{false,true}){
  auto prefix=std::string("direct-")+std::to_string(kind)+"-"+std::to_string(route)+"-"+std::to_string(sample)+"-"+std::to_string(binary)+"-"+std::to_string(strictText)+"-";auto work=root/(prefix+"work.dxf");dxfRW w(work.string().c_str());if(strictText)w.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);Author a(w,kind,route);
  for(unsigned i=0;i<2;++i){a.selected()->lWeight=static_cast<DRW_LW_Conv::lineWidth>(sample);a.written=false;const auto type=a.selected()->eType;const auto handle=a.selected()->handle;
   if(!seed(work)||w.write(&a,ver(i),binary)||a.written||!preserved(work)||!intact(*a.selected(),static_cast<int>(sample))||a.selected()->eType!=type||a.selected()->handle!=handle)return false;
   a.selected()->lWeight=DRW_LW_Conv::widthByLayer;a.written=false;if(!w.write(&a,ver(i),binary)||!a.written||!intact(*a.selected(),static_cast<int>(DRW_LW_Conv::widthByLayer))||!read(work,kind,static_cast<int>(DRW_LW_Conv::widthByLayer)))return false;
   std::filesystem::copy_file(work,root/(prefix+revision(i)+"-corrected.dxf"),std::filesystem::copy_options::overwrite_existing);
  }
  a.selected()->lWeight=static_cast<DRW_LW_Conv::lineWidth>(sample);a.written=false;int normalized=static_cast<int>(sample);
  for(unsigned i:{2u,3u}) {a.written=false;if(!w.write(&a,ver(i),binary)||!a.written||!intact(*a.selected(),static_cast<int>(sample))||!read(work,kind,normalized))return false;
   std::filesystem::copy_file(work,root/(prefix+revision(i)+".dxf"),std::filesystem::copy_options::overwrite_existing);}
 }
 return true;
}
bool adapter(const std::filesystem::path& root){
 for(unsigned kind=0;kind<3;++kind)for(unsigned sample=0;sample<3;++sample){
  const int weight[]={0,35,211};const auto source=root/("source-"+std::to_string(kind)+"-"+std::to_string(sample)+".dxf");
  {std::ofstream f(source);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n0\n"<<(kind==0?"LINE":kind==1?"CIRCLE":"ARC")<<"\n100\nAcDbEntity\n8\n0\n62\n3\n370\n"<<weight[sample]<<"\n100\n"<<(kind==0?"AcDbLine":"AcDbCircle")<<"\n10\n1\n20\n2\n30\n3\n";if(kind==0)f<<"11\n4\n21\n5\n31\n6\n";else f<<"40\n4\n";if(kind==2)f<<"100\nAcDbArc\n50\n14.32394487827058\n51\n71.6197243913529\n";f<<"0\nENDSEC\n0\nEOF\n";if(!f)return false;}
  for(bool binary:{false,true})for(bool strict:{false,true})for(bool strictText:{false,true}){
   dx_iface codec;dx_data data;if(!codec.fileImport(source.string(),&data,false)||!data.mBlock||data.mBlock->ent.size()!=1u)return false;auto* p=dynamic_cast<DRW_Point*>(data.mBlock->ent.front());int value=sample==0?0:sample==1?9:23;if(!p||!intact(*p,value))return false;
   auto policy=strictText?DRW::DxfTextWritePolicy::RequireLossless:DRW::DxfTextWritePolicy::Compatible;auto input=strict?dx_dxfSourceTextPolicy::RequireValidSource:dx_dxfSourceTextPolicy::Compatible;auto proxy=strict?dx_dxfProxyGraphicsPolicy::FailIfNotPreserved:dx_dxfProxyGraphicsPolicy::Compatible;auto complete=strict?dx_dwgReadCompletenessPolicy::RequireComplete:dx_dwgReadCompletenessPolicy::Legacy;
   auto prefix=std::string("adapter-")+std::to_string(kind)+"-"+std::to_string(sample)+"-"+std::to_string(binary)+"-"+std::to_string(strict)+"-"+std::to_string(strictText)+"-";
   for(unsigned i=0;i<2;++i){auto out=root/(prefix+revision(i)+"-corrected.dxf");if(!seed(out)||codec.fileExport(out.string(),ver(i),binary,&data,false,strict,input,policy,proxy,complete)||!preserved(out)||!intact(*p,value))return false;
    p->lWeight=DRW_LW_Conv::widthByLayer;if(!codec.fileExport(out.string(),ver(i),binary,&data,false,strict,input,policy,proxy,complete)||!read(out,kind,static_cast<int>(DRW_LW_Conv::widthByLayer)))return false;p->lWeight=static_cast<DRW_LW_Conv::lineWidth>(value);
   }
   for(unsigned i:{2u,3u}){auto out=root/(prefix+revision(i)+".dxf");if(!codec.fileExport(out.string(),ver(i),binary,&data,false,strict,input,policy,proxy,complete)||!read(out,kind,value))return false;}
  }
 }
 return true;
}
bool existingRoutes(const std::filesystem::path& root){
 for(bool binary:{false,true}) {
  const auto path=root/(std::string("routing-")+std::to_string(binary)+".dxf");
  for(unsigned kind:{0u,1u,2u}) {
   const unsigned route=kind==2u?1u:0u;dxfRW w(path.string().c_str());Author a(w,kind,route);
   const auto type=a.selected()->eType;a.selected()->eType=DRW::UNKNOWN;a.selected()->lWeight=DRW_LW_Conv::width09;
   if(!seed(path)||w.write(&a,DRW::AC1018,binary)||a.written||!preserved(path))return false;
   a.selected()->eType=type;a.written=false;
   if(!w.write(&a,DRW::AC1018,binary)||!a.written||!read(path,kind,9))return false;
  }
  for(unsigned route:{4u,5u}) {
   dxfRW w(path.string().c_str());Author a(w,2u,route);a.selected()->lWeight=DRW_LW_Conv::width09;
   if(!seed(path)||w.write(&a,DRW::AC1018,binary)||a.written||!preserved(path))return false;
   a.route=3u;a.written=false;if(!w.write(&a,DRW::AC1018,binary)||!a.written||!read(path,2u,9))return false;
  }
 }
 return true;
}
}
int main(int argc,char** argv){if(argc!=2||!std::filesystem::is_directory(argv[1]))return 2;auto root=std::filesystem::path(argv[1]);if(!direct(root)){std::cerr<<"direct lineweight failed\n";return 1;}if(!adapter(root)){std::cerr<<"adapter lineweight failed\n";return 1;}if(!existingRoutes(root)){std::cerr<<"existing routes failed\n";return 1;}std::cout<<"PASS: direct/base/derived, tag/subtype rejection, strict/compatible adapter lineweight, preservation and corrected retries\n";}
