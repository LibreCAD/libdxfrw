// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DWGREADER_OWNERSHIP_DETAIL_H
#define DWGREADER_OWNERSHIP_DETAIL_H

#include "../drw_objects.h"
#include "dwgsafety.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

namespace dwgReaderDetail {

/// Immutable ordering key for the bounded catch-all ENTITIES sweep. The
/// source map is unordered; retaining only this key lets the reader reproduce
/// its established sourceOrdinal/location/handle order without keeping
/// invalidatable map iterators across frame detach/erase operations.
struct DwgResidualEntityKey {
  std::uint64_t sourceOrdinal{0};
  std::uint32_t location{0};
  std::uint32_t handle{0};
};

inline bool residualEntityKeyLess(const DwgResidualEntityKey &lhs,
                                  const DwgResidualEntityKey &rhs) noexcept {
  if (lhs.sourceOrdinal != rhs.sourceOrdinal)
    return lhs.sourceOrdinal < rhs.sourceOrdinal;
  if (lhs.location != rhs.location)
    return lhs.location < rhs.location;
  return lhs.handle < rhs.handle;
}

/// Snapshot and sort a source-map identity set before the reader mutates the
/// map. `maxScratchBytes` accounts for the temporary key vector separately
/// from the already-admitted DWG source frames, including any old output
/// capacity retained through the atomic swap. On any admission/allocation
/// failure, `output` remains unchanged.
template <typename ObjectMap, typename Allocator>
bool buildDwgResidualEntityOrder(
    const ObjectMap &objects,
    std::vector<DwgResidualEntityKey, Allocator> &output,
    std::size_t maxEntries, std::size_t maxScratchBytes,
    std::size_t *comparisonCount = nullptr) noexcept {
  if (comparisonCount != nullptr)
    *comparisonCount = 0u;
  const std::size_t count = objects.size();
  const std::size_t maxKeyCapacity =
      maxScratchBytes / sizeof(DwgResidualEntityKey);
  if (count > maxEntries || count > maxKeyCapacity ||
      output.capacity() > maxKeyCapacity ||
      count > maxKeyCapacity - output.capacity()) {
    return false;
  }

  try {
    std::vector<DwgResidualEntityKey, Allocator> prepared(
        output.get_allocator());
    prepared.reserve(count);
    if (prepared.capacity() > maxKeyCapacity - output.capacity()) {
      return false;
    }
    for (const auto &entry : objects) {
      prepared.push_back({entry.second.sourceOrdinal, entry.second.loc,
                          entry.first});
    }
    std::sort(prepared.begin(), prepared.end(),
              [comparisonCount](const DwgResidualEntityKey &lhs,
                                const DwgResidualEntityKey &rhs) noexcept {
                if (comparisonCount != nullptr)
                  ++*comparisonCount;
                return residualEntityKeyLess(lhs, rhs);
              });
    output.swap(prepared);
    return true;
  } catch (...) {
    return false;
  }
}

/// A residual frame may be restored only for one bounded soft-failure retry.
/// The caller separately verifies that the restored map entry still has the
/// exact immutable source identity captured in its ordering key.
inline bool canRetryResidualEntity(
    bool firstAttempt, bool mapContainsSameSource, bool readSucceeded,
    bool frameFailure, bool hasCoverage,
    DRW_DwgFrameDisposition disposition,
    std::uint8_t publicationCount) noexcept {
  return firstAttempt && mapContainsSameSource && !readSucceeded &&
         !frameFailure && hasCoverage &&
         disposition == DRW_DwgFrameDisposition::Pending &&
         publicationCount == 0u;
}

inline bool fitsByteBudget(std::size_t retainedBytes,
                           std::size_t additionalBytes,
                           std::size_t limitBytes) noexcept {
  return retainedBytes <= limitBytes &&
         additionalBytes <= limitBytes - retainedBytes;
}

template <typename Range, typename HandleOf, typename Less>
void fillPolylineHandleIndex(const Range &values,
    std::vector<std::pair<std::uint32_t, std::size_t>> &index,
    HandleOf handleOf, Less less) {
  index.reserve(values.size());
  std::size_t slot = 0u;
  for (const auto &value : values)
    index.emplace_back(handleOf(value), slot++);
  std::sort(index.begin(), index.end(), less);
}

template <typename DeclaredHandles>
bool buildPolylineDeclaredIndex(
    const DeclaredHandles &declaredHandles,
    std::vector<std::pair<std::uint32_t, std::size_t>> &sortedIndex,
    std::vector<std::uint8_t> &stagedSlots,
    std::size_t maxBytes) noexcept {
  using HandleIndex = std::pair<std::uint32_t, std::size_t>;
  const std::size_t count = declaredHandles.size();
  if (count > static_cast<std::size_t>(dwgSafety::MaxOwnedObjectCount))
    return false;

  std::size_t priorOutputBytes = 0u;
  if (sortedIndex.capacity() > maxBytes / sizeof(HandleIndex))
    return false;
  priorOutputBytes = sortedIndex.capacity() * sizeof(HandleIndex);
  if (!fitsByteBudget(priorOutputBytes, stagedSlots.capacity(), maxBytes))
    return false;
  priorOutputBytes += stagedSlots.capacity();
  constexpr std::size_t bytesPerChild = sizeof(HandleIndex) + sizeof(std::uint8_t);
  if (count > (maxBytes - priorOutputBytes) / bytesPerChild)
    return false;

  std::vector<HandleIndex> index;
  std::vector<std::uint8_t> received;
  try {
    fillPolylineHandleIndex(declaredHandles, index,
        [](std::uint32_t handle) { return handle; }, std::less<HandleIndex>{});
    received.resize(count, 0u);
  } catch (...) {
    return false;
  }

  std::size_t actualBytes = priorOutputBytes;
  if (!fitsByteBudget(actualBytes, index.capacity() * sizeof(HandleIndex),
                      maxBytes)) {
    return false;
  }
  actualBytes += index.capacity() * sizeof(HandleIndex);
  if (!fitsByteBudget(actualBytes, received.capacity(), maxBytes))
    return false;

  sortedIndex.swap(index);
  stagedSlots.swap(received);
  return true;
}

template <typename Index, typename Less>
bool findPolylineDeclaredChildSlot(const Index &sortedIndex,
                                   std::uint32_t handle, std::size_t &slot,
                                   bool requireExactlyOnce,
                                   Less less) noexcept {
  if (handle == DRW::NoHandle)
    return false;
  const auto found = std::lower_bound(
      sortedIndex.cbegin(), sortedIndex.cend(), handle,
      [&less](const auto &entry, std::uint32_t target) {
        return less(entry.first, target);
      });
  if (found == sortedIndex.cend() || found->first != handle ||
      (requireExactlyOnce && (found + 1) != sortedIndex.cend() &&
       (found + 1)->first == handle)) {
    return false;
  }
  slot = found->second;
  return true;
}

// Charge an explicit, allocator-independent model for red-black tree nodes.
// Five pointer widths cover the parent/child links plus conservative node
// linkage/alignment overhead across the supported standard libraries;
// allocator metadata is not represented by this ceiling.
constexpr std::size_t PolylineTreeNodeLinkChargeBytes = 5u * sizeof(void *);
constexpr std::size_t PolylineClaimOwnerNodeChargeBytes =
    sizeof(std::uint32_t) + PolylineTreeNodeLinkChargeBytes;
constexpr std::size_t PolylineClaimHandleNodeChargeBytes =
    sizeof(std::pair<const std::uint32_t, std::set<std::uint32_t>>) +
    PolylineTreeNodeLinkChargeBytes +
    // The mapped set may allocate its own head/sentinel node independently
    // of the map node, notably with the MSVC standard library.
    PolylineClaimOwnerNodeChargeBytes;
constexpr std::size_t PolylineOwnershipClaimNodeChargeBytes =
    sizeof(std::pair<const std::uint32_t, std::uint32_t>) +
    PolylineTreeNodeLinkChargeBytes;
constexpr std::size_t PolylineOwnershipReferenceChargeBytes =
    sizeof(std::uint32_t);

static_assert(PolylineClaimOwnerNodeChargeBytes <=
              (std::numeric_limits<std::size_t>::max)() - PolylineClaimHandleNodeChargeBytes,
              "polyline claim charge must fit");
constexpr std::size_t polylineClaimCharge(bool newHandle) noexcept {
  return PolylineClaimOwnerNodeChargeBytes +
      (newHandle ? PolylineClaimHandleNodeChargeBytes : 0u);
}

// Preflight claims need only the first parent for each child: each later
// competing parent is marked invalid as it is observed. This avoids retaining
// a copy of every parent's child vector while keeping deterministic lookup.
// The accounting charges each scanned reference (including repeats) to bound
// work, plus conservative map/set node estimates for retained scratch state.
// It is an explicit policy model, not an allocator/RSS measurement.
class PolylineOwnershipPreflightIndex {
public:
  using FirstOwnerMap = std::map<std::uint32_t, std::uint32_t>;
  using InvalidOwnerSet = std::set<std::uint32_t>;

