// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdxfrw.h"
#include "libdwgr.h"
#include "geometry_display_profile.h"
#include "intern/dwgbufferw.h"

#include <iomanip>
#include <fstream>
#include <iterator>
#include <vector>

namespace {
using namespace geometry_profile;

struct CodecProbe : DRW_LWPolyline {
    using DRW_LWPolyline::encodeDwg;
};

bool checkLegacyCodecRefusal() {
    CodecProbe p;
    p.addVertex()->identifier = 100;
    dwgBufferW body;
    body.putBit(1);
    const auto bytes = body.data();
    const auto bit = body.bitPos();
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021})
        if (p.encodeDwg(version, &body) || body.data() != bytes || body.bitPos() != bit)
            return false;
    return true;
}

DRW_LWPolyline makePolyline(unsigned i) {
    DRW_LWPolyline p;
    p.flags = i == 0u ? 0 : (i == 1u ? 1 : 128);
    p.elevation = i == 0u ? 0 : (i == 1u ? 2.5 : -1);
    p.thickness = i == 1u ? 0.75 : 0;
    p.width = i == 2u ? 1.25 : 0;
    if (i == 2u) p.extPoint = {0, 1, 0};
    for (unsigned j = 0; j < 4u; ++j) {
        auto v = p.addVertex();
        v->x = double(i * 10u + j * 2u + 1u);
        v->y = double(i * 3u + j * j + 2u);
        if (i == 1u) {
            v->stawidth = j == 0u ? 0 : 0.25 * j;
            v->endwidth = j == 3u ? 0 : 0.5 * (j + 1u);
            v->bulge = j == 1u ? 0.5 : (j == 2u ? -0.25 : 0);
        }
    }
    p.vertexnum = static_cast<int>(p.vertlist.size());
    style(p, i);
    return p;
}

template<class Writer>
struct Source final : LC3CompatCheck {
    explicit Source(Writer& writer) : writer(writer) {}
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeEntities() override {
        for (unsigned i = 0; i < 3u; ++i) {
            auto p = makePolyline(i);
            if (identifiers)
                for (std::size_t j = 0; j < p.vertlist.size(); ++j)
                    p.vertlist[j]->identifier = static_cast<int>(100 + j);
            accepted = writer.writeLWPolyline(&p) && accepted;
        }
    }
    Writer& writer;
    bool identifiers = false;
    bool accepted = true;
};

struct Capture final : LC3CompatCheck, DRW_DxfSparseMaterialRawPolicy, Report {
    bool wantsDxfSparseMaterialRawCapture() const noexcept override { return true; }
    std::vector<DRW_LWPolyline> entries;
    void addLWPolyline(const DRW_LWPolyline& p) override { entries.push_back(p); }
    void report() const {
        for (const auto& p : entries) {
            std::cout << "W " << p.flags << ' ' << p.elevation << ' ' << p.thickness
                      << ' ' << p.width;
            coord(p.extPoint);
            std::cout << ' ' << p.vertexnum << ' ' << p.vertlist.size();
            for (const auto& v : p.vertlist) {
                if (!v) { std::cout << " invalid"; break; }
                std::cout << ' ' << v->x << ' ' << v->y << ' ' << v->stawidth
                          << ' ' << v->endwidth << ' ' << v->bulge << ' ' << v->identifier;
            }
            common(p);
        }
    }
};

struct Projection final : LC3CompatCheck {
    explicit Projection(dxfRW& writer, std::vector<DRW_LWPolyline>& entries)
        : writer(writer), entries(entries) {}
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeEntities() override {
        for (auto& p : entries) {
            p.handle = DRW::NoHandle;
            p.parentHandle = DRW::NoHandle;
            accepted = writer.writeLWPolyline(&p) && accepted;
        }
    }
    dxfRW& writer;
    std::vector<DRW_LWPolyline>& entries;
    bool accepted = true;
};
}

int main(int argc, char** argv) {
    std::cout << std::setprecision(17);
    if (argc == 3 && std::string(argv[1]) == "--write-dwg-ids") {
        if (!checkLegacyCodecRefusal()) return 1;
        for (std::size_t i = 0; i < names.size(); ++i) {
            const auto path = std::string(argv[2]) + "/" + names[i] + ".dwg";
            if (versions[i] < DRW::AC1024) {
                std::ofstream sentinel(path, std::ios::binary);
                sentinel << "preserve destination";
            }
            dwgRW writer(path.c_str());
            Source<dwgRW> source(writer);
            source.identifiers = true;
            const bool written = writer.write(&source, versions[i], true);
            if (versions[i] >= DRW::AC1024) {
                if (!written || !source.accepted) return 1;
            } else {
                std::ifstream input(path, std::ios::binary);
                const std::string contents((std::istreambuf_iterator<char>(input)),
                                           std::istreambuf_iterator<char>());
                if (written || source.accepted || contents != "preserve destination") return 1;
                input.close();
                Source<dwgRW> retry(writer);
                if (!writer.write(&retry, versions[i], true) || !retry.accepted) return 1;
            }
        }
        return 0;
    }
    if (argc == 3 && std::string(argv[1]) == "--write-dwg") {
        for (std::size_t i = 0; i < names.size(); ++i) {
            const auto path = std::string(argv[2]) + "/" + names[i] + ".dwg";
            dwgRW writer(path.c_str());
            Source<dwgRW> source(writer);
            if (!writer.write(&source, versions[i], true) || !source.accepted) return 1;
        }
        return 0;
    }
    if (argc == 3 && std::string(argv[1]) == "--inspect-dwg") {
        Capture capture;
        dwgR reader(argv[2]);
        if (!reader.read(&capture, false)) return 1;
        for (const auto& p : capture.entries) {
            std::cout << "{\"handle\":" << p.handle << ",\"parent\":" << p.parentHandle
                      << ",\"layer\":" << std::quoted(p.layer) << ",\"flags\":" << p.flags
                      << ",\"elevation\":" << p.elevation << ",\"thickness\":" << p.thickness
                      << ",\"width\":" << p.width << ",\"extrusion\":[" << p.extPoint.x
                      << ',' << p.extPoint.y << ',' << p.extPoint.z << "],\"vertices\":[";
            bool first = true;
            for (const auto& v : p.vertlist) {
                if (!v) return 1;
                if (!first) std::cout << ',';
                first = false;
                std::cout << '[' << v->x << ',' << v->y << ',' << v->stawidth << ','
                          << v->endwidth << ',' << v->bulge << ',' << v->identifier << ']';
            }
            std::cout << "]}\n";
        }
        return 0;
    }
    if (argc == 3 && (std::string(argv[1]) == "--read-dwg"
                      || std::string(argv[1]) == "--read-dxf")) {
        Capture capture;
        bool ok;
        if (std::string(argv[1]) == "--read-dwg") {
            dwgR reader(argv[2]);
            ok = reader.read(&capture, false);
        } else {
            dxfRW reader(argv[2]);
            ok = reader.read(&capture, false);
        }
        capture.report();
        return ok && capture.entries.size() == 3 ? 0 : 1;
    }
    if (argc == 6 && std::string(argv[1]) == "--project-dxf") {
        const auto version = versionFor(argv[2]);
        if (version == DRW::UNKNOWNV) return 2;
        Capture capture;
        dxfRW input(argv[3]), output(argv[4]);
        if (!input.read(&capture, false) || capture.entries.size() != 3) return 1;
        Projection projection(output, capture.entries);
        return output.write(&projection, version, std::string(argv[5]) == "binary")
            && projection.accepted ? 0 : 1;
    }
    return 2;
}
