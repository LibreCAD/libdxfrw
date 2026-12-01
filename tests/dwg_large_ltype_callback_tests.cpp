// SPDX-License-Identifier: GPL-2.0-or-later
// Selected ODA AC1024 large LTYPE_CONTROL callback graph.
#include "libdwgr.h"
#include "lc3_compat_check.cpp"
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <set>
#include <sstream>
#include <string>
#include <vector>

class Observer final : public LC3CompatCheck {
public:
    explicit Observer(unsigned ordinary) : count(ordinary), target(0x100u+ordinary-2u) {
        std::ostringstream text;
        text << "LCNT_" << std::setw(3) << std::setfill('0') << (ordinary-2u);
        targetName=text.str();
    }
    void addLType(const DRW_LType& row) override {
        ++ltypes;
        if (!names.insert(row.name).second || !handles.insert(row.handle).second) valid=false;
        if (row.name==targetName || row.handle==target) {
            ++targets;
            targetValid=row.name==targetName && row.handle==target && row.parentHandle==0x500u
                && row.path.size()==2u && row.path[0]==0.5 && row.path[1]==-0.5;
        }
    }
    void addLayer(const DRW_Layer& row) override {
        if (row.name!="COUNT_LAYER") return;
        ++layers;
        layerValid=row.handle==0x400u && row.lTypeH.ref==target && row.lineType==targetName;
    }
    void addLine(const DRW_Line& row) override {
        ++lines;
        lineValid=row.handle==0x401u && row.dwgLayerHandle()==0x400u
            && row.dwgLinetypeHandle()==target && row.layer=="COUNT_LAYER"
            && row.lineType==targetName && row.basePoint.x==0.0 && row.basePoint.y==0.0
            && row.basePoint.z==0.0 && row.secPoint.x==4.0 && row.secPoint.y==0.0
            && row.secPoint.z==0.0;
    }
    bool empty() const { return ltypes==0u && layers==0u && lines==0u; }
    bool complete() const {
        if (!valid || ltypes!=count+2u || names.size()!=count+2u || handles.size()!=count+2u
            || targets!=1u || !targetValid || layers!=1u || !layerValid || lines!=1u || !lineValid) {
            std::cerr << "expected ordinary="<<count<<" callbacks="<<ltypes<<" uniqueNames="<<names.size()
              <<" uniqueHandles="<<handles.size()<<" targets="<<targets<<" targetValid="<<targetValid
              <<" layers="<<layers<<" layerValid="<<layerValid<<" lines="<<lines
              <<" lineValid="<<lineValid<<" globallyValid="<<valid<<'\n';
            return false;
        }
        return true;
    }
private:
    unsigned count; std::uint32_t target; std::string targetName;
    std::set<std::string> names; std::set<std::uint32_t> handles;
    unsigned ltypes{0}, targets{0}, layers{0}, lines{0};
    bool targetValid{false}, layerValid{false}, lineValid{false}, valid{true};
};
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    const unsigned count=static_cast<unsigned>(std::stoul(argv[2]));
    if(count<255u||count>257u)return 2;
    std::ifstream input(argv[1],std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)),{});
    if(bytes.size()<6u || std::string(bytes.begin(),bytes.begin()+6)!="AC1024")return 2;
    for(bool extrusion : {false,true}) {
        dwgR reader(argv[1]); Observer rejected(count),accepted(count);
        if(reader.readBuffer(bytes.data(),6u,&rejected,extrusion) || !rejected.empty()) {
            std::cerr << "truncation unexpectedly accepted\n";return 1;
        }
        const bool result=reader.read(&accepted,extrusion);
        if(!result || reader.getError()!=DRW::BAD_NONE || reader.getVersion()!=DRW::AC1024 || !accepted.complete()) {
            std::cerr<<"full read="<<result<<" error="<<reader.getError()<<" extrusion="<<extrusion<<'\n';return 1;
        }
    }
    std::cout<<"AC1024 ordinary="<<count<<" graph callbacks, extrusion, truncation and same-reader retry passed\n";
}
