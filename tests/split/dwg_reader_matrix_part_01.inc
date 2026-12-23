#line 1841 "tests/dwg_reader_matrix_tests.cpp"
namespace {
void verifyPolylineVertexOrderingAndClaims(TestContext& t,
                                             std::size_t childLimit) {
    struct StagedVertexProbe {
        std::uint32_t handle;
    };
    struct CountingHandleLess {
        std::size_t* comparisons;
        bool operator()(std::uint32_t lhs, std::uint32_t rhs) const noexcept {
            ++*comparisons;
            return lhs < rhs;
        }
    };
    std::vector<std::uint32_t> declaredHandles;
    std::vector<StagedVertexProbe> stagedVertices;
    declaredHandles.reserve(childLimit);
    stagedVertices.reserve(childLimit);
    for (std::size_t index = 0; index < childLimit; ++index) {
        declaredHandles.push_back(static_cast<std::uint32_t>(
            (index * 197u) % childLimit + 1u));
        stagedVertices.push_back(
            {static_cast<std::uint32_t>(index + 1u)});
    }
    std::vector<std::size_t> orderedIndices;
    std::size_t handleComparisons = 0u;
    const bool orderBuilt = dwgReaderDetail::buildPolylineVertexOrder(
        declaredHandles, stagedVertices,
        [](const StagedVertexProbe& vertex) { return vertex.handle; },
        CountingHandleLess{&handleComparisons}, orderedIndices, 0u,
        dwgSafety::MaxPolylinePreparationScratchBytes);
    bool sourceOrderPreserved = orderBuilt &&
        orderedIndices.size() == declaredHandles.size();
    for (std::size_t index = 0;
         sourceOrderPreserved && index < declaredHandles.size(); ++index) {
        sourceOrderPreserved =
            stagedVertices[orderedIndices[index]].handle == declaredHandles[index];
    }
    t.expect(sourceOrderPreserved &&
                 handleComparisons < childLimit * 32u,
             "POLYLINE sorted child index preserves declared order within a bounded comparison envelope");

    std::vector<std::uint32_t> duplicateDeclarations = declaredHandles;
    duplicateDeclarations[1] = duplicateDeclarations[0];
    std::vector<std::size_t> retainedOrder{17u};
    const bool duplicateRefused = !dwgReaderDetail::buildPolylineVertexOrder(
        duplicateDeclarations, stagedVertices,
        [](const StagedVertexProbe& vertex) { return vertex.handle; },
        CountingHandleLess{&handleComparisons}, retainedOrder, 0u,
        dwgSafety::MaxPolylinePreparationScratchBytes);
    t.expect(duplicateRefused && retainedOrder == std::vector<std::size_t>{17u},
             "POLYLINE sorted child index rejects duplicate declarations without replacing prior output");

    std::vector<std::uint32_t> missingDeclarations = declaredHandles;
    missingDeclarations[0] = static_cast<std::uint32_t>(childLimit + 1u);
    const bool missingChildRefused = !dwgReaderDetail::buildPolylineVertexOrder(
        missingDeclarations, stagedVertices,
        [](const StagedVertexProbe& vertex) { return vertex.handle; },
        CountingHandleLess{&handleComparisons}, retainedOrder, 0u,
        dwgSafety::MaxPolylinePreparationScratchBytes);
    t.expect(missingChildRefused &&
                 retainedOrder == std::vector<std::size_t>{17u},
             "POLYLINE sorted child index rejects a missing handle without replacing prior output");

    const bool scratchLimitRefused =
        !dwgReaderDetail::buildPolylineVertexOrder(
            declaredHandles, stagedVertices,
            [](const StagedVertexProbe& vertex) { return vertex.handle; },
            CountingHandleLess{&handleComparisons}, retainedOrder, 0u, 1u);
    t.expect(scratchLimitRefused &&
                 retainedOrder == std::vector<std::size_t>{17u},
             "POLYLINE child index refuses an undersized scratch budget atomically");

    std::vector<std::pair<std::uint32_t, std::size_t>> declaredIndex;
    std::vector<std::uint8_t> stagedSlots;
    const bool membershipIndexBuilt = dwgReaderDetail::buildPolylineDeclaredIndex(
        declaredHandles, declaredIndex, stagedSlots,
        dwgSafety::MaxPolylineStagingBytes);
    std::size_t membershipComparisons = 0u;
    bool slotsMatchSource = membershipIndexBuilt &&
        declaredIndex.size() == declaredHandles.size() &&
        stagedSlots.size() == declaredHandles.size();
    for (const std::uint32_t declared : declaredHandles) {
        std::size_t slot = 0u;
        const bool found = dwgReaderDetail::findPolylineDeclaredChildSlot(
            declaredIndex, declared, slot, true,
            CountingHandleLess{&membershipComparisons});
        slotsMatchSource = slotsMatchSource && found &&
            slot < declaredHandles.size() && declaredHandles[slot] == declared &&
            stagedSlots[slot] == 0u;
        if (found && slot < stagedSlots.size())
            stagedSlots[slot] = 1u;
    }
    t.expect(slotsMatchSource &&
                 membershipComparisons < childLimit * 16u &&
                 std::all_of(stagedSlots.cbegin(), stagedSlots.cend(),
                             [](std::uint8_t value) { return value == 1u; }),
             "POLYLINE declared-child membership lookup is logarithmic and tracks each source slot once");

    std::vector<std::pair<std::uint32_t, std::size_t>> duplicateIndex;
    std::vector<std::uint8_t> duplicateSlots;
    const bool duplicateIndexBuilt = dwgReaderDetail::buildPolylineDeclaredIndex(
        duplicateDeclarations, duplicateIndex, duplicateSlots,
        dwgSafety::MaxPolylineStagingBytes);
    std::size_t duplicateSlot = 99u;
    const bool duplicateIndexRejectsExactOnce =
        duplicateIndexBuilt && !dwgReaderDetail::findPolylineDeclaredChildSlot(
            duplicateIndex, duplicateDeclarations[0], duplicateSlot, true,
            CountingHandleLess{&membershipComparisons});
    t.expect(duplicateIndexRejectsExactOnce && duplicateSlot == 99u,
             "POLYLINE declared index preserves duplicate declarations for exact-once rejection");

    const bool declaredIndexBudgetRefused =
        !dwgReaderDetail::buildPolylineDeclaredIndex(
            declaredHandles, declaredIndex, stagedSlots, 1u);
    t.expect(declaredIndexBudgetRefused && declaredIndex.size() == childLimit &&
                 stagedSlots.size() == childLimit &&
                 dwgReaderDetail::fitsByteBudget(100u, 20u, 120u) &&
                 !dwgReaderDetail::fitsByteBudget(100u, 21u, 120u) &&
                 !dwgReaderDetail::fitsByteBudget(121u, 0u, 120u),
             "POLYLINE membership index enforces a byte ceiling without replacing retained output");

    std::size_t claimComparisons = 0u;
    dwgReaderDetail::PolylineDeclaredClaimIndex<CountingHandleLess> claims(
        CountingHandleLess{&claimComparisons});
    constexpr std::size_t competingParentCount = 4u;
    std::array<std::uint32_t, competingParentCount> parentHandles{
        10001u, 10002u, 10003u, 10004u};
    bool allClaimsAdded = true;
    for (const std::uint32_t parent : parentHandles) {
        std::size_t added = 0u;
        allClaimsAdded = claims.addParent(
                             parent, declaredIndex, 0u,
                             dwgSafety::MaxPolylineStagingBytes, added) &&
                         allClaimsAdded;
    }
    bool everyClaimHasAllOwners = allClaimsAdded && claims.bytes() != 0u;
    for (const std::uint32_t child : declaredHandles) {
        const auto* owners = claims.ownersFor(child);
        everyClaimHasAllOwners = everyClaimHasAllOwners && owners != nullptr &&
            owners->size() == competingParentCount;
        for (const std::uint32_t parent : parentHandles) {
            everyClaimHasAllOwners = everyClaimHasAllOwners &&
                claims.containsParent(parent, child);
        }
    }
    std::size_t releasedClaimBytes = 0u;
    const bool firstClaimRemoved = claims.removeParent(
        parentHandles.front(), declaredIndex, releasedClaimBytes);
    bool remainingClaimsRetained = firstClaimRemoved &&
        releasedClaimBytes != 0u && claims.ownersFor(declaredHandles[0]) != nullptr &&
        claims.ownersFor(declaredHandles[0])->size() == competingParentCount - 1u;
    for (std::size_t index = 1u; index < parentHandles.size(); ++index) {
        std::size_t released = 0u;
        remainingClaimsRetained = claims.removeParent(
                                      parentHandles[index], declaredIndex,
                                      released) && remainingClaimsRetained;
    }
    t.expect(everyClaimHasAllOwners && remainingClaimsRetained &&
                 claims.empty() && claims.bytes() == 0u &&
                 claims.validateAccounting() &&
                 claimComparisons < competingParentCount * childLimit * 80u,
             "POLYLINE reverse claims retain every competing parent with bounded ordered-index work and exact release");

    dwgReaderDetail::PolylineDeclaredClaimIndex<CountingHandleLess>
        underBudgetClaims(CountingHandleLess{&claimComparisons});
    std::size_t underBudgetAdded = 77u;
    const bool claimBudgetRefused = !underBudgetClaims.addParent(
        10001u, declaredIndex, 0u, 1u, underBudgetAdded);
    t.expect(claimBudgetRefused && underBudgetClaims.empty() &&
                 underBudgetClaims.bytes() == 0u && underBudgetAdded == 77u,
             "POLYLINE reverse-claim budget refusal leaves no partial owner index");

    dwgReaderDetail::PolylineDeclaredClaimIndex<> duplicateClaims;
    std::size_t duplicateClaimBytes = 0u;
    const bool duplicateClaimAdded = duplicateIndexBuilt &&
        duplicateClaims.addParent(10001u, duplicateIndex, 0u,
                                  dwgSafety::MaxPolylineStagingBytes,
                                  duplicateClaimBytes);
    const auto* duplicateOwners =
        duplicateClaims.ownersFor(duplicateDeclarations[0]);
    t.expect(duplicateClaimAdded && duplicateOwners != nullptr &&
                 duplicateOwners->size() == 1u &&
                 duplicateClaims.validateAccounting(),
             "POLYLINE reverse claims count one parent once despite duplicate declaration slots");

    // A failed addition must not remove an owner's earlier claim, including
    // when that collision appears after handles that were previously absent.
    dwgReaderDetail::PolylineDeclaredClaimIndex<> retainedClaims;
    std::size_t retainedCharge = 0u;
    const bool seededRetainedClaim = retainedClaims.addOwner(
        101u, 30u, 0u, dwgSafety::MaxPolylineStagingBytes, retainedCharge);
    const auto retainedBytes = retainedClaims.bytes();
    const std::vector<std::pair<std::uint32_t, std::size_t>> collidingIndex{
        {10u, 0u}, {20u, 1u}, {30u, 2u}};
    std::size_t refusedCharge = 77u;
    const bool collisionRefused = !retainedClaims.addParent(
        101u, collidingIndex, 0u, dwgSafety::MaxPolylineStagingBytes,
        refusedCharge);
    std::size_t retryCharge = 0u;
    const bool independentRetry = retainedClaims.addParent(
        102u, collidingIndex, 0u, dwgSafety::MaxPolylineStagingBytes,
        retryCharge);
    t.expect(seededRetainedClaim && collisionRefused && refusedCharge == 77u &&
                 retainedBytes == retainedCharge && independentRetry &&
                 retainedClaims.containsParent(101u, 30u) &&
                 !retainedClaims.containsParent(101u, 10u) &&
                 !retainedClaims.containsParent(101u, 20u) &&
                 retainedClaims.containsParent(102u, 10u) &&
                 retainedClaims.containsParent(102u, 20u) &&
                 retainedClaims.containsParent(102u, 30u) &&
                 retainedClaims.validateAccounting(),
             "POLYLINE reverse-claim collision preserves earlier ownership and permits an independent retry");

    std::size_t orphanComparisons = 0u;
    dwgReaderDetail::PolylineDeclaredClaimIndex<CountingHandleLess>
        orphanClaims(CountingHandleLess{&orphanComparisons});
    constexpr std::uint32_t orphanOwner = 20001u;
    constexpr std::uint32_t lateForeignParent = 20002u;
    std::size_t orphanCharge = 0u;
    const bool orphanClaimAdded = orphanClaims.addOwner(
        orphanOwner, declaredHandles.front(), 0u,
        dwgSafety::MaxPolylineStagingBytes, orphanCharge);
    const std::size_t beforeLateParentLookup = orphanComparisons;
    const bool lateForeignParentRejected =
        dwgReaderDetail::hasForeignPolylineOrphanOwner(
            lateForeignParent, declaredIndex, orphanClaims);
    const bool matchingLateParentAccepted =
        !dwgReaderDetail::hasForeignPolylineOrphanOwner(
            orphanOwner, declaredIndex, orphanClaims);
    const std::size_t lateParentLookupWork =
        orphanComparisons - beforeLateParentLookup;
    const std::size_t retainedOrphanClaimBytes = orphanClaims.bytes();
    std::size_t duplicateOrphanCharge = 91u;
    const bool duplicateOrphanOwnerRefused = !orphanClaims.addOwner(
        orphanOwner, declaredHandles.front(), 0u,
        dwgSafety::MaxPolylineStagingBytes, duplicateOrphanCharge);
    const bool duplicateOrphanPreserved =
        orphanClaims.bytes() == retainedOrphanClaimBytes;
    std::size_t releasedOrphanBytes = 0u;
    const bool orphanClaimReleased = orphanClaims.removeOwner(
        orphanOwner, declaredHandles.front(), releasedOrphanBytes);
    t.expect(orphanClaimAdded && orphanCharge != 0u &&
                 lateForeignParentRejected && matchingLateParentAccepted &&
                 lateParentLookupWork < childLimit * 16u &&
                 duplicateOrphanOwnerRefused &&
                 duplicateOrphanCharge == 91u &&
                 duplicateOrphanPreserved &&
                 orphanClaimReleased &&
                 releasedOrphanBytes == retainedOrphanClaimBytes &&
                 orphanClaims.empty() && orphanClaims.bytes() == 0u &&
                 orphanClaims.validateAccounting(),
             "late POLYLINE parents reject foreign staged orphans while preserving the matching owner and exact claim accounting");

    dwgReaderDetail::PolylineDeclaredClaimIndex<> underBudgetOrphans;
    std::size_t underBudgetOrphanCharge = 113u;
    const bool orphanClaimBudgetRefused = !underBudgetOrphans.addOwner(
        orphanOwner, declaredHandles.front(), 0u, 1u,
        underBudgetOrphanCharge);
    t.expect(orphanClaimBudgetRefused && underBudgetOrphans.empty() &&
                 underBudgetOrphans.bytes() == 0u &&
                 underBudgetOrphanCharge == 113u &&
                 underBudgetOrphans.validateAccounting(),
             "orphan ownership index budget refusal is atomic and retry-safe");
}

void testBoundedPolylineStagingGrowth(TestContext& t) {
    testMappedPolylineCrossBlockOwnership(t);
    testAc1015LegacyPolylineChainValidation(t);
    testAc1015LegacySharedPolylineWalk(t);
    testAc1015LegacySharedInsertWalk(t);
    testPolylineOwnershipPreflightIndex(t);
    testPolylineStagingAllocationRequestEstimates(t);
    constexpr std::size_t childLimit = 512u;
    PolylineStageTestReader baselineReader;
    const std::size_t initialBucketBytes =
        baselineReader.ownerMapBucketCount() * sizeof(void *);
    t.expect(baselineReader.stagingBytes() == initialBucketBytes &&
                 baselineReader.ownerMapBucketBytes() == initialBucketBytes &&
                 baselineReader.validateState(),
             "POLYLINE byte ledger includes both owner maps' initial bucket arrays");

    std::vector<std::uint32_t> vertices;
    std::size_t vectorGrowths = 0u;
    bool vectorReservationSucceeded = true;
    for (std::size_t index = 0; index < childLimit; ++index) {
        const std::size_t oldCapacity = vertices.capacity();
        if (!dwgReaderDetail::reserveVectorForOneMore(vertices, childLimit)) {
            vectorReservationSucceeded = false;
            break;
        }
        vectorGrowths += vertices.capacity() > oldCapacity ? 1u : 0u;
        vertices.push_back(static_cast<std::uint32_t>(index));
    }
    const std::size_t fullVectorCapacity = vertices.capacity();
    const bool vectorLimitRefused =
        !dwgReaderDetail::reserveVectorForOneMore(vertices, childLimit);
    t.expect(vectorReservationSucceeded && vertices.size() == childLimit
                 && vectorGrowths <= 10u && vectorLimitRefused
                 && vertices.capacity() == fullVectorCapacity,
             "POLYLINE orphan vector uses bounded geometric growth through 512 children");

    using TestMap = std::unordered_map<std::uint32_t, std::uint32_t>;
    TestMap owners;
    std::size_t mapGrowths = 0u;
    bool mapReservationSucceeded = true;
    for (std::size_t index = 0; index < childLimit; ++index) {
        const std::size_t oldBuckets = owners.bucket_count();
        if (!dwgReaderDetail::reserveUnorderedMapForOneMore(owners, childLimit)) {
            mapReservationSucceeded = false;
            break;
        }
        mapGrowths += owners.bucket_count() > oldBuckets ? 1u : 0u;
        const auto inserted = owners.emplace(static_cast<std::uint32_t>(index),
                                             static_cast<std::uint32_t>(index));
        mapReservationSucceeded = mapReservationSucceeded && inserted.second;
    }
    const std::size_t fullMapBuckets = owners.bucket_count();
    const bool mapLimitRefused =
        !dwgReaderDetail::reserveUnorderedMapForOneMore(owners, childLimit);
    t.expect(mapReservationSucceeded && owners.size() == childLimit
                 && mapGrowths <= 12u && mapLimitRefused
                 && owners.bucket_count() == fullMapBuckets,
             "POLYLINE pending-owner map grows geometrically and respects its count cap");

    TestMap budgetedOwners;
    budgetedOwners.reserve(1u);
    while (budgetedOwners.size() < childLimit) {
        const long double currentElementCapacity =
            static_cast<long double>(budgetedOwners.bucket_count()) *
            static_cast<long double>(budgetedOwners.max_load_factor());
        const std::size_t elementsToFill =
            currentElementCapacity >= static_cast<long double>(childLimit)
                ? childLimit
                : static_cast<std::size_t>(currentElementCapacity);
        if (budgetedOwners.size() >= elementsToFill)
            break;
        const auto next = static_cast<std::uint32_t>(budgetedOwners.size());
        budgetedOwners.emplace(next, next);
    }
    const std::size_t bucketsBeforeBudgetRefusal =
        budgetedOwners.bucket_count();
    std::size_t plannedTarget = 0u;
    std::size_t upperRetainedBucketBytes = 0u;
    std::size_t upperTransientBucketBytes = 0u;
    const bool growthEnvelopeKnown =
        dwgReaderDetail::planUnorderedMapForOneMore(
            budgetedOwners, childLimit, plannedTarget) &&
        plannedTarget != 0u &&
        dwgReaderDetail::unorderedMapBucketGrowthUpperBound(
            budgetedOwners, plannedTarget, upperRetainedBucketBytes,
            upperTransientBucketBytes);
    std::size_t refusedBucketBytes = 99u;
    const bool bucketBudgetRefused =
        !dwgReaderDetail::reserveUnorderedMapForOneMoreWithinBudget(
            budgetedOwners, childLimit, 0u, 0u, refusedBucketBytes);
    std::size_t refusedPeakBucketBytes = 99u;
    const bool transientPeakBudgetRefused = growthEnvelopeKnown &&
        upperTransientBucketBytes > 0u &&
        !dwgReaderDetail::reserveUnorderedMapForOneMoreWithinBudget(
            budgetedOwners, childLimit,
            dwgSafety::MaxPolylineStagingBytes,
            upperTransientBucketBytes - 1u, refusedPeakBucketBytes);
    const bool refusalPreservedBuckets =
        budgetedOwners.bucket_count() == bucketsBeforeBudgetRefusal;
    std::size_t addedBucketBytes = 0u;
    const bool budgetedReservationSucceeded =
        dwgReaderDetail::reserveUnorderedMapForOneMoreWithinBudget(
            budgetedOwners, childLimit,
            dwgSafety::MaxPolylineStagingBytes,
            upperTransientBucketBytes, addedBucketBytes);
    const std::size_t bucketsAfterBudgetedReservation =
        budgetedOwners.bucket_count();
    const bool bucketBytesMatchGrowth =
        bucketsAfterBudgetedReservation >= bucketsBeforeBudgetRefusal &&
        addedBucketBytes ==
            (bucketsAfterBudgetedReservation - bucketsBeforeBudgetRefusal) *
                sizeof(void *);
    const bool transientPeakCoversReplacementArray =
        bucketsAfterBudgetedReservation <=
            upperTransientBucketBytes / sizeof(void *) &&
        upperRetainedBucketBytes >= addedBucketBytes;
    const auto nextBudgetedOwner =
        static_cast<std::uint32_t>(budgetedOwners.size());
    const auto budgetedInsert =
        budgetedOwners.emplace(nextBudgetedOwner, nextBudgetedOwner);
    t.expect(growthEnvelopeKnown && bucketBudgetRefused &&
                 refusedBucketBytes == 0u && transientPeakBudgetRefused &&
                 refusedPeakBucketBytes == 0u && refusalPreservedBuckets &&
                 budgetedReservationSucceeded && addedBucketBytes != 0u &&
                 bucketBytesMatchGrowth && transientPeakCoversReplacementArray &&
                 addedBucketBytes <= dwgSafety::MaxPolylineStagingBytes &&
                 budgetedInsert.second,
             "POLYLINE owner-map admission budgets retained bucket delta and conservative old-plus-replacement rehash peak before reserve");

    std::vector<std::uint32_t, ThrowOnceAllocator<std::uint32_t>> failingVector;
    RangeAllocationFailure::failNext = true;
    const bool allocationFailureRejected =
        !dwgReaderDetail::reserveVectorForOneMore(failingVector, childLimit);
    RangeAllocationFailure::failNext = false;
    t.expect(allocationFailureRejected && failingVector.empty()
                 && failingVector.capacity() == 0u,
             "POLYLINE staging reservation failure leaves vector state unchanged");

    using FailingMap = std::unordered_map<
        std::uint32_t, std::uint32_t, std::hash<std::uint32_t>,
        std::equal_to<std::uint32_t>,
        ThrowOnceAllocator<std::pair<const std::uint32_t, std::uint32_t>>>;
    FailingMap failingOwners;
    std::uint32_t nextFailingOwner = 1u;
    std::size_t failingMapGrowthTarget = 0u;
    bool failingMapPrepared = true;
    while (failingMapPrepared) {
        if (!dwgReaderDetail::planUnorderedMapForOneMore(
                failingOwners, childLimit, failingMapGrowthTarget)) {
            failingMapPrepared = false;
            break;
        }
        if (failingMapGrowthTarget != 0u && !failingOwners.empty())
            break;
        failingMapPrepared =
            dwgReaderDetail::reserveUnorderedMapForOneMore(
                failingOwners, childLimit) &&
            failingOwners.emplace(nextFailingOwner, nextFailingOwner).second;
        ++nextFailingOwner;
    }
    const std::size_t failingMapSizeBefore = failingOwners.size();
    const std::size_t failingMapBucketsBefore = failingOwners.bucket_count();
    const bool growthWasRequired = failingMapPrepared
        && !failingOwners.empty() && failingMapGrowthTarget != 0u;
    RangeAllocationFailure::failNext = true;
    const bool mapAllocationFailureRejected = growthWasRequired
        && !dwgReaderDetail::reserveUnorderedMapForOneMore(failingOwners,
                                                           childLimit);
    bool mapStatePreserved = failingOwners.size() == failingMapSizeBefore
        && failingOwners.bucket_count() == failingMapBucketsBefore
        && failingOwners.find(nextFailingOwner) == failingOwners.end();
    for (std::uint32_t owner = 1u;
         owner < nextFailingOwner && mapStatePreserved; ++owner) {
        const auto found = failingOwners.find(owner);
        mapStatePreserved = found != failingOwners.end()
            && found->second == owner;
    }
    RangeAllocationFailure::failNext = false;
    const bool mapReservationRecovered = growthWasRequired
        && dwgReaderDetail::reserveUnorderedMapForOneMore(failingOwners,
                                                          childLimit)
        && failingOwners.emplace(nextFailingOwner, nextFailingOwner).second;
    t.expect(mapAllocationFailureRejected && mapStatePreserved
                 && failingOwners.size() == failingMapSizeBefore + 1u
                 && mapReservationRecovered,
             "POLYLINE owner-map reservation failure is rejected and same map can retry");

    verifyPolylineVertexOrderingAndClaims(t, childLimit);
}

void testResidualDwgEntitySweep(TestContext& t) {
    using Key = dwgReaderDetail::DwgResidualEntityKey;
    using SourceMap = std::unordered_map<std::uint32_t, objHandle>;
    constexpr std::size_t count = 512u;
    SourceMap objects;
    objects.reserve(count);
    for (std::size_t index = 0u; index < count; ++index) {
        const std::uint32_t handle =
            0x50000u + static_cast<std::uint32_t>((index * 197u) % count);
        const std::uint64_t ordinal =
            static_cast<std::uint64_t>((index * 73u) % count);
        const std::uint32_t location =
            static_cast<std::uint32_t>((index * 29u) % count);
        objects.emplace(handle, objHandle(0u, handle, location, ordinal));
    }

    std::vector<Key> ordered;
    std::size_t sortComparisons = 0u;
    const bool built = dwgReaderDetail::buildDwgResidualEntityOrder(
        objects, ordered, count, count * sizeof(Key), &sortComparisons);
    const bool sorted = built && ordered.size() == count &&
        std::is_sorted(ordered.cbegin(), ordered.cend(),
                       dwgReaderDetail::residualEntityKeyLess);
    t.expect(sorted && sortComparisons < count * 64u,
             "512 residual frame keys sort once within a bounded comparison envelope");

    SourceMap tiedObjects;
    tiedObjects.emplace(9u, objHandle(0u, 9u, 44u, 7u));
    tiedObjects.emplace(3u, objHandle(0u, 3u, 44u, 7u));
    tiedObjects.emplace(6u, objHandle(0u, 6u, 44u, 7u));
    std::vector<Key> tiedOrder;
    const bool tiedBuilt = dwgReaderDetail::buildDwgResidualEntityOrder(
        tiedObjects, tiedOrder, 3u, 3u * sizeof(Key));
    t.expect(tiedBuilt && tiedOrder.size() == 3u &&
                 tiedOrder[0].handle == 3u && tiedOrder[1].handle == 6u &&
                 tiedOrder[2].handle == 9u,
             "residual ordering breaks equal ordinal/location ties by handle");

    std::vector<Key> preserved{{99u, 88u, 77u}};
    const bool overCountRejected =
        !dwgReaderDetail::buildDwgResidualEntityOrder(
            objects, preserved, count - 1u, count * sizeof(Key)) &&
        preserved.size() == 1u && preserved[0].handle == 77u;
    const bool overBytesRejected =
        !dwgReaderDetail::buildDwgResidualEntityOrder(
            objects, preserved, count, count * sizeof(Key) - 1u) &&
        preserved.size() == 1u && preserved[0].handle == 77u;
    std::vector<Key> retainedCapacity;
    retainedCapacity.reserve(count);
    retainedCapacity.push_back({99u, 88u, 77u});
    const bool retainedCapacityRejected =
        !dwgReaderDetail::buildDwgResidualEntityOrder(
            objects, retainedCapacity, count, count * sizeof(Key)) &&
        retainedCapacity.size() == 1u &&
        retainedCapacity[0].handle == 77u;
    t.expect(overCountRejected && overBytesRejected &&
                 retainedCapacityRejected,
             "residual key admission rejects count, byte and simultaneous-capacity overflow atomically");

    using FailingKeyVector = std::vector<Key, ThrowOnceAllocator<Key>>;
    FailingKeyVector allocationPreserved;
    allocationPreserved.push_back({99u, 88u, 77u});
    RangeAllocationFailure::failNext = true;
    const bool allocationRejected =
        !dwgReaderDetail::buildDwgResidualEntityOrder(
            objects, allocationPreserved, count, 2u * count * sizeof(Key)) &&
        allocationPreserved.size() == 1u &&
        allocationPreserved[0].handle == 77u &&
        !RangeAllocationFailure::failNext;
    t.expect(allocationRejected,
             "residual key allocation failure preserves prior scratch and is retry-safe");

    const bool validRetry = dwgReaderDetail::canRetryResidualEntity(
        true, true, false, false, true, DRW_DwgFrameDisposition::Pending, 0u);
    const bool invalidRetry =
        !dwgReaderDetail::canRetryResidualEntity(
            false, true, false, false, true,
            DRW_DwgFrameDisposition::Pending, 0u) &&
        !dwgReaderDetail::canRetryResidualEntity(
            true, true, true, false, true,
            DRW_DwgFrameDisposition::Pending, 0u) &&
        !dwgReaderDetail::canRetryResidualEntity(
            true, true, false, true, true,
            DRW_DwgFrameDisposition::Pending, 0u) &&
        !dwgReaderDetail::canRetryResidualEntity(
            true, true, false, false, true,
            DRW_DwgFrameDisposition::Published, 1u);
    t.expect(validRetry && invalidRetry,
             "residual retry is limited to one soft unpublished frame restoration");

    class VertexSink final : public dx_iface {
    public:
        void addDwgFramePublication(
            const DRW_DwgFramePublication& value) override {
            handles.push_back(value.m_handle);
        }
        std::vector<std::uint32_t> handles;
    };
    constexpr std::uint32_t retryHandle = 0x62001u;
    PolylineStageTestReader retryReader;
    retryReader.setReaderVersionForTest(DRW::AC1015);
    std::vector<std::uint8_t> retrySource;
    DRW_Vertex retryVertex;
    retryVertex.handle = retryHandle;
    retryVertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex2D);
    const bool retryFrameEncoded = retryReader.addEncodedEntityFrame(
        retrySource, dwgType::VERTEX_2D, retryHandle,
        [&retryVertex](dwgBufferW* body, dwgBufferW* handles) {
            return DrwEntityEncodeTestAccess::encodeVertex(
                retryVertex, DRW::AC1015, body, handles);
        });
    const bool retryReady = retryFrameEncoded &&
        retryReader.setSourceOrdinal(retryHandle, 17u) &&
        retryReader.seedPendingCoverageForTest(retryHandle);
    retryReader.configureResidualRestoreForTest(retryHandle, 1u);
    VertexSink retrySink;
    const bool restoredRetrySucceeded = retryReady &&
        retryReader.runEntitySweep(retrySource, retrySink);
    const auto& retryCoverage = retryReader.coverageEntries();
    const bool retryPublishedOnce = retryCoverage.size() == 1u &&
        retryCoverage[0].m_disposition == DRW_DwgFrameDisposition::Published &&
        retryCoverage[0].m_publicationCount == 1u;
    t.expect(restoredRetrySucceeded &&
                 retryReader.residualReadAttemptsForTest() == 2u &&
                 retrySink.handles == std::vector<std::uint32_t>{retryHandle} &&
                 retryReader.ObjectMap.empty() && retryPublishedOnce,
             "AC1015 legacy VERTEX restoration receives exactly one same-key retry and one publication");

