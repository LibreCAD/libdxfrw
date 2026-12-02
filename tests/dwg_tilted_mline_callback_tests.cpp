// SPDX-License-Identifier: GPL-2.0-or-later
// Optional ODA-produced tilted-plane MLINE callback control.
#include "libdwgr.h"
#include "intern/dwgreader21.h"
#include "lc3_compat_check.cpp"
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
bool near(double a, double b) { return std::fabs(a - b) <= 1e-10; }
bool same(const DRW_Coord& actual, double x, double y, double z) {
    return near(actual.x, x) && near(actual.y, y) && near(actual.z, z);
}
// Decode R2007 page data through the library, then independently verify the
// selected object's MS length and CRC with a small bitwise implementation.
class R2007Objects final : public dwgReader21 {
public:
    explicit R2007Objects(std::vector<std::uint8_t>& bytes)
        : dwgReader21(std::make_unique<dwgBuffer>(bytes.data(),bytes.size()),nullptr) {
        version=DRW::AC1021; decoder.setVersion(version,false);
    }
    bool decode(std::vector<std::uint8_t>& out) {
        if (!readFileHeader()) return false;
        const auto section=sections.find(secEnum::OBJECTS);
        if (section==sections.end() || section->second.size==0u
            || section->second.size>64u*1024u*1024u) return false;
        out.resize(static_cast<std::size_t>(section->second.size));
        return parseDataPage(section->second,out.data());
    }
};
bool independentStyleCrc(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    if (offset>bytes.size() || bytes.size()-offset<4u) return false;
    const auto size=static_cast<std::uint16_t>(bytes[offset] | (bytes[offset+1u]<<8u));
    // The selected fixture uses one MS word; do not guess multi-word sizes.
    if ((size & 0x8000u)!=0u || size==0u || size>bytes.size()-offset-4u) return false;
    const std::size_t end=offset+2u+size;
    std::uint16_t crc=0xC0C1u;
    for (std::size_t pos=offset; pos<end; ++pos) {
        crc^=bytes[pos];
        for (unsigned bit=0; bit<8u; ++bit)
            crc=static_cast<std::uint16_t>((crc>>1u) ^ ((crc & 1u) ? 0xA001u : 0u));
    }
    return crc==static_cast<std::uint16_t>(bytes[end] | (bytes[end+1u]<<8u));
}

