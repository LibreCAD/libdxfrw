// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstddef>
#include <cstdlib>
#include <new>
namespace lc_layer_binding_fault {
long captureAllocationCountdown = -1;
bool captureAllocationFailed = false;
}
void* operator new(std::size_t size) {
    if (lc_layer_binding_fault::captureAllocationCountdown >= 0 && lc_layer_binding_fault::captureAllocationCountdown-- == 0) {
        lc_layer_binding_fault::captureAllocationCountdown = -1;
        lc_layer_binding_fault::captureAllocationFailed = true;
        throw std::bad_alloc();
    }
    if (void* p = std::malloc(size == 0u ? 1u : size)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
