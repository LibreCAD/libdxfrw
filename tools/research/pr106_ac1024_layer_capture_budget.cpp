// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "intern/dwgreader.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

class DwgReadObservationTestAccess {
public:
    static std::size_t retained(const dwgRW& facade) {
        return facade.reader ? facade.reader->ac1024LayerSources().size() : static_cast<std::size_t>(-1);
    }
};
class Legacy final : public LC3CompatCheck {
public:
    explicit Legacy(dwgRW& reader) : facade(reader) {}
    dwgRW& facade;
    unsigned headers=0, lines=0;
    std::size_t retained=0;
    std::vector<std::uint32_t> layers;
    void addHeader(const DRW_Header*) override { ++headers; retained=DwgReadObservationTestAccess::retained(facade); }
    void addLayer(const DRW_Layer& layer) override { layers.push_back(layer.handle); }
    void addLine(const DRW_Line&) override { ++lines; }
};
class Evidence final : public LC3CompatCheck, public DRW_DwgAc1024LayerSourceHandler {
public:
    explicit Evidence(dwgRW& reader) : facade(reader) {}
    dwgRW& facade;
    unsigned headers=0, lines=0, receipts=0;
    std::size_t retained=0;
    bool order=true;
    std::vector<std::uint32_t> layers, captured;
    void addHeader(const DRW_Header*) override { ++headers; retained=DwgReadObservationTestAccess::retained(facade); }
    void addLayer(const DRW_Layer& layer) override { layers.push_back(layer.handle); }
    void addLine(const DRW_Line&) override { ++lines; }
    void addDwgAc1024LayerSource(const DRW_DwgAc1024LayerSource& data) noexcept override {
        if (headers!=1 || !layers.empty() || !data.m_raw.m_handle || data.m_raw.m_rawBytes.empty()
            || data.m_raw.m_rawBytes.size()>1024u) order=false;
        ++receipts;
        try { captured.push_back(data.m_raw.m_handle); } catch (...) { order=false; }
    }
};
int main(int argc,char** argv) {
    if (argc != 6) return 2;
    const unsigned expected[] = {6,7,256,257,2};
    for (int i=0;i<5;++i) {
        const std::string path=argv[i+1]; dwgRW reader(path.c_str());
        std::ifstream input(path,std::ios::binary);
        const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)), {});
        if (bytes.size()<6) return 2;
        Legacy legacy(reader); Evidence truncated(reader), first(reader), again(reader);
        if (reader.readBuffer(bytes.data(),6u,&truncated,false) || truncated.headers || truncated.receipts || !truncated.layers.empty()) {
            std::cerr << "truncated read published callbacks n=" << expected[i] << '\n'; return 1;
        }
        if (!reader.read(&legacy,false) || !reader.read(&first,false) || !reader.read(&again,false)) {
            std::cerr << "read/retry failed n=" << expected[i] << '\n'; return 1;
        }
        const auto count = i!=4 && expected[i]<=DRW_DwgAc1024LayerSource::kMaxCapturedRecords ? expected[i] : 0u;
        if (legacy.headers!=1 || first.headers!=1 || again.headers!=1 || legacy.layers.size()!=expected[i]
            || first.layers!=legacy.layers || again.layers!=legacy.layers || legacy.lines!=first.lines || first.lines!=again.lines
            || legacy.retained!=0 || first.retained!=count || again.retained!=count
            || first.receipts!=count || again.receipts!=count || first.captured!=again.captured || !first.order || !again.order) {
            std::cerr << "capture or ordinary callback mismatch n=" << expected[i]
                      << " ordinary=" << legacy.layers.size() << " captured=" << first.receipts
                      << " lines=" << legacy.lines << '/' << first.lines << '\n'; return 1;
        }
        std::cout << "PASS count=" << expected[i] << " receipts=" << count << " lines=" << legacy.lines << '\n';
    }
}
