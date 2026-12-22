// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "objects_allocation_failure.h"

template <typename Emit>
inline void runTrackedObjectsEmission(const Emit& emit, const long& failAt, long& reached) {
    if (failAt < 0) {
        emit();
        return;
    }
    const auto before = failedAllocations;
    try {
        AllocationFailure failure(failAt);
        emit();
        reached = failedAllocations != before
            ? static_cast<long>(failedAllocations - before)
            : failAt - allocationsBeforeFailure;
    } catch (const std::bad_alloc&) {
        reached = failedAllocations != before
            ? static_cast<long>(failedAllocations - before)
            : failAt - allocationsBeforeFailure;
        throw;
    }
}
