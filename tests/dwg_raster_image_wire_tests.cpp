// SPDX-License-Identifier: GPL-2.0-or-later
#include "drw_entities.h"
#include "intern/dwgbufferw.h"

#include <array>
#include <cstdint>
#include <iostream>

namespace {
struct Image : DRW_Image {
    int wireType() const { return oType; }
};
struct Wipeout : DRW_Wipeout {
    using DRW_Wipeout::encodeDwg;
    int wireType() const { return oType; }
};

struct Fingerprint {
    std::uint64_t value = UINT64_C(14695981039346656037);
    void byte(std::uint8_t b) {
        value ^= b;
        value *= UINT64_C(1099511628211);
    }
    void number(std::uint64_t n) {
        for (unsigned i = 0; i < 8; ++i, n >>= 8) byte(static_cast<std::uint8_t>(n));
    }
    void stream(const dwgBufferW& b) {
        number(b.size());
        byte(b.bitPos());
        for (auto v : b.data()) byte(v);
    }
};

template<class Entity>
bool encode(Fingerprint& hash, DRW::Version version, int boundary, bool split, bool refs) {
    Entity image;
    image.handle = 0x123u;
    image.parentHandle = 0x1fu;
    image.m_classVersion = 3;
    image.basePoint = {1.25, -2, 3};
    image.secPoint = {4, 5.5, 6};
    image.vVector = {-7, 8, 9.25};
    image.sizeu = 123.5;
    image.sizev = 45.25;
    image.m_displayProps = 7;
    image.clip = 1;
    image.brightness = 33;
    image.contrast = 61;
    image.fade = 19;
    image.clipMode = refs;
    image.m_clipBoundaryType = boundary == 3 ? 0 : boundary;
    if (boundary == 1 || boundary == 3)
        image.clipPath = {{-1, -2, 0}, {3, 4, 0}};
    if (boundary == 2)
        image.clipPath = {{-1, -2, 0}, {3, 4, 0}, {5, -6, 0}};
    image.ref = refs ? 0xabcdu : 0u;
    image.m_imageDefReactorHandle = refs ? 0x12345u : 0u;
    dwgBufferW body, handles;
    if (!image.encodeDwg(version, &body, 0u, nullptr, split ? &handles : nullptr))
        return false;
    hash.number(static_cast<std::uint64_t>(image.wireType()));
    hash.stream(body);
    hash.stream(handles);
    return body.isGood() && handles.isGood()
        && image.m_clipBoundaryType == (boundary == 3 ? 0 : boundary);
}

constexpr std::array<DRW::Version, 6> versions{{DRW::AC1015, DRW::AC1018,
    DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}};
// Captured from ed3bc9131 before sharing the IMAGE and WIPEOUT encoders.
// Includes object types, stream lengths, bit positions and bytes in loop order.
constexpr std::array<std::uint64_t, 6> expected{{
    UINT64_C(9756835867729269669), UINT64_C(924339011109935397),
    UINT64_C(3466211526020481803), UINT64_C(9150762279144469161),
    UINT64_C(5090292492499193605), UINT64_C(5090292492499193605)}};
}

int main() {
    for (std::size_t i = 0; i < versions.size(); ++i) {
        Fingerprint hash;
        for (int boundary : {0, 1, 2, 3})
            for (bool split : {false, true})
                for (bool refs : {false, true}) {
                    if (!encode<Image>(hash, versions[i], boundary, split, refs)) return 1;
                    if ((boundary == 1 || boundary == 2)
                        && !encode<Wipeout>(hash, versions[i], boundary, split, refs)) return 1;
                }
        if (hash.value != expected[i]) {
            std::cerr << "Raster image wire mismatch at version " << int(versions[i]) << '\n';
            return 1;
        }
    }
}