    PolylineStageTestReader repeatedRestoreReader;
    repeatedRestoreReader.setReaderVersionForTest(DRW::AC1015);
    std::vector<std::uint8_t> repeatedRestoreSource;
    DRW_Vertex repeatedRestoreVertex;
    repeatedRestoreVertex.handle = retryHandle;
    repeatedRestoreVertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex2D);
    const bool repeatedFrameEncoded =
        repeatedRestoreReader.addEncodedEntityFrame(
            repeatedRestoreSource, dwgType::VERTEX_2D, retryHandle,
            [&repeatedRestoreVertex](dwgBufferW* body,
                                     dwgBufferW* handles) {
                return DrwEntityEncodeTestAccess::encodeVertex(
                    repeatedRestoreVertex, DRW::AC1015, body, handles);
            });
    const bool repeatedRestoreReady = repeatedFrameEncoded &&
        repeatedRestoreReader.setSourceOrdinal(retryHandle, 17u) &&
        repeatedRestoreReader.seedPendingCoverageForTest(retryHandle);
    repeatedRestoreReader.configureResidualRestoreForTest(retryHandle, 2u);
    VertexSink repeatedRestoreSink;
    const bool repeatedRestoreAccepted = repeatedRestoreReady &&
        repeatedRestoreReader.runEntitySweep(repeatedRestoreSource,
                                             repeatedRestoreSink);
    const auto& repeatedCoverage = repeatedRestoreReader.coverageEntries();
    t.expect(!repeatedRestoreAccepted &&
                 repeatedRestoreReader.residualReadAttemptsForTest() == 2u &&
                 repeatedRestoreSink.handles.empty() &&
                 repeatedRestoreReader.ObjectMap.size() == 1u &&
                 repeatedCoverage.size() == 1u &&
                 repeatedCoverage[0].m_disposition ==
                     DRW_DwgFrameDisposition::Failed &&
                 repeatedCoverage[0].m_publicationCount == 0u,
             "a second restored legacy frame is rejected without publication or an unbounded retry");

    class LineSink final : public dx_iface {
    public:
        void addLine(const DRW_Line& value) override {
            handles.push_back(value.handle);
        }
        std::vector<std::uint32_t> handles;
    };
    constexpr std::size_t lineCount = 64u;
    PolylineStageTestReader reader;
    reader.setReaderVersionForTest(DRW::AC1021);
    std::vector<std::uint8_t> source;
    std::vector<Key> expected;
    bool framesEncoded = true;
    for (std::size_t index = 0u; index < lineCount; ++index) {
        const std::uint32_t handle =
            0x70000u + static_cast<std::uint32_t>((index * 29u) % lineCount);
        const std::uint64_t ordinal =
            static_cast<std::uint64_t>((index * 17u) % 16u);
        DRW_Line line;
        line.handle = handle;
        line.parentHandle = DRW::NoHandle;
        line.basePoint = DRW_Coord{static_cast<double>(index), 1.0, 0.0};
        line.secPoint = DRW_Coord{static_cast<double>(index + 1u), 2.0, 0.0};
        framesEncoded = framesEncoded && reader.addEncodedEntityFrame(
            source, dwgType::LINE, handle,
            [&line](dwgBufferW* body, dwgBufferW* handles) {
                return DrwEntityEncodeTestAccess::encodeLine(
                    line, DRW::AC1021, body, nullptr, handles);
            }) && reader.setSourceOrdinal(handle, ordinal);
        expected.push_back(
            {ordinal, static_cast<std::uint32_t>(index), handle});
    }
    std::sort(expected.begin(), expected.end(),
              dwgReaderDetail::residualEntityKeyLess);
    LineSink sink;
    const bool swept = framesEncoded && reader.runEntitySweep(source, sink);
    std::vector<std::uint32_t> expectedHandles;
    expectedHandles.reserve(expected.size());
    for (const auto& item : expected)
        expectedHandles.push_back(item.handle);
    if (!swept || sink.handles != expectedHandles || !reader.ObjectMap.empty()) {
        std::cerr << "residual sweep generated control: encoded=" << framesEncoded
                  << " swept=" << swept << " expected="
                  << expectedHandles.size() << " observed=" << sink.handles.size()
                  << " remaining=" << reader.ObjectMap.size()
                  << " parseFailures=" << reader.entityParseFailures() << '\n';
        for (std::size_t index = 0;
             index < std::min<std::size_t>(reader.entityFailures().size(), 4u);
             ++index) {
            const auto& failure = reader.entityFailures()[index];
            std::cerr << "failure handle=" << failure.handle
                      << " type=" << failure.type
                      << " phase=" << static_cast<unsigned>(failure.phase)
                      << '\n';
        }
    }
    t.expect(swept && sink.handles == expectedHandles &&
                 reader.ObjectMap.empty(),
             "generated AC1021 LINE sweep preserves exact sourceOrdinal/location transcript");
}

