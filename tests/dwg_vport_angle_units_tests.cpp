#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "libdxfrw.h"
#include "intern/dwgbuffer.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgwriter18.h"
#include "drw_header.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <iostream>
#include <limits>

struct VportProbe:DRW_Vport {using DRW_Vport::parseDwg;};
class DwgBlockRecordXrefWireTestAccess {public:
 static bool frame(dwgWriter15& w,std::uint32_t id,std::vector<std::uint8_t>& b){auto i=std::find_if(w.m_objectMap.begin(),w.m_objectMap.end(),[id](const auto& x){return x.first==id;});if(i==w.m_objectMap.end())return false;const auto& d=w.buffer();dwgBuffer in(d.data()+i->second,d.size()-i->second);auto n=in.getModularShort();auto start=in.getPosition();if(!in.isGood()||n<=0||start+static_cast<std::size_t>(n)+2>d.size()-i->second)return false;b.assign(d.begin()+i->second+start,d.begin()+i->second+start+n);return true;}
 static bool emit(dwgWriter15& w,std::uint32_t id,const DRW_Vport& v){return w.emitVportRecord(id,v);}
};
static std::size_t findBD(const std::vector<std::uint8_t>& body,double value){dwgBufferW pattern;pattern.putBitDouble(value);const auto bit=[](const std::vector<std::uint8_t>& d,std::size_t i){return (d[i/8u]>>(7u-i%8u))&1u;};std::size_t found=body.size()*8u;for(std::size_t p=0;p+pattern.bitCount()<=body.size()*8u;++p){bool same=true;for(std::size_t i=0;i<pattern.bitCount();++i)if(bit(body,p+i)!=bit(pattern.data(),i)){same=false;break;}if(same){if(found!=body.size()*8u)return body.size()*8u;found=p;}}return found;}
static bool parseOverflow(){DRW_Header h;dwgWriter18 w(nullptr,&h);if(!w.prepareDwgClassManifest()||!w.writeFileHeaderStub()||!w.writeDwgHeader()||!w.writeDwgClasses()||!w.writeDwgObjects())return false;DRW_Vport v;v.name="ANGLECHECK";v.snapAngle=30.;v.twistAngle=45.;if(!DwgBlockRecordXrefWireTestAccess::emit(w,0xB00u,v))return false;std::vector<std::uint8_t> body;if(!DwgBlockRecordXrefWireTestAccess::frame(w,0xB00u,body))return false;VportProbe parsed;dwgBuffer good(body.data(),body.size());if(!parsed.parseDwg(DRW::AC1018,&good,0)||std::fabs(parsed.snapAngle-30.)>1e-10||std::fabs(parsed.twistAngle-45.)>1e-10)return false;for(double field:{30./ARAD,45./ARAD}){auto pos=findBD(body,field);if(pos==body.size()*8u)return false;auto bytes=body;dwgBufferW huge;huge.putBitDouble(1.e308);if(huge.bitCount()!=66u)return false;for(std::size_t i=0;i<66u;++i){auto mask=static_cast<std::uint8_t>(0x80u>>((pos+i)%8u));if((huge.data()[i/8u]>>(7u-i%8u))&1u)bytes[(pos+i)/8u]|=mask;else bytes[(pos+i)/8u]&=static_cast<std::uint8_t>(~mask);}dwgBuffer bad(bytes.data(),bytes.size());if(parsed.parseDwg(DRW::AC1018,&bad,0)||parsed.snapAngle!=0.||parsed.twistAngle!=0.)return false;dwgBuffer retry(body.data(),body.size());if(!parsed.parseDwg(DRW::AC1018,&retry,0)||std::fabs(parsed.snapAngle-30.)>1e-10||std::fabs(parsed.twistAngle-45.)>1e-10)return false;}return true;}
struct DerivedVport:DRW_Vport {};
struct Adapter:LC3CompatCheck {
 dwgRW* out=nullptr;bool bad=false,tilt=false,badTwist=false,derived=false,duplicate=false,active=false;int count=0;DRW_Vport got,value;DerivedVport sub;
 void writeVports() override {DRW_Vport& v=derived?static_cast<DRW_Vport&>(sub):value;v.name=active?"*AcTiVe":"ANGLECHECK";v.snapAngle=bad&&!badTwist?30.*std::numeric_limits<double>::denorm_min():30.;v.twistAngle=bad&&badTwist?30.*std::numeric_limits<double>::denorm_min():45.;if(tilt){v.viewDir={1,2,3};v.viewTarget={4,5,6};}(void)out->addVport(&v);if(duplicate){v.name="anglecheck";v.snapAngle=30.*std::numeric_limits<double>::denorm_min();(void)out->addVport(&v);}}
 void writeEntities() override {DRW_Line l;l.basePoint={1,2,3};l.secPoint={4,5,6};(void)out->writeLine(&l);}
 void addVport(const DRW_Vport& v) override {if(v.name=="ANGLECHECK"){got=v;++count;}}
};
// ODA 5.4.1 §20.4.64: inspect fields in wire order independently of
// DRW_Vport::parseDwg. R2007+ keeps the name in the separate string stream.
static bool wire() {
    const auto xy = [](const DRW_Coord& a, const DRW_Coord& b) {
        return a.x == b.x && a.y == b.y;
    };
    const auto xyz = [](const DRW_Coord& a, const DRW_Coord& b) {
        return a.x == b.x && a.y == b.y && a.z == b.z;
    };
    const auto near = [](double a, double b) { return std::fabs(a - b) < 1e-12; };
    for (auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                         DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        DRW_Vport v;
        v.name = "ANGLECHECK";
        v.height = 37.5; v.ratio = 1.75;
        v.center = {7, 8, 0}; v.viewTarget = {4, 5, 6}; v.viewDir = {1, 2, 3};
        v.twistAngle = 45; v.snapAngle = 30;
        v.viewMode = 21; v.fastZoom = 0; v.ucsIcon = 2;
        v.grid = 1; v.snap = 1; v.snapStyle = 1; v.snapIsopair = 2;
        v.gridSpacing = {2, 3, 0}; v.snapBase = {0.25, 0.5, 0};
        v.snapSpacing = {0.75, 1.25, 0};
        dwgBufferW body, strings, handles;
        if (!v.encodeDwg(version, &body, &strings, &handles)) return false;
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer in(body.data().data(), body.size(), &codec);
        dwgBuffer text(strings.data().data(), strings.size(), &codec);
        dwgBuffer* names = version > DRW::AC1018 ? &text : &in;
        if (names->getVariableText(version) != v.name) return false;
        if (version > DRW::AC1018) (void)in.getBitShort();
        else { (void)in.getBit(); (void)in.getBitShort(); (void)in.getBit(); }
        if (!near(in.getBitDouble(), v.height)
            || !near(in.getBitDouble(), v.height * v.ratio)
            || !xy(in.get2RawDouble(), v.center)
            || !xyz(in.get3BitDouble(), v.viewTarget)
            || !xyz(in.get3BitDouble(), v.viewDir)
            || !near(in.getBitDouble(), 45.0 / ARAD)) return false;
        (void)in.getBitDouble(); (void)in.getBitDouble(); (void)in.getBitDouble();
        for (int bit : {1, 0, 1, 0}) if (in.getBit() != bit) return false;
        if (in.getRawChar8() != v.renderMode) return false;
        if (version > DRW::AC1018) {
            if (in.getBit() != v.useDefaultLighting
                || in.getRawChar8() != v.defaultLightingType
                || !near(in.getBitDouble(), v.brightness)
                || !near(in.getBitDouble(), v.contrast)) return false;
            (void)in.getCmColor(version, nullptr, names);
        }
        if (!xy(in.get2RawDouble(), v.lowerLeft)
            || !xy(in.get2RawDouble(), v.UpperRight)
            || in.getBit() != 0 || in.getBitShort() != v.circleZoom
            || in.getBit() != 0 || in.getBit() != 0 || in.getBit() != 1
            || in.getBit() != 1 || !xy(in.get2RawDouble(), v.gridSpacing)
            || in.getBit() != 1 || in.getBit() != 1 || in.getBitShort() != 2
            || !near(in.getBitDouble(), 30.0 / ARAD)
            || !xy(in.get2RawDouble(), v.snapBase)
            || !xy(in.get2RawDouble(), v.snapSpacing) || !in.isGood() || !text.isGood())
            return false;
    }
    return true;
}
// S2: the legacy view variables live in the VPORT table record. Use
// asymmetric values so swapped coordinates and flag bits cannot cancel out.
struct VportProjectionControl : LC3CompatCheck {
    dwgRW* writer = nullptr;
    dxfRW* dxfWriter = nullptr;
    DRW_Vport expected, actual;
    unsigned ports = 0, lines = 0;

