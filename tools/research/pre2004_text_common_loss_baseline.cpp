#include "lc3_compat_check.cpp"
#include <filesystem>
#include <iostream>
#include <string>
class TextAuthor final : public LC3CompatCheck {
public:
 explicit TextAuthor(dxfRW& target, unsigned selected) : writer(target) {
  text.basePoint={1.,2.,0.};text.height=2.5;text.text="LEGACY APPEARANCE WITNESS";
  if(selected==0) text.color24=0x1276ab;
  if(selected==1) text.transparency=0x03000080;
  if(selected==2) text.lWeight=DRW_LW_Conv::width07;
 }
 void writeEntities() override {written=writer.writeText(&text);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& writer; DRW_Text text; bool written=false;
};
int main(int argc,char** argv) {
 if(argc!=2 || !std::filesystem::is_directory(argv[1]))return 2;
 for(unsigned field=0;field<3;++field)for(const auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015,DRW::AC1018})for(bool binary:{false,true}) {
  auto path=std::filesystem::path(argv[1])/(std::to_string(field)+"-"+std::to_string((int)version)+"-"+std::to_string(binary)+".dxf");
  dxfRW writer(path.string().c_str());TextAuthor author(writer,field);bool ok=writer.write(&author,version,binary);
  std::cout<<path.filename().string()<<" "<<ok<<" "<<author.written<<" "<<writer.getLastDiagnostic().code<<"\n";
 }
}