void testPolylineStageRollbackTranscript(TestContext& t) {
    constexpr std::uint32_t orphanOwner = 31001u;
    constexpr std::uint32_t foreignOwner = 31002u;
    constexpr std::uint32_t childHandle = 32001u;
    dx_iface interface;

    const auto makeParent = [](std::uint32_t owner, std::uint32_t child) {
        DRW_Polyline parent;
        parent.handle = owner;
        DrwEntityEncodeTestAccess::addPolylineHandle(parent, child);
        return parent;
    };
    const auto makeVertex = [](std::uint32_t owner, std::uint32_t child) {
        DRW_Vertex vertex;
        vertex.handle = child;
        vertex.parentHandle = owner;
        vertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex2D);
        return vertex;
    };

    PolylineStageTestReader reader;
    bool vertexFrameRemains = true;
    const bool orphanFrameInserted = reader.addFrame(childHandle);
    const auto orphanOutcome = reader.stageVertex(
        makeVertex(orphanOwner, childHandle), interface, vertexFrameRemains);
    const bool orphanStageValid = orphanFrameInserted &&
        orphanOutcome == PolylineStageTestReader::Outcome::StagedCompound &&
        !vertexFrameRemains && reader.hasOrphan(orphanOwner) &&
        reader.hasOrphanClaim(orphanOwner, childHandle) &&
        reader.stagingBytes() != 0u && reader.validateState();

    bool foreignParentFrameRemains = false;
    const bool foreignParentInserted = reader.addFrame(foreignOwner);
    const auto foreignOutcome = reader.stageParent(
        makeParent(foreignOwner, childHandle), interface,
        foreignParentFrameRemains);
    const bool foreignConflictRolledBack = foreignParentInserted &&
        foreignOutcome == PolylineStageTestReader::Outcome::Rejected &&
        foreignParentFrameRemains && !reader.hasPending(foreignOwner) &&
        reader.hasOrphan(orphanOwner) &&
        reader.hasOrphanClaim(orphanOwner, childHandle) &&
        reader.validateState();
    reader.ObjectMap.erase(foreignOwner);

    bool matchingParentFrameRemains = true;
    const bool matchingParentInserted = reader.addFrame(orphanOwner);
    const auto matchingOutcome = reader.stageParent(
        makeParent(orphanOwner, childHandle), interface,
        matchingParentFrameRemains);
    const bool matchingOrphanAdopted = matchingParentInserted &&
        matchingOutcome == PolylineStageTestReader::Outcome::StagedCompound &&
        !matchingParentFrameRemains && !reader.hasOrphan(orphanOwner) &&
        !reader.hasOrphanClaim(orphanOwner, childHandle) &&
        reader.hasPending(orphanOwner) &&
        reader.pendingVertexCount(orphanOwner) == 1u &&
        reader.validateState();
    reader.terminalize(orphanOwner);
    const bool terminalizedCleanly = reader.stagedStateIsEmpty() &&
        reader.validateState();
    t.expect(orphanStageValid && foreignConflictRolledBack &&
                 matchingOrphanAdopted && terminalizedCleanly,
             "POLYLINE orphan/late-parent/adoption/terminalization releases staged charges and retains only owner-map bucket estimates");

    const std::array<PolylineStageTestReader::StageFailure, 4> failurePoints{
        PolylineStageTestReader::StageFailure::BeforeParentStateReserve,
        PolylineStageTestReader::StageFailure::BeforeParentStateInsert,
        PolylineStageTestReader::StageFailure::BeforeFrameStaging,
        PolylineStageTestReader::StageFailure::BeforeOrphanAdoption};
    const std::array<std::uint32_t, 4> failureOwners{
        33001u, 33002u, 33003u, 33004u};
    const std::array<std::uint32_t, 4> failureChildren{
        34001u, 34002u, 34003u, 34004u};
    bool failuresRolledBack = true;
    bool retriesSucceeded = true;
    for (std::size_t index = 0u; index < failurePoints.size(); ++index) {
        PolylineStageTestReader failingReader;
        const std::uint32_t owner = failureOwners[index];
        const std::uint32_t child = failureChildren[index];
        bool childRemains = true;
        bool parentRemains = false;
        const bool childAdded = failingReader.addFrame(child);
        const auto childOutcome = failingReader.stageVertex(
            makeVertex(owner, child), interface, childRemains);
        failingReader.failStageAt(failurePoints[index]);
        const bool parentAdded = failingReader.addFrame(owner);
        const auto parentOutcome = failingReader.stageParent(
            makeParent(owner, child), interface, parentRemains);
        const bool shouldRestoreParent =
            failurePoints[index] !=
            PolylineStageTestReader::StageFailure::BeforeOrphanAdoption;
        const bool rolledBack = childAdded &&
            childOutcome == PolylineStageTestReader::Outcome::StagedCompound &&
            !childRemains && parentAdded &&
            parentOutcome == PolylineStageTestReader::Outcome::Rejected &&
            parentRemains == shouldRestoreParent &&
            failingReader.stagedStateIsEmpty() &&
            !failingReader.hasOrphanClaim(owner, child) &&
            failingReader.validateState();
        failuresRolledBack = failuresRolledBack && rolledBack;

        const std::uint32_t retryOwner = owner + 100u;
        const std::uint32_t retryChild = child + 100u;
        bool retryChildRemains = true;
        bool retryParentRemains = true;
        const bool retryChildAdded = failingReader.addFrame(retryChild);
        const auto retryChildOutcome = failingReader.stageVertex(
            makeVertex(retryOwner, retryChild), interface, retryChildRemains);
        const bool retryParentAdded = failingReader.addFrame(retryOwner);
        const auto retryParentOutcome = failingReader.stageParent(
            makeParent(retryOwner, retryChild), interface,
            retryParentRemains);
        const bool retryStaged = retryChildAdded &&
            retryChildOutcome == PolylineStageTestReader::Outcome::StagedCompound &&
            !retryChildRemains && retryParentAdded &&
            retryParentOutcome == PolylineStageTestReader::Outcome::StagedCompound &&
            !retryParentRemains && failingReader.hasPending(retryOwner) &&
            failingReader.pendingVertexCount(retryOwner) == 1u &&
            failingReader.validateState();
        failingReader.terminalize(retryOwner);
        retriesSucceeded = retriesSucceeded && retryStaged &&
            failingReader.stagedStateIsEmpty() && failingReader.validateState();
    }
    t.expect(failuresRolledBack && retriesSucceeded,
             "POLYLINE stage failure injection releases every claim/lease and the same reader retries after all four adoption boundaries");

    constexpr std::size_t ownerCount = 512u;
    PolylineStageTestReader pendingGrowthReader;
    bool pendingOwnersStaged = true;
    for (std::size_t index = 0u; index < ownerCount; ++index) {
        const std::uint32_t owner =
            40000u + static_cast<std::uint32_t>(index);
        const std::uint32_t child =
            50000u + static_cast<std::uint32_t>(index);
        bool frameRemains = true;
        const bool frameAdded = pendingGrowthReader.addFrame(owner);
        const auto outcome = pendingGrowthReader.stageParent(
            makeParent(owner, child), interface, frameRemains);
        pendingOwnersStaged = pendingOwnersStaged && frameAdded &&
            outcome == PolylineStageTestReader::Outcome::StagedCompound &&
            !frameRemains && pendingGrowthReader.hasPending(owner);
    }
    const std::size_t pendingBucketCharge =
        pendingGrowthReader.ownerMapBucketBytes();
    const bool pendingBucketsCharged = pendingOwnersStaged &&
        pendingBucketCharge != 0u &&
        pendingGrowthReader.stagingBytes() >= pendingBucketCharge &&
        pendingGrowthReader.validateState();
    bool pendingOwnersTerminalized = true;
    for (std::size_t index = 0u; index < ownerCount; ++index) {
        pendingGrowthReader.terminalize(
            40000u + static_cast<std::uint32_t>(index));
        pendingOwnersTerminalized = pendingOwnersTerminalized &&
            !pendingGrowthReader.hasPending(
                40000u + static_cast<std::uint32_t>(index));
    }
    const bool pendingBucketsRetainedAndCharged =
        pendingOwnersTerminalized && pendingGrowthReader.stagedStateIsEmpty() &&
        pendingGrowthReader.stagingBytes() == pendingBucketCharge &&
        pendingGrowthReader.validateState();
    const std::uint32_t reusedPendingOwner = 59001u;
    const std::uint32_t reusedPendingChild = 69001u;
    bool reusedPendingFrameRemains = true;
    const bool reusedPendingFrameAdded =
        pendingGrowthReader.addFrame(reusedPendingOwner);
    const auto reusedPendingOutcome = pendingGrowthReader.stageParent(
        makeParent(reusedPendingOwner, reusedPendingChild), interface,
        reusedPendingFrameRemains);
    const bool pendingReaderReused = reusedPendingFrameAdded &&
        reusedPendingOutcome ==
            PolylineStageTestReader::Outcome::StagedCompound &&
        !reusedPendingFrameRemains && pendingGrowthReader.validateState();
    pendingGrowthReader.terminalize(reusedPendingOwner);
    const bool pendingReaderReuseReleased = pendingReaderReused &&
        pendingGrowthReader.stagedStateIsEmpty() &&
        pendingGrowthReader.stagingBytes() == pendingBucketCharge &&
        pendingGrowthReader.validateState();

    PolylineStageTestReader orphanGrowthReader;
    bool orphanOwnersStaged = true;
    for (std::size_t index = 0u; index < ownerCount; ++index) {
        const std::uint32_t owner =
            70000u + static_cast<std::uint32_t>(index);
        const std::uint32_t child =
            90000u + static_cast<std::uint32_t>(index);
        bool frameRemains = true;
        const bool frameAdded = orphanGrowthReader.addFrame(child);
        const auto outcome = orphanGrowthReader.stageVertex(
            makeVertex(owner, child), interface, frameRemains);
        orphanOwnersStaged = orphanOwnersStaged && frameAdded &&
            outcome == PolylineStageTestReader::Outcome::StagedCompound &&
            !frameRemains && orphanGrowthReader.hasOrphan(owner);
    }
    const std::size_t orphanBucketCharge =
        orphanGrowthReader.ownerMapBucketBytes();
    const bool orphanBucketsCharged = orphanOwnersStaged &&
        orphanBucketCharge != 0u &&
        orphanGrowthReader.stagingBytes() >= orphanBucketCharge &&
        orphanGrowthReader.validateState();
    const bool orphanOwnersAbandoned = orphanGrowthReader.abandonState();
    const bool orphanBucketsRetainedAndCharged = orphanOwnersAbandoned &&
        orphanGrowthReader.stagedStateIsEmpty() &&
        orphanGrowthReader.stagingBytes() == orphanBucketCharge &&
        orphanGrowthReader.validateState();
    const std::uint32_t reusedOrphanOwner = 81001u;
    const std::uint32_t reusedOrphanChild = 91001u;
    bool reusedOrphanFrameRemains = true;
    const bool reusedOrphanFrameAdded =
        orphanGrowthReader.addFrame(reusedOrphanChild);
    const auto reusedOrphanOutcome = orphanGrowthReader.stageVertex(
        makeVertex(reusedOrphanOwner, reusedOrphanChild), interface,
        reusedOrphanFrameRemains);
    const bool orphanReaderReused = reusedOrphanFrameAdded &&
        reusedOrphanOutcome ==
            PolylineStageTestReader::Outcome::StagedCompound &&
        !reusedOrphanFrameRemains && orphanGrowthReader.validateState();
    const bool orphanReaderReabandoned = orphanGrowthReader.abandonState();
    const bool orphanReaderReuseReleased = orphanReaderReused &&
        orphanReaderReabandoned && orphanGrowthReader.stagedStateIsEmpty() &&
        orphanGrowthReader.stagingBytes() == orphanBucketCharge &&
        orphanGrowthReader.validateState();
    t.expect(pendingBucketsCharged,
             "POLYLINE pending owner-map buckets are charged while staged");
    t.expect(pendingBucketsRetainedAndCharged,
             "POLYLINE pending owner-map buckets stay charged after terminalization");
    t.expect(pendingReaderReuseReleased,
             "POLYLINE pending map reuse retains only its charged buckets");
    t.expect(orphanBucketsCharged,
             "POLYLINE orphan owner-map buckets are charged while staged");
    t.expect(orphanBucketsRetainedAndCharged,
             "POLYLINE orphan owner-map buckets stay charged after abandonment");
    t.expect(orphanReaderReuseReleased,
             "POLYLINE orphan map reuse retains only its charged buckets");
}