    VportProjectionControl() {
        expected.name = "PROJECTION_CONTROL";
        expected.height = 37.5;
        expected.ratio = 1.75;
        expected.viewDir = {1.0, 2.0, 3.0};
        expected.viewTarget = {4.0, 5.0, 6.0};
        expected.center = {7.0, 8.0, 0.0};
        expected.snapBase = {0.25, 0.5, 0.0};
        expected.snapSpacing = {0.75, 1.25, 0.0};
        expected.gridSpacing = {2.0, 3.0, 0.0};
        expected.snapAngle = 30.0;
        expected.twistAngle = 45.0;
        expected.viewMode = 31;
        expected.circleZoom = 80;
        expected.fastZoom = 0;
        expected.ucsIcon = 3;
        expected.snap = 1;
        expected.grid = 1;
        expected.snapStyle = 1;
        expected.snapIsopair = 2;
    }
    void writeVports() override {
        if (writer) (void)writer->addVport(&expected);
        else if (dxfWriter) (void)dxfWriter->writeVport(&expected);
    }
    void writeEntities() override {
        DRW_Line line;
        line.basePoint = {1.0, 2.0, 3.0};
        line.secPoint = {4.0, 5.0, 6.0};
        if (writer) (void)writer->writeLine(&line);
        else if (dxfWriter) (void)dxfWriter->writeLine(&line);
    }
    void addVport(const DRW_Vport& value) override {
        if (value.name == expected.name) { actual = value; ++ports; }
    }
    void addLine(const DRW_Line&) override { ++lines; }

