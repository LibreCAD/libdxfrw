// SPDX-License-Identifier: GPL-2.0-or-later
#include "drw_objects.h"
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "libdxfrw.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "support/dwg_count_fixture_wire.h"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <iomanip>
#include <vector>
#include <new>
#include <limits>

namespace fault { long remaining = -1; std::size_t count = 0u; bool active = false; }
void* operator new(std::size_t n) {
    if (fault::active) ++fault::count;
    if (fault::remaining == 0) { fault::remaining = -1; throw std::bad_alloc(); }
    if (fault::remaining > 0) --fault::remaining;
    if (void* p = std::malloc(n ? n : 1u)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

namespace {
class GeometryProbe : public DRW_TableGeometry {
public:
    using DRW_TableGeometry::encodeDwg;
    using DRW_TableGeometry::parseDwg;
};

GeometryProbe sample() {
    GeometryProbe g;
    g.parentHandle = 0xbcu;
    g.reactorHandles = {0xd1u};
    g.xDictHandle = 0xdfu;
    g.setDwgCommonObjectState(1, 0, false);
    g.m_rowCount = 2;
    g.m_columnCount = 2;
    g.m_cellCount = 4;
    g.m_cells.resize(4);
    for (std::size_t i = 0; i < g.m_cells.size(); ++i) {
        auto& cell = g.m_cells[i];
        cell.m_flags = static_cast<std::int32_t>(i + 3u);
        cell.m_widthWithGap = 1.25 + i;
        cell.m_heightWithGap = 2.5 + i;
        cell.m_unknownHandle = i == 0u ? 0u : 0x700u + static_cast<std::uint32_t>(i);
        for (std::size_t j = 0; j < i; ++j) {
            DRW_TableGeometryContent c;
            c.m_topLeft = {1.25 + i, 2.5 + j, 3.75};
            c.m_center = {4.5, 5.25 + i, 6.5 + j};
            c.m_contentWidth = 7.25 + i;
            c.m_contentHeight = 8.5 + j;
            c.m_width = 9.75;
            c.m_height = 10.25;
            c.m_hasDwgUnknownValue = j == 0u;
            c.m_dwgUnknownValue = j == 0u ? 112.0 : 0.0;
            c.m_unknown = j == 0u ? 112 : -4;
            cell.m_contents.push_back(c);
        }
    }
    return g;
}

bool samePoint(const DRW_Coord& a, const DRW_Coord& b) {
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

bool wire(const GeometryProbe& g, const dwgBufferW& body,
          const dwgBufferW& handles, DRW::Version version) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBuffer b(body.data().data(), body.size(), &codec);
    if (b.getBitLong() != 2 || b.getBitLong() != 2 || b.getBitLong() != 4)
        return false;
    for (const auto& cell : g.m_cells) {
        if (b.getBitLong() != cell.m_flags
            || b.getBitDouble() != cell.m_widthWithGap
            || b.getBitDouble() != cell.m_heightWithGap
            || b.getBitLong() != static_cast<std::int32_t>(cell.m_contents.size()))
            return false;
        for (const auto& c : cell.m_contents) {
            const DRW_Coord top = b.get3BitDouble(), center = b.get3BitDouble();
            if (!samePoint(top, c.m_topLeft) || !samePoint(center, c.m_center)
                || b.getBitDouble() != c.m_contentWidth
                || b.getBitDouble() != c.m_contentHeight
                || b.getBitDouble() != c.m_width || b.getBitDouble() != c.m_height
                || b.getBitLong() != c.m_unknown)
                return false;
        }
    }
    dwgBuffer h(handles.data().data(), handles.size(), &codec);
    for (std::uint32_t expected : {0xbcu, 0xd1u, 0xdfu}) {
        const dwgHandle ref = h.getHandle();
        if (ref.ref64 != expected) return false;
    }
    for (const auto& cell : g.m_cells) {
        const dwgHandle ref = h.getHandle();
        const dwgHandle expected = reference(DRW::DwgSoftPointer, cell.m_unknownHandle);
        if (ref.rawCode != DRW::DwgSoftPointer || ref.ref64 != expected.ref64)
            return false;
    }
    return b.isGood() && h.isGood();
}

bool roundtrip(DRW::Version version) {
    GeometryProbe g = sample();
    dwgBufferW body, handles, strings;
    strings.putRawChar8(0xa5u);
    const auto oldStrings = strings.data();
    if (!g.encodeDwg(version, &body, &strings, &handles)
        || strings.data() != oldStrings || !wire(g, body, handles, version))
        return false;

    // Wrap the payload in a common object frame. The independent wire check
    // above verifies the ODA field order before the library parser sees it.
    dwgBufferW frame;
    frame.putObjType(version, 0u);
    const auto sizeOffset = frame.bitCount();
    if (version < DRW::AC1024) frame.putRawLong32(0u);
    frame.putFixedHandle(0u, 2u, 0x500u);
    frame.putBitShort(0u);
    frame.putBitLong(1);
    frame.putBit(0u);
    if (version > DRW::AC1024) frame.putBit(0u);
    appendBits(frame, body);
    frame.alignToByte();
    for (int i = 0; i < 7; ++i) frame.putBit(0u);
    frame.putRawShort16(7u);
    frame.putBit(1u);
    frame.alignToByte();
    const auto handleStart = frame.bitCount();
    if (version < DRW::AC1024)
        frame.patchRawLong32AtBit(sizeOffset, static_cast<std::uint32_t>(handleStart));
    appendBits(frame, handles);
    frame.alignToByte();
    const auto handleBits = static_cast<std::uint32_t>(frame.bitCount() - handleStart);

    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBuffer input(frame.data().data(), frame.size(), &codec);
    GeometryProbe decoded;
    if (!decoded.parseDwg(version, &input, handleBits)
        || decoded.handle != 0x500u || decoded.parentHandle != g.parentHandle
        || decoded.reactorHandles != g.reactorHandles || decoded.xDictHandle != g.xDictHandle
        || decoded.m_rowCount != 2 || decoded.m_columnCount != 2
        || decoded.m_cellCount != 4 || decoded.m_cells.size() != 4u)
        return false;
    for (std::size_t i = 0; i < g.m_cells.size(); ++i) {
        const auto& a = g.m_cells[i];
        const auto& b = decoded.m_cells[i];
        if (a.m_flags != b.m_flags || a.m_widthWithGap != b.m_widthWithGap
            || a.m_heightWithGap != b.m_heightWithGap
            || a.m_unknownHandle != b.m_unknownHandle || a.m_contents.size() != b.m_contents.size())
            return false;
        for (std::size_t j = 0; j < a.m_contents.size(); ++j) {
            const auto& x = a.m_contents[j];
            const auto& y = b.m_contents[j];
            const double expectedUnknown = x.m_hasDwgUnknownValue
                ? x.m_dwgUnknownValue : static_cast<double>(x.m_unknown);
            if (!samePoint(x.m_topLeft, y.m_topLeft) || !samePoint(x.m_center, y.m_center)
                || x.m_contentWidth != y.m_contentWidth || x.m_contentHeight != y.m_contentHeight
                || x.m_width != y.m_width || x.m_height != y.m_height
                || !y.m_hasDwgUnknownValue || expectedUnknown != y.m_dwgUnknownValue
                || x.m_unknown != y.m_unknown)
                return false;
        }
    }
    return true;
}

bool refusals() {
    GeometryProbe g = sample();
    dwgBufferW body, strings, handles;
    body.putRawChar8(0xa1u); strings.putRawChar8(0xb2u); handles.putRawChar8(0xc3u);
    const auto b = body.data(), s = strings.data(), h = handles.data();
    const auto refused = [&](DRW::Version version) {
        return !g.encodeDwg(version, &body, &strings, &handles)
            && body.data() == b && strings.data() == s && handles.data() == h;
    };
    if (!refused(DRW::AC1018)) return false;
    g.m_cellCount = 3;
    if (!refused(DRW::AC1024)) return false;
    g = sample(); g.m_cells[1].m_widthWithGap = std::numeric_limits<double>::infinity();
    if (!refused(DRW::AC1024)) return false;
    g = sample(); g.m_cells[0].m_contents.resize(DRW_TableGeometry::kMaxContentGeometry + 1u);
    if (!refused(DRW::AC1024)) return false;
    g = sample(); g.m_cells[2].m_contents[0].m_dwgUnknownValue =
        std::numeric_limits<double>::quiet_NaN();
    if (!refused(DRW::AC1024)) return false;
    g = sample(); g.m_cells[2].m_contents[0].m_unknown = 9;
    if (!refused(DRW::AC1024)) return false;
    g = sample(); g.setDwgCommonObjectState(2, 0, false);
    if (!refused(DRW::AC1024)) return false;
    g = sample(); g.setDwgCommonObjectState(1, 1, false);
    if (!refused(DRW::AC1024)) return false;
    g = sample(); g.setDwgCommonObjectState(1, 0, true);
    if (!refused(DRW::AC1024)) return false;
    g = sample();
    return g.encodeDwg(DRW::AC1024, &body, &strings, &handles)
        && body.data() != b && handles.data() != h;
}
bool allocationRetry() {
    const GeometryProbe g = sample();
    dwgBufferW body, handles;
    body.putRawChar8(0xa1u); handles.putRawChar8(0xb2u);
    fault::active = true; fault::count = 0u;
    const bool encoded = g.encodeDwg(DRW::AC1024, &body, nullptr, &handles);
    fault::active = false;
    const std::size_t count = fault::count;
    if (!encoded || count == 0u || count > 128u) return false;
    for (std::size_t i = 0; i < count; ++i) {
        dwgBufferW b, h;
        b.putRawChar8(0xa1u); h.putRawChar8(0xb2u);
        const auto oldBody = b.data(), oldHandles = h.data();
        fault::remaining = static_cast<long>(i);
        const bool ok = g.encodeDwg(DRW::AC1024, &b, nullptr, &h);
        fault::remaining = -1;
        if (ok || b.data() != oldBody || h.data() != oldHandles
            || !g.encodeDwg(DRW::AC1024, &b, nullptr, &h)) return false;
    }
    return true;
}
// Optional source witness: emit the native projection for comparison with the
// separately saved DXF by dwg_tablegeometry_witness.py.
struct WitnessCapture final : LC3CompatCheck {
    std::vector<DRW_TableGeometry> records;
    void addTableGeometry(const DRW_TableGeometry& value) override {
        records.push_back(value);
    }
};

bool dumpGeometry(const WitnessCapture& capture) {
    std::cout << std::setprecision(17);
    for (const auto& g : capture.records) {
        std::cout << "G " << g.m_rowCount << ' ' << g.m_columnCount
                  << ' ' << g.m_cellCount << '\n';
        for (const auto& c : g.m_cells) {
            std::cout << "C " << c.m_flags << ' ' << c.m_widthWithGap << ' '
                      << c.m_heightWithGap << ' ' << c.m_unknownHandle << ' '
                      << c.m_contents.size() << '\n';
            for (const auto& v : c.m_contents) {
                std::cout << "V " << v.m_topLeft.x << ' ' << v.m_topLeft.y << ' '
                          << v.m_topLeft.z << ' ' << v.m_center.x << ' '
                          << v.m_center.y << ' ' << v.m_center.z << ' '
                          << v.m_contentWidth << ' ' << v.m_contentHeight << ' '
                          << v.m_width << ' ' << v.m_height << ' '
                          << (v.m_hasDwgUnknownValue ? v.m_dwgUnknownValue
                                                   : static_cast<double>(v.m_unknown))
                          << '\n';
            }
        }
    }
    return true;
}

// Report the source ownership chain used by the independent witness checker.
struct LinkCapture final : LC3CompatCheck {
    void addTableGeometry(const DRW_TableGeometry& g) override {
        std::cout << "G " << g.handle << ' ' << g.parentHandle << '\n';
    }
    void addXRecord(const DRW_XRecord& x) override {
        for (const auto& edge : x.m_handleValues)
            if (edge.first == 360 || edge.first == 361)
                std::cout << "X " << x.handle << ' ' << x.parentHandle << ' '
                          << edge.first << ' ' << edge.second << '\n';
    }
    void addTable(const DRW_Table& t) override {
        std::cout << "T " << t.handle << ' ' << t.xDictHandle << '\n';
    }
    void addDictionary(const DRW_Dictionary& d) override {
        for (const auto& entry : d.m_entries)
            if (entry.m_name == "ACAD_XREC_ROUNDTRIP")
                std::cout << "D " << d.handle << ' ' << d.parentHandle << ' '
                          << entry.m_handle << '\n';
    }
};

bool dumpLinks(const char* path) {
    LinkCapture capture;
    dwgR reader(path);
    return reader.read(&capture, false) && reader.getError() == DRW::BAD_NONE;
}

bool dumpWitness(const char* path, bool dxf) {
    WitnessCapture capture;
    if (dxf) {
        dxfRW reader(path);
        if (!reader.read(&capture, false) || reader.getError() != DRW::BAD_NONE) {
            std::cerr << "DXF witness read failed: " << reader.getError()
                      << ", geometry records: " << capture.records.size() << '\n';
            return false;
        }
    } else {
        dwgR reader(path);
        if (!reader.read(&capture, false) || reader.getError() != DRW::BAD_NONE)
            return false;
    }
    return dumpGeometry(capture);
}
} // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--dump-links")
        return dumpLinks(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--dump-witness")
        return dumpWitness(argv[2], false) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--dump-dxf-witness")
        return dumpWitness(argv[2], true) ? 0 : 1;
    if (argc != 1) return 2;
    for (DRW::Version version : {DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        if (!roundtrip(version)) {
            std::cerr << "TABLEGEOMETRY wire control failed: " << static_cast<int>(version) << '\n';
            return 1;
        }
    }
    if (!refusals() || !allocationRetry()) {
        std::cerr << "TABLEGEOMETRY refusal control failed\n";
        return 1;
    }
    return 0;
}