std::uint16_t polylineHandleMapTestCrc(const std::vector<std::uint8_t>& bytes,
                                      std::size_t start, std::size_t end) {
    // Independent bitwise projection of the ODA reflected CRC16 algorithm.
    std::uint16_t crc = 0xC0C1u;
    for (std::size_t index = start; index < end; ++index) {
        crc ^= bytes[index];
        for (unsigned int bit = 0; bit < 8u; ++bit) {
            crc = static_cast<std::uint16_t>(
                (crc >> 1u) ^ ((crc & 1u) != 0u ? 0xA001u : 0u));
        }
    }
    return crc;
}

void appendBigEndianShort(std::vector<std::uint8_t>& bytes,
                          std::uint16_t value) {
    bytes.push_back(static_cast<std::uint8_t>(value >> 8u));
    bytes.push_back(static_cast<std::uint8_t>(value));
}

std::vector<std::uint8_t> makePolylineHandleMapVector(
    const std::array<std::uint32_t, 4>& handles,
    const std::array<std::uint32_t, 4>& offsets) {
    dwgBufferW entries;
    std::uint32_t previousHandle = 0u;
    std::uint32_t previousOffset = 0u;
    for (std::size_t index = 0u; index < handles.size(); ++index) {
        const bool wroteHandle =
            entries.putUModularChar(handles[index] - previousHandle);
        const bool wroteOffset = entries.putModularChar(
            static_cast<std::int64_t>(offsets[index]) - previousOffset);
        if (!wroteHandle || !wroteOffset || !entries.isGood())
            return {};
        previousHandle = handles[index];
        previousOffset = offsets[index];
    }

    const auto& entryBytes = entries.data();
    const std::size_t groupSize = entryBytes.size() + 2u;
    if (groupSize > (std::numeric_limits<std::uint16_t>::max)())
        return {};

    std::vector<std::uint8_t> bytes;
    bytes.reserve(groupSize + 6u);
    appendBigEndianShort(bytes, static_cast<std::uint16_t>(groupSize));
    bytes.insert(bytes.end(), entryBytes.begin(), entryBytes.end());
    appendBigEndianShort(bytes, polylineHandleMapTestCrc(bytes, 0u,
                                                          bytes.size()));

    const std::size_t terminatorStart = bytes.size();
    appendBigEndianShort(bytes, 2u);
    appendBigEndianShort(
        bytes, polylineHandleMapTestCrc(bytes, terminatorStart, bytes.size()));
    return bytes;
}

void testLocatedPolylineCallbackPublication(TestContext& t) {
    constexpr std::uint32_t parentHandle = 10101u;
    constexpr std::uint32_t firstChildHandle = 10201u;
    constexpr std::uint32_t secondChildHandle = 10202u;
    constexpr std::uint32_t sequenceHandle = 10301u;
    constexpr std::array<std::uint32_t, 4> handles{
        parentHandle, firstChildHandle, secondChildHandle, sequenceHandle};
    constexpr std::array<std::uint32_t, 4> offsets{
        0x100u, 0x180u, 0x1C0u, 0x240u};
    constexpr std::array<std::uint64_t, 4> ordinals{0u, 1u, 2u, 3u};

    PolylineStageTestReader reader;
    PolylinePublicationSink sink;
    std::vector<std::uint8_t> handleMap =
        makePolylineHandleMapVector(handles, offsets);
    const bool handleMapRead = !handleMap.empty()
        && reader.readHandleMapSection(handleMap);
    bool sourceMapExact = handleMapRead
        && reader.ObjectMap.size() == handles.size()
        && reader.coverageEntries().size() == handles.size();
    for (std::size_t index = 0u; index < handles.size(); ++index) {
        const auto mapped = reader.ObjectMap.find(handles[index]);
        sourceMapExact = sourceMapExact
            && mapped != reader.ObjectMap.end()
            && mapped->second.handle == handles[index]
            && mapped->second.loc == offsets[index]
            && mapped->second.sourceOrdinal == ordinals[index]
            && mapped->second.sourceOffsetSpace
                == DRW_DwgFrameOffsetSpace::DecodedBuffer;
        if (index < reader.coverageEntries().size()) {
            const auto& ledger = reader.coverageEntries()[index];
            sourceMapExact = sourceMapExact
                && ledger.m_handle == handles[index]
                && ledger.m_sourceOffset == offsets[index]
                && ledger.m_sourceMapOrdinal == ordinals[index]
                && ledger.m_sourceOffsetSpace
                    == DRW_DwgFrameOffsetSpace::DecodedBuffer;
        }
    }

    DRW_Vertex firstChild;
    firstChild.handle = firstChildHandle;
    firstChild.parentHandle = parentHandle;
    firstChild.basePoint.x = 1.0;
    firstChild.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex2D);
    DRW_Vertex secondChild;
    secondChild.handle = secondChildHandle;
    secondChild.parentHandle = parentHandle;
    secondChild.basePoint.x = 2.0;
    secondChild.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex2D);
    DRW_Polyline parent;
    parent.handle = parentHandle;
    parent.setDwgSeqEndHandle(sequenceHandle);
    DrwEntityEncodeTestAccess::addPolylineHandle(parent, firstChildHandle);
    DrwEntityEncodeTestAccess::addPolylineHandle(parent, secondChildHandle);

    bool secondChildRemains = true;
    const auto secondChildOutcome = reader.stageVertex(
        secondChild, sink, secondChildRemains);
    const bool noEarlyCallbackAfterSecondChild =
        secondChildOutcome == PolylineStageTestReader::Outcome::StagedCompound
        && !secondChildRemains && sink.polylines.empty()
        && sink.framePublications.empty();

    bool firstChildRemains = true;
    const auto firstChildOutcome = reader.stageVertex(
        firstChild, sink, firstChildRemains);
    const bool noEarlyCallbackAfterFirstChild =
        firstChildOutcome == PolylineStageTestReader::Outcome::StagedCompound
        && !firstChildRemains && sink.polylines.empty()
        && sink.framePublications.empty();

    bool parentRemains = true;
    const auto parentOutcome = reader.stageParent(parent, sink, parentRemains);
    const bool parentWaitsForSeqEnd =
        parentOutcome == PolylineStageTestReader::Outcome::StagedCompound
        && !parentRemains && reader.hasPending(parentHandle)
        && sink.polylines.empty() && sink.framePublications.empty();

    bool sequenceRemains = true;
    const auto sequenceOutcome = reader.stageSequenceEnd(
        sequenceHandle, parentHandle, sink, sequenceRemains);
    const bool committed =
        sequenceOutcome == PolylineStageTestReader::Outcome::CommittedCompound
        && !sequenceRemains && !reader.hasPending(parentHandle)
        && reader.stagedStateIsEmpty() && reader.validateState()
        && !reader.coverageIntegrityViolation()
        && sink.polylines.size() == 1u
        && sink.framePublications.size() == handles.size();

    bool orderedVertices = committed
        && sink.polylines.front().vertlist.size() == 2u;
    if (orderedVertices) {
        orderedVertices = sink.polylines.front().vertlist[0] != nullptr
            && sink.polylines.front().vertlist[1] != nullptr
            && sink.polylines.front().vertlist[0]->handle == firstChildHandle
            && sink.polylines.front().vertlist[1]->handle == secondChildHandle;
    }

    bool sourceReceiptsExact = committed;
    bool frameLedgerPublishedExactlyOnce =
        reader.coverageEntries().size() == handles.size();
    for (std::size_t index = 0u; index < handles.size(); ++index) {
        const auto receipt = std::find_if(
            sink.framePublications.begin(), sink.framePublications.end(),
            [handle = handles[index]](const DRW_DwgFramePublication& value) {
                return value.m_handle == handle;
            });
        sourceReceiptsExact = sourceReceiptsExact
            && receipt != sink.framePublications.end()
            && receipt->m_version == DRW::AC1021
            && receipt->m_sourceOffset == offsets[index]
            && receipt->m_sourceMapOrdinal == ordinals[index]
            && receipt->m_sourceOffsetSpace
                == DRW_DwgFrameOffsetSpace::DecodedBuffer
            && receipt->m_hasSourceLocation
            && receipt->m_isEntity;

        const auto ledgerEntry = std::find_if(
            reader.coverageEntries().begin(), reader.coverageEntries().end(),
            [handle = handles[index]](
                const DRW_DwgFrameCoverageEntry& value) {
                return value.m_handle == handle;
            });
        frameLedgerPublishedExactlyOnce = frameLedgerPublishedExactlyOnce
            && ledgerEntry != reader.coverageEntries().end()
            && ledgerEntry->m_sourceOffset == offsets[index]
            && ledgerEntry->m_sourceMapOrdinal == ordinals[index]
            && ledgerEntry->m_sourceOffsetSpace
                == DRW_DwgFrameOffsetSpace::DecodedBuffer
            && ledgerEntry->m_disposition ==
                DRW_DwgFrameDisposition::Published
            && ledgerEntry->m_publicationCount == 1u;
    }

    reader.finalizeCoverage(sink, true);
    const bool completeReport = sink.coverageReports.size() == 1u
        && sink.coverageReports.front().m_status
            == DRW_DwgFrameCoverageStatus::FinalizedComplete
        && sink.coverageReports.front().m_complete
        && sink.coverageReports.front().m_entries.size() == handles.size();
    t.expect(sourceMapExact && noEarlyCallbackAfterSecondChild
                 && noEarlyCallbackAfterFirstChild && parentWaitsForSeqEnd
                 && committed && orderedVertices && sourceReceiptsExact
                 && frameLedgerPublishedExactlyOnce && completeReport,
             "production HANDLES parsing seeds source-located POLYLINE/child/SEQEND leases which publish one ordered callback and exact frame-coverage receipts");
}

template <typename AddDeclaredHandles, typename HasDeclaredOrder>
bool verifyParentFirstInsertAttributeStaging(
    const std::vector<std::uint32_t>& declaredHandles,
    std::size_t attributeCount, std::uint32_t parentFirstHandle,
    std::uint32_t sequenceHandle, std::uint32_t lineSentinelHandle,
    const AddDeclaredHandles& addDeclaredHandles,
    const HasDeclaredOrder& hasDeclaredOrder) {
    PolylineStageTestReader parentFirstReader;
    PolylinePublicationSink parentFirstSink;
    DRW_Insert parentFirst;
    parentFirst.handle = parentFirstHandle;
    parentFirst.seqendH.ref = sequenceHandle;
    addDeclaredHandles(parentFirst, declaredHandles);
    bool parentFrameRemains = true;
    bool parentFirstValid = parentFirstReader.addFrame(parentFirstHandle) &&
        parentFirstReader.addFrame(sequenceHandle) &&
        parentFirstReader.addFrame(lineSentinelHandle) &&
        parentFirstReader.stageInsert(parentFirst, parentFirstSink,
                                      parentFrameRemains) ==
            PolylineStageTestReader::Outcome::StagedCompound &&
        !parentFrameRemains &&
        parentFirstReader.pendingAttributeCount(parentFirstHandle) == 0u;
    for (std::size_t offset = attributeCount; offset > 0u; --offset) {
        const std::uint32_t handle = declaredHandles[offset - 1u];
        bool frameRemains = true;
        parentFirstValid = parentFirstValid &&
            parentFirstReader.addFrame(handle) &&
            parentFirstReader.stageAttribute(handle, parentFirstHandle, handle,
                                             parentFirstSink, frameRemains) ==
                PolylineStageTestReader::Outcome::StagedCompound &&
            !frameRemains && parentFirstSink.inserts.empty();
    }
    parentFirstValid = parentFirstValid &&
        parentFirstReader.stagedAttributeIndexSize() == attributeCount &&
        parentFirstReader.pendingAttributeCount(parentFirstHandle) ==
            attributeCount &&
        parentFirstReader.validateState();
    bool sequenceFrameRemains = true;
    parentFirstValid = parentFirstValid &&
        parentFirstReader.stageSequenceEnd(sequenceHandle, parentFirstHandle,
                                           parentFirstSink,
                                           sequenceFrameRemains) ==
            PolylineStageTestReader::Outcome::CommittedCompound &&
        !sequenceFrameRemains && parentFirstSink.inserts.size() == 1u &&
        hasDeclaredOrder(parentFirstSink.inserts.front(), declaredHandles) &&
        parentFirstReader.stagedAttributeIndexSize() == 0u &&
        parentFirstReader.ObjectMap.find(lineSentinelHandle) !=
            parentFirstReader.ObjectMap.end() &&
        parentFirstReader.validateState();

    return parentFirstValid;
}

