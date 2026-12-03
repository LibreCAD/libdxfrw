#include "lc3_compat_check.cpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
class Author final : public LC3CompatCheck {
public:
 explicit Author(dxfRW& value):writer(value) {text.basePoint={1.,2.,0.};text.height=2.5;text.text="HIDDEN";}
 void writeEntities() override {written=writer.writeText(&text);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& writer;DRW_Text text;bool written=false;
};
int main(int argc,char** argv) {
 if(argc!=2)return 2;
 const auto output=std::filesystem::path(argv[1]);unsigned count=0;
 for(unsigned field=0;field<3u;++field)for(int value:field==0u?std::vector<int>{0,0x1276ab,0xffffff}:field==1u?std::vector<int>{-1,0x02000080,0x03000080}:std::vector<int>{0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23})
  for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015})for(bool binary:{false,true})for(bool strict:{false,true}) {
   if(field==2u && version==DRW::AC1015)continue;
   dxfRW writer(output.string().c_str());if(strict)writer.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);Author author(writer);
   if(field==0u)author.text.color24=value;else if(field==1u)author.text.transparency=value;else author.text.lWeight=static_cast<DRW_LW_Conv::lineWidth>(value);
   const auto before=author.text;{std::ofstream f(output,std::ios::binary|std::ios::trunc);if(!(f<<"SENTINEL"))return 3;}
   if(writer.write(&author,version,binary) || author.written)return 4;
   std::ifstream f(output,std::ios::binary);if(!f || std::string(std::istreambuf_iterator<char>(f),{})!="SENTINEL")return 5;f.close();
   if(author.text.eType!=before.eType || author.text.color24!=before.color24 || author.text.colorName!=before.colorName || author.text.transparency!=before.transparency || author.text.lWeight!=before.lWeight || author.text.ltypeScale!=before.ltypeScale || author.text.visible!=before.visible || author.text.text!=before.text || author.text.height!=before.height || author.text.basePoint.x!=before.basePoint.x || author.text.basePoint.y!=before.basePoint.y || author.text.basePoint.z!=before.basePoint.z)return 6;
   const char* reason=field==0u?"TEXT (truecolor is not preserved by this DXF writer)":field==1u?"TEXT (explicit transparency is not retained for this DXF target)":"TEXT (lineweight is not preserved by this DXF writer)";if(writer.leftOut().count(reason)!=1u)return 7;
   if(field==0u)author.text.color24=-1;else if(field==1u)author.text.transparency=DRW::Opaque;else author.text.lWeight=DRW_LW_Conv::widthByLayer;
   author.written=false;if(!writer.write(&author,version,binary) || !author.written)return 8;++count;
  }
 if(count!=264u)return 9;std::cout<<"PASS "<<count<<" selected direct refusal/state/sentinel/same-writer retry controls\n";return 0;
}
