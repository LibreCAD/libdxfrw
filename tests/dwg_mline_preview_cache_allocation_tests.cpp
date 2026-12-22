// SPDX-License-Identifier: GPL-2.0-or-later
// Isolated allocator fault injection: a cache allocation is optional and must
// not turn a successfully parsed style into an unavailable preview.
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <new>
#include <iostream>
#include "libdwgr.h"
#include "intern/dwgreader.h"
#include "lc3_compat_check.cpp"

namespace {
long countdown = -1;
bool injected = false;
std::size_t matchedSize = 0u;
}
void* operator new(std::size_t size) {
    if (countdown >= 0 && (matchedSize == 0u || size == matchedSize) && countdown-- == 0) {
        countdown = -1;
        injected = true;
        throw std::bad_alloc();
    }
    if (void* p = std::malloc(size ? size : 1u)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

class DwgCodePageTestAccess {
public:
    static bool cacheIsEmpty(dwgRW& facade) {
        return facade.reader && facade.reader->m_mlineStylePreviewCache.empty()
            && facade.reader->m_mlineStylePreviewMisses==1u
            && facade.reader->m_mlineStylePreviewAccountedBytes>0u;
    }
};

class Sink final : public LC3CompatCheck, public DRW_DwgMLineStylePreviewHandler {
public:
    Sink(dwgRW& input, long point) : input(input), point(point) {}
    bool wantsDwgMLineStylePreview() const noexcept override {
        if (!armed) { armed=true; countdown=point; }
        return true;
    }
    void previewDwgMLineStyle(std::uint32_t, std::uint32_t,
                              const DRW_MLineStyle* style) override {
        countdown=-1;
        ++previews;
        if (style && style->name=="STANDARD") ++available;
        emptyAtPreview=DwgCodePageTestAccess::cacheIsEmpty(input);
    }
    void addMLine(const DRW_MLine*) override { ++lines; }
    void addMLineStyle(const DRW_MLineStyle&) override { ++styles; }
    dwgRW& input;
    long point;
    mutable bool armed{false};
    bool emptyAtPreview{false};
    unsigned previews{0u}, available{0u}, lines{0u}, styles{0u};
};

int main(int argc, char** argv) {
    if (argc!=2 && (argc!=3 || std::strcmp(argv[2],"wide")!=0)) return 2;
    // The generated wide fixture has a 4137-byte style body. Only count
    // allocations of that exact size so the matrix targets frame copies
    // without thousands of unrelated 255-element parsing allocations.
    matchedSize=argc==3 ? 4137u : 0u;
    const long points=matchedSize ? 32 : 1024;
    for (long point=0; point<points; ++point) {
        countdown=-1; injected=false;
        dwgRW reader(argv[1]); Sink sink(reader,point);
        const bool read=reader.read(&sink,false);
        countdown=-1;
        if (injected && read && sink.previews==1u && sink.available==1u
            && sink.lines==1u && sink.styles==1u && sink.emptyAtPreview) {
            std::cout << "cache allocation failure softened at allocation " << point << '\n';
            return 0;
        }
    }
    std::cerr << "No cache-only allocation failure was observed\n";
    return 1;
}