void testInsertAttributeStagingIndex(TestContext& t) {
    constexpr std::size_t attributeCount = 257u;
    constexpr std::uint32_t parentFirstHandle = 0x21000u;
    constexpr std::uint32_t sequenceHandle = 0x22000u;
    constexpr std::uint32_t lineSentinelHandle = 0x23000u;
    const auto makeHandles = [attributeCount] {
        std::vector<std::uint32_t> handles;
        handles.reserve(attributeCount);
        for (std::size_t index = 0u; index < attributeCount; ++index) {
            // A coprime stride produces a unique, deliberately nonmonotonic
            // declaration sequence while keeping handles deterministic.
            const std::size_t slot = (index * 73u) % attributeCount;
            handles.push_back(0x30000u +
                              static_cast<std::uint32_t>(slot * 3u + 1u));
        }
        return handles;
    };
    const std::vector<std::uint32_t> declaredHandles = makeHandles();
    const auto addDeclaredHandles = [](DRW_Insert &insert,
                                       const std::vector<std::uint32_t> &handles) {
        for (const std::uint32_t handle : handles) {
            dwgHandle reference;
            reference.ref = handle;
            insert.attribHandles.push_back(reference);
        }
    };
    const auto hasDeclaredOrder = [](const DRW_Insert &insert,
                                     const std::vector<std::uint32_t> &handles) {
        if (insert.attlist.size() != handles.size())
            return false;
        for (std::size_t index = 0u; index < handles.size(); ++index) {
            if (!insert.attlist[index] ||
                insert.attlist[index]->handle != handles[index]) {
                return false;
            }
        }
        return true;
    };

    const bool parentFirstValid = verifyParentFirstInsertAttributeStaging(
        declaredHandles, attributeCount, parentFirstHandle,
        sequenceHandle, lineSentinelHandle, addDeclaredHandles,
        hasDeclaredOrder);

    constexpr std::uint32_t childFirstHandle = 0x24000u;
    PolylineStageTestReader childFirstReader;
    PolylinePublicationSink childFirstSink;
    bool childFirstValid = true;
    for (std::size_t offset = 0u; offset < attributeCount; ++offset) {
        const std::size_t index = (offset * 97u) % attributeCount;
        const std::uint32_t handle = declaredHandles[index];
        bool frameRemains = true;
        childFirstValid = childFirstValid && childFirstReader.addFrame(handle) &&
            childFirstReader.stageAttribute(handle, childFirstHandle, handle,
                                            childFirstSink, frameRemains) ==
                PolylineStageTestReader::Outcome::StagedCompound &&
            !frameRemains;
    }
    childFirstValid = childFirstValid &&
        childFirstReader.hasOrphanAttributeOwner(childFirstHandle) &&
        childFirstReader.orphanAttributeCount(childFirstHandle) ==
            attributeCount &&
        childFirstReader.stagedAttributeIndexSize() == attributeCount &&
        childFirstReader.validateState();
    DRW_Insert childFirst;
    childFirst.handle = childFirstHandle;
    addDeclaredHandles(childFirst, declaredHandles);
    bool lateParentFrameRemains = true;
    childFirstValid = childFirstValid &&
        childFirstReader.addFrame(childFirstHandle) &&
        childFirstReader.stageInsert(childFirst, childFirstSink,
                                     lateParentFrameRemains) ==
            PolylineStageTestReader::Outcome::CommittedCompound &&
        !lateParentFrameRemains && childFirstSink.inserts.size() == 1u &&
        hasDeclaredOrder(childFirstSink.inserts.front(), declaredHandles) &&
        !childFirstReader.hasOrphanAttributeOwner(childFirstHandle) &&
        childFirstReader.stagedAttributeIndexSize() == 0u &&
        childFirstReader.validateState();

    // A following ATTRIB with a different owner and an untouched LINE frame
    // must remain isolated from the just-committed INSERT group.
    constexpr std::uint32_t followingOwner = 0x25000u;
    constexpr std::uint32_t followingAttribute = 0x25001u;
    constexpr std::uint32_t followingLine = 0x25002u;
    bool followingAttributeRemains = true;
    const bool followingSentinelsIsolated =
        childFirstReader.addFrame(followingAttribute) &&
        childFirstReader.addFrame(followingLine) &&
        childFirstReader.stageAttribute(followingAttribute, followingOwner,
                                        followingAttribute, childFirstSink,
                                        followingAttributeRemains) ==
            PolylineStageTestReader::Outcome::StagedCompound &&
        !followingAttributeRemains &&
        childFirstReader.hasOrphanAttributeOwner(followingOwner) &&
        childFirstReader.stagedAttributeIndexSize() == 1u &&
        childFirstSink.inserts.size() == 1u &&
        childFirstReader.ObjectMap.find(followingLine) !=
            childFirstReader.ObjectMap.end() &&
        childFirstReader.validateState();
    childFirstReader.terminalizeOrphanAttributes(followingOwner);
    const bool followingCleanup =
        followingSentinelsIsolated &&
        childFirstReader.stagedAttributeIndexSize() == 0u &&
        childFirstReader.validateState();

    PolylineStageTestReader malformedReader;
    PolylinePublicationSink malformedSink;
    constexpr std::uint32_t malformedOwner = 0x26000u;
    constexpr std::uint32_t duplicateHandle = 0x26001u;
    DRW_Insert duplicateDeclaration;
    duplicateDeclaration.handle = malformedOwner;
    addDeclaredHandles(duplicateDeclaration,
                       {duplicateHandle, duplicateHandle});
    bool malformedParentRemains = false;
    const bool duplicateDeclarationRejected =
        malformedReader.addFrame(malformedOwner) &&
        malformedReader.stageInsert(duplicateDeclaration, malformedSink,
                                    malformedParentRemains) ==
            PolylineStageTestReader::Outcome::Rejected &&
        malformedParentRemains &&
        !malformedReader.hasPendingInsert(malformedOwner) &&
        malformedReader.stagedAttributeIndexSize() == 0u &&
        malformedReader.validateState();

    constexpr std::uint32_t missingOwner = 0x27000u;
    constexpr std::uint32_t missingFirst = 0x27001u;
    constexpr std::uint32_t missingSecond = 0x27002u;
    DRW_Insert missingChild;
    missingChild.handle = missingOwner;
    addDeclaredHandles(missingChild, {missingFirst, missingSecond});
    bool missingParentRemains = true;
    bool missingFirstRemains = true;
    const bool missingChildWaits =
        malformedReader.addFrame(missingOwner) &&
        malformedReader.stageInsert(missingChild, malformedSink,
                                    missingParentRemains) ==
            PolylineStageTestReader::Outcome::StagedCompound &&
        !missingParentRemains && malformedReader.addFrame(missingFirst) &&
        malformedReader.stageAttribute(missingFirst, missingOwner, missingFirst,
                                       malformedSink, missingFirstRemains) ==
            PolylineStageTestReader::Outcome::StagedCompound &&
        !missingFirstRemains && malformedSink.inserts.empty() &&
        malformedReader.stagedAttributeIndexSize() == 1u &&
        malformedReader.validateState();
    malformedReader.terminalizeInsert(missingOwner);
    const bool missingChildReleasesIndex =
        missingChildWaits &&
        !malformedReader.hasPendingInsert(missingOwner) &&
        malformedReader.stagedAttributeIndexSize() == 0u &&
        malformedReader.validateState();

    constexpr std::uint32_t duplicateOwner = 0x28000u;
    constexpr std::uint32_t duplicateChild = 0x28001u;
    constexpr std::uint32_t duplicateFrame = 0x28002u;
    constexpr std::uint32_t duplicateMissing = 0x28003u;
    DRW_Insert duplicateChildParent;
    duplicateChildParent.handle = duplicateOwner;
    addDeclaredHandles(duplicateChildParent,
                       {duplicateChild, duplicateMissing});
    bool duplicateOwnerRemains = true;
    bool firstDuplicateRemains = true;
    bool secondDuplicateRemains = false;
    const bool duplicateOwnerSetup =
        malformedReader.addFrame(duplicateOwner) &&
        malformedReader.stageInsert(duplicateChildParent, malformedSink,
                                    duplicateOwnerRemains) ==
            PolylineStageTestReader::Outcome::StagedCompound &&
        !duplicateOwnerRemains;
    const bool firstDuplicateStaged = duplicateOwnerSetup &&
        malformedReader.addFrame(duplicateChild) &&
        malformedReader.stageAttribute(duplicateChild, duplicateOwner,
                                       duplicateChild, malformedSink,
                                       firstDuplicateRemains) ==
            PolylineStageTestReader::Outcome::StagedCompound &&
        !firstDuplicateRemains;
    const auto duplicateChildOutcome = malformedReader.addFrame(duplicateFrame)
        ? malformedReader.stageAttribute(duplicateFrame, duplicateOwner,
                                         duplicateChild, malformedSink,
                                         secondDuplicateRemains)
        : PolylineStageTestReader::Outcome::StagedCompound;
    const bool duplicateChildRejected = firstDuplicateStaged &&
        duplicateChildOutcome == PolylineStageTestReader::Outcome::Rejected &&
        secondDuplicateRemains &&
        !malformedReader.hasPendingInsert(duplicateOwner) &&
        malformedReader.stagedAttributeIndexSize() == 0u &&
        malformedReader.validateState();

    constexpr std::uint32_t wrongOwner = 0x29000u;
    constexpr std::uint32_t expectedOwner = 0x29100u;
    constexpr std::uint32_t wrongOwnerAttribute = 0x29001u;
    DRW_Insert wrongOwnerParent;
    wrongOwnerParent.handle = expectedOwner;
    addDeclaredHandles(wrongOwnerParent, {wrongOwnerAttribute});
    bool wrongAttributeRemains = true;
    bool expectedParentRemains = true;
    const bool wrongAttributeStaged =
        malformedReader.addFrame(wrongOwnerAttribute) &&
        malformedReader.stageAttribute(wrongOwnerAttribute, wrongOwner,
                                       wrongOwnerAttribute, malformedSink,
                                       wrongAttributeRemains) ==
            PolylineStageTestReader::Outcome::StagedCompound &&
        !wrongAttributeRemains;
    const bool expectedOwnerPending = wrongAttributeStaged &&
        malformedReader.addFrame(expectedOwner) &&
        malformedReader.stageInsert(wrongOwnerParent, malformedSink,
                                    expectedParentRemains) ==
            PolylineStageTestReader::Outcome::StagedCompound &&
        !expectedParentRemains;
    const bool wrongOwnerDoesNotAdopt = expectedOwnerPending &&
        malformedSink.inserts.empty() &&
        malformedReader.hasOrphanAttributeOwner(wrongOwner) &&
        malformedReader.pendingAttributeCount(expectedOwner) == 0u &&
        malformedReader.validateState();
    malformedReader.terminalizeInsert(expectedOwner);
    malformedReader.terminalizeOrphanAttributes(wrongOwner);
    const bool wrongOwnerCleaned =
        wrongOwnerDoesNotAdopt &&
        malformedReader.stagedAttributeIndexSize() == 0u &&
        malformedReader.validateState();

    t.expect(parentFirstValid,
             "generated parent-first INSERT/ATTRIB chain commits declared order after SEQEND and preserves the LINE sentinel");
    t.expect(childFirstValid,
             "generated child-first INSERT/ATTRIB chain adopts orphans and commits declared order");
    t.expect(followingCleanup,
             "following ATTRIB and LINE sentinels remain isolated after INSERT commit");
    t.expect(duplicateDeclarationRejected,
             "duplicate declared ATTRIB handles are rejected without staging");
    t.expect(missingChildReleasesIndex,
             "missing declared ATTRIB keeps the INSERT pending and terminalization releases its index entry");
    t.expect(duplicateChildRejected,
             "duplicate staged ATTRIB handles terminalize the owner without leaking index entries");
    t.expect(duplicateOwnerSetup && firstDuplicateStaged &&
                 duplicateChildOutcome ==
                     PolylineStageTestReader::Outcome::Rejected &&
                 secondDuplicateRemains,
             "duplicate-child negative reaches the duplicate rejection branch and restores the duplicate source frame");
    t.expect(duplicateOwnerSetup, "duplicate-child parent stages");
    t.expect(firstDuplicateStaged, "first duplicate-child frame stages");
    t.expect(duplicateChildOutcome ==
                 PolylineStageTestReader::Outcome::Rejected,
             "second duplicate-child frame is rejected");
    t.expect(secondDuplicateRemains,
             "rejected duplicate-child source frame is restored");
    t.expect(!malformedReader.hasPendingInsert(duplicateOwner) &&
                 malformedReader.stagedAttributeIndexSize() == 0u &&
                 malformedReader.validateState(),
             "duplicate-child owner/index state terminalizes cleanly");

    PolylineStageTestReader orphanDuplicateReader;
    PolylinePublicationSink orphanDuplicateSink;
    constexpr std::uint32_t orphanDuplicateOwner = 0x2B000u;
    constexpr std::uint32_t orphanDuplicateHandle = 0x2B001u;
    constexpr std::uint32_t orphanDuplicateFrame = 0x2B002u;
    bool orphanDuplicateFirstRemains = true;
    bool orphanDuplicateSecondRemains = false;
    const bool orphanDuplicateFirstStaged =
        orphanDuplicateReader.addFrame(orphanDuplicateHandle) &&
        orphanDuplicateReader.stageAttribute(
            orphanDuplicateHandle, orphanDuplicateOwner,
            orphanDuplicateHandle, orphanDuplicateSink,
            orphanDuplicateFirstRemains) ==
            PolylineStageTestReader::Outcome::StagedCompound &&
        !orphanDuplicateFirstRemains;
    const bool orphanDuplicateRejected = orphanDuplicateFirstStaged &&
        orphanDuplicateReader.addFrame(orphanDuplicateFrame) &&
        orphanDuplicateReader.stageAttribute(
            orphanDuplicateFrame, orphanDuplicateOwner,
            orphanDuplicateHandle, orphanDuplicateSink,
            orphanDuplicateSecondRemains) ==
            PolylineStageTestReader::Outcome::Rejected &&
        orphanDuplicateSecondRemains &&
        !orphanDuplicateReader.hasOrphanAttributeOwner(
            orphanDuplicateOwner) &&
        orphanDuplicateReader.stagedAttributeIndexSize() == 0u &&
        orphanDuplicateReader.validateState();
    t.expect(orphanDuplicateRejected,
             "duplicate child-first ATTRIB identity terminalizes and clears its orphan index");

    PolylineStageTestReader budgetReader;
    PolylinePublicationSink budgetSink;
    constexpr std::uint32_t budgetOwner = 0x2C000u;
    constexpr std::uint32_t budgetChild = 0x2C001u;
    DRW_Insert budgetInsert;
    budgetInsert.handle = budgetOwner;
    addDeclaredHandles(budgetInsert, {budgetChild});
    budgetReader.setExpectedAttributeBudgetForTest(
        dwgSafety::MaxDwgReadObjectCount);
    bool budgetParentRemains = false;
    const bool expectedIndexBudgetRefused =
        budgetReader.addFrame(budgetOwner) &&
        budgetReader.stageInsert(budgetInsert, budgetSink,
                                 budgetParentRemains) ==
            PolylineStageTestReader::Outcome::Rejected &&
        budgetParentRemains && !budgetReader.hasPendingInsert(budgetOwner) &&
        budgetReader.stagedAttributeIndexSize() == 0u;
    budgetReader.setExpectedAttributeBudgetForTest(0u);
    t.expect(expectedIndexBudgetRefused && budgetReader.validateState(),
             "aggregate expected-handle index budget refuses an over-limit owner before mutation and permits subsequent validation");
    t.expect(wrongOwnerCleaned,
             "wrong-owner ATTRIB is not adopted by the declared INSERT and cleanup releases indexes");
    t.expect(wrongAttributeStaged && expectedOwnerPending,
             "wrong-owner negative stages the independent orphan and leaves the declared parent pending");
    t.expect(wrongAttributeStaged, "wrong-owner ATTRIB stages as an orphan");
    t.expect(expectedOwnerPending,
             "declared owner remains pending without adopting wrong-owner ATTRIB");
    t.expect(wrongOwnerDoesNotAdopt,
             "wrong-owner state validates before explicit cleanup");
    t.expect(wrongOwnerCleaned,
             "wrong-owner and parent cleanup leave no staged index entries");

    for (const DRW::Version legacyVersion : {DRW::AC1012, DRW::AC1014, DRW::AC1015}) {
        PolylineStageTestReader noAttributeReader;
        noAttributeReader.setReaderVersionForTest(legacyVersion);
        PolylinePublicationSink noAttributeSink;
        DRW_Insert noAttributeInsert;
        noAttributeInsert.handle = 0x29000u;
        DrwEntityEncodeTestAccess::setImplicitLinks(noAttributeInsert);
        noAttributeReader.setLegacyNextForTest(0x29001u);
        bool frameRemains = true;
        const bool committed = noAttributeReader.addFrame(noAttributeInsert.handle)
            && noAttributeReader.stageInsert(noAttributeInsert, noAttributeSink, frameRemains)
                == PolylineStageTestReader::Outcome::CommittedCompound;
        t.expect(committed && !frameRemains && noAttributeSink.inserts.size() == 1u
                     && noAttributeReader.legacyNextForTest() == 0x29001u,
                 "R13/R14/R2000 INSERT with no SEQEND retains the parsed implicit next link");
    }

    constexpr std::uint32_t legacyOwner = 0x2A000u;
    constexpr std::uint32_t legacyMiddle = 0x2A001u;
    constexpr std::uint32_t legacyLast = 0x2A002u;
    constexpr std::uint32_t legacyFirst = 0x2A003u;
    PolylineStageTestReader legacyReader;
    legacyReader.setReaderVersionForTest(DRW::AC1015);
    PolylinePublicationSink legacySink;
    DRW_Insert legacyInsert;
    legacyInsert.handle = legacyOwner;
    addDeclaredHandles(legacyInsert, {legacyFirst, legacyLast});
    bool legacyParentRemains = true;
    bool legacyMiddleRemains = true;
    bool legacyLastRemains = true;
    bool legacyFirstRemains = true;
    const bool legacyParentStaged = legacyReader.addFrame(legacyOwner) &&
        legacyReader.stageInsert(legacyInsert, legacySink,
                                 legacyParentRemains) ==
            PolylineStageTestReader::Outcome::StagedCompound &&
        !legacyParentRemains;
    const bool legacyMiddleStaged = legacyParentStaged &&
        legacyReader.addFrame(legacyMiddle) &&
        legacyReader.stageAttribute(legacyMiddle, legacyOwner, legacyMiddle,
                                    legacySink, legacyMiddleRemains, legacyLast) ==
            PolylineStageTestReader::Outcome::StagedCompound &&
        !legacyMiddleRemains;
    const bool legacyLastStaged = legacyMiddleStaged &&
        legacyReader.addFrame(legacyLast) &&
        legacyReader.stageAttribute(legacyLast, legacyOwner, legacyLast,
                                    legacySink, legacyLastRemains) ==
            PolylineStageTestReader::Outcome::StagedCompound &&
        !legacyLastRemains && legacySink.inserts.empty();
    const bool legacyEndpointsCommit = legacyLastStaged &&
        legacyReader.addFrame(legacyFirst) &&
        legacyReader.stageAttribute(legacyFirst, legacyOwner, legacyFirst,
                                    legacySink, legacyFirstRemains, legacyMiddle) ==
            PolylineStageTestReader::Outcome::CommittedCompound &&
        !legacyFirstRemains && legacySink.inserts.size() == 1u &&
        legacySink.inserts.front().attlist.size() == 3u &&
        legacySink.inserts.front().attlist[0]->handle == legacyFirst &&
        legacySink.inserts.front().attlist[1]->handle == legacyMiddle &&
        legacySink.inserts.front().attlist[2]->handle == legacyLast &&
        legacyReader.stagedAttributeIndexSize() == 0u &&
        legacyReader.validateState();
    t.expect(legacyEndpointsCommit,
             "R13-R2000 INSERT first/last endpoint compatibility follows ATTRIB links instead of encounter order");

    PolylineStageTestReader cyclicReader;
    cyclicReader.setReaderVersionForTest(DRW::AC1015);
    PolylinePublicationSink cyclicSink;
    DRW_Insert cyclicInsert;
    cyclicInsert.handle = legacyOwner;
    addDeclaredHandles(cyclicInsert, {legacyFirst, legacyLast});
    bool ownerRemains = true, firstRemains = true, lastRemains = true;
    const bool cyclicRejected = cyclicReader.addFrame(legacyOwner) &&
        cyclicReader.stageInsert(cyclicInsert, cyclicSink, ownerRemains) ==
            PolylineStageTestReader::Outcome::StagedCompound &&
        cyclicReader.addFrame(legacyFirst) &&
        cyclicReader.stageAttribute(legacyFirst, legacyOwner, legacyFirst,
                                    cyclicSink, firstRemains, legacyFirst) ==
            PolylineStageTestReader::Outcome::StagedCompound &&
        cyclicReader.addFrame(legacyLast) &&
        cyclicReader.stageAttribute(legacyLast, legacyOwner, legacyLast,
                                    cyclicSink, lastRemains) ==
            PolylineStageTestReader::Outcome::Rejected &&
        cyclicSink.inserts.empty() && cyclicReader.validateState();
    t.expect(cyclicRejected, "cyclic legacy ATTRIB chain is not published");
}

