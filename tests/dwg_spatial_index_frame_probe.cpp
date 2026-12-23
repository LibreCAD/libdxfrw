// SPDX-License-Identifier: GPL-2.0-or-later
// Probe a bounded decompressed object frame, not a complete DWG file.
#include "drw_objects.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"

#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <vector>

class SpatialIndexProbe final : public DRW_SpatialIndex {
public:
    using DRW_SpatialIndex::encodeDwg;
    using DRW_SpatialIndex::parseDwg;
};

static void printHex(const dwgBufferW& buffer) {
    std::cout << '"';
    for (const auto byte : buffer.data())
        std::cout << std::hex << std::setw(2) << std::setfill('0') << unsigned(byte);
    std::cout << std::dec << '"';
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    std::ifstream file(argv[1], std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)), {});
    if (bytes.size() != 260u) return 3;
    SpatialIndexProbe index;
    dwgBuffer input(bytes.data(), bytes.size());
    if (!index.parseDwg(DRW::AC1032, &input, 35u) || !input.isGood()) return 4;
    const auto handle = index.handle;
    const auto parent = index.parentHandle;
    const auto reactors = index.reactorHandles;
    const auto day = index.timestamp1;
    const auto milliseconds = index.timestamp2;

    // A failed parse must clear the previous record and permit a fresh retry.
    dwgBuffer truncated(bytes.data(), 4u);
    if (index.parseDwg(DRW::AC1032, &truncated, 35u)
        || index.handle != 0u || !index.reactorHandles.empty()
        || index.timestamp1 != 0u || index.timestamp2 != 0u) return 5;
    dwgBuffer retry(bytes.data(), bytes.size());
    if (!index.parseDwg(DRW::AC1032, &retry, 35u) || !retry.isGood()) return 6;

    dwgBufferW body, handles, otherBody, otherHandles;
    if (!index.encodeDwg(DRW::AC1032, &body, nullptr, &handles)
        || index.encodeDwg(DRW::AC1027, &otherBody, nullptr, &otherHandles)) return 7;
    std::cout << "{\"handle\":" << handle << ",\"parent\":" << parent
              << ",\"reactors\":[";
    for (std::size_t i = 0; i < reactors.size(); ++i) {
        if (i) std::cout << ',';
        std::cout << reactors[i];
    }
    std::cout << "],\"timestamps\":[" << day << ',' << milliseconds
              << "],\"body_bits\":" << body.bitCount() << ",\"body_hex\":";
    printHex(body);
    std::cout << ",\"handle_bits\":" << handles.bitCount() << ",\"handles_hex\":";
    printHex(handles);
    std::cout << "}\n";
}
