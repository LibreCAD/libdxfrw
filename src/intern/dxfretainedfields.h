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
// Scalar XDATA values share decoding and retained-string accounting. The
// caller owns the variant allocation and its record-specific capacity policy.
template <typename Append>
bool readXdataScalar(int code, const std::unique_ptr<dxfReader>& reader,
                     std::shared_ptr<DxfReadRetainedLease>& lease, Append append) {
    if (!reader->chargeTypedVariantNode())
        return false;
    if (code >= 1000 && code <= 1005) {
        DxfReadRetainedLeaseCheckpoint checkpoint(lease);
        std::string value = reader->takeString();
        if (!retainDxfReadBytes(lease, reader->retainedByteBudget(), value.size())
            || !append(code, std::move(value)))
            return false;
        checkpoint.commit();
        return true;
    }
    if (code >= 1040 && code <= 1042)
        return append(code, reader->getDouble());
    if (code == 1070 || code == 1071)
        return append(code, reader->getInt32());
    return false;
}

// Coordinate components may arrive out of order. A repeated component or a
// different role starts a new tuple. The caller owns allocation and storage.
template <typename Cursor, typename Begin>
bool readXdataCoordinate(int code, const std::unique_ptr<dxfReader>& reader,
                         Cursor& cursor, std::uint8_t& mask, Begin begin) {
    const int component = (code - 1010) / 10;
    const int pointCode = code - component * 10;
    const auto present = static_cast<std::uint8_t>(1u << component);
    if (cursor == nullptr || cursor->code() != pointCode || (mask & present) != 0) {
        if (!begin(pointCode, cursor != nullptr || component != 0))
            return false;
        mask = 0;
    }
    if (component == 0)
        cursor->setCoordX(reader->getDouble());
    else if (component == 1)
        cursor->setCoordY(reader->getDouble());
    else
        cursor->setCoordZ(reader->getDouble());
    mask |= present;
    if (mask == 7) {
        cursor = nullptr;
        mask = 0;
    }
    return true;
}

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
