// SPDX-License-Identifier: GPL-2.0-or-later
// Generated direct-writer baseline; no native producer or rendering claim.
#include "../../tests/lc3_compat_check.cpp"
#include <filesystem>
#include <iostream>
#include <string>

class Author final : public LC3CompatCheck {
public:
 Author(dxfRW& output, unsigned type): writer(output), kind(type) {
  for (DRW_Point* p : {&point, static_cast<DRW_Point*>(&circle), static_cast<DRW_Point*>(&arc)}) {
   p->basePoint={1.,2.,0.};p->color=3;p->color24=-1;p->colorName="Palette$Blue";
  }
  circle.radious=2.;arc.radious=2.;arc.staangle=0.1;arc.endangle=1.1;
 }
 void writeEntities() override {written=kind==0u?writer.writePoint(&point):kind==1u?writer.writeCircle(&circle):writer.writeArc(&arc);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& writer;unsigned kind;bool written=false;DRW_Point point;DRW_Circle circle;DRW_Arc arc;
};
int main(int argc,char** argv) {
 if(argc!=2 || !std::filesystem::is_directory(argv[1]))return 2;
 for(unsigned kind=0;kind<3;++kind) for(unsigned index=0;index<4;++index)
  for(bool binary:{false,true}) for(bool lossless:{false,true}) {
   const auto version=index==0?DRW::AC1009:index==1?DRW::AC1014:index==2?DRW::AC1015:DRW::AC1018;
   const auto name=std::to_string(kind)+"-"+std::to_string(index)+"-"+std::to_string(binary)+"-"+std::to_string(lossless)+".dxf";
   const auto output=std::filesystem::path(argv[1])/name;dxfRW writer(output.string().c_str());
   if(lossless)writer.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
   Author author(writer,kind);const bool result=writer.write(&author,version,binary);
   if(!result || !author.written){std::cerr << "baseline write refused " << name << '\n';return 1;}
  }
 std::cout << "48 generated baseline writes accepted\n";
}