  bool registerClaim(std::uint32_t owner, std::uint32_t handle,
                     std::size_t otherRetainedBytes,
                     std::size_t maxBytes) noexcept {
    if (owner == DRW::NoHandle || handle == DRW::NoHandle ||
        !fitsByteBudget(otherRetainedBytes, m_chargedBytes, maxBytes)) {
      return false;
    }

    const auto first = m_firstOwner.find(handle);
    const bool newHandle = first == m_firstOwner.end();
    const bool conflict = !newHandle && first->second != owner;
    std::size_t additionalBytes = PolylineOwnershipReferenceChargeBytes;
    const auto charge = [&additionalBytes](std::size_t bytes) {
      if (!fitsByteBudget(additionalBytes, bytes, (std::numeric_limits<std::size_t>::max)()))
        return false;
      additionalBytes += bytes;
      return true;
    };
    const auto needsInvalidOwner = [this](std::uint32_t candidate) {
      return m_invalidOwners.find(candidate) == m_invalidOwners.end();
    };
    if ((newHandle && !charge(PolylineOwnershipClaimNodeChargeBytes)) ||
        (conflict && needsInvalidOwner(first->second) && !charge(PolylineClaimOwnerNodeChargeBytes)) ||
        (conflict && needsInvalidOwner(owner) && !charge(PolylineClaimOwnerNodeChargeBytes)))
      return false;
    if (!fitsByteBudget(otherRetainedBytes + m_chargedBytes,
                        additionalBytes, maxBytes)) {
      return false;
    }

    try {
      if (newHandle)
        m_firstOwner.emplace(handle, owner);
      if (conflict) {
        m_invalidOwners.insert(first->second);
        m_invalidOwners.insert(owner);
      }
    } catch (...) {
      return false;
    }
    m_chargedBytes += additionalBytes;
    ++m_referenceCount;
    return true;
  }

