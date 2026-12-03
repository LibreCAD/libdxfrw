// SPDX-License-Identifier: GPL-2.0-or-later
// Differential lineweight sentinel and invalid representations, not rendering proof.
#include "../../tests/lc3_compat_check.cpp"
#include <filesystem>
#include <fstream>
#include <iostream>
class Author final:public LC3CompatCheck {
public:
 Author(dxfRW& w,unsigned k,int value):writer(w),kind(k) {
  for(DRW_Point* p:{static_cast<DRW_Point*>(&line),static_cast<DRW_Point*>(&circle),static_cast<DRW_Point*>(&arc)}){p->basePoint={1.,2.,0.};p->color=3;p->lWeight=static_cast<DRW_LW_Conv::lineWidth>(value);}
  line.secPoint={3.,4.,0.};circle.radious=arc.radious=2.;arc.staangle=.25;arc.endangle=1.25;
 }
 void writeEntities()override{written=kind==0?writer.writeLine(&line):kind==1?writer.writeCircle(&circle):writer.writeArc(&arc);}
 bool finalizeDxfWrite()override{return written;}
 dxfRW& writer;unsigned kind;bool written=false;DRW_Line line;DRW_Circle circle;DRW_Arc arc;
};
int main(int argc,char** argv){
 if(argc!=2||!std::filesystem::is_directory(argv[1]))return 2;
 const int values[]={29,30,31,-1,24,28,32,2147483647};
 for(unsigned k=0;k<3;++k)for(unsigned a=0;a<8;++a)for(unsigned v=0;v<4;++v)for(bool binary:{false,true})for(bool lossless:{false,true}){
  auto version=v==0?DRW::AC1009:v==1?DRW::AC1014:v==2?DRW::AC1015:DRW::AC1018;
  auto name=std::to_string(k)+"-"+std::to_string(a)+"-"+std::to_string(v)+"-"+std::to_string(binary)+"-"+std::to_string(lossless)+".dxf";
  auto path=std::filesystem::path(argv[1])/name;{std::ofstream f(path,std::ios::binary);f<<"SENTINEL";if(!f)return 1;}
  dxfRW w(path.string().c_str());if(lossless)w.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);Author a1(w,k,values[a]);bool ok=w.write(&a1,version,binary);
  std::cout<<name<<' '<<ok<<' '<<a1.written<<' '<<w.getLastDiagnostic().code;for(const auto& row:w.leftOut())std::cout<<' '<<row.first<<'='<<row.second;std::cout<<'\n';
 }
}
