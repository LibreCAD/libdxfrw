// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LIBDXFRW_TEST_ATTEMPT_COUNTED_ALLOCATION_FAILURE_H
#define LIBDXFRW_TEST_ATTEMPT_COUNTED_ALLOCATION_FAILURE_H

#include <cstddef>
#include <cstdlib>
#include <new>

namespace {
long allocationsBeforeFailure = -1;
std::size_t allocationAttempts = 0;

void armAllocationFailure(long count) noexcept {
    allocationsBeforeFailure = count;
    allocationAttempts = 0;
}

void disarmAllocationFailure() noexcept {
    allocationsBeforeFailure = -1;
}

struct AllocationScope {
    explicit AllocationScope(long offset) noexcept {
        armAllocationFailure(offset);
    }
    ~AllocationScope() { disarmAllocationFailure(); }
};
} // namespace

void* operator new(std::size_t size) {
    if (allocationsBeforeFailure >= 0)
        ++allocationAttempts;
    if (allocationsBeforeFailure == 0) {
        allocationsBeforeFailure = -1;
        throw std::bad_alloc();
    }
    if (allocationsBeforeFailure > 0)
        --allocationsBeforeFailure;
    if (void* value = std::malloc(size == 0u ? 1u : size))
        return value;
    throw std::bad_alloc();
}

void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* value) noexcept { std::free(value); }
void operator delete[](void* value) noexcept { std::free(value); }
void operator delete(void* value, std::size_t) noexcept { std::free(value); }
void operator delete[](void* value, std::size_t) noexcept { std::free(value); }

#endif
