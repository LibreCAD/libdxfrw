// Optional regression for the separately authored ODA AC1024 producer witness.
// Source ownership is independently observed by the companion LibreDWG check;
// these callbacks do not establish physical-frame identity or export support.
#include "lc3_compat_check.cpp"

#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace {
class MInsertCallbacks final : public LC3CompatCheck {
public:
    void addBlock(const DRW_Block& data) override {
        names[data.handle] = data.name;
        current = data.name;
    }
    void setBlock(int handle) override {
        const auto it = names.find(static_cast<std::uint32_t>(handle));
        current = it == names.end() ? "<unknown>" : it->second;
    }
    void endBlock() override { current.clear(); }
    void addInsert(const DRW_Insert& data) override {
        ++inserts;
        if (current.empty() && data.handle == 142u && data.name == "M_ARRAY"
            && data.isMInsert() && data.colcount == 4 && data.rowcount == 3
            && data.colspace == 4.5 && data.rowspace == 5.5
            && data.basePoint.x == 11.0 && data.basePoint.y == 12.0
            && data.basePoint.z == 0.0 && data.xscale == 1.0
            && data.yscale == 1.0 && data.zscale == 1.0 && data.angle == 0.0
            && data.extPoint.x == 0.0 && data.extPoint.y == 0.0
            && data.extPoint.z == 1.0 && data.attlist.empty())
            ++matchingInserts;
    }
    void addLine(const DRW_Line& data) override {
        ++lines;
        if (data.handle == 141u && current == "M_ARRAY"
            && data.basePoint.x == 0.0 && data.basePoint.y == 0.0
            && data.basePoint.z == 0.0 && data.secPoint.x == 2.0
            && data.secPoint.y == 1.0 && data.secPoint.z == 0.0)
            ++blockLines;
        if (data.handle == 144u && current.empty()
            && data.basePoint.x == 21.0 && data.basePoint.y == 22.0
            && data.basePoint.z == 0.0 && data.secPoint.x == 23.0
            && data.secPoint.y == 24.0 && data.secPoint.z == 0.0)
            ++followingLines;
    }
    bool matches() const {
        return inserts == 1u && matchingInserts == 1u && lines == 2u
            && blockLines == 1u && followingLines == 1u;
    }
    std::map<std::uint32_t, std::string> names;
    std::string current;
    unsigned inserts = 0, matchingInserts = 0, lines = 0;
    unsigned blockLines = 0, followingLines = 0;
};

bool run(bool ext, const std::vector<std::uint8_t>& original) {
    dwgR reader("");
    MInsertCallbacks positive;
    if (!reader.readBuffer(original.data(), original.size(), &positive, ext)
        || reader.getError() != DRW::BAD_NONE || !positive.matches()) {
        std::cerr << "positive callback mismatch, extrusion=" << ext << '\n';
        return false;
    }
    auto corrupt = original;
    corrupt[0] = 'X';
    for (unsigned which = 0; which != 2u; ++which) {
        const auto& bytes = which == 0u ? corrupt : original;
        const std::size_t size = which == 0u ? bytes.size() : bytes.size() / 2u;
        MInsertCallbacks damaged;
        const bool readOk = reader.readBuffer(bytes.data(), size, &damaged, ext);
        std::cout << (which == 0u ? "bad magic" : "truncated")
                  << " extrusion=" << ext << " read=" << readOk
                  << " error=" << int(reader.getError())
                  << " inserts=" << damaged.inserts << '\n';
        if (damaged.inserts != 0u || damaged.matchingInserts != 0u)
            return false;
        MInsertCallbacks retry;
        if (!reader.readBuffer(original.data(), original.size(), &retry, ext)
            || reader.getError() != DRW::BAD_NONE || !retry.matches()) {
            std::cerr << "same-reader retry mismatch, extrusion=" << ext << '\n';
            return false;
        }
    }
    return true;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    std::ifstream in(argv[1], std::ios::binary);
    if (!in) return 2;
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
    if (bytes.size() <= 64u) return 2;
    const bool ok = run(false, bytes) && run(true, bytes);
    std::cout << "AC1024 ODA MINSERT callback and same-reader retry: "
              << (ok ? "PASS" : "FAIL") << '\n';
    return ok ? 0 : 1;
}