    bool matches(const DRW_Vport& other) const {
        const auto coord = [](const DRW_Coord& a, const DRW_Coord& b) {
            return a.x == b.x && a.y == b.y && a.z == b.z;
        };
        return coord(expected.viewDir, other.viewDir)
            && coord(expected.viewTarget, other.viewTarget)
            && coord(expected.center, other.center)
            && coord(expected.snapBase, other.snapBase)
            && coord(expected.snapSpacing, other.snapSpacing)
            && coord(expected.gridSpacing, other.gridSpacing)
            && expected.height == other.height && expected.ratio == other.ratio
            && std::fabs(expected.snapAngle - other.snapAngle) < 1e-10
            && std::fabs(expected.twistAngle - other.twistAngle) < 1e-10
            && expected.viewMode == other.viewMode
            && expected.circleZoom == other.circleZoom
            && expected.fastZoom == other.fastZoom && expected.ucsIcon == other.ucsIcon
            && expected.snap == other.snap && expected.grid == other.grid
            && expected.snapStyle == other.snapStyle
            && expected.snapIsopair == other.snapIsopair;
    }
};

static bool vportProjection(const std::filesystem::path& directory) {
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        const auto path = directory / ("projection-" + std::to_string(int(version)) + ".dwg");
        dwgRW output(path.string().c_str());
        VportProjectionControl source;
        source.writer = &output;
        if (!output.write(&source, version, true)) return false;
        dwgRW input(path.string().c_str());
        VportProjectionControl decoded;
        if (!input.read(&decoded, false) || decoded.ports != 1u
            || decoded.lines != 1u || !source.matches(decoded.actual)) {
            std::cerr << "VPORT projection failed for version " << int(version) << '\n';
            return false;
        }
    }
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (bool binary : {false, true}) {
            const auto path = directory / ("projection-" + std::to_string(int(version))
                                           + (binary ? "-binary.dxf" : "-ascii.dxf"));
            dxfRW output(path.string().c_str());
            VportProjectionControl source;
            source.dxfWriter = &output;
            if (!output.write(&source, version, binary)) return false;
            dxfRW input(path.string().c_str());
            VportProjectionControl decoded;
            if (!input.read(&decoded, false) || decoded.ports != 1u
                || decoded.lines != 1u || !source.matches(decoded.actual)) {
                std::cerr << "DXF VPORT projection failed for version " << int(version)
                          << " binary=" << binary << '\n';
                return false;
            }
        }
    }
    return true;
}
int main(){
 if(!parseOverflow()){std::cerr<<"overflow/reset failed\n";return 13;}
 if(!wire()){std::cerr<<"wire failed\n";return 1;}
 for(int which=0;which<2;++which)for(double value:{std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::denorm_min(),30.*std::numeric_limits<double>::denorm_min()}){DRW_Vport v;v.name="ANGLECHECK";v.snapAngle=30;v.twistAngle=45;(which?v.snapAngle:v.twistAngle)=value;dwgBufferW b,s,h;b.putRawChar8(0xa5);b.putBit(1);s.putRawChar8(0x5a);h.putRawChar8(0x3c);auto bb=b.data(),ss=s.data(),hh=h.data();auto n=b.bitCount();if(v.encodeDwg(DRW::AC1021,&b,&s,&h)||bb!=b.data()||ss!=s.data()||hh!=h.data()||n!=b.bitCount())return 2;(which?v.snapAngle:v.twistAngle)=30.;if(!v.encodeDwg(DRW::AC1021,&b,&s,&h))return 3;}
 auto dir=std::filesystem::temp_directory_path()/("vport-angles-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directory(dir);struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code e;std::filesystem::remove_all(p,e);}} cleanup{dir};
 if (!vportProjection(dir)) return 14;
 for(auto version:{DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032})for(bool tilt:{false,true}) {auto p=dir/(std::to_string(int(version))+(tilt?"t":"p")+".dwg");dwgRW out(p.string().c_str());Adapter a;a.out=&out;a.tilt=tilt;if(!out.write(&a,version,true)){std::cerr<<"write "<<int(version)<<"\n";return 4;}dwgRW in(p.string().c_str());Adapter r;if(!in.read(&r,false)||r.count!=1||std::fabs(r.got.snapAngle-30.)>1e-10||std::fabs(r.got.twistAngle-45.)>1e-10||(tilt&&(r.got.viewDir.x!=1||r.got.viewDir.y!=2||r.got.viewDir.z!=3||r.got.viewTarget.x!=4||r.got.viewTarget.y!=5||r.got.viewTarget.z!=6))){std::cerr<<"read "<<int(version)<<"\n";return 5;}}
 auto p=dir/"sentinel.dwg";{std::ofstream f(p);f<<"sentinel";}dwgRW out(p.string().c_str());for(bool active:{false,true})for(bool derived:{false,true})for(bool twist:{false,true}){Adapter bad;bad.out=&out;bad.bad=true;bad.badTwist=twist;bad.derived=derived;bad.active=active;const auto oldHandle=derived?bad.sub.handle:bad.value.handle;const auto oldOwner=derived?bad.sub.parentHandle:bad.value.parentHandle;if(out.write(&bad,DRW::AC1021,true))return 6;if((derived?bad.sub.handle:bad.value.handle)!=oldHandle||(derived?bad.sub.parentHandle:bad.value.parentHandle)!=oldOwner){std::cerr<<"derived="<<derived<<" oldHandle="<<oldHandle<<" newHandle="<<(derived?bad.sub.handle:bad.value.handle)<<" oldOwner="<<oldOwner<<" newOwner="<<(derived?bad.sub.parentHandle:bad.value.parentHandle)<<"\n";return 12;}{std::ifstream f(p);std::string x((std::istreambuf_iterator<char>(f)),{});if(x!="sentinel")return 7;}}Adapter ok;ok.out=&out;if(!out.write(&ok,DRW::AC1021,true))return 8;Adapter custom;custom.out=&out;custom.bad=false;custom.derived=true;if(!out.write(&custom,DRW::AC1021,true))return 9;Adapter duplicate;duplicate.out=&out;duplicate.duplicate=true;if(!out.write(&duplicate,DRW::AC1021,true))return 10;dwgRW in(p.string().c_str());Adapter readback;if(!in.read(&readback,false)||readback.count!=1||std::fabs(readback.got.snapAngle-30.)>1e-10)return 11;
 std::cout<<"VPORT angle controls pass\n";
}