void testExactUnknownSectionNames(TestContext& t) {
    const auto makeName = [](std::size_t index) {
        return std::string("Vendor.CommonPrefix.UnknownSection.")
            + std::to_string(index);
    };
    const auto compareWork = [&makeName](std::size_t count, int order) {
        std::size_t comparisons = 0;
        dwgSafety::ExactNameIndex<NameComparisonCounter> index(
            NameComparisonCounter{&comparisons});
        bool admitted = true;
        for (std::size_t i = 0; i < count; ++i) {
            std::size_t slot = i;
            if (order == 1)
                slot = count - i - 1;
            else if (order == 2)
                slot = (i * 197u) % count;
            admitted = admitted
                && dwgSafety::tryInsertExactName(index, makeName(slot))
                    == dwgSafety::ExactNameInsertResult::Inserted;
        }
        return std::make_pair(comparisons, admitted && index.size() == count);
    };
    for (int order = 0; order < 3; ++order) {
        const auto small = compareWork(128, order);
        const auto large = compareWork(512, order);
        t.expect(small.second && large.second
                     && small.first < 128u * 48u
                     && large.first < 512u * 48u
                     && large.first < small.first * 8u,
                 "128/512 exact unknown-name admission stays ordered-logarithmic with common prefixes");
    }

    dwgSafety::ExactNameIndex<> names;
    const std::string early = makeName(0);
    const std::string late = makeName(511);
    bool uniqueRows = true;
    for (std::size_t i = 0; i < 512; ++i) {
        uniqueRows = uniqueRows
            && dwgSafety::tryInsertExactName(names, makeName(i))
                == dwgSafety::ExactNameInsertResult::Inserted;
    }
    const auto duplicateEarly = dwgSafety::tryInsertExactName(names, early);
    const auto duplicateLate = dwgSafety::tryInsertExactName(names, late);
    dwgSafety::ExactNameIndex<> caseDistinct;
    const bool casesRemainDistinct = dwgSafety::tryInsertExactName(
            caseDistinct, "Vendor:Context")
            == dwgSafety::ExactNameInsertResult::Inserted
        && dwgSafety::tryInsertExactName(caseDistinct, "vendor:Context")
            == dwgSafety::ExactNameInsertResult::Inserted;
    t.expect(uniqueRows && duplicateEarly
                     == dwgSafety::ExactNameInsertResult::Duplicate
                 && duplicateLate == dwgSafety::ExactNameInsertResult::Duplicate
                 && casesRemainDistinct,
             "unknown-name admission rejects exact early/late duplicates but preserves case-distinct names");

    using FailingNameIndex = dwgSafety::ExactNameIndex<
        std::less<std::string>, ThrowOnceAllocator<std::string>>;
    FailingNameIndex recoverable;
    const bool firstInserted = dwgSafety::tryInsertExactName(
        recoverable, "Vendor:Stable")
        == dwgSafety::ExactNameInsertResult::Inserted;
    RangeAllocationFailure::failNext = true;
    const bool resourceReported = dwgSafety::tryInsertExactName(
        recoverable, "Vendor:Retry")
        == dwgSafety::ExactNameInsertResult::ResourceFailure;
    const bool retainedAfterFailure = recoverable.size() == 1;
    const bool retried = dwgSafety::tryInsertExactName(
        recoverable, "Vendor:Retry")
        == dwgSafety::ExactNameInsertResult::Inserted;
    t.expect(firstInserted && resourceReported && retainedAfterFailure
                 && retried && recoverable.size() == 2,
             "unknown-name index handles node-allocation failure without losing prior staged names");
}

bool readLe32(const std::vector<std::uint8_t>& bytes, std::size_t offset,
              std::uint32_t& value) {
    if (offset > bytes.size() || bytes.size() - offset < 4u)
        return false;
    value = static_cast<std::uint32_t>(bytes[offset])
        | (static_cast<std::uint32_t>(bytes[offset + 1u]) << 8u)
        | (static_cast<std::uint32_t>(bytes[offset + 2u]) << 16u)
        | (static_cast<std::uint32_t>(bytes[offset + 3u]) << 24u);
    return true;
}

bool writeLe32(std::vector<std::uint8_t>& bytes, std::size_t offset,
               std::uint32_t value) {
    if (offset > bytes.size() || bytes.size() - offset < 4u)
        return false;
    for (unsigned int i = 0; i < 4u; ++i)
        bytes[offset + i] = static_cast<std::uint8_t>(value >> (i * 8u));
    return true;
}

std::uint32_t r2004PageChecksumReference(std::uint32_t seed,
                                        const std::uint8_t* data,
                                        std::uint64_t size) {
    std::uint32_t sum1 = seed & 0xffffu;
    std::uint32_t sum2 = seed >> 16u;
    while (size != 0u) {
        const std::uint64_t chunk = std::min<std::uint64_t>(size, 0x15b0u);
        size -= chunk;
        for (std::uint64_t index = 0; index < chunk; ++index) {
            sum1 += data[index];
            sum2 += sum1;
        }
        data += chunk;
        sum1 %= 0xfff1u;
        sum2 %= 0xfff1u;
    }
    return (sum2 << 16u) | (sum1 & 0xffffu);
}

std::vector<std::uint8_t> makeR2004DataPageVector(
        std::uint64_t address, std::uint32_t sectionId,
        std::uint32_t startOffset,
        const std::array<std::uint8_t, 7>& literals) {
    constexpr std::uint32_t physicalPageSize = 64u;
    // Four initial literal bytes, a 57-byte distance-two back-reference,
    // and three literal bytes produce exactly one 64-byte output page.
    const std::array<std::uint8_t, 12> payload{{
        0x01u, literals[0], literals[1], literals[2], literals[3],
        0x20u, 0x18u, 0x07u, 0x00u,
        literals[4], literals[5], literals[6]}};
    std::array<std::uint8_t, 32> header{};
    const auto putHeaderLong = [&header](std::size_t offset,
                                         std::uint32_t value) {
        for (unsigned int index = 0; index < 4u; ++index)
            header[offset + index] = static_cast<std::uint8_t>(
                value >> (index * 8u));
    };
    putHeaderLong(0u, 0x4163043bu);
    putHeaderLong(4u, sectionId);
    putHeaderLong(8u, static_cast<std::uint32_t>(payload.size()));
    // Match the captured AC1024 profile: this word records physical extent.
    putHeaderLong(12u, physicalPageSize);
    putHeaderLong(16u, startOffset);
    const std::uint32_t dataChecksum = r2004PageChecksumReference(
        0u, payload.data(), payload.size());
    putHeaderLong(28u, dataChecksum);
    putHeaderLong(24u, r2004PageChecksumReference(
        dataChecksum, header.data(), header.size()));

    dwgCompressor::decrypt18Hdr(header.data(), header.size(), address);
    std::vector<std::uint8_t> page(physicalPageSize, 0xa5u);
    std::copy(header.begin(), header.end(), page.begin());
    std::copy(payload.begin(), payload.end(), page.begin() + 32u);
    return page;
}

std::array<std::uint8_t, 64> expectedR2004PageOutput(
        const std::array<std::uint8_t, 7>& literals) {
    std::array<std::uint8_t, 64> expected{};
    std::copy_n(literals.begin(), 4u, expected.begin());
    for (std::size_t index = 4u; index < 61u; ++index)
        expected[index] = expected[index - 2u];
    std::copy_n(literals.begin() + 4, 3u, expected.begin() + 61u);
    return expected;
}

std::vector<std::uint8_t> encodeR2004LiteralRun(
        const std::vector<std::uint8_t>& source) {
    if (source.empty() || source.size() > std::numeric_limits<std::uint32_t>::max())
        return {};
    const auto length = static_cast<std::uint32_t>(source.size());
    std::vector<std::uint8_t> compressed;
    if (length <= 18u) {
        compressed.push_back(static_cast<std::uint8_t>(length - 3u));
    } else {
        compressed.push_back(0);
        std::uint32_t remaining = length - 18u;
        while (remaining > 0xFFu) {
            compressed.push_back(0);
            remaining -= 0xFFu;
        }
        compressed.push_back(static_cast<std::uint8_t>(remaining));
    }
    compressed.insert(compressed.end(), source.begin(), source.end());
    return compressed;
}

std::vector<std::uint8_t> encodeR2004SystemPage(
        std::uint32_t pageType, const std::vector<std::uint8_t>& content) {
    const auto compressed = encodeR2004LiteralRun(content);
    if (compressed.empty()
        || content.size() > std::numeric_limits<std::uint32_t>::max()
        || compressed.size() > std::numeric_limits<std::uint32_t>::max())
        return {};
    std::vector<std::uint8_t> page(20u, 0);
    (void)writeLe32(page, 0, pageType);
    (void)writeLe32(page, 4, static_cast<std::uint32_t>(content.size()));
    (void)writeLe32(page, 8, static_cast<std::uint32_t>(compressed.size()));
    (void)writeLe32(page, 12, 2u);
    std::uint32_t checksum = dwgUtil::checksum18(0, page.data(), page.size());
    checksum = dwgUtil::checksum18(checksum, compressed.data(), compressed.size());
    (void)writeLe32(page, 16, checksum);
    page.insert(page.end(), compressed.begin(), compressed.end());
    return page;
}

