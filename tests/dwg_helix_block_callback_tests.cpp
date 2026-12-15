// SPDX-License-Identifier: GPL-2.0-or-later
// Optional independent-producer test. The ODA-generated drawing is local to
// the test run; see run_dwg_helix_block_control.py for source and provenance.
#include "libdwgr.h"
#include "lc3_compat_check.cpp"
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <stdexcept>
#include <vector>

namespace {
struct CallbackSink : LC3CompatCheck {
    std::string block;
    unsigned namedRecords{0}, namedBegins{0}, namedEnds{0}, splines{0}, helices{0}, inserts{0};
    unsigned fallbackHelices{0}, ordinarySplines{0};
    bool valid{true};

    void addBlockRecord(const DRW_Block_Record& record) override {
        if (record.name == "HELIX_TEST") {
            ++namedRecords;
            valid = valid && record.handle == 0x24u;
        }
    }
    void addBlock(const DRW_Block& value) override {
        if (!block.empty()) valid = false;
        block = value.name;
        if (block == "HELIX_TEST") {
            ++namedBegins;
            valid = valid && value.handle == 0x25u && value.parentHandle == 0x24u;
        }
    }
    void endBlock() override {
        if (block == "HELIX_TEST") ++namedEnds;
        block.clear();
    }
    void addSpline(const DRW_Spline* value) override {
        ++splines;
        if (!value) { valid = false; return; }
        if (value->handle == 0x22u) {
            ++fallbackHelices;
            valid = valid && block == "HELIX_TEST" && value->parentHandle == 0x24u
                && value->eType == DRW::HELIX;
        } else {
            ++ordinarySplines;
            valid = valid && value->handle == 0x23u && block.empty()
                && value->eType == DRW::SPLINE;
        }
    }
    void addInsert(const DRW_Insert& value) override {
        ++inserts;
        valid = valid && block.empty() && value.handle == 0x27u
            && value.name == "HELIX_TEST";
    }
    bool complete(bool typed) const {
        return valid && block.empty() && namedRecords == 1u && namedBegins == 1u
            && namedEnds == 1u && inserts == 1u && helices == (typed ? 1u : 0u)
            && splines == (typed ? 1u : 2u) && ordinarySplines == 1u
            && fallbackHelices == (typed ? 0u : 1u);
    }
    bool hasNoSelectedCallbacks() const {
        return namedRecords == 0u && namedBegins == 0u && namedEnds == 0u
            && splines == 0u && helices == 0u && inserts == 0u;
    }
};
struct TypedSink final : CallbackSink {
    std::uint32_t helixHandle{0u}, helixOwner{0u};
    bool helixInBlock{false}, throwInHelix{false};
    void addHelix(const DRW_Helix* value) override {
        ++helices;
        if (throwInHelix) throw std::runtime_error("injected HELIX callback failure");
        valid = valid && value && block == "HELIX_TEST";
        if (!value) return;
        helixHandle = value->handle;
        helixOwner = value->parentHandle;
        helixInBlock = !block.empty();
        valid = valid && value->handle == 0x22u && value->parentHandle == 0x24u
            && value->eType == DRW::HELIX && value->radius == 1.0
            && value->turns == 1.0 && value->turnHeight == 4.0
            && value->axisVector.z == 1.0 && value->handedness
            && value->constraintType == 2;
    }
};

bool exercise(const char* path, const std::vector<std::uint8_t>& bytes,
              DRW::Version expectedVersion, bool extrusion) {
    dwgR reader(path);
    CallbackSink rejected;
    if (reader.readBuffer(bytes.data(), 6u, &rejected, extrusion)
        || !rejected.hasNoSelectedCallbacks()) {
        std::cerr << "Truncated DWG unexpectedly admitted callbacks\n";
        return false;
    }
    TypedSink typed;
    if (!reader.read(&typed, extrusion) || reader.getError() != DRW::BAD_NONE
        || reader.getVersion() != expectedVersion || !typed.complete(true)) {
        std::cerr << "Typed named-block HELIX callback mismatch, error=" << reader.getError() << '\n';
        return false;
    }
    CallbackSink fallback;
    if (!reader.read(&fallback, extrusion) || reader.getError() != DRW::BAD_NONE
        || !fallback.complete(false)) {
        std::cerr << "Spline-only named-block HELIX callback mismatch, error=" << reader.getError() << '\n';
        return false;
    }
    TypedSink throwing;
    throwing.throwInHelix=true;
    if (reader.read(&throwing,extrusion) || throwing.helices!=1u) {
        std::cerr << "Throwing HELIX callback was not contained\n";
        return false;
    }
    TypedSink retry;
    if (!reader.read(&retry,extrusion) || reader.getError()!=DRW::BAD_NONE
        || reader.getVersion()!=expectedVersion || !retry.complete(true)) {
        std::cerr << "HELIX callback exception same-reader retry mismatch\n";
        return false;
    }
    return true;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2 && argc != 3) return 2;
    const bool negative = argc == 3 && std::string(argv[2]) == "--modelspace-control";
    if (argc == 3 && !negative) return 2;
    std::ifstream input(argv[1], std::ios::binary);
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)), {});
    if (bytes.size() < 6u) return 2;
    const std::string magic(bytes.begin(),bytes.begin()+6);
    const auto version=magic=="AC1027" ? DRW::AC1027
        : magic=="AC1032" ? DRW::AC1032 : DRW::UNKNOWNV;
    if (version==DRW::UNKNOWNV) return 2;
    if (negative) {
        for (bool extrusion : {false, true}) {
            dwgR reader(argv[1]);
            TypedSink sink;
            if (!reader.read(&sink, extrusion) || reader.getError() != DRW::BAD_NONE
                || reader.getVersion() != version || sink.valid
                || sink.helices != 1u || sink.helixHandle != 0x22u
                || sink.helixOwner != 0u || sink.helixInBlock
                || sink.ordinarySplines != 1u || sink.namedRecords != 0u
                || sink.namedBegins != 0u || sink.namedEnds != 0u || sink.inserts != 0u) {
                std::cerr << "Modelspace control did not prove block-profile refusal\n";
                return 1;
            }
        }
        std::cout << "Readable modelspace HELIX refused the named-block profile in both extrusion modes\n";
        return 0;
    }
    for (bool extrusion : {false, true})
        if (!exercise(argv[1], bytes, version, extrusion)) return 1;
    std::cout << magic << " named-block HELIX: typed and spline-only once in both extrusion modes; truncated-input and callback-exception same-reader retries passed\n";
    return 0;
}
