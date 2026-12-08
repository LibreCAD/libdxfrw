namespace {
void testDataStorageBlobPageAggregateControls(TestContext& t, const BlobPageTestState& state) {
    const std::size_t recordOffset = state.recordOffset;

constexpr std::size_t segmentIndexOffset = 64u;
constexpr std::size_t dataIndexOffset = 256u;
constexpr std::size_t dataOffset = 384u;
const auto putU32 = [](std::vector<std::uint8_t>& bytes,
                   std::size_t offset, std::uint32_t value) {
for (unsigned byte = 0; byte < 4u; ++byte)
    bytes[offset + byte] =
        static_cast<std::uint8_t>(value >> (byte * 8u));
};
const auto putU64 = [&putU32](std::vector<std::uint8_t>& bytes,
                          std::size_t offset, std::uint64_t value) {
putU32(bytes, offset, static_cast<std::uint32_t>(value));
putU32(bytes, offset + 4u, static_cast<std::uint32_t>(value >> 32));
};

    const BlobFixture& fixture = state.fixture;
    const std::vector<std::uint8_t>& payload = state.payload;
    const std::vector<std::uint8_t>& sentinel = state.sentinel;
    const std::string& acisMarker = state.acisMarker;
    const std::size_t firstPageSize = state.firstPageSize;
// A small AcDs section may reference the same blob pages from multiple
// records. Bound the aggregate copied payload, not just each individual
// blob, while keeping the section itself structurally replayable.
BlobFixture repeatedBlobs = fixture;
constexpr std::size_t insertedDataRecordBytes = 256u;
constexpr std::size_t repeatedDataSegmentSize = 448u;
const std::size_t pageOneSegmentOffset = dataOffset + 192u;
repeatedBlobs.bytes.insert(
    repeatedBlobs.bytes.begin()
        + static_cast<std::ptrdiff_t>(pageOneSegmentOffset),
    insertedDataRecordBytes, 0u);
putU32(repeatedBlobs.bytes, 52u,
       static_cast<std::uint32_t>(repeatedBlobs.bytes.size()));
putU32(repeatedBlobs.bytes, dataOffset + 16u,
       repeatedDataSegmentSize);
putU32(repeatedBlobs.bytes,
       segmentIndexOffset + 48u + 2u * 12u + 8u,
       repeatedDataSegmentSize);
putU32(repeatedBlobs.bytes, dataOffset + 36u, 10u);
repeatedBlobs.pageOneHeaderOffset += insertedDataRecordBytes;
repeatedBlobs.pageZeroHeaderOffset += insertedDataRecordBytes;
const std::size_t pageOneIndexEntry = segmentIndexOffset + 48u + 3u * 12u;
const std::size_t pageZeroIndexEntry = segmentIndexOffset + 48u + 4u * 12u;
putU64(repeatedBlobs.bytes, pageOneIndexEntry,
       pageOneSegmentOffset + insertedDataRecordBytes);
putU64(repeatedBlobs.bytes,
       pageZeroIndexEntry,
       pageOneSegmentOffset + insertedDataRecordBytes
           + repeatedBlobs.pageSegmentSize);
constexpr std::size_t repeatedBlobCount = 5u;
constexpr std::size_t dataRecordHeaderStart = dataOffset + 48u;
constexpr std::size_t repeatedDataRegionOffset = dataOffset + 160u;
putU32(repeatedBlobs.bytes, dataIndexOffset + 48u,
       repeatedBlobCount);
for (std::size_t index = 0; index < repeatedBlobCount; ++index) {
    const std::size_t directoryEntry = dataIndexOffset + 56u + index * 12u;
    const std::size_t recordHeader =
        dataRecordHeaderStart
        + index * DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE;
    putU32(repeatedBlobs.bytes, directoryEntry, 2u);
    putU32(repeatedBlobs.bytes, directoryEntry + 4u,
           static_cast<std::uint32_t>(
               index * DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE));
    putU32(repeatedBlobs.bytes, directoryEntry + 8u, 7u);
    putU32(repeatedBlobs.bytes, recordHeader,
           DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE);
    putU64(repeatedBlobs.bytes, recordHeader + 8u,
           0xb00u + index);
    putU32(repeatedBlobs.bytes, recordHeader + 16u,
           static_cast<std::uint32_t>(index * 52u));

    const std::size_t descriptor = repeatedDataRegionOffset + index * 52u;
    putU32(repeatedBlobs.bytes, descriptor,
           DRW_DataStorageConst::DATA_BLOB_REFERENCE_MARKER);
    const std::size_t blobDescriptor = descriptor + 4u;
    putU64(repeatedBlobs.bytes, blobDescriptor, payload.size());
    putU32(repeatedBlobs.bytes, blobDescriptor + 8u, 2u);
    putU32(repeatedBlobs.bytes, blobDescriptor + 12u,
           DRW_DataStorageConst::DATA_BLOB_REFERENCE_FIXED_SIZE
               + 2u * DRW_DataStorageConst::DATA_BLOB_PAGE_ENTRY_SIZE);
    putU32(repeatedBlobs.bytes, blobDescriptor + 16u,
           static_cast<std::uint32_t>(firstPageSize));
    putU32(repeatedBlobs.bytes, blobDescriptor + 20u,
           static_cast<std::uint32_t>(firstPageSize));
    putU32(repeatedBlobs.bytes, blobDescriptor + 32u, 4u);
    putU32(repeatedBlobs.bytes, blobDescriptor + 36u,
           static_cast<std::uint32_t>(firstPageSize));
    putU32(repeatedBlobs.bytes, blobDescriptor + 40u, 3u);
    putU32(repeatedBlobs.bytes, blobDescriptor + 44u,
           static_cast<std::uint32_t>(firstPageSize));
}
DRW_DataStorageSection repeatedBlobsParsed =
    DRW_parseDataStorage(repeatedBlobs.bytes, DRW::AC1027);
const bool hasRetentionBudgetDiagnostic = std::any_of(
    repeatedBlobsParsed.diagnostics.cbegin(),
    repeatedBlobsParsed.diagnostics.cend(),
    [](const DRW_DataStorageDiagnostic& diagnostic) {
        return diagnostic.code
                == "datastorage-payload-retention-budget-exceeded"
            && diagnostic.kind
                   == DRW_DataStorageDiagnostic::Kind::SupportedOpaque;
    });
bool firstFourBlobsRetained = repeatedBlobsParsed.records.size() == 5u;
for (std::size_t index = 0;
     firstFourBlobsRetained && index < repeatedBlobCount - 1u; ++index) {
    const DRW_DataStorageRecord* repeatedRecord =
        repeatedBlobsParsed.findRecordByHandle(0xb00u + index);
    firstFourBlobsRetained = repeatedRecord != nullptr
        && repeatedRecord->isBlobReference
        && repeatedRecord->blobPayloadRetained
        && repeatedRecord->payload == payload;
}
const DRW_DataStorageRecord* budgetOmittedBlob =
    repeatedBlobsParsed.findRecordByHandle(0xb04u);
t.expect(repeatedBlobsParsed.structurallyValid
             && repeatedBlobsParsed.replayAllowed
             && !repeatedBlobsParsed.payloadsRetained
             && firstFourBlobsRetained && budgetOmittedBlob != nullptr
             && budgetOmittedBlob->isBlobReference
             && !budgetOmittedBlob->blobPayloadRetained
             && budgetOmittedBlob->payload.empty()
             && hasRetentionBudgetDiagnostic,
         "DataStorage aggregate payload retention cap preserves replay while omitting over-budget blob copies");

std::vector<std::uint8_t> aggregateLinkReaderBacking{0u};
dwgRW aggregateLinkParent(nullptr);
DataStorageLinkTestReader aggregateLinkReader(
    std::unique_ptr<dwgBuffer>(new dwgBuffer(
        aggregateLinkReaderBacking.data(),
        aggregateLinkReaderBacking.size())),
    &aggregateLinkParent);
aggregateLinkReader.setFormatVersion(DRW::AC1027);
aggregateLinkReader.m_dataStorageSections.push_back(
    std::move(repeatedBlobsParsed));
std::array<DRW_ModelerGeometry, 4> aggregateLinkedBodies;
std::size_t expectedLinkedPayloadBytes = 0u;
bool allAggregateSourcesFound = true;
for (std::size_t index = 0; index < aggregateLinkedBodies.size(); ++index) {
    DRW_ModelerGeometry& linkedBody = aggregateLinkedBodies[index];
    const DRW_DataStorageRecord* sourceRecord =
        aggregateLinkReader.m_dataStorageSections.front()
            .findRecordByHandle(0xb00u + index);
    if (sourceRecord == nullptr) {
        allAggregateSourcesFound = false;
        continue;
    }
    linkedBody.eType = DRW::E3DSOLID;
    linkedBody.handle = 0xc00u + static_cast<std::uint32_t>(index);
    linkedBody.setHasDataStorageBinaryData(true);
    linkedBody.dataStorageHandle = sourceRecord->handle;
    linkedBody.dataStorageHandleKey = sourceRecord->handleKey;
    expectedLinkedPayloadBytes += sourceRecord->payload.size();
    aggregateLinkReader.linkDataStorage(linkedBody);
}
aggregateLinkReader.linkDataStorage(aggregateLinkedBodies.front());
aggregateLinkReader.finalizeDataStorageLinks();
bool allAggregateCopiesMatch = allAggregateSourcesFound;
for (const DRW_ModelerGeometry& linkedBody : aggregateLinkedBodies) {
    allAggregateCopiesMatch = allAggregateCopiesMatch
        && linkedBody.hasDataStorageRecord
        && linkedBody.dataStorageData == payload;
}
t.expect(allAggregateCopiesMatch
             && expectedLinkedPayloadBytes
                    == aggregateLinkReader.m_dataStorageLinkedPayloadBytes
             && aggregateLinkReader.m_dataStorageLinkedPayloadBytes
                    <= DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP
             && aggregateLinkReader.m_dataStorageLinkedRecords.size() == 4u
             && aggregateLinkReader.m_dataStorageLinkFailures == 0u
             && aggregateLinkReader.m_dataStorageOrphanRecords == 1u,
         "DataStorage linked entity payload copies remain cumulatively budgeted and idempotent");

DRW_DataStorageSection linkBudgetSection;
linkBudgetSection.m_version = DRW::AC1027;
const auto appendLinkBudgetRecord = [&linkBudgetSection](
    std::uint64_t handle, const UTF8STRING& handleKey,
    std::vector<std::uint8_t> payload) {
    DRW_DataStorageRecord record;
    record.handle = handle;
    record.handleKey = handleKey;
    record.payload = std::move(payload);
    const std::size_t index = linkBudgetSection.records.size();
    linkBudgetSection.recordIndexByHandle.emplace(handle, index);
    linkBudgetSection.recordIndexByHandleKey.emplace(handleKey, index);
    linkBudgetSection.records.push_back(std::move(record));
};
std::vector<std::uint8_t> exactLinkBudgetPayload(
    DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP, 0x5au);
appendLinkBudgetRecord(0xc10u, "C10", std::move(exactLinkBudgetPayload));
appendLinkBudgetRecord(0xc11u, "C11", {0xa5u});

std::vector<std::uint8_t> linkBudgetReaderBacking{0u};
dwgRW linkBudgetParent(nullptr);
DataStorageLinkTestReader linkBudgetReader(
    std::unique_ptr<dwgBuffer>(new dwgBuffer(
        linkBudgetReaderBacking.data(), linkBudgetReaderBacking.size())),
    &linkBudgetParent);
linkBudgetReader.setFormatVersion(DRW::AC1027);
linkBudgetReader.m_dataStorageSections.push_back(
    std::move(linkBudgetSection));
DRW_ModelerGeometry atLinkBudget(DRW::E3DSOLID);
atLinkBudget.handle = 0xc20u;
atLinkBudget.setHasDataStorageBinaryData(true);
atLinkBudget.dataStorageHandle = 0xc10u;
atLinkBudget.dataStorageHandleKey = "C10";
linkBudgetReader.linkDataStorage(atLinkBudget);
DRW_ModelerGeometry overLinkBudget(DRW::E3DSOLID);
overLinkBudget.handle = 0xc21u;
overLinkBudget.setHasDataStorageBinaryData(true);
overLinkBudget.dataStorageHandle = 0xc11u;
overLinkBudget.dataStorageHandleKey = "C11";
overLinkBudget.m_isEmpty = true;
overLinkBudget.m_modelerVersion = 168u;
linkBudgetReader.linkDataStorage(overLinkBudget);
linkBudgetReader.finalizeDataStorageLinks();
const DRW_DataStorageSection& linkBudgetLinkedSection =
    linkBudgetReader.m_dataStorageSections.front();
t.expect(atLinkBudget.hasDataStorageRecord
             && atLinkBudget.dataStorageData.size()
                    == DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP
             && atLinkBudget.dataStorageData
                    == linkBudgetLinkedSection.records[0].payload
             && !overLinkBudget.hasDataStorageRecord
             && overLinkBudget.dataStorageData.empty()
             && overLinkBudget.m_isEmpty
             && overLinkBudget.m_modelerVersion == 168u
             && linkBudgetReader.m_dataStorageLinkedPayloadBytes
                    == DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP
             && linkBudgetReader.m_dataStorageLinkedRecords.size() == 1u
             && linkBudgetReader.m_dataStorageLinkFailures == 1u
             && linkBudgetReader.m_dataStorageOrphanRecords == 1u
             && linkBudgetLinkedSection.orphanRecordCount == 1u,
         "over-budget DataStorage link is refused atomically without changing prior links or modeler state");

const auto rejectsBlobAndKeepsSuffix = [&](BlobFixture changed,
                                            const std::string& label) {
    const DRW_DataStorageSection rejected =
        DRW_parseDataStorage(changed.bytes, DRW::AC1027);
    const DRW_DataStorageRecord* suffixRecord =
        rejected.findRecordByHandle(0xa18u);
    const bool hasPageDiagnostic = std::any_of(
        rejected.diagnostics.cbegin(), rejected.diagnostics.cend(),
        [](const DRW_DataStorageDiagnostic& diagnostic) {
            return diagnostic.code
                == "datastorage-blob-page-segment-invalid";
        });
    t.expect(!rejected.structurallyValid && !rejected.replayAllowed
                 && rejected.findRecordByHandle(0xa17u) == nullptr
                 && suffixRecord != nullptr
                 && suffixRecord->payload == sentinel
                 && hasPageDiagnostic,
             label);
};

BlobFixture badStart = makeDataStorageBlobFixture(state);
putU64(badStart.bytes, badStart.pageOneHeaderOffset + 8u,
       firstPageSize + 1u);
rejectsBlobAndKeepsSuffix(std::move(badStart),
                          "DataStorage rejects noncontiguous blob page start");

BlobFixture nonzeroFirstPageStart = makeDataStorageBlobFixture(state);
putU64(nonzeroFirstPageStart.bytes,
       nonzeroFirstPageStart.pageZeroHeaderOffset + 8u, 1u);
rejectsBlobAndKeepsSuffix(std::move(nonzeroFirstPageStart),
                          "DataStorage requires the first blob page to start at offset zero");

BlobFixture missingPageSegment = makeDataStorageBlobFixture(state);
putU32(missingPageSegment.bytes,
       missingPageSegment.descriptorOffset + 32u, UINT32_MAX);
rejectsBlobAndKeepsSuffix(std::move(missingPageSegment),
                          "DataStorage rejects a page reference to a missing segment");

BlobFixture pageDataLengthMismatch = makeDataStorageBlobFixture(state);
putU64(pageDataLengthMismatch.bytes,
       pageDataLengthMismatch.pageZeroHeaderOffset + 24u,
       firstPageSize - 1u);
rejectsBlobAndKeepsSuffix(std::move(pageDataLengthMismatch),
                          "DataStorage rejects Blob01 page-header data length disagreement");

BlobFixture badPageCount = makeDataStorageBlobFixture(state);
putU32(badPageCount.bytes, badPageCount.pageOneHeaderOffset + 20u, 3u);
rejectsBlobAndKeepsSuffix(std::move(badPageCount),
                          "DataStorage rejects blob page-count disagreement");

BlobFixture aliasedPage = makeDataStorageBlobFixture(state);
putU32(aliasedPage.bytes, aliasedPage.descriptorOffset + 40u, 4u);
rejectsBlobAndKeepsSuffix(std::move(aliasedPage),
                          "DataStorage rejects a Blob01 page segment "
                          "referenced twice");

BlobFixture mismatchedTotal = makeDataStorageBlobFixture(state);
const std::uint64_t declaredTotal = payload.size() + 1u;
putU64(mismatchedTotal.bytes, mismatchedTotal.descriptorOffset,
       declaredTotal);
putU64(mismatchedTotal.bytes,
       mismatchedTotal.pageZeroHeaderOffset, declaredTotal);
putU64(mismatchedTotal.bytes,
       mismatchedTotal.pageOneHeaderOffset, declaredTotal);
rejectsBlobAndKeepsSuffix(std::move(mismatchedTotal),
                          "DataStorage rejects page-chain total unequal "
                          "to assembled bytes");

BlobFixture overflowingTotal = makeDataStorageBlobFixture(state);
const std::uint64_t maximumTotal =
    (std::numeric_limits<std::uint64_t>::max)();
putU64(overflowingTotal.bytes, overflowingTotal.descriptorOffset,
       maximumTotal);
putU64(overflowingTotal.bytes, overflowingTotal.pageZeroHeaderOffset,
       maximumTotal);
putU64(overflowingTotal.bytes, overflowingTotal.pageOneHeaderOffset,
       maximumTotal);
rejectsBlobAndKeepsSuffix(std::move(overflowingTotal),
                          "DataStorage rejects maximal declared total without losing suffix");

BlobFixture truncatedPageSegment = makeDataStorageBlobFixture(state);
putU32(truncatedPageSegment.bytes,
       truncatedPageSegment.pageZeroSegmentSizeOffset,
       truncatedPageSegment.pageSegmentSize - 1u);
const DRW_DataStorageSection rejectedTruncatedPage =
    DRW_parseDataStorage(truncatedPageSegment.bytes, DRW::AC1027);
const DRW_DataStorageRecord* truncatedPageSuffix =
    rejectedTruncatedPage.findRecordByHandle(0xa18u);
t.expect(!rejectedTruncatedPage.structurallyValid
             && !rejectedTruncatedPage.replayAllowed
             && rejectedTruncatedPage.findRecordByHandle(0xa17u) == nullptr
             && truncatedPageSuffix != nullptr
             && truncatedPageSuffix->payload == sentinel,
         "DataStorage rejects a page segment truncated by one byte and preserves suffix");

BlobFixture truncatedPageHeader = makeDataStorageBlobFixture(state);
putU32(truncatedPageHeader.bytes,
       truncatedPageHeader.pageZeroSegmentSizeOffset, 64u);
const DRW_DataStorageSection rejectedTruncatedPageHeader =
    DRW_parseDataStorage(truncatedPageHeader.bytes, DRW::AC1027);
const DRW_DataStorageRecord* pageHeaderSuffix =
    rejectedTruncatedPageHeader.findRecordByHandle(0xa18u);
const bool hasTruncatedPageHeaderDiagnostic = std::any_of(
    rejectedTruncatedPageHeader.diagnostics.cbegin(),
    rejectedTruncatedPageHeader.diagnostics.cend(),
    [](const DRW_DataStorageDiagnostic& diagnostic) {
        return diagnostic.code
            == "datastorage-blob-page-segment-invalid";
    });
t.expect(!rejectedTruncatedPageHeader.structurallyValid
             && !rejectedTruncatedPageHeader.replayAllowed
             && rejectedTruncatedPageHeader.findRecordByHandle(0xa17u)
                    == nullptr
             && pageHeaderSuffix != nullptr
             && pageHeaderSuffix->payload == sentinel
             && hasTruncatedPageHeaderDiagnostic,
         "DataStorage rejects a page segment truncated before its page header");

BlobFixture truncatedDescriptor = makeDataStorageBlobFixture(state);
constexpr std::uint32_t shortBlobRecordLength = 35u;
putU32(truncatedDescriptor.bytes,
       truncatedDescriptor.suffixRecordHeaderOffset + 16u,
       shortBlobRecordLength);
const std::size_t overlappedSuffixOffset =
    truncatedDescriptor.dataRegionOffset + shortBlobRecordLength;
putU32(truncatedDescriptor.bytes, overlappedSuffixOffset,
       static_cast<std::uint32_t>(sentinel.size()));
std::copy(sentinel.begin(), sentinel.end(),
          truncatedDescriptor.bytes.begin()
              + static_cast<std::ptrdiff_t>(overlappedSuffixOffset + 4u));
const DRW_DataStorageSection rejectedTruncatedDescriptor =
    DRW_parseDataStorage(truncatedDescriptor.bytes, DRW::AC1027);
const DRW_DataStorageRecord* truncatedDescriptorSuffix =
    rejectedTruncatedDescriptor.findRecordByHandle(0xa18u);
const bool hasTruncatedDescriptorDiagnostic = std::any_of(
    rejectedTruncatedDescriptor.diagnostics.cbegin(),
    rejectedTruncatedDescriptor.diagnostics.cend(),
    [](const DRW_DataStorageDiagnostic& diagnostic) {
        return diagnostic.code
            == "datastorage-blob-reference-truncated";
    });
t.expect(!rejectedTruncatedDescriptor.structurallyValid
             && !rejectedTruncatedDescriptor.replayAllowed
             && rejectedTruncatedDescriptor.findRecordByHandle(0xa17u)
                    == nullptr
             && truncatedDescriptorSuffix != nullptr
             && truncatedDescriptorSuffix->payload == sentinel
             && hasTruncatedDescriptorDiagnostic,
         "DataStorage bounds a truncated blob descriptor at the next record");

BlobFixture wrongSegmentKind = makeDataStorageBlobFixture(state);
putU32(wrongSegmentKind.bytes, wrongSegmentKind.descriptorOffset + 32u, 2u);
rejectsBlobAndKeepsSuffix(std::move(wrongSegmentKind),
                          "DataStorage rejects blob reference to non-blob segment");

BlobFixture oversizedPage = makeDataStorageBlobFixture(state);
putU32(oversizedPage.bytes, oversizedPage.descriptorOffset + 36u,
       DRW_DataStorageConst::DATA_BLOB_PAGE_MAX_SIZE + 1u);
const DRW_DataStorageSection rejectedOversizedPage =
    DRW_parseDataStorage(oversizedPage.bytes, DRW::AC1027);
const DRW_DataStorageRecord* oversizedPageSuffix =
    rejectedOversizedPage.findRecordByHandle(0xa18u);
const bool hasPageSizeDiagnostic = std::any_of(
    rejectedOversizedPage.diagnostics.cbegin(),
    rejectedOversizedPage.diagnostics.cend(),
    [](const DRW_DataStorageDiagnostic& diagnostic) {
        return diagnostic.code
            == "datastorage-blob-page-size-over-limit";
    });
t.expect(!rejectedOversizedPage.structurallyValid
             && !rejectedOversizedPage.replayAllowed
             && rejectedOversizedPage.findRecordByHandle(0xa17u) == nullptr
             && oversizedPageSuffix != nullptr
             && oversizedPageSuffix->payload == sentinel
             && hasPageSizeDiagnostic,
         "DataStorage rejects a blob page above the ODA page-size limit");

const auto rejectsInvalidBlobDescriptor = [&](BlobFixture changed,
                                               const std::string& label) {
    const DRW_DataStorageSection rejected =
        DRW_parseDataStorage(changed.bytes, DRW::AC1027);
    const DRW_DataStorageRecord* suffixRecord =
        rejected.findRecordByHandle(0xa18u);
    const bool hasDescriptorDiagnostic = std::any_of(
        rejected.diagnostics.cbegin(), rejected.diagnostics.cend(),
        [](const DRW_DataStorageDiagnostic& diagnostic) {
            return diagnostic.code
                == "datastorage-blob-reference-invalid";
        });
    t.expect(!rejected.structurallyValid && !rejected.replayAllowed
                 && rejected.findRecordByHandle(0xa17u) == nullptr
                 && suffixRecord != nullptr
                 && suffixRecord->payload == sentinel
                 && hasDescriptorDiagnostic,
             label);
};

BlobFixture undersizedBlob = makeDataStorageBlobFixture(state);
putU64(undersizedBlob.bytes, undersizedBlob.descriptorOffset,
       DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE);
rejectsInvalidBlobDescriptor(std::move(undersizedBlob),
                             "DataStorage rejects blob use at inline size limit");

BlobFixture zeroPageBlob = makeDataStorageBlobFixture(state);
putU32(zeroPageBlob.bytes, zeroPageBlob.descriptorOffset + 8u, 0u);
rejectsInvalidBlobDescriptor(std::move(zeroPageBlob),
                             "DataStorage rejects zero-page blob descriptor");

BlobFixture overlappingRecord = makeDataStorageBlobFixture(state);
putU32(overlappingRecord.bytes,
       static_cast<std::size_t>(recordOffset), 100u);
const DRW_DataStorageSection rejectedOverlap =
    DRW_parseDataStorage(overlappingRecord.bytes, DRW::AC1027);
const DRW_DataStorageRecord* overlapSuffix =
    rejectedOverlap.findRecordByHandle(0xa18u);
const bool hasOverlapDiagnostic = std::any_of(
    rejectedOverlap.diagnostics.cbegin(), rejectedOverlap.diagnostics.cend(),
    [](const DRW_DataStorageDiagnostic& diagnostic) {
        return diagnostic.code
            == "datastorage-record-payload-out-of-record";
    });
t.expect(!rejectedOverlap.structurallyValid
             && !rejectedOverlap.replayAllowed
             && rejectedOverlap.findRecordByHandle(0xa17u) == nullptr
             && overlapSuffix != nullptr
             && overlapSuffix->payload == sentinel
             && hasOverlapDiagnostic,
         "DataStorage prevents inline payload from crossing next-record boundary");

BlobFixture oversizedBlobDescriptor = makeDataStorageBlobFixture(state);
putU32(oversizedBlobDescriptor.bytes,
       oversizedBlobDescriptor.descriptorOffset + 8u, 3u);
const DRW_DataStorageSection rejectedDescriptor =
    DRW_parseDataStorage(oversizedBlobDescriptor.bytes, DRW::AC1027);
const DRW_DataStorageRecord* descriptorSuffix =
    rejectedDescriptor.findRecordByHandle(0xa18u);
t.expect(!rejectedDescriptor.structurallyValid
             && !rejectedDescriptor.replayAllowed
             && rejectedDescriptor.findRecordByHandle(0xa17u) == nullptr
             && descriptorSuffix != nullptr
             && descriptorSuffix->payload == sentinel,
         "DataStorage prevents blob descriptor from crossing next-record boundary");

}

void testDataStorageBlobPageDirectControls(TestContext& t, BlobPageTestState& state) {
    const auto putU32 = [](std::vector<std::uint8_t>& bytes,
                           std::size_t offset, std::uint32_t value) {
        for (unsigned byte = 0; byte < 4u; ++byte)
            bytes[offset + byte] =
                static_cast<std::uint8_t>(value >> (byte * 8u));
    };
    const auto putU64 = [&putU32](std::vector<std::uint8_t>& bytes,
                                  std::size_t offset, std::uint64_t value) {
        putU32(bytes, offset, static_cast<std::uint32_t>(value));
        putU32(bytes, offset + 4u, static_cast<std::uint32_t>(value >> 32));
    };

    const BlobFixture& fixture = state.fixture;
    const std::vector<std::uint8_t>& payload = state.payload;
    const std::vector<std::uint8_t>& sentinel = state.sentinel;
    const std::string& acisMarker = state.acisMarker;
    const std::size_t firstPageSize = state.firstPageSize;
struct DirectFixture {
    std::vector<std::uint8_t> bytes;
    std::vector<std::uint8_t> suffix;
    std::size_t dataSegmentOffset = 0;
    std::size_t dataSegmentSize = 0;
    std::size_t dataRegionOffset = 0;
};
const auto makeDirectFixture = [&](
    std::uint32_t directSize, std::size_t dataRegionRelativeOffset,
    bool reverseDirectoryAndPayload) {
    constexpr std::size_t segmentIndexOffset = 64u;
    constexpr std::size_t dataIndexOffset = 256u;
    constexpr std::size_t dataOffset = 384u;
    DirectFixture directFixture;
    directFixture.dataSegmentOffset = dataOffset;
    const std::string directSuffixText = "DIRECT_RECORD_TAIL";
    directFixture.suffix.assign(directSuffixText.begin(),
                                directSuffixText.end());
    const std::size_t secondRecordLocalOffset =
        static_cast<std::size_t>(directSize) + 4u;
    const std::size_t requiredSegmentSize = dataRegionRelativeOffset + 4u
        + static_cast<std::size_t>(directSize) + 4u
        + directFixture.suffix.size();
    const std::size_t dataSegmentSize = (requiredSegmentSize + 63u) & ~63u;
    directFixture.dataSegmentSize = dataSegmentSize;
    const std::size_t sectionSize = dataOffset + dataSegmentSize;
    directFixture.bytes.assign(sectionSize, 0u);

    const auto putU16Local = [&directFixture](std::size_t offset,
                                               std::uint16_t value) {
        directFixture.bytes[offset] =
            static_cast<std::uint8_t>(value & 0xffu);
        directFixture.bytes[offset + 1u] =
            static_cast<std::uint8_t>(value >> 8);
    };
    const auto putU64Local = [&directFixture](std::size_t offset,
                                             std::uint64_t value) {
        for (unsigned byte = 0; byte < 8u; ++byte)
            directFixture.bytes[offset + byte] =
                static_cast<std::uint8_t>(value >> (byte * 8u));
    };
    const auto putSegmentLocal = [&directFixture, &putU16Local,
                                  &putU32](std::size_t offset,
                                          const char* name,
                                          std::uint32_t index,
                                          std::uint32_t size,
                                          std::uint32_t
                                              objectDataAlignmentOffset) {
        putU16Local(offset, DRW_DataStorageConst::SEGMENT_SIGNATURE);
        for (std::size_t byte = 0; byte < 6u; ++byte)
            directFixture.bytes[offset + 2u + byte] =
                static_cast<std::uint8_t>(name[byte]);
        putU32(directFixture.bytes, offset + 8u, index);
        putU32(directFixture.bytes, offset + 16u, size);
        putU32(directFixture.bytes, offset + 24u, 1u);
        putU32(directFixture.bytes, offset + 36u,
               objectDataAlignmentOffset);
    };

    putU32(directFixture.bytes, 4u,
           DRW_DataStorageConst::HEADER_SIZE);
    putU32(directFixture.bytes, 12u, 1u);
    putU32(directFixture.bytes, 20u, 1u);
    putU32(directFixture.bytes, 24u,
           static_cast<std::uint32_t>(segmentIndexOffset));
    putU32(directFixture.bytes, 32u, 3u);
    putU32(directFixture.bytes, 36u, 0xffffffffu);
    putU32(directFixture.bytes, 40u, 1u);
    putU32(directFixture.bytes, 44u, 0xffffffffu);
    putU32(directFixture.bytes, 48u, 0xffffffffu);
    putU32(directFixture.bytes, 52u,
           static_cast<std::uint32_t>(sectionSize));

    const std::array<std::pair<std::size_t, std::uint32_t>, 3> segments{{
        {segmentIndexOffset, 192u},
        {dataIndexOffset, 128u},
        {dataOffset, static_cast<std::uint32_t>(dataSegmentSize)}}};
    const std::array<const char*, 3> names{{"segidx", "datidx", "_data_"}};
    for (std::size_t index = 0; index < segments.size(); ++index) {
        putSegmentLocal(segments[index].first, names[index],
                        static_cast<std::uint32_t>(index),
                        segments[index].second,
                        index == 2u
                            ? static_cast<std::uint32_t>(
                                  dataRegionRelativeOffset / 16u)
                            : 0u);
        const std::size_t entry =
            segmentIndexOffset + 48u + index * 12u;
        putU64Local(entry, segments[index].first);
        putU32(directFixture.bytes, entry + 8u, segments[index].second);
    }

    putU32(directFixture.bytes, dataIndexOffset + 48u, 2u);
    const std::uint32_t firstHeaderOffset = reverseDirectoryAndPayload
        ? DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE : 0u;
    const std::uint32_t secondHeaderOffset = reverseDirectoryAndPayload
        ? 0u : DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE;
    putU32(directFixture.bytes, dataIndexOffset + 56u, 2u);
    putU32(directFixture.bytes, dataIndexOffset + 60u, firstHeaderOffset);
    putU32(directFixture.bytes, dataIndexOffset + 64u, 0u);
    putU32(directFixture.bytes, dataIndexOffset + 68u, 2u);
    putU32(directFixture.bytes, dataIndexOffset + 72u, secondHeaderOffset);
    putU32(directFixture.bytes, dataIndexOffset + 76u, 0u);

    const std::size_t firstRecordHeader = dataOffset + 48u;
    putU32(directFixture.bytes, firstRecordHeader,
           DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE);
    putU64Local(firstRecordHeader + 8u,
                reverseDirectoryAndPayload ? 0xa18u : 0xa17u);
    putU32(directFixture.bytes, firstRecordHeader + 16u, 0u);
    const std::size_t secondRecordHeader =
        firstRecordHeader + DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE;
    putU32(directFixture.bytes, secondRecordHeader,
           DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE);
    putU64Local(secondRecordHeader + 8u,
                reverseDirectoryAndPayload ? 0xa17u : 0xa18u);
    putU32(directFixture.bytes, secondRecordHeader + 16u,
           static_cast<std::uint32_t>(secondRecordLocalOffset));

    const std::size_t dataRegionOffset =
        dataOffset + dataRegionRelativeOffset;
    directFixture.dataRegionOffset = dataRegionOffset;
    const std::size_t packedHeadersEnd = dataOffset + 48u + 2u * 20u;
    std::fill(directFixture.bytes.begin()
                  + static_cast<std::ptrdiff_t>(packedHeadersEnd),
              directFixture.bytes.begin()
                  + static_cast<std::ptrdiff_t>(dataRegionOffset),
              0x62u);
    putU32(directFixture.bytes, dataRegionOffset, directSize);
    for (std::size_t byte = 0; byte < directSize; ++byte)
        directFixture.bytes[dataRegionOffset + 4u + byte] =
            static_cast<std::uint8_t>(byte % 251u + 1u);
    const std::size_t suffixRecordOffset =
        dataRegionOffset + secondRecordLocalOffset;
    putU32(directFixture.bytes, suffixRecordOffset,
           static_cast<std::uint32_t>(directFixture.suffix.size()));
    std::copy(directFixture.suffix.begin(), directFixture.suffix.end(),
              directFixture.bytes.begin()
                  + static_cast<std::ptrdiff_t>(suffixRecordOffset + 4u));
    return directFixture;
};

const DirectFixture belowDirectLimitFixture = makeDirectFixture(
    DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE - 1u, 96u, false);
const DRW_DataStorageSection belowDirectLimit = DRW_parseDataStorage(
    belowDirectLimitFixture.bytes, DRW::AC1027);
const DRW_DataStorageRecord* belowLimitRecord =
    belowDirectLimit.findRecordByHandle(0xa17u);
const DRW_DataStorageRecord* belowLimitSuffix =
    belowDirectLimit.findRecordByHandle(0xa18u);
t.expect(belowDirectLimit.structurallyValid
             && belowDirectLimit.replayAllowed
             && belowLimitRecord != nullptr
             && !belowLimitRecord->isBlobReference
             && belowLimitRecord->dataByteLength
                    == DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE - 1u
             && belowLimitRecord->payload.size()
                    == DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE - 1u
             && belowLimitRecord->payload.front() == 1u
             && belowLimitSuffix != nullptr
             && belowLimitSuffix->payload
                    == belowDirectLimitFixture.suffix,
         "DataStorage accepts one byte below ODA inline limit and following record");

const DirectFixture directLimitFixture = makeDirectFixture(
    DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE, 96u, false);
const DRW_DataStorageSection directLimit = DRW_parseDataStorage(
    directLimitFixture.bytes, DRW::AC1027);
const DRW_DataStorageRecord* directRecord =
    directLimit.findRecordByHandle(0xa17u);
const DRW_DataStorageRecord* directSuffix =
    directLimit.findRecordByHandle(0xa18u);
t.expect(directLimit.structurallyValid && directLimit.replayAllowed
             && directRecord != nullptr && !directRecord->isBlobReference
             && directRecord->dataByteLength
                    == DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE
             && directRecord->payload.size()
                    == DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE
             && directRecord->payload.front() == 1u
             && directRecord->payload.back()
                    == static_cast<std::uint8_t>(
                        (DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE
                         - 1u) % 251u + 1u)
             && directSuffix != nullptr
             && directSuffix->payload == directLimitFixture.suffix,
         "DataStorage accepts exact ODA inline limit and following record");

const DirectFixture oversizedDirectFixture = makeDirectFixture(
    DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE + 1u, 96u, false);
const DRW_DataStorageSection oversizedDirect = DRW_parseDataStorage(
    oversizedDirectFixture.bytes, DRW::AC1027);
const DRW_DataStorageRecord* oversizedSuffix =
    oversizedDirect.findRecordByHandle(0xa18u);
const bool hasInlineLimitDiagnostic = std::any_of(
    oversizedDirect.diagnostics.cbegin(), oversizedDirect.diagnostics.cend(),
    [](const DRW_DataStorageDiagnostic& diagnostic) {
        return diagnostic.code
            == "datastorage-record-inline-size-over-limit";
    });
t.expect(!oversizedDirect.structurallyValid
             && !oversizedDirect.replayAllowed
             && oversizedDirect.findRecordByHandle(0xa17u) == nullptr
             && oversizedSuffix != nullptr
             && oversizedSuffix->payload == oversizedDirectFixture.suffix
             && hasInlineLimitDiagnostic,
         "DataStorage rejects oversized direct record and preserves suffix");

const DirectFixture offsetAnchoredFixture = makeDirectFixture(37u, 112u,
                                                               true);
const DRW_DataStorageSection offsetAnchored = DRW_parseDataStorage(
    offsetAnchoredFixture.bytes, DRW::AC1027);
const DRW_DataStorageRecord* offsetAnchoredFirst =
    offsetAnchored.findRecordByHandle(0xa17u);
const DRW_DataStorageRecord* offsetAnchoredSecond =
    offsetAnchored.findRecordByHandle(0xa18u);
std::vector<std::uint8_t> offsetAnchoredPayload(37u);
for (std::size_t byte = 0; byte < offsetAnchoredPayload.size(); ++byte)
    offsetAnchoredPayload[byte] =
        static_cast<std::uint8_t>(byte % 251u + 1u);
t.expect(offsetAnchored.structurallyValid && offsetAnchored.replayAllowed
             && offsetAnchored.records.size() == 2u
             && offsetAnchored.records[0].handle == 0xa17u
             && offsetAnchored.records[0].recordLocalOffset == 41u
             && offsetAnchored.records[1].handle == 0xa18u
             && offsetAnchored.records[1].recordLocalOffset == 0u
             && offsetAnchoredFirst != nullptr
             && offsetAnchoredFirst->payload
                    == offsetAnchoredFixture.suffix
             && offsetAnchoredSecond != nullptr
             && offsetAnchoredSecond->recordOffset
                    == offsetAnchoredFixture.dataRegionOffset
             && offsetAnchoredSecond->payload == offsetAnchoredPayload,
         "DataStorage follows object-data anchor despite extra padding and unsorted record offsets");

const auto rejectsInvalidObjectDataAnchor = [&](
    DirectFixture changed, std::uint32_t anchorUnits,
    const char* label) {
    putU32(changed.bytes, changed.dataSegmentOffset + 36u, anchorUnits);
    const DRW_DataStorageSection rejected =
        DRW_parseDataStorage(changed.bytes, DRW::AC1027);
    const bool hasAnchorDiagnostic = std::any_of(
        rejected.diagnostics.cbegin(), rejected.diagnostics.cend(),
        [](const DRW_DataStorageDiagnostic& diagnostic) {
            return diagnostic.code
                == "datastorage-object-data-alignment-offset-invalid";
        });
    t.expect(!rejected.structurallyValid && !rejected.replayAllowed
                 && rejected.records.empty() && hasAnchorDiagnostic,
             label);
};
const DirectFixture invalidAnchorFixture =
    makeDirectFixture(37u, 112u, false);
rejectsInvalidObjectDataAnchor(
    invalidAnchorFixture, 2u,
    "DataStorage rejects an object-data anchor before record headers");
rejectsInvalidObjectDataAnchor(
    invalidAnchorFixture,
    static_cast<std::uint32_t>(
        invalidAnchorFixture.dataSegmentSize / 16u + 1u),
    "DataStorage rejects an object-data anchor beyond its segment");

// Compose the real generated-section parser with the DWG record linker.
// The carrier is deliberately only a structural link control: its bytes
// have an SAB signature but are not asserted to be valid SAB geometry.
std::vector<std::uint8_t> readerBacking{0u};
dwgRW parent(nullptr);
DataStorageLinkTestReader reader(
    std::unique_ptr<dwgBuffer>(new dwgBuffer(readerBacking.data(),
                                             readerBacking.size())),
    &parent);
reader.setFormatVersion(DRW::AC1027);
reader.m_dataStorageSections.push_back(std::move(state.parsed));

DRW_ModelerGeometry body(DRW::E3DSOLID);
body.handle = 0xb17u;
body.parentHandle = 0xb00u;
body.setHasDataStorageBinaryData(true);
body.dataStorageHandle = 0xa17u;
body.dataStorageHandleKey = "A17";
DRW_ModelerGeometry suffixBody(DRW::BODY);
suffixBody.handle = 0xb18u;
suffixBody.parentHandle = 0xc00u;
suffixBody.setHasDataStorageBinaryData(true);
suffixBody.dataStorageHandle = 0xa18u;
suffixBody.dataStorageHandleKey = "A18";
suffixBody.m_modelerVersion = 168u;
// Traverse the later stored record first; the suffix remains opaque and
// must not be mistaken for a valid SAB carrier.
reader.linkDataStorage(suffixBody);
reader.linkDataStorage(body);
reader.finalizeDataStorageLinks();

const DRW_DataStorageSection& linkedSection =
    reader.m_dataStorageSections.front();
t.expect(body.hasDataStorageRecord
             && body.dataStorageHandle == 0xa17u
             && body.dataStorageHandleKey == "A17"
             && body.dataStorageData == payload
             && body.dataStorageSegmentIndex == 2u
             && body.dataStorageSchemaIndex == 7u
             && body.hasDataStoragePayloadMarker
             && body.dataStoragePayloadMarkerOffset == 0u
             && body.dataStoragePayloadMarkerLength == 15u
             && body.parentHandle == 0xb00u
             && body.m_dwgSourceVersion == DRW::AC1027
             && body.m_modelerVersion == 2u
             && body.m_hasModelerData && !body.m_isEmpty
             && suffixBody.hasDataStorageRecord
             && suffixBody.dataStorageHandle == 0xa18u
             && suffixBody.dataStorageHandleKey == "A18"
             && suffixBody.dataStorageData == sentinel
             && !suffixBody.hasDataStoragePayloadMarker
             && suffixBody.m_modelerVersion == 168u
             && suffixBody.parentHandle == 0xc00u
             && reader.m_dataStorageLinkFailures == 0u
             && reader.m_dataStorageLinkedRecords.size() == 2u
             && reader.m_dataStorageOrphanRecords == 0u
             && linkedSection.orphanRecordCount == 0u,
         "parsed DataStorage records link to bodies across reversed traversal order");

std::vector<std::uint8_t> anchoredReaderBacking{0u};
dwgRW anchoredParent(nullptr);
DataStorageLinkTestReader anchoredReader(
    std::unique_ptr<dwgBuffer>(new dwgBuffer(
        anchoredReaderBacking.data(), anchoredReaderBacking.size())),
    &anchoredParent);
anchoredReader.setFormatVersion(DRW::AC1027);
anchoredReader.m_dataStorageSections.push_back(offsetAnchored);
DRW_ModelerGeometry anchoredBody(DRW::E3DSOLID);
anchoredBody.handle = 0xb1au;
anchoredBody.setHasDataStorageBinaryData(true);
anchoredBody.dataStorageHandle = 0xa18u;
anchoredBody.dataStorageHandleKey = "A18";
anchoredReader.linkDataStorage(anchoredBody);
anchoredReader.finalizeDataStorageLinks();
t.expect(anchoredBody.hasDataStorageRecord
             && anchoredBody.dataStorageHandle == 0xa18u
             && anchoredBody.dataStorageHandleKey == "A18"
             && anchoredBody.dataStorageData == offsetAnchoredPayload
             && anchoredReader.m_dataStorageLinkFailures == 0u
             && anchoredReader.m_dataStorageLinkedRecords.size() == 1u
             && anchoredReader.m_dataStorageOrphanRecords == 1u,
         "header-anchored DataStorage payload resolves to its entity handle");

std::vector<std::uint8_t> unqualifiedBodyReaderBacking{0u};
dwgRW unqualifiedBodyParent(nullptr);
DataStorageLinkTestReader unqualifiedBodyReader(
    std::unique_ptr<dwgBuffer>(new dwgBuffer(
        unqualifiedBodyReaderBacking.data(),
        unqualifiedBodyReaderBacking.size())),
    &unqualifiedBodyParent);
unqualifiedBodyReader.setFormatVersion(DRW::AC1027);
unqualifiedBodyReader.m_dataStorageSections.push_back(
    DRW_parseDataStorage(fixture.bytes, DRW::AC1027));
DRW_ModelerGeometry unqualifiedBody(DRW::BODY);
unqualifiedBody.handle = 0xb19u;
unqualifiedBody.setHasDataStorageBinaryData(true);
unqualifiedBody.dataStorageHandle = 0xa17u;
unqualifiedBody.dataStorageHandleKey = "A17";
unqualifiedBody.m_modelerVersion = 168u;
unqualifiedBodyReader.linkDataStorage(unqualifiedBody);
unqualifiedBodyReader.finalizeDataStorageLinks();
t.expect(unqualifiedBody.hasDataStorageRecord
             && unqualifiedBody.dataStorageData == payload
             && unqualifiedBody.dataStorageHandle == 0xa17u
             && unqualifiedBody.m_dwgSourceVersion == DRW::UNKNOWNV
             && unqualifiedBody.m_modelerVersion == 168u
             && !unqualifiedBody.m_hasModelerData
             && unqualifiedBodyReader.m_dataStorageLinkFailures == 0u
             && unqualifiedBodyReader.m_dataStorageOrphanRecords == 1u,
         "BODY keeps exact AcDs bytes opaque without REGION/3DSOLID SAB normalization");

std::vector<std::uint8_t> orphanReaderBacking{0u};
dwgRW orphanParent(nullptr);
DataStorageLinkTestReader orphanReader(
    std::unique_ptr<dwgBuffer>(new dwgBuffer(
        orphanReaderBacking.data(), orphanReaderBacking.size())),
    &orphanParent);
orphanReader.setFormatVersion(DRW::AC1027);
orphanReader.m_dataStorageSections.push_back(
    DRW_parseDataStorage(fixture.bytes, DRW::AC1027));
DRW_ModelerGeometry onlyFirstBody(DRW::E3DSOLID);
onlyFirstBody.setHasDataStorageBinaryData(true);
onlyFirstBody.dataStorageHandle = 0xa17u;
onlyFirstBody.dataStorageHandleKey = "A17";
orphanReader.linkDataStorage(onlyFirstBody);
orphanReader.finalizeDataStorageLinks();
const DRW_DataStorageSection& orphanSection =
    orphanReader.m_dataStorageSections.front();
const bool hasOrphanDiagnostic = std::any_of(
    orphanSection.diagnostics.cbegin(), orphanSection.diagnostics.cend(),
    [](const DRW_DataStorageDiagnostic& diagnostic) {
        return diagnostic.code == "datastorage-orphan-record"
            && diagnostic.handle == 0xa18u;
    });
t.expect(orphanReader.m_dataStorageOrphanRecords == 1u
             && orphanSection.orphanRecordCount == 1u
             && hasOrphanDiagnostic,
         "parsed DataStorage finalization reports unattached record by handle");

std::vector<std::uint8_t> sourceMappedReaderBacking{0u};
dwgRW sourceMappedParent(nullptr);
DataStorageLinkTestReader sourceMappedReader(
    std::unique_ptr<dwgBuffer>(new dwgBuffer(
        sourceMappedReaderBacking.data(),
        sourceMappedReaderBacking.size())),
    &sourceMappedParent);
sourceMappedReader.setFormatVersion(DRW::AC1027);
sourceMappedReader.m_dataStorageSections.push_back(
    DRW_parseDataStorage(fixture.bytes, DRW::AC1027));
sourceMappedReader.addSourceFrame(0xa18u);
DRW_ModelerGeometry sourceMappedBody(DRW::E3DSOLID);
sourceMappedBody.setHasDataStorageBinaryData(true);
sourceMappedBody.dataStorageHandle = 0xa17u;
sourceMappedBody.dataStorageHandleKey = "A17";
sourceMappedReader.linkDataStorage(sourceMappedBody);
sourceMappedReader.finalizeDataStorageLinks();
const DRW_DataStorageSection& sourceMappedSection =
    sourceMappedReader.m_dataStorageSections.front();
const bool hasUnboundSourceDiagnostic = std::any_of(
    sourceMappedSection.diagnostics.cbegin(),
    sourceMappedSection.diagnostics.cend(),
    [](const DRW_DataStorageDiagnostic& diagnostic) {
        return diagnostic.code == "datastorage-unbound-source-frame" &&
            diagnostic.handle == 0xa18u && diagnostic.hasOffset &&
            diagnostic.kind ==
                DRW_DataStorageDiagnostic::Kind::Informational;
    });
t.expect(sourceMappedReader.m_dataStorageOrphanRecords == 0u &&
             sourceMappedSection.orphanRecordCount == 0u &&
             sourceMappedSection.unboundRecordCount == 1u &&
             hasUnboundSourceDiagnostic,
         "unlinked DataStorage record with a validated source handle is reported separately from a dangling record");

std::vector<std::uint8_t> invalidSourceMapReaderBacking{0u};
dwgRW invalidSourceMapParent(nullptr);
DataStorageLinkTestReader invalidSourceMapReader(
    std::unique_ptr<dwgBuffer>(new dwgBuffer(
        invalidSourceMapReaderBacking.data(),
        invalidSourceMapReaderBacking.size())),
    &invalidSourceMapParent);
invalidSourceMapReader.setFormatVersion(DRW::AC1027);
invalidSourceMapReader.m_dataStorageSections.push_back(
    DRW_parseDataStorage(fixture.bytes, DRW::AC1027));
invalidSourceMapReader.m_dwgSourceFrameIndexes.emplace(0xa18u, 0u);
invalidSourceMapReader.finalizeDataStorageLinks();
const DRW_DataStorageSection& invalidSourceMapSection =
    invalidSourceMapReader.m_dataStorageSections.front();
t.expect(invalidSourceMapReader.m_dataStorageOrphanRecords == 2u &&
             invalidSourceMapSection.orphanRecordCount == 2u &&
             invalidSourceMapSection.unboundRecordCount == 0u,
         "stale source-frame index cannot suppress DataStorage orphan diagnostics");

std::vector<std::uint8_t> mismatchReaderBacking{0u};
dwgRW mismatchParent(nullptr);
DataStorageLinkTestReader mismatchReader(
    std::unique_ptr<dwgBuffer>(new dwgBuffer(
        mismatchReaderBacking.data(), mismatchReaderBacking.size())),
    &mismatchParent);
mismatchReader.setFormatVersion(DRW::AC1027);
mismatchReader.m_dataStorageSections.push_back(
    DRW_parseDataStorage(fixture.bytes, DRW::AC1027));
DRW_ModelerGeometry mismatchedIdentity(DRW::E3DSOLID);
mismatchedIdentity.setHasDataStorageBinaryData(true);
mismatchedIdentity.dataStorageHandle = 0xa17u;
mismatchedIdentity.dataStorageHandleKey = "A18";
mismatchReader.linkDataStorage(mismatchedIdentity);
mismatchReader.finalizeDataStorageLinks();
const DRW_DataStorageSection& mismatchSection =
    mismatchReader.m_dataStorageSections.front();
t.expect(!mismatchedIdentity.hasDataStorageRecord
             && mismatchedIdentity.dataStorageData.empty()
             && mismatchReader.m_dataStorageLinkFailures == 1u
             && mismatchReader.m_dataStorageLinkedRecords.empty()
             && mismatchReader.m_dataStorageOrphanRecords == 2u
             && mismatchSection.orphanRecordCount == 2u,
         "DataStorage rejects conflicting lexical and numeric body identities atomically");

std::vector<std::uint8_t> duplicateReaderBacking{0u};
dwgRW duplicateParent(nullptr);
DataStorageLinkTestReader duplicateReader(
    std::unique_ptr<dwgBuffer>(new dwgBuffer(
        duplicateReaderBacking.data(), duplicateReaderBacking.size())),
    &duplicateParent);
duplicateReader.setFormatVersion(DRW::AC1027);
duplicateReader.m_dataStorageSections.push_back(
    DRW_parseDataStorage(fixture.bytes, DRW::AC1027));
DRW_ModelerGeometry firstClaim(DRW::E3DSOLID);
firstClaim.setHasDataStorageBinaryData(true);
firstClaim.dataStorageHandle = 0xa17u;
firstClaim.dataStorageHandleKey = "A17";
DRW_ModelerGeometry duplicateClaim(DRW::REGION);
duplicateClaim.setHasDataStorageBinaryData(true);
duplicateClaim.dataStorageHandle = 0xa17u;
duplicateClaim.dataStorageHandleKey = "A17";
duplicateReader.linkDataStorage(firstClaim);
duplicateReader.linkDataStorage(duplicateClaim);
duplicateReader.finalizeDataStorageLinks();
const DRW_DataStorageSection& duplicateSection =
    duplicateReader.m_dataStorageSections.front();
t.expect(firstClaim.hasDataStorageRecord
             && firstClaim.dataStorageData == payload
             && !duplicateClaim.hasDataStorageRecord
             && duplicateClaim.dataStorageData.empty()
             && duplicateReader.m_dataStorageLinkFailures == 1u
             && duplicateReader.m_dataStorageLinkedRecords.size() == 1u
             && duplicateReader.m_dataStorageOrphanRecords == 1u
             && duplicateSection.orphanRecordCount == 1u,
         "DataStorage rejects a second entity claim without stealing the first body link");
}

void testDataStorageBlobPages(TestContext& t) {
    BlobPageTestState state = makeBlobPageTestState();
    if (!testDataStorageBlobPageCapture(t, state))
        return;
    testDataStorageBlobPageSingleControls(t, state);
    testDataStorageBlobPageAggregateControls(t, state);
    testDataStorageBlobPageDirectControls(t, state);
}


void testDataStorageRecordCountAlignmentAnchors(TestContext& t) {
    struct WireRecord {
        std::uint64_t handle;
        std::string payload;
    };

    const auto roundUp = [](std::size_t value, std::size_t alignment) {
        return (value + alignment - 1u) & ~(alignment - 1u);
    };
    const auto checkProfile = [&t, &roundUp](
        const std::string& label, const std::vector<WireRecord>& records,
        const std::vector<std::size_t>& dataIndexOrder,
        std::uint32_t dataRegionAlignmentUnits) {
        constexpr std::size_t segmentIndexOffset = 64u;
        constexpr std::size_t segmentIndexSize = 128u;
        const std::size_t dataIndexEntriesEnd = 56u
            + records.size() * DRW_DataStorageConst::DATA_INDEX_ENTRY_SIZE;
        const std::size_t dataIndexSegmentSize = roundUp(dataIndexEntriesEnd, 64u);
        const std::size_t dataIndexOffset =
            segmentIndexOffset + segmentIndexSize;
        const std::size_t dataOffset = dataIndexOffset + dataIndexSegmentSize;
        const std::size_t dataRegionRelativeOffset =
            static_cast<std::size_t>(dataRegionAlignmentUnits) * 16u;
        const std::size_t minimumHeaderEnd =
            DRW_DataStorageConst::SEGMENT_HEADER_SIZE
            + records.size() * DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE;
        const std::size_t countDerivedAlignedBase =
            roundUp(minimumHeaderEnd, 16u);

        std::vector<std::size_t> payloadOffsets(records.size(), 0u);
        std::size_t payloadBytes = 0u;
        for (std::size_t index = 0; index < records.size(); ++index) {
            payloadOffsets[index] = payloadBytes;
            payloadBytes += 4u + records[index].payload.size();
        }
        const std::size_t dataSegmentSize =
            roundUp(dataRegionRelativeOffset + payloadBytes + 64u, 64u);
        const std::size_t blobOffset = dataOffset + dataSegmentSize;
        constexpr std::size_t blobSegmentSize = 192u;
        const std::size_t sectionSize = blobOffset + blobSegmentSize;
        const bool orderIsValid = dataIndexOrder.size() == records.size()
            && std::all_of(records.cbegin(), records.cend(),
                           [](const WireRecord& record) {
                               return !record.payload.empty();
                           });
        std::vector<bool> orderSeen(records.size(), false);
        for (const std::size_t recordIndex : dataIndexOrder) {
            if (recordIndex >= records.size() || orderSeen[recordIndex])
                continue;
            orderSeen[recordIndex] = true;
        }
        const bool orderIsPermutation = orderIsValid
            && std::all_of(orderSeen.cbegin(), orderSeen.cend(),
                           [](bool seen) { return seen; });
        if (!orderIsPermutation
            || dataRegionRelativeOffset <= countDerivedAlignedBase
            || dataIndexSegmentSize < dataIndexEntriesEnd) {
            t.expect(false, label + " has a distinct, bounded explicit anchor");
            return;
        }

        std::vector<std::uint8_t> bytes(sectionSize, 0u);
        const auto putU16 = [&bytes](std::size_t offset, std::uint16_t value) {
            bytes[offset] = static_cast<std::uint8_t>(value & 0xffu);
            bytes[offset + 1u] = static_cast<std::uint8_t>(value >> 8u);
        };
        const auto putU32 = [&bytes](std::size_t offset, std::uint32_t value) {
            for (unsigned byte = 0; byte < 4u; ++byte)
                bytes[offset + byte] =
                    static_cast<std::uint8_t>(value >> (byte * 8u));
        };
        const auto putU64 = [&putU32](std::size_t offset, std::uint64_t value) {
            putU32(offset, static_cast<std::uint32_t>(value));
            putU32(offset + 4u, static_cast<std::uint32_t>(value >> 32u));
        };
        const auto putSegment = [&bytes, &putU16, &putU32](
            std::size_t offset, const char* name, std::uint32_t index,
            std::size_t size, std::uint32_t objectDataAlignmentOffset) {
            putU16(offset, DRW_DataStorageConst::SEGMENT_SIGNATURE);
            for (std::size_t byte = 0; byte < 6u; ++byte)
                bytes[offset + 2u + byte] =
                    static_cast<std::uint8_t>(name[byte]);
            putU32(offset + 8u, index);
            putU32(offset + 16u, static_cast<std::uint32_t>(size));
            putU32(offset + 24u, 1u);
            putU32(offset + 36u, objectDataAlignmentOffset);
        };

        putU32(4u, DRW_DataStorageConst::HEADER_SIZE);
        putU32(12u, 1u);
        putU32(20u, 1u);
        putU32(24u, static_cast<std::uint32_t>(segmentIndexOffset));
        putU32(32u, 4u);
        putU32(36u, UINT32_MAX);
        putU32(40u, 1u);
        putU32(44u, UINT32_MAX);
        putU32(48u, UINT32_MAX);
        putU32(52u, static_cast<std::uint32_t>(sectionSize));

        const std::array<std::tuple<std::size_t, const char*, std::size_t>, 4>
            segments{{
                {segmentIndexOffset, "segidx", segmentIndexSize},
                {dataIndexOffset, "datidx", dataIndexSegmentSize},
                {dataOffset, "_data_", dataSegmentSize},
                {blobOffset, "blob01", blobSegmentSize}}};
        for (std::size_t index = 0; index < segments.size(); ++index) {
            const std::size_t offset = std::get<0>(segments[index]);
            const std::size_t size = std::get<2>(segments[index]);
            putSegment(offset, std::get<1>(segments[index]),
                       static_cast<std::uint32_t>(index), size,
                       index == 2u ? dataRegionAlignmentUnits : 0u);
            const std::size_t segmentIndexEntry = segmentIndexOffset
                + DRW_DataStorageConst::SEGMENT_HEADER_SIZE
                + index * DRW_DataStorageConst::SEGMENT_INDEX_ENTRY_SIZE;
            putU64(segmentIndexEntry, offset);
            putU32(segmentIndexEntry + 8u, static_cast<std::uint32_t>(size));
        }

        const std::size_t dataIndexHeader = dataIndexOffset
            + DRW_DataStorageConst::SEGMENT_HEADER_SIZE;
        putU32(dataIndexHeader, static_cast<std::uint32_t>(records.size()));
        for (std::size_t row = 0; row < dataIndexOrder.size(); ++row) {
            const std::size_t recordIndex = dataIndexOrder[row];
            const std::size_t entry = dataIndexHeader + 8u
                + row * DRW_DataStorageConst::DATA_INDEX_ENTRY_SIZE;
            putU32(entry, 2u);
            putU32(entry + 4u, static_cast<std::uint32_t>(
                recordIndex * DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE));
            putU32(entry + 8u, 0u);
        }

        const std::size_t recordHeaders = dataOffset
            + DRW_DataStorageConst::SEGMENT_HEADER_SIZE;
        const std::size_t dataRegion =
            dataOffset + dataRegionRelativeOffset;
        std::fill(bytes.begin() + static_cast<std::ptrdiff_t>(
                      recordHeaders + records.size()
                          * DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE),
                  bytes.begin() + static_cast<std::ptrdiff_t>(dataRegion), 0xe7u);
        for (std::size_t index = 0; index < records.size(); ++index) {
            const std::size_t header = recordHeaders
                + index * DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE;
            putU32(header, DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE);
            putU64(header + 8u, records[index].handle);
            putU32(header + 16u,
                   static_cast<std::uint32_t>(payloadOffsets[index]));

            const std::size_t payload = dataRegion + payloadOffsets[index];
            putU32(payload,
                   static_cast<std::uint32_t>(records[index].payload.size()));
            std::copy(records[index].payload.begin(),
                      records[index].payload.end(),
                      bytes.begin() + static_cast<std::ptrdiff_t>(payload + 4u));
        }

        const DRW_DataStorageSection parsed =
            DRW_parseDataStorage(bytes, DRW::AC1027);
        const bool exactAnchor = parsed.segments.size() == 4u
            && parsed.segments[2].objectDataAlignmentOffset
                == dataRegionAlignmentUnits
            && parsed.segments[2].offset + dataRegionRelativeOffset
                == dataRegion;
        bool exactAssociations = parsed.records.size() == records.size();
        for (const WireRecord& expected : records) {
            const DRW_DataStorageRecord* actual =
                parsed.findRecordByHandle(expected.handle);
            const std::vector<std::uint8_t> expectedPayload(
                expected.payload.begin(), expected.payload.end());
            exactAssociations = exactAssociations && actual != nullptr
                && !actual->isBlobReference && actual->payload == expectedPayload;
        }
        bool exactEntityLinks = records.empty();
        if (!records.empty()) {
            std::vector<std::uint8_t> readerBacking{0u};
            dwgRW parent(nullptr);
            DataStorageLinkTestReader reader(
                std::unique_ptr<dwgBuffer>(new dwgBuffer(
                    readerBacking.data(), readerBacking.size())),
                &parent);
            reader.setFormatVersion(DRW::AC1027);
            reader.m_dataStorageSections.push_back(parsed);

            std::vector<std::unique_ptr<DRW_ModelerGeometry>> modelers;
            modelers.reserve(records.size());
            for (std::size_t index = 0; index < records.size(); ++index) {
                const DRW_DataStorageRecord* record =
                    parsed.findRecordByHandle(records[index].handle);
                if (record == nullptr)
                    continue;
                std::unique_ptr<DRW_ModelerGeometry> modeler(
                    new DRW_ModelerGeometry(DRW::E3DSOLID));
                modeler->handle = 0xb000u + index;
                modeler->setHasDataStorageBinaryData(true);
                modeler->dataStorageHandle = records[index].handle;
                modeler->dataStorageHandleKey = record->handleKey;
                reader.linkDataStorage(*modeler);
                modelers.push_back(std::move(modeler));
            }
            reader.finalizeDataStorageLinks();
            exactEntityLinks = modelers.size() == records.size()
                && reader.m_dataStorageLinkFailures == 0u
                && reader.m_dataStorageLinkedRecords.size() == records.size()
                && reader.m_dataStorageOrphanRecords == 0u;
            for (std::size_t index = 0; index < modelers.size(); ++index) {
                const std::vector<std::uint8_t> expectedPayload(
                    records[index].payload.begin(), records[index].payload.end());
                exactEntityLinks = exactEntityLinks
                    && modelers[index]->hasDataStorageRecord
                    && modelers[index]->dataStorageHandle
                        == records[index].handle
                    && modelers[index]->dataStorageData == expectedPayload;
            }
        }
        t.expect(exactAnchor
                     && countDerivedAlignedBase < dataRegionRelativeOffset,
                 label + " uses the explicit anchor beyond count-derived alignment");
        t.expect(!parsed.parseFailed && parsed.structurallyValid
                     && parsed.replayAllowed && exactAssociations,
                 label + " preserves every handle/payload association");
        t.expect(exactEntityLinks,
                 label + " links every modeler entity to its exact payload");

        if (records.size() == 4u) {
            putU32(40u, 0u); // Point the header's DataIndex slot at segidx.
            const DRW_DataStorageSection rejectedDataIndexKind =
                DRW_parseDataStorage(bytes, DRW::AC1027);
            const bool hasDataIndexKindDiagnostic = std::any_of(
                rejectedDataIndexKind.diagnostics.cbegin(),
                rejectedDataIndexKind.diagnostics.cend(),
                [](const DRW_DataStorageDiagnostic& diagnostic) {
                    return diagnostic.code
                        == "datastorage-data-index-kind-invalid";
                });
            t.expect(!rejectedDataIndexKind.structurallyValid
                         && !rejectedDataIndexKind.replayAllowed
                         && rejectedDataIndexKind.dataIndexEntries.empty()
                         && rejectedDataIndexKind.records.empty()
                         && hasDataIndexKindDiagnostic,
                     "DataStorage rejects a header DataIndex reference to the segment-index segment");
            putU32(40u, 1u);

            // A DataIndex row must target a data-record segment, not a Blob01
            // page. Give the Blob01 segment bytes that are plausible as a
            // record header/payload so the role check—not incidental bounds—
            // is what rejects the association.
            constexpr std::size_t invalidRow = 2u;
            const std::size_t invalidEntry = dataIndexHeader + 8u
                + invalidRow * DRW_DataStorageConst::DATA_INDEX_ENTRY_SIZE;
            const std::uint64_t rejectedBlobHandle =
                records[dataIndexOrder[invalidRow]].handle;
            const std::size_t blobRecordHeader = blobOffset
                + DRW_DataStorageConst::SEGMENT_HEADER_SIZE;
            const std::size_t blobRecordPayload = blobOffset + 128u;
            putU32(blobOffset + 36u, 8u);
            putU32(invalidEntry, 3u);
            putU32(invalidEntry + 4u, 0u);
            putU32(blobRecordHeader,
                   DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE);
            putU32(blobRecordHeader + 4u, 1u);
            putU64(blobRecordHeader + 8u, 0xbad01u);
            putU32(blobRecordHeader + 16u, 0u);
            putU32(blobRecordPayload, 4u);
            putU32(blobRecordPayload + 4u, 0xa1b2c3d4u);
            const DRW_DataStorageSection rejectedBlobTarget =
                DRW_parseDataStorage(bytes, DRW::AC1027);
            const bool hasBlobTargetDiagnostic = std::any_of(
                rejectedBlobTarget.diagnostics.cbegin(),
                rejectedBlobTarget.diagnostics.cend(),
                [](const DRW_DataStorageDiagnostic& diagnostic) {
                    return diagnostic.code
                        == "datastorage-record-segment-kind-invalid";
                });
            bool validBlobNeighborsRetained =
                rejectedBlobTarget.records.size() == records.size() - 1u
                && rejectedBlobTarget.findRecordByHandle(rejectedBlobHandle)
                    == nullptr;
            for (std::size_t index = 0;
                 validBlobNeighborsRetained && index < records.size(); ++index) {
                if (index == dataIndexOrder[invalidRow])
                    continue;
                const DRW_DataStorageRecord* retained =
                    rejectedBlobTarget.findRecordByHandle(records[index].handle);
                const std::vector<std::uint8_t> expectedPayload(
                    records[index].payload.begin(), records[index].payload.end());
                validBlobNeighborsRetained = retained != nullptr
                    && retained->payload == expectedPayload;
            }
            t.expect(!rejectedBlobTarget.structurallyValid
                         && !rejectedBlobTarget.replayAllowed
                         && hasBlobTargetDiagnostic
                         && validBlobNeighborsRetained,
                     "DataStorage rejects DataIndex rows targeting Blob01 while retaining valid data records");
            putU32(blobOffset + 36u, 0u);
            putU32(invalidEntry, 2u);
            putU32(invalidEntry + 4u, static_cast<std::uint32_t>(
                dataIndexOrder[invalidRow]
                * DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE));

            // ODA §24.2.2.2 reserves segment index zero for a stub row. It
            // remains ignorable even when its unused offset/schema fields are
            // nonzero; the other valid rows should still be parsed.
            const std::uint64_t stubbedHandle =
                records[dataIndexOrder[invalidRow]].handle;
            putU32(invalidEntry, 0u);
            putU32(invalidEntry + 4u, UINT32_MAX);
            putU32(invalidEntry + 8u, 0x77u);
            const DRW_DataStorageSection ignoredStubRow =
                DRW_parseDataStorage(bytes, DRW::AC1027);
            const bool hasUnexpectedStubDiagnostic = std::any_of(
                ignoredStubRow.diagnostics.cbegin(),
                ignoredStubRow.diagnostics.cend(),
                [](const DRW_DataStorageDiagnostic& diagnostic) {
                    return diagnostic.code
                        == "datastorage-record-segment-kind-invalid";
                });
            bool validStubNeighborsRetained =
                !ignoredStubRow.parseFailed
                && ignoredStubRow.structurallyValid
                && ignoredStubRow.replayAllowed
                && ignoredStubRow.records.size() == records.size() - 1u
                && ignoredStubRow.findRecordByHandle(stubbedHandle) == nullptr
                && !hasUnexpectedStubDiagnostic;
            for (std::size_t index = 0;
                 validStubNeighborsRetained && index < records.size(); ++index) {
                if (index == dataIndexOrder[invalidRow])
                    continue;
                const DRW_DataStorageRecord* retained =
                    ignoredStubRow.findRecordByHandle(records[index].handle);
                const std::vector<std::uint8_t> expectedPayload(
                    records[index].payload.begin(), records[index].payload.end());
                validStubNeighborsRetained = retained != nullptr
                    && retained->payload == expectedPayload;
            }
            t.expect(validStubNeighborsRetained,
                     "DataStorage ignores a nonzero segment-index-zero stub row and retains valid data records");
            putU32(invalidEntry, 2u);
            putU32(invalidEntry + 4u, static_cast<std::uint32_t>(
                dataIndexOrder[invalidRow]
                * DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE));
            putU32(invalidEntry + 8u, 0u);

            // Point one DataIndex row at the object-data region itself. This
            // is physically inside the segment but is not a record-header
            // location; it must not be decoded as a header or payload anchor.
            putU32(invalidEntry + 4u, static_cast<std::uint32_t>(
                dataRegionRelativeOffset
                - DRW_DataStorageConst::SEGMENT_HEADER_SIZE));
            const DRW_DataStorageSection rejectedHeaderReference =
                DRW_parseDataStorage(bytes, DRW::AC1027);
            const bool hasHeaderBoundsDiagnostic = std::any_of(
                rejectedHeaderReference.diagnostics.cbegin(),
                rejectedHeaderReference.diagnostics.cend(),
                [](const DRW_DataStorageDiagnostic& diagnostic) {
                    return diagnostic.code
                        == "datastorage-record-header-outside-data-region";
                });
            const std::uint64_t rejectedHandle =
                records[dataIndexOrder[invalidRow]].handle;
            bool validNeighborsRetained =
                rejectedHeaderReference.records.size() == records.size() - 1u
                && rejectedHeaderReference.findRecordByHandle(rejectedHandle)
                    == nullptr;
            for (std::size_t index = 0;
                 validNeighborsRetained && index < records.size(); ++index) {
                if (index == dataIndexOrder[invalidRow])
                    continue;
                const DRW_DataStorageRecord* retained =
                    rejectedHeaderReference.findRecordByHandle(
                        records[index].handle);
                const std::vector<std::uint8_t> expectedPayload(
                    records[index].payload.begin(), records[index].payload.end());
                validNeighborsRetained = retained != nullptr
                    && retained->payload == expectedPayload;
            }
            t.expect(!rejectedHeaderReference.structurallyValid
                         && !rejectedHeaderReference.replayAllowed
                         && hasHeaderBoundsDiagnostic
                         && validNeighborsRetained,
                     "DataIndex row into payload region is rejected without losing adjacent valid records");

            // An in-range DataIndex header can still claim a payload start
            // inside a different record. Keep the declared boundary, reject
            // the overlapping records, and do not reinterpret either byte
            // range as a plausible record. The independently bounded records
            // on either side remain available for diagnostics only.
            const std::size_t falseRecordHeader = recordHeaders
                + records.size()
                    * DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE;
            putU32(falseRecordHeader,
                   DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE);
            putU32(falseRecordHeader + 4u, 1u);
            putU64(falseRecordHeader + 8u, 0xfadeu);
            putU32(falseRecordHeader + 16u,
                   static_cast<std::uint32_t>(payloadOffsets[1] + 4u));
            putU32(invalidEntry + 4u, static_cast<std::uint32_t>(
                falseRecordHeader
                - dataOffset
                - DRW_DataStorageConst::SEGMENT_HEADER_SIZE));
            const DRW_DataStorageSection overlappingRecordBoundary =
                DRW_parseDataStorage(bytes, DRW::AC1027);
            const DRW_DataStorageRecord* firstUnambiguous =
                overlappingRecordBoundary.findRecordByHandle(records[0].handle);
            const DRW_DataStorageRecord* secondUnambiguous =
                overlappingRecordBoundary.findRecordByHandle(records[2].handle);
            const bool hasOverlappingRecordDiagnostic = std::any_of(
                overlappingRecordBoundary.diagnostics.cbegin(),
                overlappingRecordBoundary.diagnostics.cend(),
                [](const DRW_DataStorageDiagnostic& diagnostic) {
                    return diagnostic.code
                        == "datastorage-record-payload-out-of-record";
                });
            const bool hasFalseRecordDiagnostic = std::any_of(
                overlappingRecordBoundary.diagnostics.cbegin(),
                overlappingRecordBoundary.diagnostics.cend(),
                [](const DRW_DataStorageDiagnostic& diagnostic) {
                    return diagnostic.code
                        == "datastorage-record-inline-size-over-limit";
                });
            t.expect(!overlappingRecordBoundary.structurallyValid
                         && !overlappingRecordBoundary.replayAllowed
                         && overlappingRecordBoundary.records.size() == 2u
                         && firstUnambiguous != nullptr
                         && firstUnambiguous->payload
                             == std::vector<std::uint8_t>(
                                 records[0].payload.begin(),
                                 records[0].payload.end())
                         && secondUnambiguous != nullptr
                         && secondUnambiguous->payload
                             == std::vector<std::uint8_t>(
                                 records[2].payload.begin(),
                                 records[2].payload.end())
                         && overlappingRecordBoundary.findRecordByHandle(
                                records[1].handle) == nullptr
                         && overlappingRecordBoundary.findRecordByHandle(
                                records[3].handle) == nullptr
                         && overlappingRecordBoundary.findRecordByHandle(
                                0xfadeu) == nullptr
                         && hasOverlappingRecordDiagnostic
                         && hasFalseRecordDiagnostic,
                     "DataStorage refuses an in-range overlapping record boundary and retains only independently bounded neighbors");
        }
    };

    const std::vector<WireRecord> noRecords;
    const std::vector<WireRecord> oneRecord{{0xa401u, "NEXT_RECORD_SENTINEL"}};
    const std::vector<WireRecord> fourRecords{{
        {0xa501u, "first-record"},
        {0xa502u, "second-record"},
        {0xa503u, "third-record"},
        {0xa504u, "NEXT_RECORD_SENTINEL"}}};
    std::vector<WireRecord> twelveRecords;
    for (std::size_t index = 0; index < 12u; ++index) {
        twelveRecords.push_back({
            0xa600u + index,
            index == 11u ? "NEXT_RECORD_SENTINEL"
                         : "record-" + std::to_string(index)});
    }

    checkProfile("empty DataStorage record index", noRecords, {}, 4u);
    checkProfile("single-record DataStorage index", oneRecord, {0u}, 6u);
    checkProfile("four-record DataStorage index", fourRecords,
                 {2u, 0u, 3u, 1u}, 12u);
    checkProfile("twelve-record DataStorage index", twelveRecords,
                 {7u, 0u, 11u, 3u, 8u, 1u, 10u, 5u, 2u, 9u, 4u, 6u},
                 20u);
}
}