  bool markInvalid(std::uint32_t owner, std::size_t otherRetainedBytes,
                   std::size_t maxBytes) noexcept {
    if (owner == DRW::NoHandle ||
        !fitsByteBudget(otherRetainedBytes, m_chargedBytes, maxBytes)) {
      return false;
    }
    if (m_invalidOwners.find(owner) != m_invalidOwners.end())
      return true;
    if (!fitsByteBudget(otherRetainedBytes + m_chargedBytes,
                        PolylineClaimOwnerNodeChargeBytes, maxBytes)) {
      return false;
    }
    try {
      m_invalidOwners.insert(owner);
    } catch (...) {
      return false;
    }
    m_chargedBytes += PolylineClaimOwnerNodeChargeBytes;
    return true;
  }

  bool isInvalid(std::uint32_t owner) const noexcept {
    return m_invalidOwners.find(owner) != m_invalidOwners.end();
  }
  bool hasInvalidOwners() const noexcept { return !m_invalidOwners.empty(); }
  std::size_t invalidOwnerCount() const noexcept {
    return m_invalidOwners.size();
  }
  std::size_t referenceCount() const noexcept { return m_referenceCount; }
  std::size_t chargedBytes() const noexcept { return m_chargedBytes; }

private:
  FirstOwnerMap m_firstOwner;
  InvalidOwnerSet m_invalidOwners;
  std::size_t m_referenceCount{0u};
  std::size_t m_chargedBytes{0u};
};

// Reverse ownership index: for any vertex handle, locate every pending
// POLYLINE that declares it without scanning all pending parents. The ordered
// maps/sets give deterministic logarithmic lookup and retain every competing
// owner so the reader can reject and terminalize the same groups as before.
template <typename Compare = std::less<std::uint32_t>>
class PolylineDeclaredClaimIndex {
public:
  using OwnerSet = std::set<std::uint32_t, Compare>;
  using ClaimMap = std::map<std::uint32_t, OwnerSet, Compare>;

