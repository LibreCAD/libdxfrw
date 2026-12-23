// SPDX-License-Identifier: GPL-2.0-or-later
#include "drw_entities.h"
#include "intern/dwgbufferw.h"
#include <cstdint>
#include <iostream>
#include <type_traits>

template<class T> struct Probe : T {
    using T::encodeDwg;
    void clearBlock() { this->blockH = dwgHandle{}; }
    void setupLinkMetadata() {
        this->dimStyleH.code = this->dimStyleH.rawCode = 5;
        this->dimStyleH.size = 2; this->dimStyleH.ref64 = this->dimStyleH.ref;
        this->blockH.code = this->blockH.rawCode = 5;
        this->blockH.size = 3; this->blockH.ref64 = this->blockH.ref;
    }
    void setup(unsigned n) {
        this->handle = 0xA100 + n;
        this->parentHandle = 0xA200;
        this->setDefPoint({1.25+n, 2.5, 3.75});
        this->setTextPoint({4.25, 5.5+n, 6.75});
        this->setPt2({0.5, 1.5, 2.5});
        this->setPt3({3.5, 4.5+n, 5.5});
        this->setPt4({6.5, 7.5, 8.5+n});
        this->setPt5({9.5+n, 10.5, 11.5});
        this->setPt6({12.5, 13.5, 14.5+n});
        this->setOb52(5+n); this->setAn50(30+n); this->setRa40(2.5+n);
        this->setText("dimension"); this->setStyle("CUSTOM");
        this->dimStyleH.ref = 0xB100 + n; this->blockH.ref = 0xB200 + n;
        this->type = n ? 0x40 : 0;
        if constexpr (std::is_same_v<T, DRW_DimLargeRadial>) {
            this->jogPoint = {1, 2, 3}; this->overrideCenterPoint = {4, 5, 6}; this->jogAngle = 0.75;
        }
        if constexpr (std::is_same_v<T, DRW_DimArc>) {
            this->leaderPt2 = {3, 4, 5}; this->arcStartAngle = 0.25;
            this->arcEndAngle = 1.25; this->isPartial = n != 0; this->hasLeader = n != 0;
        }
    }
};
// FNV-1a over each stream's eight-byte length followed by its bytes.
// The reference values were captured from 07c34b428 before sharing the
// dimension writer. Each version covers nine types and three field profiles.
void hashStream(std::uint64_t& hash, const dwgBufferW& buffer) {
    const auto add = [&hash](std::uint8_t byte) {
        hash = (hash ^ byte) * UINT64_C(1099511628211);
    };
    const auto size = static_cast<std::uint64_t>(buffer.data().size());
    for (unsigned shift = 0; shift < 64; shift += 8)
        add(static_cast<std::uint8_t>(size >> shift));
    for (auto byte : buffer.data()) add(byte);
}
bool sameHandle(const dwgHandle& a, const dwgHandle& b) {
    return a.code == b.code && a.rawCode == b.rawCode && a.size == b.size
        && a.ref == b.ref && a.ref64 == b.ref64;
}

template<class T> bool checkDimensionCopies() {
    Probe<T> source;
    source.setup(0);
    source.setupLinkMetadata();
    const T& original = source;
    T copied(original), assigned;
    assigned = original;
    const auto matches = [&original](const T& candidate) {
        return sameHandle(candidate.dwgDimensionStyleHandle(), original.dwgDimensionStyleHandle())
            && sameHandle(candidate.dwgDimensionBlockHandle(), original.dwgDimensionBlockHandle());
    };
    return matches(copied) && matches(assigned);
}

template<class T> bool check(DRW::Version version, unsigned n, std::uint64_t& hash) {
    Probe<T> p; p.setup(n);
    dwgBufferW body, strings, handles;
    if (!p.encodeDwg(version, &body, 0, &strings, &handles)) return false;
    hashStream(hash, body); hashStream(hash, strings); hashStream(hash, handles);
    return true;
}
int main() {
    if (!(checkDimensionCopies<DRW_DimAligned>() && checkDimensionCopies<DRW_DimLinear>()
        && checkDimensionCopies<DRW_DimRadial>() && checkDimensionCopies<DRW_DimLargeRadial>()
        && checkDimensionCopies<DRW_DimDiametric>() && checkDimensionCopies<DRW_DimAngular>()
        && checkDimensionCopies<DRW_DimAngular3p>() && checkDimensionCopies<DRW_DimArc>()
        && checkDimensionCopies<DRW_DimOrdinate>())) {
        std::cerr << "Dimension copy lost DWG links\n";
        return 1;
    }
    constexpr DRW::Version versions[] = {
        DRW::AC1015, DRW::AC1018, DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032};
    constexpr std::uint64_t expected[] = {
        0xcd63c8da99c73891ULL, 0x717caeb14fb87bd1ULL, 0x79299e2f594a266fULL,
        0x5e02d057aac3a985ULL, 0x1caca07c1a89c378ULL, 0x1caca07c1a89c378ULL};
    for (unsigned i = 0; i < 6; ++i) {
        std::uint64_t hash = UINT64_C(14695981039346656037);
        for (unsigned n = 0; n < 3; ++n) {
            const auto v = versions[i];
            if (!(check<DRW_DimAligned>(v,n,hash) && check<DRW_DimLinear>(v,n,hash)
                && check<DRW_DimRadial>(v,n,hash) && check<DRW_DimLargeRadial>(v,n,hash)
                && check<DRW_DimDiametric>(v,n,hash) && check<DRW_DimAngular>(v,n,hash)
                && check<DRW_DimAngular3p>(v,n,hash) && check<DRW_DimArc>(v,n,hash)
                && check<DRW_DimOrdinate>(v,n,hash))) return 1;
        }
        if (hash != expected[i]) {
            std::cerr << "Dimension wire mismatch for version " << i << ": " << std::hex << hash << '\n';
            return 1;
        }
        Probe<DRW_DimLinear> linear;
        linear.setup(0);
        linear.clearBlock();
        dwgBufferW body, strings, handles;
        if (!linear.encodeDwg(versions[i], &body, 0, &strings, &handles)
            || handles.data().empty() || handles.data().back() != 0x50u) {
            std::cerr << "Missing null hard-pointer role for version " << i << '\n';
            return 1;
        }
    }
}
