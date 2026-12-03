#include "lc3_compat_check.cpp"
#include <filesystem>
#include <iostream>
class Author final:public LC3CompatCheck {
public:
 explicit Author(dxfRW& value,int mode):writer(value) {text.basePoint={1.,2.,0.};text.height=2.5;text.text="SHADOW ENUM WITNESS";text.shadow=static_cast<DRW::ShadowMode>(mode);text.shadowHandle=0x1234;}
 void writeEntities() override {written=writer.writeText(&text);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& writer;DRW_Text text;bool written=false;
};
int main(int argc,char**argv) {
 if(argc!=2 || !std::filesystem::is_directory(argv[1]))return 2;
 for(int mode:{0,1,2,3})for(auto v:{DRW::AC1009,DRW::AC1014,DRW::AC1015,DRW::AC1018,DRW::AC1021})for(bool b:{false,true}) {
  const auto path=std::filesystem::path(argv[1])/(std::to_string(mode)+"-"+std::to_string(static_cast<int>(v))+"-"+std::to_string(b)+".dxf");dxfRW writer(path.string().c_str());Author a(writer,mode);bool ok=writer.write(&a,v,b);std::cout<<path.filename().string()<<' '<<ok<<' '<<a.written<<' '<<writer.getLastDiagnostic().code<<'\n';
 }
}