  explicit PolylineDeclaredClaimIndex(Compare compare = Compare{})
      : m_claims(compare) {}

  // Add one observed orphan-child owner. This single-entry operation is used
  // by the reader's inverse index so a later parent can test ownership in
  // logarithmic time without scanning every orphan vector.
  bool addOwner(std::uint32_t owner, std::uint32_t handle,
                std::size_t otherRetainedBytes, std::size_t maxBytes,
                std::size_t &addedBytes) noexcept {
    if (owner == DRW::NoHandle || handle == DRW::NoHandle ||
        !fitsByteBudget(otherRetainedBytes, m_bytes, maxBytes)) {
      return false;
    }

    auto existing = m_claims.find(handle);
    const bool newHandle = existing == m_claims.end();
    if (!newHandle && existing->second.find(owner) != existing->second.end())
      return false;

    const std::size_t charge = polylineClaimCharge(newHandle);
    if (!fitsByteBudget(otherRetainedBytes + m_bytes, charge, maxBytes)) {
      return false;
    }

    typename ClaimMap::iterator claimIt = m_claims.end();
    bool insertedHandle = false;
    try {
      if (newHandle) {
        const auto claim = m_claims.emplace(
            std::piecewise_construct, std::forward_as_tuple(handle),
            std::forward_as_tuple(m_claims.key_comp()));
        claimIt = claim.first;
        insertedHandle = claim.second;
      } else {
        claimIt = existing;
      }
      if (!claimIt->second.insert(owner).second) {
        if (insertedHandle && claimIt->second.empty())
          m_claims.erase(claimIt);
        return false;
      }
    } catch (...) {
      if (insertedHandle && claimIt != m_claims.end() &&
          claimIt->second.empty()) {
        m_claims.erase(claimIt);
      }
      return false;
    }
    m_bytes += charge;
    addedBytes = charge;
    return true;
  }

  // Removal is idempotent so cleanup can repair a partially observed state
  // without allocating. The returned charge is zero when this owner was not
  // present for the handle.
  bool removeOwner(std::uint32_t owner, std::uint32_t handle,
                   std::size_t &releasedBytes) noexcept {
    const auto claim = m_claims.find(handle);
    if (claim == m_claims.end() ||
        claim->second.find(owner) == claim->second.end()) {
      releasedBytes = 0u;
      return true;
    }
    std::size_t released = PolylineClaimOwnerNodeChargeBytes;
    const bool removesHandle = claim->second.size() == 1u;
    if (removesHandle)
      released += PolylineClaimHandleNodeChargeBytes;
    if (released > m_bytes)
      return false;
    claim->second.erase(owner);
    if (removesHandle) {
      m_claims.erase(claim);
    }
    m_bytes -= released;
    releasedBytes = released;
    return true;
  }

  template <typename Index>
  bool addParent(std::uint32_t owner, const Index &sortedIndex,
                 std::size_t otherRetainedBytes, std::size_t maxBytes,
                 std::size_t &addedBytes) noexcept {
    if (owner == DRW::NoHandle ||
        !fitsByteBudget(otherRetainedBytes, m_bytes, maxBytes)) {
      return false;
    }

    // Rollback removes this owner's claims for the entire declaration. Check
    // for pre-existing claims before inserting anything, so a collision or
    // allocation failure cannot erase claims retained by an earlier call.
    for (const auto &entry : sortedIndex) {
      const auto existing = m_claims.find(entry.first);
      if (existing != m_claims.end() &&
          existing->second.find(owner) != existing->second.end()) {
        return false;
      }
    }

    std::size_t newlyChargedBytes = 0u;
    bool havePrevious = false;
    std::uint32_t previousHandle = DRW::NoHandle;
    for (const auto &entry : sortedIndex) {
      const std::uint32_t handle = entry.first;
      if (havePrevious && handle == previousHandle)
        continue;
      havePrevious = true;
      previousHandle = handle;

      const auto existing = m_claims.find(handle);
      const bool newHandle = existing == m_claims.end();
      const std::size_t charge = polylineClaimCharge(newHandle);
      if (!newHandle && existing->second.find(owner) != existing->second.end()) {
        rollbackParent(owner, sortedIndex);
        return false;
      }

      if (!fitsByteBudget(otherRetainedBytes, m_bytes, maxBytes) ||
          !fitsByteBudget(otherRetainedBytes + m_bytes, charge, maxBytes)) {
        rollbackParent(owner, sortedIndex);
        return false;
      }

      try {
        auto claim = newHandle
            ? m_claims.emplace(std::piecewise_construct,
                               std::forward_as_tuple(handle),
                               std::forward_as_tuple(m_claims.key_comp()))
            : std::make_pair(existing, false);
        try {
          if (!claim.first->second.insert(owner).second) {
            if (claim.second && claim.first->second.empty())
              m_claims.erase(claim.first);
            rollbackParent(owner, sortedIndex);
            return false;
          }
        } catch (...) {
          if (claim.second && claim.first->second.empty())
            m_claims.erase(claim.first);
          throw;
        }
      } catch (...) {
        rollbackParent(owner, sortedIndex);
        return false;
      }
      m_bytes += charge;
      newlyChargedBytes += charge;
    }
    addedBytes = newlyChargedBytes;
    return true;
  }

