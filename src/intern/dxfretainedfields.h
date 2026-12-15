// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DXFRETAINEDFIELDS_H
#define DXFRETAINEDFIELDS_H

#include "dxfreader.h"
#include "drw_reserve.h"

#include <limits>
#include <list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class DRW_Variant;

// Shared retained byte accounting for entity and table record fields.
namespace dxfRetained {
bool readApplicationGroup(int code, const std::unique_ptr<dxfReader>& reader,
                          std::shared_ptr<DxfReadRetainedLease>& lease,
                          std::list<std::list<DRW_Variant>>& appData,
                          std::vector<std::uint32_t>& reactorHandles,
                          std::uint32_t& xDictHandle);


static inline bool appendDxfRetainedStringField(
    const std::unique_ptr<dxfReader>& reader,
    std::shared_ptr<DxfReadRetainedLease>& lease, std::size_t& ownerBytes,
    std::vector<std::string>& destination, std::string value) {
    if (reader == nullptr
        || destination.size()
            >= static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        return false;
    }
    if (destination.size() == destination.capacity()
        && !DRW::reserve(destination,
                         static_cast<int>(destination.size() + 1u))) {
        return false;
    }

    const auto budget = reader->retainedByteBudget();
    const std::size_t valueBytes = value.size();
    if (budget != nullptr
        && valueBytes > (std::numeric_limits<std::size_t>::max)()
            - ownerBytes) {
        budget->reject();
        return false;
    }

    DxfReadRetainedLeaseCheckpoint checkpoint(lease);
    if (!retainDxfReadBytes(lease, budget, valueBytes))
        return false;
    destination.push_back(std::move(value));
    if (budget != nullptr)
        ownerBytes += valueBytes;
    checkpoint.commit();
    return true;
}

static inline bool replaceDxfRetainedStringBytes(
    const std::unique_ptr<dxfReader>& reader,
    std::shared_ptr<DxfReadRetainedLease>& lease, std::size_t& ownerBytes,
    std::size_t newOwnerBytes) {
    if (reader == nullptr)
        return false;

    DxfReadRetainedLeaseCheckpoint checkpoint(lease);
    const auto budget = reader->retainedByteBudget();
    if (ownerBytes != 0u
        && (lease == nullptr
            || ownerBytes > lease->bytes())) {
        if (budget != nullptr)
            budget->reject();
        return false;
    }
    if (!retainDxfReadBytes(lease, budget, newOwnerBytes))
        return false;
    if (ownerBytes != 0u && lease != nullptr
        && !lease->resizeTo(
            lease->bytes() - ownerBytes)) {
        return false;
    }

    ownerBytes = budget != nullptr ? newOwnerBytes : 0u;
    checkpoint.commit();
    return true;
}
} // namespace dxfRetained

#endif