class ClassicSink final : public LC3CompatCheck {
public:
    unsigned mlines{0}, styles{0}, rawStyles{0}, styleFrames{0};
    void addMLine(const DRW_MLine* value) override { if (value && value->handle==0x42u) ++mlines; }
    void addMLineStyle(const DRW_MLineStyle& value) override { if (value.handle==0x41u) ++styles; }
    void addUnsupportedObject(const DRW_UnsupportedObject& value) override { if (value.m_handle==0x41u) ++rawStyles; }
    void addDwgFramePublication(const DRW_DwgFramePublication& value) override { if (value.m_handle==0x41u) ++styleFrames; }
    bool complete() const { return mlines==1u && styles==1u && rawStyles==1u && styleFrames==1u; }
};
class Sink final : public LC3CompatCheck, public DRW_DwgMLineStylePreviewHandler {
public:
    explicit Sink(std::size_t lineCount=2u, bool namedColors=false)
        : lineCount(lineCount), namedColors(namedColors) {}
    std::size_t lineCount;
    bool namedColors;
    bool checkOffsets(const DRW_MLineStyle& style) const {
        if (style.elements.size()!=lineCount) return false;
        if (lineCount==255u) {
            if (style.fillColor!=256 || style.flags!=0) return false;
            if (namedColors && (style.fillColor24!=0x123456 || style.fillColorFlags!=3u
                || style.fillColorName!="DeepBlue" || style.fillColorBookName!="MyColorBook")) return false;
            for (const auto& element:style.elements) {
                if (element.color!=256 || element.linetypeIndex!=0) return false;
                if (namedColors && (element.color24!=0x123456 || element.colorFlags!=3u
                    || element.colorName!="DeepBlue" || element.colorBookName!="MyColorBook")) return false;
            }
        }
        if (lineCount==2u) return near(style.elements[0].offset,0.5) && near(style.elements[1].offset,-0.5);
        if (lineCount!=5u && lineCount!=255u) return false;
        const std::size_t extra=lineCount-5u;
        for (std::size_t i=0; i<extra; ++i)
            if (!near(style.elements[i].offset,3.0+0.5*(extra-i-1u))) return false;
        const double offsets[]={2.5,2.0,1.5,0.5,-0.5};
        for (std::size_t i=0; i<5u; ++i) if (!near(style.elements[extra+i].offset,offsets[i])) return false;
        return true;
    }
    unsigned mlines{0}, styles{0}, lines{0}, previews{0}, rawStyles{0}, styleFrames{0};
    std::uint32_t styleOffset{0};
    bool throwPreview{false}, previewEnabled{true};
    bool wantsDwgMLineStylePreview() const noexcept override { return previewEnabled; }
    void previewDwgMLineStyle(std::uint32_t entity, std::uint32_t styleHandle,
                              const DRW_MLineStyle* style) override {
        ++previews;
        if (throwPreview) throw std::runtime_error("injected preview failure");
        valid = valid && entity==0x42u && styleHandle==0x41u && style
            && style->handle==0x41u && style->parentHandle==0x44u
            && style->name=="Standard" && checkOffsets(*style);
    }
    void addUnsupportedObject(const DRW_UnsupportedObject& value) override {
        if (value.m_handle==0x41u) ++rawStyles;
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& value) override {
        if (value.m_handle==0x41u) { ++styleFrames; styleOffset=value.m_sourceOffset; }
    }
    bool valid{true};
    void addMLine(const DRW_MLine* mline) override {
        ++mlines;
        if (!mline) { valid = false; return; }
        valid = valid && mline->handle == 0x42u && mline->styleHandle == 0x41u
            && (mline->styleName.empty() || mline->styleName == "Standard")
            && mline->numVerts == 3u && mline->numLines == lineCount && mline->vertlist.size() == 3u
            && same(mline->basePoint, 0, 0, 0) && same(mline->extPoint, 0, 1, 0);
        if (mline->vertlist.size() != 3u) return;
        const double t = 1.0 / std::sqrt(29.0), dx = 5*t, dz = 2*t;
        const auto& a = mline->vertlist[0];
        const auto& b = mline->vertlist[1];
        const auto& c = mline->vertlist[2];
        valid = valid && same(a.position,0,0,0) && same(b.position,10,0,4) && same(c.position,15,0,2)
            && same(a.vertexDir,dx,0,dz) && same(b.vertexDir,dx,0,-dz) && same(c.vertexDir,dx,0,-dz)
            && same(a.miterDir,dz,0,-dx) && same(b.miterDir,0,0,-1) && same(c.miterDir,-dz,0,-dx);
        const double offsets[] = {-1.0, -std::sqrt(29.0)/5.0, -1.0};
        for (std::size_t i=0; i<3u; ++i) {
            const auto& vertex = mline->vertlist[i];
            if (vertex.segParms.size() != lineCount || vertex.areaFillParms.size() != lineCount
                || vertex.segParms[0].size() != 2u || vertex.segParms[1].size() != 2u) {
                valid = false;
                continue;
            }
            valid = valid && near(vertex.segParms[0][0],0) && near(vertex.segParms[0][1],0)
                && near(vertex.segParms[1][0],offsets[i]) && near(vertex.segParms[1][1],0)
                && vertex.areaFillParms[0].empty() && vertex.areaFillParms[1].empty();
            for (std::size_t j=2u; j<lineCount; ++j)
                valid = valid && vertex.segParms[j].size()==2u
                    && near(vertex.segParms[j][0],0) && near(vertex.segParms[j][1],0)
                    && vertex.areaFillParms[j].empty();
        }
    }
    void addMLineStyle(const DRW_MLineStyle& style) override {
        ++styles;
        valid = valid && style.handle == 0x41u && style.parentHandle == 0x44u
            && style.name == "Standard" && checkOffsets(style);
    }
    void addLine(const DRW_Line& line) override {
        ++lines;
        valid = valid && line.handle == 0x43u && same(line.basePoint,30,0,0)
            && same(line.secPoint,40,0,0);
    }
    bool complete() const { return valid && mlines == 1u && styles == 1u && lines == 1u
            && previews == (previewEnabled ? 1u : 0u) && rawStyles == 1u && styleFrames == 1u; }
    bool empty() const { return mlines == 0u && styles == 0u && lines == 0u; }
};
}
int main(int argc, char** argv) {
    if (argc != 3 && argc != 4) return 2;
    const bool five=argc==4 && std::string(argv[3])=="five";
    const bool named=argc==4 && std::string(argv[3])=="named";
    const bool maximum=argc==4 && (std::string(argv[3])=="max" || named);
    if (argc==4 && !five && !maximum) return 2;
    const std::string expected = argv[2];
    if ((five || maximum) && expected!="AC1024") return 2;
    const std::size_t lineCount=maximum ? 255u : five ? 5u : 2u;
    const DRW::Version version = expected == "AC1018" ? DRW::AC1018
        : expected == "AC1021" ? DRW::AC1021
        : expected == "AC1024" ? DRW::AC1024 : DRW::UNKNOWNV;
    if (version == DRW::UNKNOWNV) return 2;
    std::ifstream input(argv[1],std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)), {});
    if (bytes.size() < 6u || std::string(bytes.begin(), bytes.begin()+6) != expected) return 2;
    std::uint32_t styleOffset=0u;
    for (bool extrusion : {false, true}) {
        dwgR reader(argv[1]); Sink rejected(lineCount,named), thrown(lineCount,named),
            accepted(lineCount,named), disabled(lineCount,named); ClassicSink classic;
        if (reader.readBuffer(bytes.data(),6u,&rejected,extrusion) || !rejected.empty()) {
            std::cerr << "Truncated input was accepted or published selected callbacks\n";
            return 1;
        }
        thrown.throwPreview=true;
        if (reader.read(&thrown,extrusion) || thrown.previews!=1u || thrown.mlines!=0u) {
            std::cerr << "Throwing preview was not refused before MLINE\n";
            return 1;
        }
        if (!reader.read(&classic,extrusion) || !classic.complete()) {
            std::cerr << "Classic adapter changed ordinary callbacks\n";
            return 1;
        }
        disabled.previewEnabled=false;
        if (!reader.read(&disabled,extrusion) || !disabled.complete()) {
            std::cerr << "Opt-out changed ordinary callbacks\n";
            return 1;
        }
        if (!reader.read(&accepted,extrusion) || reader.getError() != DRW::BAD_NONE
            || reader.getVersion() != version || !accepted.complete()) {
            std::cerr << "Tilted MLINE callback mismatch: version=" << expected
                      << " extrusion=" << extrusion << " error=" << reader.getError() << '\n';
            return 1;
        }
        if (styleOffset && styleOffset!=accepted.styleOffset) return 1;
        styleOffset=accepted.styleOffset;
    }
    if (version==DRW::AC1021) {
        std::vector<std::uint8_t> fileBytes=bytes, objects;
        R2007Objects decoder(fileBytes);
        if (!styleOffset || !decoder.decode(objects) || !independentStyleCrc(objects,styleOffset)) {
            std::cerr << "AC1021 producer style frame CRC mismatch\n";
            return 1;
        }
    }
    std::cout << expected << ": tilted MLINE, style, following LINE and same-reader retry passed\n";
}
