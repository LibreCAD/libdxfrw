// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include <cstdlib>
#include <iostream>
#include <new>
#include <vector>

static long countdown=-1;
static bool failed=false;
void* operator new(std::size_t size) {
    if (size==39u && countdown>=0 && countdown--==0) {
        countdown=-1; failed=true; throw std::bad_alloc();
    }
    if (void* p=std::malloc(size ? size : 1u)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p,std::size_t) noexcept { std::free(p); }
void operator delete[](void* p,std::size_t) noexcept { std::free(p); }
class Sink final : public LC3CompatCheck, public DRW_DwgAc1024LayerSourceHandler {
public:
 unsigned receipts=0,layers=0,lines=0;
 void addLayer(const DRW_Layer&) override { ++layers; }
 void addLine(const DRW_Line&) override { ++lines; }
 void addDwgAc1024LayerSource(const DRW_DwgAc1024LayerSource&) noexcept override { ++receipts; }
};
int main(int argc,char**argv) {
 if(argc!=2) return 2;
 for(long nth=0;nth<1000;++nth) {
   dwgR reader(argv[1]);Sink injected;failed=false;countdown=nth;
   const bool ok=reader.read(&injected,false);countdown=-1;
   if(ok && failed && injected.receipts==0 && injected.layers==7 && injected.lines==1) {
     Sink retried;
     if(!reader.read(&retried,false)||retried.receipts!=7||retried.layers!=7||retried.lines!=1) return 1;
     std::cout << "PASS single 39-byte allocation failure at occurrence=" << nth << ", ordinary callbacks intact; same-reader retry captured 7\n";
     return 0;
   }
 }
 std::cerr << "No isolated capture failure found\n";return 1;
}