bool decodeR2004SystemPage(const std::vector<std::uint8_t>& bytes,
                           std::uint64_t address, std::uint32_t expectedType,
                           std::vector<std::uint8_t>& content) {
    if (address > bytes.size() || bytes.size() - static_cast<std::size_t>(address) < 20u)
        return false;
    const auto offset = static_cast<std::size_t>(address);
    std::uint32_t pageType = 0, decompressedSize = 0, compressedSize = 0;
    if (!readLe32(bytes, offset, pageType)
        || !readLe32(bytes, offset + 4u, decompressedSize)
        || !readLe32(bytes, offset + 8u, compressedSize)
        || pageType != expectedType || decompressedSize == 0
        || decompressedSize > dwgSafety::MaxBufferSize
        || compressedSize == 0
        || compressedSize > bytes.size() - offset - 20u)
        return false;

    content.resize(decompressedSize);
    dwgCompressor decompressor;
    return decompressor.decompress18(bytes.data() + offset + 20u,
                                     content.data(), compressedSize,
                                     decompressedSize)
        && decompressor.decompressedBytes() == decompressedSize;
}

bool makeOverflowingR2004SectionPageMapOffset(
        std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < 0x100u)
        return false;

    std::array<std::uint8_t, 0x6c> variableHeader{};
    for (std::size_t index = 0; index < variableHeader.size(); ++index) {
        variableHeader[index] = static_cast<std::uint8_t>(
            bytes[0x80u + index]
            ^ static_cast<std::uint8_t>(DRW_magicNum18[index]));
    }
    const auto putLong = [&variableHeader](std::size_t offset,
                                           std::uint32_t value) {
        for (unsigned int byte = 0; byte < 4u; ++byte) {
            variableHeader[offset + byte] = static_cast<std::uint8_t>(
                value >> (byte * 8u));
        }
    };
    constexpr std::uint64_t overflowingOffset =
        std::numeric_limits<std::uint64_t>::max() - 0xFFu;
    for (unsigned int byte = 0; byte < 8u; ++byte) {
        variableHeader[0x54u + byte] = static_cast<std::uint8_t>(
            overflowingOffset >> (byte * 8u));
    }

    // The file-header CRC slot is zeroed while computing the checksum.
    std::fill(variableHeader.begin() + 0x68u, variableHeader.end(), 0u);
    const std::uint32_t headerCrc = dwgUtil::crc32(
        0u, variableHeader.data(), variableHeader.size());
    putLong(0x68u, headerCrc);
    for (std::size_t index = 0; index < variableHeader.size(); ++index) {
        bytes[0x80u + index] = static_cast<std::uint8_t>(
            variableHeader[index]
            ^ static_cast<std::uint8_t>(DRW_magicNum18[index]));
    }
    return true;
}

bool makeDuplicateUnknownR2004SectionMap(std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < 0x100u)
        return false;

    std::array<std::uint8_t, 0x6c> variableHeader{};
    for (std::size_t i = 0; i < variableHeader.size(); ++i)
        variableHeader[i] = bytes[0x80u + i]
            ^ static_cast<std::uint8_t>(DRW_magicNum18[i]);
    const auto headerValue32 = [&variableHeader](std::size_t offset) {
        return static_cast<std::uint32_t>(variableHeader[offset])
            | (static_cast<std::uint32_t>(variableHeader[offset + 1u]) << 8u)
            | (static_cast<std::uint32_t>(variableHeader[offset + 2u]) << 16u)
            | (static_cast<std::uint32_t>(variableHeader[offset + 3u]) << 24u);
    };
    const std::uint32_t sectionPageMapId = headerValue32(0x50u);
    const std::uint32_t dataSectionMapId = headerValue32(0x5cu);
    const std::uint64_t sectionPageMapOffset = headerValue32(0x54u)
        | (static_cast<std::uint64_t>(headerValue32(0x58u)) << 32u);
    if (sectionPageMapOffset > std::numeric_limits<std::uint64_t>::max() - 0x100u)
        return false;
    const std::uint64_t sectionPageMapAddress = sectionPageMapOffset + 0x100u;

    std::vector<std::uint8_t> sectionPageMapContent;
    if (!decodeR2004SystemPage(bytes, sectionPageMapAddress, 0x41630e3bu,
                               sectionPageMapContent)
        || sectionPageMapContent.size() % 8u != 0u)
        return false;

    std::uint64_t physicalAddress = 0x100u;
    std::uint64_t dataSectionMapAddress = 0;
    std::uint32_t dataSectionMapPageSize = 0;
    bool foundSectionPageMap = false;
    bool foundDataSectionMap = false;
    for (std::size_t offset = 0; offset < sectionPageMapContent.size(); offset += 8u) {
        std::uint32_t pageId = 0, pageSize = 0;
        if (!readLe32(sectionPageMapContent, offset, pageId)
            || !readLe32(sectionPageMapContent, offset + 4u, pageSize)
            || pageSize == 0
            || physicalAddress > std::numeric_limits<std::uint64_t>::max() - pageSize)
            return false;
        if (pageId == sectionPageMapId) {
            if (physicalAddress != sectionPageMapAddress)
                return false;
            foundSectionPageMap = true;
        }
        if (pageId == dataSectionMapId) {
            dataSectionMapAddress = physicalAddress;
            dataSectionMapPageSize = pageSize;
            foundDataSectionMap = true;
        }
        physicalAddress += pageSize;
    }
    if (!foundSectionPageMap || !foundDataSectionMap
        || dataSectionMapAddress > bytes.size()
        || dataSectionMapPageSize > bytes.size() - dataSectionMapAddress)
        return false;

    std::vector<std::uint8_t> dataSectionMapContent;
    if (!decodeR2004SystemPage(bytes, dataSectionMapAddress, 0x4163003bu,
                               dataSectionMapContent)
        || dataSectionMapContent.size() < 20u)
        return false;
    std::uint32_t descriptionCount = 0;
    if (!readLe32(dataSectionMapContent, 0, descriptionCount)
        || descriptionCount < 2u)
        return false;

    std::vector<std::size_t> nameOffsets;
    std::size_t offset = 20u;
    for (std::uint32_t i = 0; i < descriptionCount; ++i) {
        std::uint32_t pageCount = 0;
        if (offset > dataSectionMapContent.size()
            || dataSectionMapContent.size() - offset < 96u
            || !readLe32(dataSectionMapContent, offset + 8u, pageCount))
            return false;
        nameOffsets.push_back(offset + 32u);
        const std::uint64_t next = static_cast<std::uint64_t>(offset) + 96u
            + static_cast<std::uint64_t>(pageCount) * 16u;
        if (next > dataSectionMapContent.size())
            return false;
        offset = static_cast<std::size_t>(next);
    }
    if (nameOffsets.size() < 2u)
        return false;

    constexpr char duplicateName[] = "AcDb:CodexDuplicate";
    for (std::size_t i = 0; i < 2u; ++i) {
        const auto nameOffset = nameOffsets[i];
        std::fill(dataSectionMapContent.begin() + static_cast<std::ptrdiff_t>(nameOffset),
                  dataSectionMapContent.begin() + static_cast<std::ptrdiff_t>(nameOffset + 64u),
                  std::uint8_t{0});
        std::copy(duplicateName, duplicateName + sizeof(duplicateName) - 1u,
                  dataSectionMapContent.begin() + static_cast<std::ptrdiff_t>(nameOffset));
    }

    auto replacement = encodeR2004SystemPage(0x4163003bu, dataSectionMapContent);
    if (replacement.empty() || replacement.size() > dataSectionMapPageSize)
        return false;
    replacement.resize(dataSectionMapPageSize, 0);
    std::copy(replacement.begin(), replacement.end(),
              bytes.begin() + static_cast<std::ptrdiff_t>(dataSectionMapAddress));
    return true;
}

class SectionMapPublicationProbe final : public dwgReader18 {
public:
    SectionMapPublicationProbe(std::vector<std::uint8_t>& bytes, dwgRW* owner)
        : dwgReader18(std::make_unique<dwgBuffer>(bytes.data(), bytes.size()), owner) {
        version = DRW::AC1018;
        decoder.setVersion(version, false);
    }
    bool parse() { return readFileHeader(); }
    std::size_t knownSections() const { return sections.size(); }
    std::size_t unknownSections() const { return m_unknownSections.size(); }
    const std::vector<DwgIntegrityDiagnostic>& diagnostics() const {
        return m_integrityDiagnostics;
    }
};

class R2004SystemPageDecodeProbe final : public dwgReader18 {
public:
    explicit R2004SystemPageDecodeProbe(const std::vector<std::uint8_t>& bytes)
        : dwgReader18(std::make_unique<dwgBuffer>(bytes.data(), bytes.size()),
                      nullptr) {
        version = DRW::AC1018;
        decoder.setVersion(version, false);
    }

    bool decode(const std::vector<std::uint8_t>& bytes,
                std::uint64_t availableSize,
                std::vector<std::uint8_t>& decoded) {
        if (availableSize > bytes.size() || decoded.empty())
            return false;
        fileBuf = std::make_unique<dwgBuffer>(
            bytes.data(), availableSize, &decoder);
        if (!fileBuf->setPosition(8u))
            return false;
        return parseSysPage(decoded.data(),
                            static_cast<std::uint32_t>(decoded.size()),
                            DwgIntegrityPhase::PageMap, 1u, true, 0u, true);
    }

    const std::vector<DwgIntegrityDiagnostic>& diagnostics() const {
        return m_integrityDiagnostics;
    }
};

template<class Reader>
class AuxHeaderSectionProbe final : public Reader {
public:
    AuxHeaderSectionProbe(std::vector<std::uint8_t>& bytes,
                          DRW::Version version)
        : Reader(std::make_unique<dwgBuffer>(bytes.data(), bytes.size()),
                 nullptr) {
        this->version = version;
        this->decoder.setVersion(version, false);
    }

    bool decode(std::vector<std::uint8_t>& decoded) {
        if (!this->readFileHeader())
            return false;
        const auto section = this->sections.find(secEnum::AUXHEADER);
        if (section == this->sections.end())
            return false;
        std::unique_ptr<std::uint8_t[]> data;
        std::uint64_t size = 0;
        if (!this->parseDataPage(section->second, data, size)
            || data == nullptr
            || size > std::numeric_limits<std::size_t>::max())
            return false;
        decoded.assign(data.get(), data.get() + static_cast<std::size_t>(size));
        return true;
    }
};

class DataPageDecodeProbe final : public dwgReader18 {
public:
    explicit DataPageDecodeProbe(std::vector<std::uint8_t>& bytes)
        : dwgReader18(std::make_unique<dwgBuffer>(bytes.data(), bytes.size()),
                      nullptr) {
        version = DRW::AC1024;
        decoder.setVersion(version, false);
    }
    bool decode(const dwgSectionInfo& section,
                std::unique_ptr<std::uint8_t[]>& decoded,
                std::uint64_t& logicalSize) {
        return parseDataPage(section, decoded, logicalSize);
    }
    const std::vector<DwgIntegrityDiagnostic>& diagnostics() const {
        return m_integrityDiagnostics;
    }
};

class R21DataPageDecodeProbe final : public dwgReader21 {
public:
    explicit R21DataPageDecodeProbe(std::vector<std::uint8_t>& bytes)
        : dwgReader21(std::make_unique<dwgBuffer>(bytes.data(), bytes.size()),
                      nullptr) {
        version = DRW::AC1021;
        decoder.setVersion(version, false);
    }
    bool readSections() { return readFileHeader(); }
    std::size_t knownSections() const { return sections.size(); }
    std::size_t unknownSections() const { return m_unknownSections.size(); }
    const dwgSectionInfo* findSection(const std::string& name) const {
        for (const auto& entry : sections) {
            if (entry.second.name == name)
                return &entry.second;
        }
        return nullptr;
    }
    bool decode(const dwgSectionInfo& section, std::uint8_t* decoded) {
        return parseDataPage(section, decoded);
    }
    bool decodePageMapSystemPage(
        std::uint64_t compressedSize, std::uint64_t uncompressedSize,
        std::uint64_t correctionFactor, std::uint64_t offset,
        std::uint64_t crcSeed, std::uint64_t compressedCrc,
        std::uint64_t uncompressedCrc, std::vector<std::uint8_t>& decoded,
        DwgIntegrityPhase phase = DwgIntegrityPhase::PageMap) {
        if (uncompressedSize == 0u
            || uncompressedSize > std::numeric_limits<std::size_t>::max())
            return false;
        decoded.assign(static_cast<std::size_t>(uncompressedSize), 0u);
        return parseSysPage(compressedSize, uncompressedSize,
                            correctionFactor, offset, crcSeed, compressedCrc,
                            uncompressedCrc, decoded.data(),
                            phase);
    }
    bool parsePageMapEntries(
        std::uint8_t* data, std::uint64_t size,
        std::uint64_t expectedRecordCount, std::uint64_t maxPageId,
        std::uint64_t fileSize,
        std::unordered_map<std::uint64_t, dwgPageInfo>& pages) {
        return parseSectionPageMap(data, size, expectedRecordCount, maxPageId,
                                   fileSize, pages);
    }
    const std::vector<DwgIntegrityDiagnostic>& diagnostics() const {
        return m_integrityDiagnostics;
    }
};

class SectionMapSink final : public dx_iface {
public:
    SectionMapSink() {
        cData = &data;
        currentBlock = data.mBlock;
    }
    void addHeader(const DRW_Header*) override { ++headers; }
    void addLine(const DRW_Line& value) override {
        ++lines;
        end = value.secPoint;
    }
    dx_data data;
    std::size_t headers{0};
    std::size_t lines{0};
    DRW_Coord end;
};
}

namespace {
template <typename Entity>
class JournalEntityWriter : public Entity {
public:
    using Entity::encodeDwg;
};

class JournalBlockWriter : public JournalEntityWriter<DRW_Block> {
public:
    void setLayer(std::uint32_t handle) { layerH.ref = handle; }
};

class JournalInsertWriter : public JournalEntityWriter<DRW_Insert> {
public:
    void setType() { oType = static_cast<std::int16_t>(dwgType::INSERT); }
};

using JournalFrame = std::pair<std::uint32_t, std::vector<std::uint8_t>>;

template <typename Writer>
std::vector<std::uint8_t> journalFrame(Writer& writer) {
    dwgBufferW body;
    if (!writer.encodeDwg(DRW::AC1018, &body, 0u, nullptr, nullptr)
        || !body.isGood() || body.data().empty())
        return {};
    const std::uint8_t code = (body.data().front() >> 6u) & 3u;
    body.patchRawLong32AtBit(code == 1u ? 10u : code == 0u ? 18u : 2u,
                             body.bitCount());
    body.alignToByte();
    dwgBufferW frame;
    frame.putModularShort(static_cast<std::int32_t>(body.size()));
    frame.putBytes(body.data().data(), body.size());
    frame.putRawShort16(frame.crc16(0xC0C1u, 0u, frame.size()));
    return frame.isGood() ? frame.data() : std::vector<std::uint8_t>{};
}

class JournalIsolationSink final : public dx_iface {
public:
    void addBlock(const DRW_Block&) override { callbacks.emplace_back("block"); }
    void endBlock() override { callbacks.emplace_back("endBlock"); }
    void addLine(const DRW_Line& value) override {
        callbacks.emplace_back("line");
        lines.push_back(value.handle);
    }
    void addPolyline(const DRW_Polyline& value) override {
        callbacks.emplace_back("polyline");
        parents.push_back(value.handle);
        childCounts.push_back(value.vertlist.size());
    }
    void addInsert(const DRW_Insert& value) override {
        callbacks.emplace_back("insert");
        parents.push_back(value.handle);
        childCounts.push_back(value.attlist.size());
        for (const auto& attribute : value.attlist)
            insertAttributes.push_back(attribute ? attribute->handle : DRW::NoHandle);
    }
    void addDwgBlockReachability(const DRW_DwgBlockReachability&) override {
        ++reachabilities;
    }
    std::vector<std::string> callbacks;
    std::vector<std::uint32_t> parents;
    std::vector<std::uint32_t> lines;
    std::vector<std::size_t> childCounts;
    std::vector<std::uint32_t> insertAttributes;
    std::size_t reachabilities{0};
};

class JournalIsolationReader final : public dwgReader18 {
public:
    JournalIsolationReader()
        : dwgReader18(std::make_unique<dwgBuffer>(nullptr, 0u), nullptr) {
        version = DRW::AC1018;
        decoder.setVersion(version, false);
        setCodePage("ANSI_1252");
    }

