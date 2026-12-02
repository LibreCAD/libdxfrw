#include "lc3_compat_check.cpp"
#include <filesystem>
#include <iostream>
class TextAuthor final : public LC3CompatCheck {
public:
 TextAuthor(dxfRW& value, DRW::ShadowMode mode):writer(value) {text.basePoint={1.,2.,0.};text.height=2.5;text.text="SHADOW TEXT WITNESS";text.shadow=mode;}
 void writeEntities() override {written=writer.writeText(&text);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& writer;DRW_Text text;bool written=false;
};
int main(int argc,char** argv) {
 if(argc!=2)return 2;
 auto dir=std::filesystem::path(argv[1]);std::filesystem::create_directories(dir);
 for(auto mode:{DRW::CastAndReceieveShadows,DRW::CastShadows,DRW::ReceiveShadows,DRW::IgnoreShadows})for(auto v:{DRW::AC1009,DRW::AC1014,DRW::AC1015,DRW::AC1018,DRW::AC1021})for(bool binary:{false,true}) {
  auto p=dir/(std::to_string(static_cast<int>(mode))+"-"+std::to_string(static_cast<int>(v))+"-"+std::to_string(binary)+".dxf");dxfRW w(p.string().c_str());TextAuthor a(w,mode);bool ok=w.write(&a,v,binary);std::cout<<p.filename().string()<<' '<<ok<<' '<<a.written<<' '<<w.getLastDiagnostic().code<<'\n';
 }
}
