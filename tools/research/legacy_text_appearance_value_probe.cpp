#include "lc3_compat_check.cpp"
#include <filesystem>
#include <iostream>
#include <string>
class TextAuthor final : public LC3CompatCheck {
public:
 TextAuthor(dxfRW& w, char kind, int value):writer(w) {text.basePoint={1.,2.,0.};text.height=2.5;text.text="WITNESS";if(kind=='a')text.transparency=value;else text.lWeight=static_cast<DRW_LW_Conv::lineWidth>(value);}
 void writeEntities() override {written=writer.writeText(&text);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& writer;DRW_Text text;bool written=false;
};
int main(int argc,char** argv) {
 if(argc!=2)return 2;std::filesystem::path dir(argv[1]);std::filesystem::create_directories(dir);
 for(char kind:{'a','w'}) { const std::vector<int> values=kind=='a'?std::vector<int>{0,1,0x00000080,-1,0x01000000,0x01000080,0x02000080,0x03000080,0x01000100,0x02000180,0x03000100,0x04000000}:std::vector<int>{-1,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,28,29,30,31,32,99};
  for(int value:values)for(auto v:{DRW::AC1009,DRW::AC1014,DRW::AC1015,DRW::AC1018})for(bool binary:{false,true}) {
   auto p=dir/(std::string(1,kind)+"-"+std::to_string(value)+"-"+std::to_string((int)v)+"-"+std::to_string(binary)+".dxf");dxfRW w(p.string().c_str());TextAuthor a(w,kind,value);bool ok=w.write(&a,v,binary);std::cout<<p.filename().string()<<' '<<ok<<' '<<a.written<<' '<<w.getLastDiagnostic().code<<'\n';
  }
 }
}