  template <typename Index>
  bool removeParent(std::uint32_t owner, const Index &sortedIndex,
                    std::size_t &releasedBytes) noexcept {
    std::size_t newlyReleasedBytes = 0u;
    bool havePrevious = false;
    std::uint32_t previousHandle = DRW::NoHandle;
    for (const auto &entry : sortedIndex) {
      const std::uint32_t handle = entry.first;
      if (havePrevious && handle == previousHandle)
        continue;
      havePrevious = true;
      previousHandle = handle;

      const auto claim = m_claims.find(handle);
      if (claim == m_claims.end() || claim->second.erase(owner) == 0u)
        continue;
      newlyReleasedBytes += PolylineClaimOwnerNodeChargeBytes;
      if (claim->second.empty()) {
        m_claims.erase(claim);
        newlyReleasedBytes += PolylineClaimHandleNodeChargeBytes;
      }
    }
    if (newlyReleasedBytes > m_bytes)
      return false;
    m_bytes -= newlyReleasedBytes;
    releasedBytes = newlyReleasedBytes;
    return true;
  }

  const OwnerSet *ownersFor(std::uint32_t handle) const noexcept {
    const auto claim = m_claims.find(handle);
    return claim == m_claims.end() ? nullptr : &claim->second;
  }

  bool containsParent(std::uint32_t owner, std::uint32_t handle) const noexcept {
    const OwnerSet *owners = ownersFor(handle);
    return owners != nullptr && owners->find(owner) != owners->end();
  }

  bool containsOwner(std::uint32_t owner, std::uint32_t handle) const noexcept {
    return containsParent(owner, handle);
  }

  const ClaimMap &entries() const noexcept { return m_claims; }
  std::size_t bytes() const noexcept { return m_bytes; }
  bool empty() const noexcept { return m_claims.empty(); }

  bool validateAccounting() const noexcept {
    std::size_t measuredBytes = 0u;
    for (const auto &entry : m_claims) {
      if (entry.second.empty() ||
          !fitsByteBudget(measuredBytes, PolylineClaimHandleNodeChargeBytes,
                          std::numeric_limits<std::size_t>::max())) {
        return false;
      }
      measuredBytes += PolylineClaimHandleNodeChargeBytes;
      if (entry.second.size() >
          (std::numeric_limits<std::size_t>::max() - measuredBytes) /
              PolylineClaimOwnerNodeChargeBytes) {
        return false;
      }
      measuredBytes += entry.second.size() * PolylineClaimOwnerNodeChargeBytes;
    }
    return measuredBytes == m_bytes;
  }

private:
  template <typename Index>
  void rollbackParent(std::uint32_t owner, const Index &sortedIndex) noexcept {
    std::size_t ignored = 0u;
    (void)removeParent(owner, sortedIndex, ignored);
  }

