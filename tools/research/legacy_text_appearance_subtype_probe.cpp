#include "lc3_compat_check.cpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
class DerivedText final : public DRW_Text {};
class Author final : public LC3CompatCheck {
public:
 Author(dxfRW& out,unsigned kind,unsigned selectedRoute):writer(out),mode(kind),route(selectedRoute) {
  for(DRW_Text* value:{static_cast<DRW_Text*>(&attrib),static_cast<DRW_Text*>(&attdef),
      static_cast<DRW_Text*>(&mtext),static_cast<DRW_Text*>(&rtext),
      static_cast<DRW_Text*>(&arcText),static_cast<DRW_Text*>(&derived)}) {
   value->basePoint={1.,2.,0.};value->height=2.5;value->text="SUBTYPE";value->color24=0x1276ab;value->transparency=0x03000080;value->lWeight=DRW_LW_Conv::width07;
  }
  attrib.tag="TEST";attdef.tag="TEST";
 }
 void writeEntities() override {
  DRW_Text* value=mode==0u?static_cast<DRW_Text*>(&attrib):mode==1u?static_cast<DRW_Text*>(&attdef)
   :mode==2u?static_cast<DRW_Text*>(&mtext):mode==3u?static_cast<DRW_Text*>(&rtext)
   :mode==4u?static_cast<DRW_Text*>(&arcText):static_cast<DRW_Text*>(&derived);
  if(route==0u)written=writer.writeText(value);
  else if(route==1u)written=writer.writeLine(value);
  else written=writer.writePoint(value);
 }
 bool finalizeDxfWrite() override {return written;}
 dxfRW& writer;unsigned mode,route;bool written=false;
 DRW_Attrib attrib;DRW_Attdef attdef;DRW_MText mtext;DRW_RText rtext;DRW_ArcAlignedText arcText;DerivedText derived;
};
int main(int argc,char** argv) {
 if(argc!=2 || !std::filesystem::is_directory(argv[1]))return 2;
 const auto root=std::filesystem::path(argv[1]);
 for(unsigned kind=0;kind<6u;++kind)for(unsigned route=0;route<3u;++route) {
  if(kind==5u && route==0u)continue;
  for(const auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015})for(bool binary:{false,true})for(bool lossless:{false,true}) {
   const auto name=std::to_string(kind)+"-"+std::to_string(route)+"-"+std::to_string(static_cast<int>(version))+"-"+std::to_string(binary)+"-"+std::to_string(lossless)+".dxf";
   const auto path=root/name;{std::ofstream out(path,std::ios::binary|std::ios::trunc);if(!(out<<"SENTINEL"))return 1;}
   dxfRW writer(path.string().c_str());if(lossless)writer.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
   Author source(writer,kind,route);const bool ok=writer.write(&source,version,binary);const auto diagnostic=writer.getLastDiagnostic();
   std::cout<<name<<' '<<ok<<' '<<source.written<<' '<<diagnostic.code<<'\n';
  }
 }
}
