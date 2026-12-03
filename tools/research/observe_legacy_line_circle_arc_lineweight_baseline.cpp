// SPDX-License-Identifier: GPL-2.0-or-later
// Generated direct-writer evidence only; no native-producer claim.
#include "../../tests/lc3_compat_check.cpp"
#include <filesystem>
#include <iostream>
#include <string>
class Author final : public LC3CompatCheck {
public:
 Author(dxfRW& w,unsigned k,DRW_LW_Conv::lineWidth weight):writer(w),kind(k){
  for(DRW_Point* p:{static_cast<DRW_Point*>(&line),static_cast<DRW_Point*>(&circle),static_cast<DRW_Point*>(&arc)})
   {p->basePoint={1.,2.,0.};p->color=3;p->lWeight=weight;}
  line.secPoint={3.,4.,0.};circle.radious=arc.radious=2.;arc.staangle=0.25;arc.endangle=1.25;
 }
 void writeEntities() override {written=kind==0?writer.writeLine(&line):kind==1?writer.writeCircle(&circle):writer.writeArc(&arc);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& writer;unsigned kind;bool written=false;DRW_Line line;DRW_Circle circle;DRW_Arc arc;
};
int main(int argc,char** argv){
 if(argc!=2||!std::filesystem::is_directory(argv[1]))return 2;
 const DRW_LW_Conv::lineWidth values[]={DRW_LW_Conv::width00,DRW_LW_Conv::width09,DRW_LW_Conv::width23,DRW_LW_Conv::widthByLayer,DRW_LW_Conv::widthByBlock,DRW_LW_Conv::widthDefault};
 for(unsigned kind=0;kind<3;++kind)for(unsigned sample=0;sample<6;++sample)for(unsigned v=0;v<4;++v)
  for(bool binary:{false,true})for(bool lossless:{false,true}){
   auto version=v==0?DRW::AC1009:v==1?DRW::AC1014:v==2?DRW::AC1015:DRW::AC1018;
   auto filename=std::to_string(kind)+"-"+std::to_string(sample)+"-"+std::to_string(v)+"-"+std::to_string(binary)+"-"+std::to_string(lossless)+".dxf";
   dxfRW writer((std::filesystem::path(argv[1])/filename).string().c_str());
   if(lossless)writer.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
   Author a(writer,kind,values[sample]);if(!writer.write(&a,version,binary)||!a.written){std::cerr<<"refused "<<filename<<'\n';return 1;}
  }
 std::cout<<"288 generated baseline writes accepted\n";
}