  ClaimMap m_claims;
  std::size_t m_bytes{0u};
};

template <typename ClaimIndex>
bool hasForeignPolylineOrphanHandleOwner(
    std::uint32_t owner, std::uint32_t handle,
    const ClaimIndex &orphanOwners) noexcept {
  const auto *owners = orphanOwners.ownersFor(handle);
  if (owners == nullptr)
    return false;
  return std::any_of(owners->cbegin(), owners->cend(),
                     [owner](std::uint32_t observedOwner) {
                       return observedOwner != owner;
                     });
}

// A late-arriving parent may adopt an orphan only when the observed child's
// owner matches it. `sortedIndex` is the parent's sorted handle/slot index;
// repeated declared handles are examined once.
template <typename Index, typename ClaimIndex>
bool hasForeignPolylineOrphanOwner(
    std::uint32_t owner, const Index &sortedIndex,
    const ClaimIndex &orphanOwners) noexcept {
  bool havePrevious = false;
  std::uint32_t previousHandle = DRW::NoHandle;
  for (const auto &entry : sortedIndex) {
    const std::uint32_t handle = entry.first;
    if (havePrevious && handle == previousHandle)
      continue;
    havePrevious = true;
    previousHandle = handle;
    if (hasForeignPolylineOrphanHandleOwner(owner, handle, orphanOwners))
      return true;
  }
  return false;
}

// Reserve for one more staged child without defeating vector's amortized
// growth. `reserve(size() + 1)` on every child can force a copy on each append
// on standard-library implementations that honor the requested capacity
// exactly. Keep the element ceiling explicit and clamp geometric growth to it.
template <typename Vector>
bool vectorCapacityForOneMore(const Vector &values, std::size_t maxCount,
                              std::size_t &targetCapacity) noexcept {
  if (values.size() >= maxCount || values.size() >= values.max_size())
    return false;
  const std::size_t needed = values.size() + 1u;
  if (needed <= values.capacity()) {
    targetCapacity = values.capacity();
    return true;
  }
  if (values.capacity() > maxCount)
    return false;

  std::size_t target = 1u;
  if (values.capacity() != 0u) {
    target = values.capacity() > maxCount / 2u
                 ? maxCount
                 : values.capacity() * 2u;
  }
  target = std::max(target, needed);
  if (target > maxCount || target > values.max_size())
    return false;
  targetCapacity = target;
  return true;
}

template <typename Vector>
bool reserveVectorForOneMore(Vector &values, std::size_t maxCount,
                             std::size_t *plannedCapacity = nullptr) noexcept {
  std::size_t targetCapacity = 0u;
  if (!vectorCapacityForOneMore(values, maxCount, targetCapacity))
    return false;
  if (plannedCapacity != nullptr)
    *plannedCapacity = targetCapacity;
  if (targetCapacity <= values.capacity())
    return true;
  const std::size_t needed = values.size() + 1u;
  try {
    values.reserve(targetCapacity);
  } catch (...) {
    return false;
  }
  return values.capacity() >= needed;
}

// unordered_map::reserve accepts an element count rather than a bucket count.
// Estimate the current element capacity using its configured load factor, then
// reserve geometrically with the same hard count ceiling as the staged owners.
template <typename UnorderedMap>
bool planUnorderedMapForOneMore(const UnorderedMap &values,
                                std::size_t maxCount,
                                std::size_t &target) noexcept {
  target = 0u;
  if (values.size() >= maxCount || values.size() >= values.max_size())
    return false;
  const std::size_t needed = values.size() + 1u;
  const long double available =
      static_cast<long double>(values.bucket_count()) *
      static_cast<long double>(values.max_load_factor());
  const std::size_t elementCapacity =
      available >= static_cast<long double>(maxCount)
          ? maxCount
          : static_cast<std::size_t>(available);
  if (needed <= elementCapacity) {
    if (!values.empty() || values.bucket_count() > 1u)
      return true;

    // Some standard libraries report one implicit bucket for a freshly
    // constructed empty map while deferring the actual bucket allocation
    // until reserve()/first insertion. Explicitly reserve the first element
    // before insertion so its bucket delta can be charged. Do not repeat this
    // for a cleared map: that one may retain a much larger allocated array.
    target = needed;
    return true;
  }

  const std::size_t geometric =
      elementCapacity == 0u
          ? 1u
          : (elementCapacity > maxCount / 2u ? maxCount
                                              : elementCapacity * 2u);
  target = std::max(needed, geometric);
  if (target > maxCount || target > values.max_size())
    return false;
  return true;
}

// Bound bucket-array growth before reserve. Standard-library implementations
// may round to primes or powers of two; allow up to 2x the minimum required
// count plus one, then verify the actual count after reserve and roll back an
// implementation that exceeds this explicit accounting policy.
template <typename UnorderedMap>
bool unorderedMapBucketGrowthUpperBound(const UnorderedMap &values,
                                        std::size_t targetElements,
                                        std::size_t &additionalBytes,
                                        std::size_t &transientRehashBytes)
    noexcept {
  additionalBytes = 0u;
  transientRehashBytes = 0u;
  if (targetElements == 0u)
    return true;
  const long double loadFactor =
      static_cast<long double>(values.max_load_factor());
  if (!(loadFactor > 0.0L))
    return false;
  const long double requiredBucketsExact =
      static_cast<long double>(targetElements) / loadFactor;
  const long double maxValue = static_cast<long double>(
      (std::numeric_limits<std::size_t>::max)());
  if (requiredBucketsExact > maxValue)
    return false;
  std::size_t requiredBuckets =
      static_cast<std::size_t>(requiredBucketsExact);
  if (static_cast<long double>(requiredBuckets) < requiredBucketsExact) {
    if (requiredBuckets == (std::numeric_limits<std::size_t>::max)())
      return false;
    ++requiredBuckets;
  }
  if (requiredBuckets >
      ((std::numeric_limits<std::size_t>::max)() - 1u) / 2u)
    return false;
  const std::size_t roundedUpperBound = requiredBuckets * 2u + 1u;
  const std::size_t upperBuckets =
      std::max(values.bucket_count(), roundedUpperBound);
  if (upperBuckets < values.bucket_count())
    return false;
  const std::size_t addedBuckets = upperBuckets - values.bucket_count();
  if (addedBuckets > (std::numeric_limits<std::size_t>::max)() /
                         sizeof(void *) ||
      upperBuckets > (std::numeric_limits<std::size_t>::max)() /
                         sizeof(void *)) {
    return false;
  }
  additionalBytes = addedBuckets * sizeof(void *);
  // During rehash, the old bucket array may remain live while the replacement
  // array is allocated. The retained charge is only the net growth; admission
  // must separately allow this conservative full replacement-array peak.
  transientRehashBytes = upperBuckets * sizeof(void *);
  return true;
}

template <typename UnorderedMap>
bool reserveUnorderedMapForOneMore(UnorderedMap &values,
                                   std::size_t maxCount) noexcept {
  std::size_t target = 0u;
  if (!planUnorderedMapForOneMore(values, maxCount, target))
    return false;
  if (target == 0u)
    return true;
  try {
    values.reserve(target);
  } catch (...) {
    return false;
  }
  return true;
}

template <typename UnorderedMap>
bool reserveUnorderedMapForOneMoreWithinBudget(
    UnorderedMap &values, std::size_t maxCount,
    std::size_t maxAdditionalBucketBytes,
    std::size_t maxTransientRehashBytes,
    std::size_t &actualAdditionalBucketBytes) noexcept {
  actualAdditionalBucketBytes = 0u;
  std::size_t target = 0u;
  if (!planUnorderedMapForOneMore(values, maxCount, target))
    return false;
  if (target == 0u)
    return true;

  std::size_t upperBoundBytes = 0u;
  std::size_t transientRehashBytes = 0u;
  if (!unorderedMapBucketGrowthUpperBound(values, target, upperBoundBytes,
                                          transientRehashBytes) ||
      upperBoundBytes > maxAdditionalBucketBytes ||
      transientRehashBytes > maxTransientRehashBytes) {
    return false;
  }

  const std::size_t oldBucketCount = values.bucket_count();
  try {
    values.reserve(target);
  } catch (...) {
    const std::size_t retainedBuckets = values.bucket_count();
    if (retainedBuckets > oldBucketCount &&
        retainedBuckets - oldBucketCount <=
            (std::numeric_limits<std::size_t>::max)() / sizeof(void *)) {
      actualAdditionalBucketBytes =
          (retainedBuckets - oldBucketCount) * sizeof(void *);
    }
    return false;
  }

  const std::size_t newBucketCount = values.bucket_count();
  if (newBucketCount >= oldBucketCount &&
      newBucketCount - oldBucketCount <=
          (std::numeric_limits<std::size_t>::max)() / sizeof(void *)) {
    actualAdditionalBucketBytes =
        (newBucketCount - oldBucketCount) * sizeof(void *);
  } else {
    return false;
  }
  if (newBucketCount - oldBucketCount <=
      upperBoundBytes / sizeof(void *))
    return actualAdditionalBucketBytes <= maxAdditionalBucketBytes;

  // The implementation rounded beyond our charged upper bound. Restore the
  // prior capacity if possible; if not, expose the retained bytes to the
  // caller so the reader can account them and fail closed.
  try {
    values.rehash(oldBucketCount);
  } catch (...) {
  }
  const std::size_t afterRollbackBuckets = values.bucket_count();
  actualAdditionalBucketBytes =
      afterRollbackBuckets > oldBucketCount &&
              afterRollbackBuckets - oldBucketCount <=
                  (std::numeric_limits<std::size_t>::max)() / sizeof(void *)
          ? (afterRollbackBuckets - oldBucketCount) * sizeof(void *)
          : 0u;
  return false;
}

// Build the POLYLINE's source-order mapping through a sorted handle/index
// scratch vector. This replaces one full staged-child scan per declared child
// while keeping the declaration vector authoritative and bounding temporary
// storage, including the caller's already-reserved output vectors.
template <typename DeclaredHandles, typename StagedVertices,
          typename HandleOf, typename Less>
bool buildPolylineVertexOrder(const DeclaredHandles &declaredHandles,
                              const StagedVertices &stagedVertices,
                              HandleOf handleOf, Less less,
                              std::vector<std::size_t> &orderedIndices,
                              std::size_t additionalScratchBytes,
                              std::size_t maxScratchBytes) noexcept {
  using HandleIndex = std::pair<std::uint32_t, std::size_t>;
  const std::size_t count = declaredHandles.size();
  if (count != stagedVertices.size() ||
      count > static_cast<std::size_t>(dwgSafety::MaxOwnedObjectCount) ||
      additionalScratchBytes > maxScratchBytes) {
    return false;
  }
  if (orderedIndices.capacity() >
      (maxScratchBytes - additionalScratchBytes) / sizeof(std::size_t)) {
    return false;
  }
  additionalScratchBytes +=
      orderedIndices.capacity() * sizeof(std::size_t);
  constexpr std::size_t scratchBytesPerChild =
      sizeof(HandleIndex) + sizeof(std::size_t) + sizeof(std::uint8_t);
  if (count >
      (maxScratchBytes - additionalScratchBytes) / scratchBytesPerChild) {
    return false;
  }

  std::vector<HandleIndex> stagedByHandle;
  std::vector<std::uint8_t> selected;
  std::vector<std::size_t> ordered;
  try {
    fillPolylineHandleIndex(stagedVertices, stagedByHandle, handleOf,
        [&less](const HandleIndex &lhs, const HandleIndex &rhs) {
          return less(lhs.first, rhs.first);
        });
    selected.resize(count, 0u);
    ordered.reserve(count);
  } catch (...) {
    return false;
  }

  std::size_t actualScratchBytes = additionalScratchBytes;
  const auto chargeCapacity = [&actualScratchBytes,
                               maxScratchBytes](std::size_t capacity,
                                                std::size_t elementBytes) {
    if (elementBytes != 0u &&
        capacity > (maxScratchBytes - actualScratchBytes) / elementBytes) {
      return false;
    }
    actualScratchBytes += capacity * elementBytes;
    return true;
  };
  if (!chargeCapacity(stagedByHandle.capacity(), sizeof(HandleIndex)) ||
      !chargeCapacity(selected.capacity(), sizeof(std::uint8_t)) ||
      !chargeCapacity(ordered.capacity(), sizeof(std::size_t))) {
    return false;
  }

  for (const std::uint32_t expected : declaredHandles) {
    std::size_t slot = 0u;
    if (!findPolylineDeclaredChildSlot(stagedByHandle, expected, slot, true, less)
        || selected[slot] != 0u)
      return false;
    selected[slot] = 1u;
    ordered.push_back(slot);
  }
  orderedIndices.swap(ordered);
  return true;
}

} // namespace dwgReaderDetail

#endif