    bool blocksResult{false};

    bool run(std::vector<std::uint8_t>& bytes, std::vector<std::uint8_t>& map,
             std::uint32_t recordHandle, std::uint32_t blockHandle,
             std::uint32_t endHandle, const UTF8STRING& name,
             const std::vector<std::uint32_t>& order, bool malformed,
             JournalIsolationSink& sink, JournalIsolationSink& sweep,
             bool structural = false, bool expectContainedSweepFailure = false,
             std::size_t expectedFailures = 1u) {
        dwgBuffer mapBuffer(map.data(), map.size());
        if (!dwgReader::readDwgHandles(&mapBuffer, 0u, map.size(), bytes.size(),
                DwgIntegrityAddressSpace::DecodedBuffer, 77))
            return false;
        const auto found = ObjectMap.find(recordHandle);
        if (found == ObjectMap.end())
            return false;
        const auto& source = found->second;
        DRW_DwgFramePublication publication;
        publication.m_handle = recordHandle;
        publication.m_sourceOffset = source.loc;
        publication.m_sourceMapOrdinal = source.sourceOrdinal;
        publication.m_sourceOffsetSpace = source.sourceOffsetSpace;
        publication.m_hasSourceLocation = true;
        publication.m_version = version;
        publication.m_encodedType = DRW::DwgBlockRecordObjectType;
        publication.m_resolvedType = DRW::DwgBlockRecordObjectType;
        publication.setCommonLinkEvidence(DRW_DwgCommonLinkEvidence::ValidatedAbsent);
        if (!publishDwgFramePublication(sink, std::move(publication)))
            return false;
        ObjectMap.erase(recordHandle);
        auto record = std::make_unique<DRW_Block_Record>();
        record->handle = recordHandle;
        record->name = name;
        DwgBlockOwnershipTestAccess::setDelimiters(*record, blockHandle, endHandle);
        DwgBlockOwnershipTestAccess::setEntityHandles(*record, order);
        if (!blockRecordmap.emplace(recordHandle, record.get()).second)
            return false;
        record.release();
        dwgBuffer input(bytes.data(), bytes.size(), &decoder);
        const bool blocks = dwgReader::readDwgBlocks(sink, &input);
        blocksResult = blocks;
        dwgBuffer remaining(bytes.data(), bytes.size(), &decoder);
        const bool entities = dwgReader::readDwgEntities(sweep, &remaining);
        return (structural ? !blocks : blocks)
            && (expectContainedSweepFailure ? !entities : entities)
            && ObjectMap.empty()
            && (expectContainedSweepFailure ? m_entityParseFailures == expectedFailures
                : (malformed ? m_entityParseFailures != 0u : m_entityParseFailures == 0u))
            && m_pendingInsertStates.empty()
            && m_orphanAttribStates.empty() && m_pendingPolylineStates.empty()
            && m_orphanPolylineVertexStates.empty() && m_stagedSeqEnds.empty();
    }

    bool publishedExactly(const std::vector<std::uint32_t>& rejected,
                          const std::vector<std::uint32_t>& accepted) const {
        for (const std::uint32_t handle : rejected) {
            const auto found = std::find_if(m_dwgSourceFrameLedger.cbegin(),
                m_dwgSourceFrameLedger.cend(), [handle](const auto& entry) {
                    return entry.m_handle == handle;
                });
            if (found == m_dwgSourceFrameLedger.cend()
                || found->m_publicationCount != 0u
                || (found->m_disposition != DRW_DwgFrameDisposition::Failed
                    && found->m_disposition != DRW_DwgFrameDisposition::Quarantined))
                return false;
        }
        for (const std::uint32_t handle : accepted) {
            const auto found = std::find_if(m_dwgSourceFrameLedger.cbegin(),
                m_dwgSourceFrameLedger.cend(), [handle](const auto& entry) {
                    return entry.m_handle == handle;
                });
            if (found == m_dwgSourceFrameLedger.cend()
                || found->m_publicationCount != 1u
                || found->m_disposition != DRW_DwgFrameDisposition::Published)
                return false;
        }
        return true;
    }

    bool quarantinedWithoutPublication(std::uint32_t handle) const {
        const auto found = std::find_if(m_dwgSourceFrameLedger.cbegin(),
            m_dwgSourceFrameLedger.cend(), [handle](const auto& entry) {
                return entry.m_handle == handle;
            });
        return found != m_dwgSourceFrameLedger.cend()
            && found->m_disposition == DRW_DwgFrameDisposition::Quarantined
            && found->m_reason == DRW_DwgFrameCoverageReason::Quarantined
            && found->m_publicationCount == 0u;
    }
};

std::vector<std::uint8_t> journalHandleMap(
    const std::vector<JournalFrame>& frames, std::vector<std::uint8_t>& bytes) {
    dwgBufferW entries;
    std::uint32_t previousHandle = 0u;
    std::uint32_t previousOffset = 0u;
    for (const auto& frame : frames) {
        if (frame.second.empty() || frame.first <= previousHandle)
            return {};
        const auto offset = static_cast<std::uint32_t>(bytes.size());
        if (!entries.putUModularChar(frame.first - previousHandle)
            || !entries.putModularChar(static_cast<std::int64_t>(offset) - previousOffset))
            return {};
        previousHandle = frame.first;
        previousOffset = offset;
        bytes.insert(bytes.end(), frame.second.cbegin(), frame.second.cend());
    }
    std::vector<std::uint8_t> map;
    appendBigEndianShort(map, static_cast<std::uint16_t>(entries.size() + 2u));
    map.insert(map.end(), entries.data().cbegin(), entries.data().cend());
    appendBigEndianShort(map, polylineHandleMapTestCrc(map, 0u, map.size()));
    const std::size_t terminator = map.size();
    appendBigEndianShort(map, 2u);
    appendBigEndianShort(map, polylineHandleMapTestCrc(map, terminator, map.size()));
    return map;
}

void testJournalledCompoundIsolation(TestContext& t) {
    constexpr std::uint32_t record = 0x910u, block = 0x911u, parentA = 0x912u,
        firstA = 0x913u, lastA = 0x914u, endA = 0x915u, parentB = 0x916u,
        childB = 0x917u, endB = 0x918u, line = 0x919u, endBlock = 0x91au;
    for (const bool insert : {false, true}) {
        for (const bool model : {false, true}) {
            for (unsigned foreign = 0u; foreign < 6u; ++foreign) {
                for (unsigned arrangement = 0u; arrangement < 6u; ++arrangement) {
                    const std::uint32_t owner = model ? DRW::NoHandle : record;
                    JournalBlockWriter begin, finish;
                    begin.handle = block;
                    begin.parentHandle = owner;
                    begin.name = model ? "*Model_Space" : "JOURNALLED_NAMED";
                    begin.color = DRW::ColorByLayer;
                    begin.setLayer(0x12u);
                    finish.handle = endBlock;
                    finish.parentHandle = owner;
                    finish.color = DRW::ColorByLayer;
                    finish.setLayer(0x12u);
                    finish.name = "";
                    finish.setIsEnd(true);
                    JournalEntityWriter<DRW_Line> lineWriter;
                    lineWriter.handle = line;
                    lineWriter.parentHandle = owner;
                    lineWriter.basePoint = DRW_Coord(1, 2, 0);
                    lineWriter.secPoint = DRW_Coord(3, 4, 0);
                    std::vector<JournalFrame> frames{
                        {record, {0u}}, {block, journalFrame(begin)}};
                    if (insert) {
                        const auto parent = [owner](std::uint32_t handle,
                            const std::vector<std::uint32_t>& children, std::uint32_t end) {
                            JournalInsertWriter value;
                            value.handle = handle;
                            value.parentHandle = owner;
                            value.setType();
                            for (const auto child : children) {
                                dwgHandle ref;
                                ref.ref = child;
                                value.attribHandles.push_back(ref);
                            }
                            value.seqendH.ref = end;
                            return journalFrame(value);
                        };
                        const auto child = [](std::uint32_t handle, std::uint32_t ownerHandle) {
                            JournalEntityWriter<DRW_Attrib> value;
                            value.handle = handle;
                            value.parentHandle = ownerHandle;
                            value.text = "value";
                            value.tag = "TAG";
                            value.height = 1.0;
                            return journalFrame(value);
                        };
                        frames.push_back({parentA, parent(parentA, {firstA, lastA}, endA)});
                        frames.push_back({firstA, child(firstA, (foreign == 0u || foreign == 5u) ? parentB : parentA)});
                        frames.push_back({lastA, child(lastA, foreign == 1u ? parentB : parentA)});
                        frames.push_back({endA, {}});
                        frames.push_back({parentB, parent(parentB, {childB}, endB)});
                        frames.push_back({childB, child(childB, parentB)});
                    } else {
                        const auto parent = [owner](std::uint32_t handle,
                            const std::vector<std::uint32_t>& children, std::uint32_t end) {
                            JournalEntityWriter<DRW_Polyline> value;
                            value.handle = handle;
                            value.parentHandle = owner;
                            for (const auto child : children) {
                                DRW_Vertex vertex;
                                vertex.handle = child;
                                vertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex2D);
                                value.addVertex(vertex);
                            }
                            value.setDwgSeqEndHandle(end);
                            return journalFrame(value);
                        };
                        const auto child = [](std::uint32_t handle, std::uint32_t ownerHandle) {
                            JournalEntityWriter<DRW_Vertex> value;
                            value.handle = handle;
                            value.parentHandle = ownerHandle;
                            value.basePoint = DRW_Coord(1, 2, 0);
                            value.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex2D);
                            return journalFrame(value);
                        };
                        frames.push_back({parentA, parent(parentA, {firstA, lastA}, endA)});
                        frames.push_back({firstA, child(firstA, (foreign == 0u || foreign == 5u) ? parentB : parentA)});
                        frames.push_back({lastA, child(lastA, foreign == 1u ? parentB : parentA)});
                        frames.push_back({endA, {}});
                        frames.push_back({parentB, parent(parentB, {childB}, endB)});
                        frames.push_back({childB, child(childB, parentB)});
                    }
                    const auto seq = [](std::uint32_t handle, std::uint32_t ownerHandle) {
                        JournalEntityWriter<DRW_SeqEnd> value;
                        value.handle = handle;
                        value.parentHandle = ownerHandle;
                        return journalFrame(value);
                    };
                    frames[5].second = seq(endA, foreign == 2u ? parentB : parentA);
                    frames.push_back({endB, seq(endB, parentB)});
                    frames.push_back({line, journalFrame(lineWriter)});
                    frames.push_back({endBlock, journalFrame(finish)});
                    if (foreign >= 4u)
                        frames.erase(frames.begin() + 4); // Declared last child has no frame.
                    std::vector<std::uint8_t> bytes;
                    auto map = journalHandleMap(frames, bytes);
                    // Exercise the bundled parent-first, child-first,
                    // owner-first and foreign-child-before-owner walks.
                    const std::uint32_t foreignHandle = foreign == 0u ? firstA
                        : foreign == 1u ? lastA : endA;
                    std::vector<std::uint32_t> order;
                    switch (arrangement) {
                    case 0u: order = {parentA, parentB, line}; break;
                    case 1u: order = {parentB, parentA, line}; break;
                    case 2u:
                        order = {firstA, lastA, endA, parentA,
                                 childB, endB, parentB, line};
                        break;
                    case 3u:
                        order = {parentB, childB, endB, parentA,
                                 firstA, lastA, endA, line};
                        break;
                    case 4u:
                        order = {foreignHandle, parentB, childB, endB, parentA};
                        for (const auto child : {firstA, lastA, endA})
                            if (child != foreignHandle) order.push_back(child);
                        order.push_back(line);
                        break;
                    default:
                        order = {firstA, parentA, childB, parentB, lastA,
                                 endA, endB, line};
                        break;
                    }
                    if (foreign >= 4u) {
                        order.erase(std::remove(order.begin(), order.end(), lastA), order.end());
                        for (const auto child : {firstA, endA, childB, endB})
                            if (std::find(order.begin(), order.end(), child) == order.end())
                                order.push_back(child);
                        if (std::find(order.begin(), order.end(), line) == order.end())
                            order.push_back(line);
                    }
                    const bool aFirst = arrangement == 0u || arrangement == 2u ||
                                        arrangement == 5u;
                    JournalIsolationReader reader;
                    JournalIsolationSink sink, sweep;
                    const bool read = !map.empty() && reader.run(bytes, map, record,
                        block, endBlock, begin.name, order, foreign != 3u, sink, sweep,
                        foreign >= 4u);
                    const std::string kind = insert ? "INSERT" : "POLYLINE";
                    const std::string label = kind + (model ? " model" : " named")
                        + " foreign " + std::to_string(foreign)
                        + " order " + std::to_string(arrangement);
                    t.expect(read, label + " completes with no staged or residual frames");
                    const std::vector<std::string> expected = model
                        ? std::vector<std::string>{"block", "endBlock", insert ? "insert" : "polyline", "line"}
                        : std::vector<std::string>{"block", insert ? "insert" : "polyline", "line", "endBlock"};
                    if (foreign >= 4u) {
                        t.expect(!reader.blocksResult && sink.callbacks.empty()
                            && sweep.callbacks.empty(),
                            label + " rolls back the block for a missing declared child");
                    } else if (foreign == 3u) {
                        const std::vector<std::uint32_t> parents = aFirst
                            ? std::vector<std::uint32_t>{parentA, parentB}
                            : std::vector<std::uint32_t>{parentB, parentA};
                        const std::vector<std::string> callbacks = model
                            ? std::vector<std::string>{"block", "endBlock", insert ? "insert" : "polyline", insert ? "insert" : "polyline", "line"}
                            : std::vector<std::string>{"block", insert ? "insert" : "polyline", insert ? "insert" : "polyline", "line", "endBlock"};
                        t.expect(sink.callbacks == callbacks && sink.parents == parents
                            && sink.childCounts == (aFirst
                                ? std::vector<std::size_t>{2u, 1u} : std::vector<std::size_t>{1u, 2u}) && sink.lines == std::vector<std::uint32_t>{line}
                            && sink.reachabilities == 1u && sweep.callbacks.empty(),
                            label + " publishes both valid groups and the line");
                        t.expect(reader.publishedExactly({},
                            {parentA, firstA, lastA, endA, parentB, childB, endB, line}),
                            label + " publishes every valid frame once");
                    } else {
                        t.expect(sink.callbacks == expected && sink.parents == std::vector<std::uint32_t>{parentB}
                            && sink.childCounts == std::vector<std::size_t>{1u}
                            && sink.lines == std::vector<std::uint32_t>{line}
                            && sink.reachabilities == 0u && sweep.callbacks.empty(),
                            label + " publishes only the independent group and line in scope");
                        t.expect(reader.publishedExactly({parentA, firstA, lastA, endA},
                            {parentB, childB, endB, line}),
                            label + " quarantines A and publishes B and line once");
                    }
                }
            }
        }
    }
}

}
