namespace {
std::vector<std::uint8_t> makeLocalDataStorageRecordsAcDsBytes(
    const std::vector<LocalDataStorageWireRecord>& records,
    std::vector<std::size_t> dataIndexOrder = {}, bool growInlineSegment = false) {
    constexpr std::size_t headerSize = 56u;
    constexpr std::size_t segmentIndexOffset = 64u;
    constexpr std::size_t indexSegmentSize = 128u;
    constexpr std::size_t dataIndexOffset =
        segmentIndexOffset + indexSegmentSize;
    constexpr std::size_t dataOffset = dataIndexOffset + indexSegmentSize;
    std::size_t dataSegmentSize = 256u;
    if (records.empty() || records.size() > 4u)
        return {};
    if (dataIndexOrder.empty()) {
        dataIndexOrder.resize(records.size());
        for (std::size_t index = 0; index < records.size(); ++index)
            dataIndexOrder[index] = index;
    }
    if (dataIndexOrder.size() != records.size())
        return {};
    std::vector<bool> rowSeen(records.size(), false);
    for (const std::size_t row : dataIndexOrder) {
        if (row >= records.size() || rowSeen[row]
            || records[row].payload.empty())
            return {};
        rowSeen[row] = true;
    }
    const std::size_t recordHeaderBytes = records.size()
        * DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE;
    const std::size_t dataRegionRelativeOffset =
        (DRW_DataStorageConst::SEGMENT_HEADER_SIZE + recordHeaderBytes + 15u)
        & ~std::size_t{15u};
    std::size_t payloadByteCount = 0;
    // Preserve every existing small fixture byte by default. The opt-in
    // native witness route may carry bounded, genuine inline SAB records.
    const std::size_t payloadRegionSize = growInlineSegment
        ? records.size() * (4u + DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE)
        : dataSegmentSize - dataRegionRelativeOffset;
    for (const LocalDataStorageWireRecord& record : records) {
        if (record.payload.size() > UINT32_MAX
            || (growInlineSegment && record.payload.size()
                > DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE)
            || payloadByteCount > payloadRegionSize
            || 4u > payloadRegionSize - payloadByteCount
            || record.payload.size()
                > payloadRegionSize - payloadByteCount - 4u)
            return {};
        payloadByteCount += 4u + record.payload.size();
    }
    if (growInlineSegment)
        dataSegmentSize = std::max(dataSegmentSize,
            (dataRegionRelativeOffset + payloadByteCount + 63u) & ~std::size_t{63u});
    const std::size_t sectionSize = dataOffset + dataSegmentSize;

    std::vector<std::uint8_t> bytes(sectionSize, 0u);
    const auto putU16 = [&bytes](std::size_t offset, std::uint16_t value) {
        bytes[offset] = static_cast<std::uint8_t>(value);
        bytes[offset + 1u] = static_cast<std::uint8_t>(value >> 8u);
    };
    const auto putU32 = [&bytes](std::size_t offset, std::uint32_t value) {
        for (unsigned byte = 0; byte < 4u; ++byte)
            bytes[offset + byte] =
                static_cast<std::uint8_t>(value >> (byte * 8u));
    };
    const auto putU64 = [&bytes](std::size_t offset, std::uint64_t value) {
        for (unsigned byte = 0; byte < 8u; ++byte)
            bytes[offset + byte] =
                static_cast<std::uint8_t>(value >> (byte * 8u));
    };
    const auto putSegment = [&bytes, &putU16, &putU32](
        std::size_t offset, const char* name, std::uint32_t index,
        std::size_t segmentSize) {
        putU16(offset, DRW_DataStorageConst::SEGMENT_SIGNATURE);
        for (std::size_t byte = 0; byte < 6u; ++byte)
            bytes[offset + 2u + byte] =
                static_cast<std::uint8_t>(name[byte]);
        putU32(offset + 8u, index);
        putU32(offset + 16u, static_cast<std::uint32_t>(segmentSize));
        putU32(offset + 24u, 1u);
        std::fill(bytes.begin() + static_cast<std::ptrdiff_t>(offset + 40u),
                  bytes.begin() + static_cast<std::ptrdiff_t>(offset + 48u),
                  0x55u);
    };

    putU32(4u, static_cast<std::uint32_t>(headerSize));
    putU32(12u, 1u);
    putU32(20u, 1u);
    putU32(24u, static_cast<std::uint32_t>(segmentIndexOffset));
    putU32(32u, 3u);
    putU32(36u, UINT32_MAX);
    putU32(40u, 1u);
    putU32(44u, UINT32_MAX);
    putU32(48u, UINT32_MAX);
    putU32(52u, static_cast<std::uint32_t>(sectionSize));

    const std::array<std::tuple<std::size_t, const char*, std::size_t>, 3>
        segments{{
            {segmentIndexOffset, "segidx", indexSegmentSize},
            {dataIndexOffset, "datidx", indexSegmentSize},
            {dataOffset, "_data_", dataSegmentSize}}};
    for (std::size_t index = 0; index < segments.size(); ++index) {
        const std::size_t offset = std::get<0>(segments[index]);
        const std::size_t segmentSize = std::get<2>(segments[index]);
        putSegment(offset, std::get<1>(segments[index]),
                   static_cast<std::uint32_t>(index), segmentSize);
        const std::size_t indexEntry = segmentIndexOffset + 48u + index * 12u;
        putU64(indexEntry, offset);
        putU32(indexEntry + 8u, static_cast<std::uint32_t>(segmentSize));
    }
    // The object-data base is expressed in 16-byte units from the segment
    // start. Keep it consistent with the aligned record-header region below;
    // a zero value would point inside the segment header and is malformed.
    putU32(dataOffset + 36u,
           static_cast<std::uint32_t>(dataRegionRelativeOffset / 16u));

    putU32(dataIndexOffset + 48u,
           static_cast<std::uint32_t>(records.size()));
    putU32(dataIndexOffset + 52u, 0u);
    for (std::size_t index = 0; index < dataIndexOrder.size(); ++index) {
        const std::size_t recordIndex = dataIndexOrder[index];
        const std::size_t dataIndexEntry =
            dataIndexOffset + 56u + index * DRW_DataStorageConst::DATA_INDEX_ENTRY_SIZE;
        putU32(dataIndexEntry, 2u);
        putU32(dataIndexEntry + 4u, static_cast<std::uint32_t>(
            recordIndex * DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE));
        putU32(dataIndexEntry + 8u, records[recordIndex].schemaIndex);
    }

    std::size_t payloadLocalOffset = 0u;
    for (std::size_t index = 0; index < records.size(); ++index) {
        const std::size_t recordHeader = dataOffset + 48u
            + index * DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE;
        putU32(recordHeader, DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE);
        putU64(recordHeader + 8u, records[index].handle);
        putU32(recordHeader + 16u,
               static_cast<std::uint32_t>(payloadLocalOffset));

        const std::size_t payloadRecord = dataOffset
            + dataRegionRelativeOffset + payloadLocalOffset;
        putU32(payloadRecord,
               static_cast<std::uint32_t>(records[index].payload.size()));
        std::copy(records[index].payload.begin(), records[index].payload.end(),
                  bytes.begin() + static_cast<std::ptrdiff_t>(payloadRecord + 4u));
        payloadLocalOffset += 4u + records[index].payload.size();
    }
    return bytes;
}

std::vector<std::uint8_t> makeLocalDataStorageRecordAcDsBytes(
    std::uint32_t recordHandle, std::uint32_t schemaIndex,
    const std::vector<std::uint8_t>& payload) {
    return makeLocalDataStorageRecordsAcDsBytes(
        {{recordHandle, schemaIndex, payload}});
}

struct LocalDataStorageBlobVector {
    std::vector<std::uint8_t> bytes;
    std::uint64_t firstPageHeaderOffset = 0;
    std::uint64_t secondPageHeaderOffset = 0;
    std::uint64_t firstPageReferenceOffset = 0;
};

LocalDataStorageBlobVector makeLocalDataStorageThresholdBlobVector(
    const std::vector<std::uint8_t>& inlinePayload,
    const std::vector<std::uint8_t>& blobPayload) {
    using namespace DRW_DataStorageConst;
    constexpr std::size_t headerSize = 56u;
    constexpr std::size_t segmentIndexOffset = 64u;
    constexpr std::size_t indexSegmentSize = 128u;
    constexpr std::size_t dataIndexOffset = segmentIndexOffset
        + indexSegmentSize;
    constexpr std::size_t dataOffset = dataIndexOffset + indexSegmentSize;
    constexpr std::size_t dataRecordCount = 2u;
    constexpr std::size_t dataRegionRelativeOffset =
        (SEGMENT_HEADER_SIZE + dataRecordCount * DATA_RECORD_HEADER_SIZE + 15u)
        & ~std::size_t{15u};
    constexpr std::size_t firstPageSize = 0x20000u;
    if (inlinePayload.size() != DATA_RECORD_INLINE_MAX_SIZE
        || blobPayload.size() != DATA_RECORD_INLINE_MAX_SIZE + 1u
        || blobPayload.size() <= firstPageSize)
        return {};

    const std::size_t blobDescriptorSize = DATA_BLOB_REFERENCE_FIXED_SIZE
        + 2u * DATA_BLOB_PAGE_ENTRY_SIZE;
    const std::size_t directRecordSize = 4u + inlinePayload.size();
    const std::size_t blobRecordSize = 4u + blobDescriptorSize;
    const std::size_t dataSegmentSize =
        (dataRegionRelativeOffset + directRecordSize + blobRecordSize + 63u)
        & ~std::size_t{63u};
    const std::size_t secondPageSize = blobPayload.size() - firstPageSize;
    const std::size_t firstBlobSegmentSize =
        (SEGMENT_HEADER_SIZE + DATA_BLOB_PAGE_HEADER_SIZE + firstPageSize + 63u)
        & ~std::size_t{63u};
    const std::size_t secondBlobSegmentSize =
        (SEGMENT_HEADER_SIZE + DATA_BLOB_PAGE_HEADER_SIZE + secondPageSize + 63u)
        & ~std::size_t{63u};
    const std::size_t firstBlobOffset = dataOffset + dataSegmentSize;
    const std::size_t secondBlobOffset = firstBlobOffset + firstBlobSegmentSize;
    const std::size_t sectionSize = secondBlobOffset + secondBlobSegmentSize;
    if (sectionSize > std::numeric_limits<std::uint32_t>::max())
        return {};

    LocalDataStorageBlobVector result;
    result.bytes.resize(sectionSize, 0u);
    std::vector<std::uint8_t>& bytes = result.bytes;
    const auto putU16 = [&bytes](std::size_t offset, std::uint16_t value) {
        bytes[offset] = static_cast<std::uint8_t>(value);
        bytes[offset + 1u] = static_cast<std::uint8_t>(value >> 8u);
    };
    const auto putU32 = [&bytes](std::size_t offset, std::uint32_t value) {
        for (unsigned byte = 0; byte < 4u; ++byte)
            bytes[offset + byte] = static_cast<std::uint8_t>(value >> (byte * 8u));
    };
    const auto putU64 = [&putU32](std::size_t offset, std::uint64_t value) {
        putU32(offset, static_cast<std::uint32_t>(value));
        putU32(offset + 4u, static_cast<std::uint32_t>(value >> 32u));
    };
    const auto putSegment = [&bytes, &putU16, &putU32](
        std::size_t offset, const char* name, std::uint32_t index,
        std::size_t segmentSize) {
        putU16(offset, SEGMENT_SIGNATURE);
        for (std::size_t byte = 0; byte < 6u; ++byte)
            bytes[offset + 2u + byte] = static_cast<std::uint8_t>(name[byte]);
        putU32(offset + 8u, index);
        putU32(offset + 16u, static_cast<std::uint32_t>(segmentSize));
        putU32(offset + 24u, 1u);
        std::fill(bytes.begin() + static_cast<std::ptrdiff_t>(offset + 40u),
                  bytes.begin() + static_cast<std::ptrdiff_t>(offset + 48u),
                  0x55u);
    };

    putU32(4u, static_cast<std::uint32_t>(headerSize));
    putU32(12u, 1u);
    putU32(20u, 1u);
    putU32(24u, static_cast<std::uint32_t>(segmentIndexOffset));
    putU32(32u, 5u);
    putU32(36u, UINT32_MAX);
    putU32(40u, 1u);
    putU32(44u, UINT32_MAX);
    putU32(48u, UINT32_MAX);
    putU32(52u, static_cast<std::uint32_t>(sectionSize));

    const std::array<std::tuple<std::size_t, const char*, std::size_t>, 5>
        segments{{
            {segmentIndexOffset, "segidx", indexSegmentSize},
            {dataIndexOffset, "datidx", indexSegmentSize},
            {dataOffset, "_data_", dataSegmentSize},
            {firstBlobOffset, "blob01", firstBlobSegmentSize},
            {secondBlobOffset, "blob01", secondBlobSegmentSize}}};
    for (std::size_t index = 0; index < segments.size(); ++index) {
        const std::size_t offset = std::get<0>(segments[index]);
        const std::size_t segmentSize = std::get<2>(segments[index]);
        putSegment(offset, std::get<1>(segments[index]),
                   static_cast<std::uint32_t>(index), segmentSize);
        const std::size_t indexEntry = segmentIndexOffset + 48u + index * 12u;
        putU64(indexEntry, offset);
        putU32(indexEntry + 8u, static_cast<std::uint32_t>(segmentSize));
    }
    putU32(dataOffset + 36u,
           static_cast<std::uint32_t>(dataRegionRelativeOffset / 16u));

    putU32(dataIndexOffset + 48u, 2u);
    putU32(dataIndexOffset + 52u, 0u);
    const std::size_t blobRecordHeaderLocalOffset = DATA_RECORD_HEADER_SIZE;
    const std::size_t blobRecordLocalOffset = directRecordSize;
    // Deliberately index the blob record before the direct record. The parser
    // must derive payload boundaries from sorted offsets, not index order.
    const std::array<std::tuple<std::size_t, std::size_t>, 2> dataIndexRows{{
        {blobRecordHeaderLocalOffset, blobRecordLocalOffset}, {0u, 0u}}};
    for (std::size_t index = 0; index < dataIndexRows.size(); ++index) {
        const std::size_t entry = dataIndexOffset + 56u
            + index * DATA_INDEX_ENTRY_SIZE;
        putU32(entry, 2u);
        putU32(entry + 4u, static_cast<std::uint32_t>(
                               std::get<0>(dataIndexRows[index])));
        putU32(entry + 8u, 1u);
    }

    const std::size_t directHeader = dataOffset + 48u;
    putU32(directHeader, DATA_RECORD_HEADER_SIZE);
    putU32(directHeader + 4u, 1u);
    putU64(directHeader + 8u, 0x700u);
    putU32(directHeader + 16u, 0u);
    const std::size_t blobHeader = directHeader + DATA_RECORD_HEADER_SIZE;
    putU32(blobHeader, DATA_RECORD_HEADER_SIZE);
    putU32(blobHeader + 4u, 1u);
    putU64(blobHeader + 8u, 0x701u);
    putU32(blobHeader + 16u, static_cast<std::uint32_t>(blobRecordLocalOffset));

    const std::size_t directRecord = dataOffset + dataRegionRelativeOffset;
    putU32(directRecord, static_cast<std::uint32_t>(inlinePayload.size()));
    std::copy(inlinePayload.begin(), inlinePayload.end(),
              bytes.begin() + static_cast<std::ptrdiff_t>(directRecord + 4u));
    const std::size_t blobRecord = directRecord + blobRecordLocalOffset;
    putU32(blobRecord, DATA_BLOB_REFERENCE_MARKER);
    const std::size_t blobDescriptor = blobRecord + 4u;
    putU64(blobDescriptor, blobPayload.size());
    putU32(blobDescriptor + 8u, 2u);
    putU32(blobDescriptor + 12u, static_cast<std::uint32_t>(blobDescriptorSize));
    putU32(blobDescriptor + 16u, static_cast<std::uint32_t>(firstPageSize));
    putU32(blobDescriptor + 20u, static_cast<std::uint32_t>(secondPageSize));
    putU32(blobDescriptor + 24u, 0u);
    putU32(blobDescriptor + 28u, 0u);
    result.firstPageReferenceOffset = blobDescriptor
        + DATA_BLOB_REFERENCE_FIXED_SIZE;
    putU32(result.firstPageReferenceOffset, 3u);
    putU32(result.firstPageReferenceOffset + 4u,
           static_cast<std::uint32_t>(firstPageSize));
    putU32(result.firstPageReferenceOffset + DATA_BLOB_PAGE_ENTRY_SIZE, 4u);
    putU32(result.firstPageReferenceOffset + DATA_BLOB_PAGE_ENTRY_SIZE + 4u,
           static_cast<std::uint32_t>(secondPageSize));

    const auto writeBlobPage = [&](std::size_t segmentOffset,
                                   std::uint64_t startOffset,
                                   std::int32_t pageIndex,
                                   const std::uint8_t* pageBytes,
                                   std::size_t pageLength) {
        const std::size_t pageHeader = segmentOffset + SEGMENT_HEADER_SIZE;
        putU64(pageHeader, blobPayload.size());
        putU64(pageHeader + 8u, startOffset);
        putU32(pageHeader + 16u, static_cast<std::uint32_t>(pageIndex));
        putU32(pageHeader + 20u, 2u);
        putU64(pageHeader + 24u, pageLength);
        std::copy(pageBytes, pageBytes + pageLength,
                  bytes.begin() + static_cast<std::ptrdiff_t>(
                                      pageHeader + DATA_BLOB_PAGE_HEADER_SIZE));
        return pageHeader;
    };
    result.firstPageHeaderOffset = writeBlobPage(
        firstBlobOffset, 0u, 0, blobPayload.data(), firstPageSize);
    result.secondPageHeaderOffset = writeBlobPage(
        secondBlobOffset, firstPageSize, 1,
        blobPayload.data() + firstPageSize, secondPageSize);
    return result;
}

bool runDataStorageThresholdBlobControls() {
    using namespace DRW_DataStorageConst;
    const auto makePayload = [](std::size_t length, std::uint8_t seed) {
        std::vector<std::uint8_t> value(length);
        for (std::size_t index = 0; index < value.size(); ++index)
            value[index] = static_cast<std::uint8_t>(
                seed + static_cast<std::uint8_t>(index * 37u));
        static constexpr char marker[] = "ACIS BinaryFile";
        std::copy(marker, marker + sizeof(marker) - 1u, value.begin());
        return value;
    };
    const std::vector<std::uint8_t> directPayload =
        makePayload(DATA_RECORD_INLINE_MAX_SIZE, 0x29u);
    const std::vector<std::uint8_t> blobPayload =
        makePayload(DATA_RECORD_INLINE_MAX_SIZE + 1u, 0x53u);
    const LocalDataStorageBlobVector vector =
        makeLocalDataStorageThresholdBlobVector(directPayload, blobPayload);
    if (vector.bytes.empty())
        return false;

    const DRW_DataStorageSection section =
        DRW_parseDataStorage(vector.bytes, DRW::AC1027);
    const DRW_DataStorageRecord* direct = section.findRecordByHandle(0x700u);
    const DRW_DataStorageRecord* blob = section.findRecordByHandle(0x701u);
    if (section.parseFailed || !section.structurallyValid
        || !section.replayAllowed || !section.payloadsRetained
        || section.dataIndexEntries.size() != 2u || section.records.size() != 2u
        || direct == nullptr || blob == nullptr || direct->isBlobReference
        || direct->dataByteLength != DATA_RECORD_INLINE_MAX_SIZE
        || direct->payload != directPayload || !direct->hasPayloadMarker
        || !blob->isBlobReference || blob->blobTotalByteLength != blobPayload.size()
        || blob->blobPageCount != 2u || blob->blobPages.size() != 2u
        || blob->blobPages[0].segmentIndex != 3u
        || blob->blobPages[1].segmentIndex != 4u
        || blob->blobPages[0].byteLength != 0x20000u
        || blob->blobPages[1].byteLength != 0x20001u
        || !blob->blobPayloadRetained || blob->dataByteLength != blobPayload.size()
        || blob->payload != blobPayload || !blob->hasPayloadMarker) {
        std::cerr << "DataStorage boundary detail: bytes=" << vector.bytes.size()
                  << " failed=" << section.parseFailed
                  << " valid=" << section.structurallyValid
                  << " replay=" << section.replayAllowed
                  << " records=" << section.records.size()
                  << " direct=" << (direct != nullptr)
                  << " blob=" << (blob != nullptr) << '\n';
        for (const DRW_DataStorageDiagnostic& diagnostic : section.diagnostics)
            std::cerr << "  " << diagnostic.code << ": "
                      << diagnostic.message << '\n';
        return false;
    }

    const auto putU32 = [](std::vector<std::uint8_t>& bytes,
                           std::uint64_t offset, std::uint32_t value) {
        if (offset > bytes.size() || bytes.size() - offset < 4u)
            return false;
        for (unsigned byte = 0; byte < 4u; ++byte)
            bytes[static_cast<std::size_t>(offset) + byte] =
                static_cast<std::uint8_t>(value >> (byte * 8u));
        return true;
    };
    const auto rejectsCorruption = [&](const char* name,
                                       std::uint64_t offset,
                                       std::uint32_t value) {
        std::vector<std::uint8_t> corrupted = vector.bytes;
        if (!putU32(corrupted, offset, value))
            return false;
        const DRW_DataStorageSection parsed =
            DRW_parseDataStorage(corrupted, DRW::AC1027);
        const DRW_DataStorageRecord* retainedDirect =
            parsed.findRecordByHandle(0x700u);
        const DRW_DataStorageRecord* rejectedBlob =
            parsed.findRecordByHandle(0x701u);
        const bool passed = !parsed.structurallyValid && !parsed.replayAllowed
            && retainedDirect != nullptr && retainedDirect->payload == directPayload
            && rejectedBlob == nullptr;
        if (!passed) {
            std::cerr << "DataStorage corrupted page metadata " << name
                      << ": valid=" << parsed.structurallyValid
                      << " replay=" << parsed.replayAllowed
                      << " direct=" << (retainedDirect != nullptr)
                      << " blob=" << (rejectedBlob != nullptr) << '\n';
            for (const DRW_DataStorageDiagnostic& diagnostic : parsed.diagnostics)
                std::cerr << "  " << diagnostic.code << ": "
                          << diagnostic.message << '\n';
        }
        return passed;
    };
    const std::uint64_t firstHeader = vector.firstPageHeaderOffset;
    const std::uint64_t secondHeader = vector.secondPageHeaderOffset;
    return rejectsCorruption("page-start", secondHeader + 8u, 0u)
        && rejectsCorruption("page-index", firstHeader + 16u, 1u)
        && rejectsCorruption("page-count", secondHeader + 20u, 1u)
        && rejectsCorruption("page-byte-length", firstHeader + 24u, 0x1ffffu)
        && rejectsCorruption("page-segment-reference",
                             vector.firstPageReferenceOffset, 1u);
}

std::vector<std::uint8_t> makeLocalSabCarrierToken(std::uint8_t suffix = 0u) {
    static constexpr char marker[] = "ACIS BinaryFile";
    std::vector<std::uint8_t> payload(marker, marker + sizeof(marker) - 1u);
    // Version 21800 followed by record count, entity count and flags, all
    // little-endian 32-bit values. This is still only a framing control.
    payload.insert(payload.end(), {0x28u, 0x55u, 0u, 0u,
                                   0u, 0u, 0u, 0u,
                                   0u, 0u, 0u, 0u,
                                   0u, 0u, 0u, 0u});
    payload.push_back(suffix);
    return payload;
}

DRW_DataStorageSection makeLocalAcadSharpDataStorageSection(
    std::uint32_t handle, const std::vector<std::uint8_t>& payload) {
    DRW_DataStorageSection section =
        makeLocalDataStorageSection(handle, payload);
    static const std::array<const char*, 8> propertyNames = {
        "AcDbDs::ID", "Thumbnail_Data", "AcDbDs::TreatedAsObjectData",
        "AcDbDs::Legacy", "AcDs:Indexable", "AcDbDs::HandleAttribute",
        "AcDbDs::ID", "ASM_Data"};
    section.schemaPropertyNameCount = 2u;
    section.schemaPropertyNames.clear();
    for (const char* name : propertyNames)
        section.schemaPropertyNames.emplace_back(name);
    if (section.schemas.size() != 6u)
        return section;

    const auto property = [](std::uint32_t nameIndex, const char* name,
                             std::uint32_t type, std::uint32_t flags,
                             std::uint16_t valueCount,
                             std::vector<std::vector<std::uint8_t>> values) {
        DRW_DataStorageSchemaProperty result;
        result.nameIndex = nameIndex;
        result.name = name;
        result.type = type;
        result.flags = flags;
        result.valueCount = valueCount;
        result.values = std::move(values);
        return result;
    };
    for (std::size_t index = 0; index < section.schemas.size(); ++index) {
        DRW_DataStorageSchema& schema = section.schemas[index];
        schema.segmentIndex = index == 5u ? 631u : 5u;
        schema.indexes.clear();
        schema.properties.clear();
        switch (index) {
        case 0:
            schema.indexes = {0u, 1u};
            schema.properties.push_back(property(
                0u, propertyNames[0], 10u, 0u, 2u,
                {{6u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
                 {7u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}}));
            schema.properties.push_back(property(
                1u, propertyNames[1], 15u, 0u, 0u, {}));
            break;
        case 1:
            schema.properties.push_back(property(
                2u, propertyNames[2], 1u, 0u, 0u, {}));
            break;
        case 2:
            schema.properties.push_back(property(
                3u, propertyNames[3], 1u, 0u, 0u, {}));
            break;
        case 3:
            schema.properties.push_back(property(
                4u, propertyNames[4], 1u, 0u, 0u, {}));
            break;
        case 4:
            schema.properties.push_back(property(
                5u, propertyNames[5], 7u, 8u, 1u, {{0u}}));
            break;
        case 5:
            schema.indexes = {6u, 4u};
            schema.properties.push_back(property(
                0u, propertyNames[6], 10u, 0u, 2u,
                {{2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
                 {3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}}));
            schema.properties.push_back(property(
                1u, propertyNames[7], 15u, 0u, 0u, {}));
            break;
        }
    }
    section.records.front().schemaIndex = 5u;
    return section;
}

void addLocalAcdsHistoryClosure(dx_data& source,
                               DRW_ModelerGeometry& modeler,
                               std::uint32_t history = 0x20Eu,
                               std::uint32_t evaluation = 0x20Du,
                               std::uint32_t operation = 0x20Cu,
                               std::uint16_t operationClassId = 519u,
                               const char* operationRecordName =
                                   "ACSH_CONE_CLASS",
                               const char* operationClassName =
                                   "AcDbShCone",
                               const char* operationSubclass =
                                   "cn:AcDbShCone") {
    constexpr std::uint32_t material = 0x96u;
    modeler.m_historyHandle = history;

    const auto proxy = [](std::uint32_t handle, std::uint32_t owner,
                          std::int32_t classId, std::uint32_t bitSize,
                          const char* subclass, int referenceCode,
                          std::uint32_t referenceHandle) {
        DRW_ProxyObject value;
        value.handle = handle;
        value.parentHandle = owner;
        value.m_hasProxyCarrierId = true;
        value.m_proxyCarrierId = DRW_ProxyObject::kDwgType;
        value.m_hasProxyClassId = true;
        value.m_proxyClassId = classId;
        value.m_proxySubclass = subclass;
        value.m_hasProxyDrawingFormat = true;
        value.m_proxyDrawingFormat = 983063u;
        value.m_hasObjectDataBitSize = true;
        value.m_objectDataBitSize = bitSize;
        value.m_objectData.resize((bitSize + 7u) / 8u,
                                  static_cast<std::uint8_t>(handle));
        if ((bitSize & 7u) != 0u)
            value.m_objectData.back() &= static_cast<std::uint8_t>(
                0xFFu << (8u - (bitSize & 7u)));
        DRW_ProxyObjectIdRef reference;
        reference.m_dxfCode = referenceCode;
        reference.m_handleCode = referenceCode == 340 ? 5 : 3;
        reference.m_handle = referenceHandle;
        reference.m_rawHandle = referenceHandle;
        value.m_objectIdRefs.push_back(reference);
        return value;
    };
    source.proxyObjects.push_back(proxy(history, modeler.handle, 521, 32,
                                        "cn:AcDbShHistory",
                                        360, evaluation));
    source.proxyObjects.push_back(proxy(evaluation, history, 520, 190,
                                        "cn:AcDbEvalGraph",
                                        360, operation));
    source.proxyObjects.push_back(proxy(operation, evaluation,
                                        operationClassId, 558,
                                        operationSubclass,
                                        340, material));

    source.dwgClassCoverage.m_status =
        DRW_DwgClassCoverageStatus::FinalizedComplete;
    source.dwgClassCoverage.m_complete = true;
    const std::array<std::tuple<std::uint16_t, const char*, const char*>, 3>
        classes {{
            {521u, "ACSH_HISTORY_CLASS", "AcDbShHistory"},
            {520u, "ACAD_EVALUATION_GRAPH", "AcDbEvalGraph"},
            {operationClassId, operationRecordName, operationClassName}
        }};
    for (const auto& cls : classes) {
        const auto existing = std::find_if(
            source.dwgClassCoverage.m_entries.begin(),
            source.dwgClassCoverage.m_entries.end(),
            [&cls](const DRW_DwgClassCoverageEntry& entry) {
                return entry.m_recordName == std::get<1>(cls)
                    && entry.m_className == std::get<2>(cls);
            });
        if (existing != source.dwgClassCoverage.m_entries.end()) {
            ++existing->m_instanceCount;
            continue;
        }
        DRW_DwgClassCoverageEntry entry;
        entry.m_classNumber = std::get<0>(cls);
        entry.m_recordName = std::get<1>(cls);
        entry.m_className = std::get<2>(cls);
        entry.m_entityFlagRaw = 0x1F3;
        entry.m_instanceCount = 1;
        entry.m_state = DRW_DwgClassCoverageState::Published;
        source.dwgClassCoverage.m_entries.push_back(std::move(entry));
    }

    const bool hasMaterialsDictionary = std::any_of(
        source.dictionaries.begin(), source.dictionaries.end(),
        [](const DRW_Dictionary& dictionary) {
            return dictionary.handle == 0x72u;
        });
    if (!hasMaterialsDictionary) {
        DRW_Dictionary materialsDictionary;
        materialsDictionary.handle = 0x72u;
        materialsDictionary.parentHandle = 0xCu;
        materialsDictionary.cloning = 1;
        materialsDictionary.m_entries.push_back({"ByLayer", 0x96u});
        materialsDictionary.m_entries.push_back({"ByBlock", 0x97u});
        materialsDictionary.m_entries.push_back({"Global", 0x98u});
        source.dictionaries.push_back(std::move(materialsDictionary));
    }
    for (const auto& materialInfo : {
             std::pair<std::uint32_t, const char*>{0x96u, "ByLayer"},
             {0x97u, "ByBlock"}, {0x98u, "Global"}}) {
        const bool exists = std::any_of(
            source.materials.begin(), source.materials.end(),
            [&materialInfo](const DRW_Material& materialRecord) {
                return materialRecord.handle == materialInfo.first;
            });
        if (exists)
            continue;
        DRW_Material value;
        value.handle = materialInfo.first;
        value.parentHandle = 0x72u;
        value.m_name = materialInfo.second;
        source.materials.push_back(std::move(value));
    }
}

void setLocallyAuthoredModelerShell(DRW_ModelerGeometry& modeler) {
    // These explicit shell values are part of generated test inputs; they
    // are not inferred from a physical DWG's undecoded revision metadata.
    modeler.m_hasDxfModelerFlag = true;
    modeler.m_dxfModelerFlag = false;
    modeler.m_hasDxfModelerUid = true;
    modeler.m_dxfModelerUid = "{00000000-0000-0000-0000-000000000000}";
}

DRW_ModelerGeometry* addLocalAcdsDataStorageModeler(
    dx_data& source, std::uint32_t handle,
    const std::vector<std::uint8_t>& payload,
    DRW::ETYPE entityType = DRW::E3DSOLID,
    bool addHistoryClosure = true,
    DRW::Version sourceVersion = DRW::AC1027) {
    auto* modeler = new DRW_ModelerGeometry(entityType);
    modeler->handle = handle;
    modeler->m_modelerVersion = 2;
    modeler->m_dwgSourceVersion = sourceVersion;
    if (sourceVersion >= DRW::AC1027)
        setLocallyAuthoredModelerShell(*modeler);
    modeler->m_hasModelerData = true;
    modeler->setHasDataStorageBinaryData(true);
    modeler->hasDataStorageRecord = true;
    modeler->dataStorageHandle = handle;
    char handleText[9] = {};
    std::snprintf(handleText, sizeof(handleText), "%X", handle);
    modeler->dataStorageHandleKey = handleText;
    modeler->dataStorageSchemaIndex = 1;
    modeler->dataStorageData = payload;
    if (addHistoryClosure)
        addLocalAcdsHistoryClosure(source, *modeler);
    source.mBlock->ent.push_back(modeler);
    source.dataStorageSections.push_back(
        makeLocalDataStorageSection(handle, payload, sourceVersion));
    return modeler;
}

using LocalAcdsRecordPayload =
    std::pair<std::string, std::vector<std::uint8_t>>;

bool collectAcdsRecordPayloads(
    const DRW_RawDxfSection& section, const std::string& recordName,
    std::vector<LocalAcdsRecordPayload>& records) {
    records.clear();
    const auto equalsAsciiCaseInsensitive = [](const std::string& lhs,
                                                const char* rhs) {
        if (rhs == nullptr || lhs.size() != std::strlen(rhs))
            return false;
        for (std::size_t index = 0; index < lhs.size(); ++index) {
            if (std::toupper(static_cast<unsigned char>(lhs[index]))
                != std::toupper(static_cast<unsigned char>(rhs[index])))
                return false;
        }
        return true;
    };
    const auto nibble = [](unsigned char value) -> int {
        if (value >= '0' && value <= '9')
            return value - '0';
        if (value >= 'A' && value <= 'F')
            return value - 'A' + 10;
        if (value >= 'a' && value <= 'f')
            return value - 'a' + 10;
        return -1;
    };
    for (std::size_t start = 0; start < section.m_groups.size();) {
        const DRW_Variant& marker = section.m_groups[start];
        if (marker.code() != 0 || marker.type() != DRW_Variant::STRING
            || marker.c_str() == nullptr) {
            ++start;
            continue;
        }
        std::size_t end = start + 1u;
        while (end < section.m_groups.size()
               && section.m_groups[end].code() != 0)
            ++end;
        if (!equalsAsciiCaseInsensitive(marker.c_str(), "ACDSRECORD")) {
            start = end;
            continue;
        }
        bool inId = false;
        bool hasPayloadName = false;
        std::size_t ownerCount = 0;
        std::string candidateOwner;
        std::vector<std::uint8_t> candidatePayload;
        for (std::size_t index = start + 1u; index < end; ++index) {
            const DRW_Variant& group = section.m_groups[index];
            if (group.code() == 2
                && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr) {
                inId = equalsAsciiCaseInsensitive(group.c_str(),
                                                  "AcDbDs::ID");
                hasPayloadName = hasPayloadName
                    || equalsAsciiCaseInsensitive(group.c_str(),
                                                  recordName.c_str());
            } else if (inId && group.code() == 320) {
                ++ownerCount;
                if (group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr)
                    return false;
                candidateOwner = group.c_str();
            } else if (hasPayloadName && group.code() == 310) {
                if (group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr)
                    return false;
                const std::string hex = group.c_str();
                if ((hex.size() & 1u) != 0u)
                    return false;
                for (std::size_t offset = 0; offset < hex.size(); offset += 2u) {
                    const int high = nibble(
                        static_cast<unsigned char>(hex[offset]));
                    const int low = nibble(
                        static_cast<unsigned char>(hex[offset + 1u]));
                    if (high < 0 || low < 0)
                        return false;
                    candidatePayload.push_back(static_cast<std::uint8_t>(
                        (static_cast<unsigned int>(high) << 4u)
                        | static_cast<unsigned int>(low)));
                }
            }
        }
        if (hasPayloadName) {
            if (ownerCount != 1u || candidateOwner.empty())
                return false;
            const bool duplicateOwner = std::any_of(
                records.begin(), records.end(),
                [&candidateOwner](const LocalAcdsRecordPayload& candidate) {
                    return candidate.first == candidateOwner;
                });
            if (duplicateOwner)
                return false;
            records.emplace_back(std::move(candidateOwner),
                                 std::move(candidatePayload));
        }
        start = end;
    }
    return !records.empty();
}

bool findAcdsRecordPayload(const DRW_RawDxfSection& section,
                           const std::string& recordName,
                           std::string& ownerHandle,
                           std::vector<std::uint8_t>& payload) {
    std::vector<LocalAcdsRecordPayload> records;
    if (!collectAcdsRecordPayloads(section, recordName, records))
        return false;
    ownerHandle = std::move(records.front().first);
    payload = std::move(records.front().second);
    return true;
}

bool exactAcdsRecordWire(const DRW_RawDxfSection& section, const char* name,
                         const std::string& key, const std::vector<std::uint8_t>& payload) {
    const auto text = [&](std::size_t at, int code, const std::string& value) {
        const auto& field = section.m_groups[at];
        return field.code() == code && field.type() == DRW_Variant::STRING
            && field.c_str() && value == field.c_str();
    };
    const auto integer = [&](std::size_t at, int code, int value) {
        const auto& field = section.m_groups[at];
        return field.code() == code && field.type() == DRW_Variant::INTEGER && field.i_val() == value;
    };
    unsigned matches = 0u;
    for (std::size_t start = 0u; start < section.m_groups.size();) {
        if (section.m_groups[start].code() != 0) { ++start; continue; }
        std::size_t end = start + 1u;
        while (end < section.m_groups.size() && section.m_groups[end].code() != 0) ++end;
        bool selected = false;
        if (text(start, 0, "ACDSRECORD")) {
            for (auto at = start + 1u; at != end; ++at) selected = selected || text(at, 2, name);
        }
        if (!selected) { start = end; continue; }
        const auto chunks = payload.size() / 127u + (payload.size() % 127u != 0u);
        if (++matches != 1u || end - start != 8u + chunks
            || !integer(start + 1u, 90, std::strcmp(name, "ASM_Data") == 0 ? 1 : 0)
            || !text(start + 2u, 2, "AcDbDs::ID") || !integer(start + 3u, 280, 10)
            || !text(start + 4u, 320, key) || !text(start + 5u, 2, name)
            || !integer(start + 6u, 280, 15) || !integer(start + 7u, 94, static_cast<int>(payload.size()))) return false;
        std::size_t bytes = 0u;
        for (auto at = start + 8u; at != end; ++at) {
            const auto& field = section.m_groups[at];
            const auto count = std::min(std::size_t{127u}, payload.size() - bytes);
            if (field.code() != 310 || field.type() != DRW_Variant::STRING
                || !field.c_str() || std::strlen(field.c_str()) != count * 2u) return false;
            static constexpr char hex[] = "0123456789ABCDEF";
            for (std::size_t n = 0; n != count; ++n) {
                if (field.c_str()[n * 2u] != hex[payload[bytes + n] >> 4u]
                    || field.c_str()[n * 2u + 1u] != hex[payload[bytes + n] & 15u]) return false;
            }
            bytes += count;
        }
        if (bytes != payload.size()) return false;
        start = end;
    }
    return matches == 1u;
}

bool acdsRecordWireControls() {
    DRW_RawDxfSection section;
    section.m_groups = {{0,std::string("ACDSRECORD")},{90,1},{2,std::string("AcDbDs::ID")},{280,10},
        {320,std::string("708")},{2,std::string("ASM_Data")},{280,15},{94,130},
        {310,std::string(254u,'0')},{310,std::string(6u,'0')},
        {0,std::string("ACDSRECORD")},{90,0},{2,std::string("AcDbDs::ID")},{280,10},
        {320,std::string("700")},{2,std::string("Thumbnail_Data")},{280,15},{94,1},{310,std::string("7F")}};
    unsigned refusals = 0u;
    for (unsigned which = 0u; which != 2u; ++which) {
        const auto* name = which ? "Thumbnail_Data" : "ASM_Data";
        const std::string key = which ? "700" : "708";
        const std::vector<std::uint8_t> payload = which
            ? std::vector<std::uint8_t>{0x7fu} : std::vector<std::uint8_t>(130u,0u);
        const std::size_t start = which ? 10u : 0u, end = which ? 19u : 10u;
        if (!exactAcdsRecordWire(section, name, key, payload)) return false;
        for (unsigned fault = 0u; fault != 13u; ++fault) {
            auto bad = section;
            switch (fault) {
            case 0: bad.m_groups[start + 7u] = DRW_Variant(94,static_cast<int>(payload.size() + 1u)); break;
            case 1: bad.m_groups.erase(bad.m_groups.begin() + static_cast<std::ptrdiff_t>(start + 7u)); break;
            case 2: bad.m_groups.insert(bad.m_groups.begin() + static_cast<std::ptrdiff_t>(end), bad.m_groups[start + 7u]); break;
            case 3: (*bad.m_groups[start + 8u].content.s)[0] = '1'; break;
            case 4: bad.m_groups[start + 8u].content.s->pop_back(); break;
            case 5: bad.m_groups.insert(bad.m_groups.begin() + static_cast<std::ptrdiff_t>(end), bad.m_groups[start + 4u]); break;
            case 6: bad.m_groups[start + 4u] = DRW_Variant(330,key); break;
            case 7: bad.m_groups.insert(bad.m_groups.begin() + static_cast<std::ptrdiff_t>(end), bad.m_groups[start + 5u]); break;
            case 8: bad.m_groups[start + 4u] = DRW_Variant(320,std::string("709")); break;
            case 9: bad.m_groups.erase(bad.m_groups.begin() + static_cast<std::ptrdiff_t>(start + 4u)); break;
            case 10: bad.m_groups[start + 1u] = DRW_Variant(90,42); break;
            case 11: bad.m_groups[start + 2u] = DRW_Variant(2,std::string("Wrong ID section")); break;
            case 12: bad.m_groups[start + 6u] = DRW_Variant(280,10); break;
            }
            if (exactAcdsRecordWire(bad, name, key, payload)
                || !exactAcdsRecordWire(section, name, key, payload)) return false;
            ++refusals;
        }
    }
    std::cout << "ACDS exact-record literal positives=2 corruption/restoration controls=" << refusals << '\n';
    return true;
}

bool hasExpectedAcdsSchemaDefinitions(const DRW_RawDxfSection& section) {
    using Field = std::pair<int, std::string>;
    const std::array<std::vector<Field>, 6> expected = {{
        {{0, "ACDSSCHEMA"}, {90, "0"}, {1, "AcDb_Thumbnail_Schema"},
         {2, "AcDbDs::ID"}, {280, "10"}, {91, "8"},
         {2, "Thumbnail_Data"}, {280, "15"}, {91, "0"}},
        {{0, "ACDSSCHEMA"}, {90, "1"}, {1, "AcDb3DSolid_ASM_Data"},
         {2, "AcDbDs::ID"}, {280, "10"}, {91, "8"},
         {2, "ASM_Data"}, {280, "15"}, {91, "0"}},
        {{0, "ACDSSCHEMA"}, {90, "2"},
         {1, "AcDbDs::TreatedAsObjectDataSchema"},
         {2, "AcDbDs::TreatedAsObjectData"}, {280, "1"}, {91, "0"}},
        {{0, "ACDSSCHEMA"}, {90, "3"}, {1, "AcDbDs::LegacySchema"},
         {2, "AcDbDs::Legacy"}, {280, "1"}, {91, "0"}},
        {{0, "ACDSSCHEMA"}, {90, "4"},
         {1, "AcDbDs::IndexedPropertySchema"},
         {2, "AcDs:Indexable"}, {280, "1"}, {91, "0"}},
        {{0, "ACDSSCHEMA"}, {90, "5"},
         {1, "AcDbDs::HandleAttributeSchema"},
         {2, "AcDbDs::HandleAttribute"}, {280, "7"}, {91, "1"},
         {284, "1"}}
    }};
    std::size_t schemaIndex = 0;
    for (std::size_t start = 0; start < section.m_groups.size();) {
        const DRW_Variant& marker = section.m_groups[start];
        if (marker.code() != 0 || marker.type() != DRW_Variant::STRING
            || marker.c_str() == nullptr) {
            ++start;
            continue;
        }
        std::size_t end = start + 1u;
        while (end < section.m_groups.size()
               && section.m_groups[end].code() != 0)
            ++end;
        if (std::strcmp(marker.c_str(), "ACDSSCHEMA") == 0) {
            if (schemaIndex >= expected.size())
                return false;
            std::size_t headerEnd = start + 1u;
            while (headerEnd < end) {
                const DRW_Variant& group = section.m_groups[headerEnd];
                if (group.code() == 101
                    && group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr
                    && std::strcmp(group.c_str(), "ACDSRECORD") == 0) {
                    break;
                }
                ++headerEnd;
            }
            std::vector<Field> actual;
            for (std::size_t index = start; index < headerEnd; ++index) {
                const DRW_Variant& group = section.m_groups[index];
                if (group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr) {
                    actual.emplace_back(group.code(), group.c_str());
                } else if (group.type() == DRW_Variant::INTEGER) {
                    actual.emplace_back(group.code(),
                                        std::to_string(group.i_val()));
                } else {
                    return false;
                }
            }
            if (actual != expected[schemaIndex])
                return false;
            ++schemaIndex;
        }
        start = end;
    }
    return schemaIndex == expected.size();
}

template <typename Next>
bool withAcdsMultiPayloadFixtures(const Next& next) {
    const auto sab = [](std::uint8_t suffix) {
        return makeLocalSabCarrierToken(suffix);
    };
    std::vector<std::uint8_t> boxPayload = sab(0x21u);
    boxPayload.resize(256u);
    for (std::size_t index = 32u; index < boxPayload.size(); ++index) {
        boxPayload[index] = static_cast<std::uint8_t>(
            (index * 37u + 0x5Bu) & 0xFFu);
    }
    const std::vector<std::uint8_t> extrusionPayload = sab(0x31u);
    const std::vector<std::uint8_t> regionPayload = sab(0x41u);
    const std::vector<std::uint8_t> pngPayload{
        0x89u, 'P', 'N', 'G', 0x0Du, 0x0Au, 0x1Au, 0x0Au,
        0x00u, 0x00u, 0x00u, 0x0Du, 'I', 'H', 'D', 'R',
        0x00u, 0x00u, 0x00u, 0x01u, 0x00u, 0x00u, 0x00u, 0x01u,
        0x08u, 0x06u, 0x00u, 0x00u, 0x00u, 0x1Fu, 0x15u, 0xC4u, 0x89u,
        0x00u, 0x00u, 0x00u, 0x0Bu, 'I', 'D', 'A', 'T',
        0x78u, 0xDAu, 0x63u, 0x64u, 0x00u, 0x02u, 0x00u, 0x00u,
        0x05u, 0x00u, 0x01u, 0xA5u, 0x50u, 0x20u, 0xA6u,
        0x00u, 0x00u, 0x00u, 0x00u, 'I', 'E', 'N', 'D',
        0xAEu, 0x42u, 0x60u, 0x82u};

    return next(boxPayload, extrusionPayload, regionPayload, pngPayload);
}

struct AcdsRetryRestoreCerr {
    std::streambuf* previous;
    ~AcdsRetryRestoreCerr() { std::cerr.rdbuf(previous); }
};

template <typename BoxIterator, typename Collect, typename CanonicalRecords,
          typename CanonicalPayloads, typename PointMatches>
bool verifyAcdsMultiReplayAndRetry(
        bool result, bool binary, bool keepOutput, std::error_code& ec,
        const std::filesystem::path& output, const std::filesystem::path& replayOutput,
        const std::filesystem::path& omittedChunkOutput,
        const std::filesystem::path& reorderedChunkOutput, dx_data& imported,
        const std::vector<std::uint8_t>& boxPayload,
        const std::vector<std::vector<std::uint8_t>>& expectedModelerSabPayloads,
        const std::map<std::string, std::vector<std::uint8_t>>& observedRecords,
        const std::map<std::string, std::vector<std::size_t>>& observedChunks,
        const BoxIterator& boxRecord, std::size_t asmRecordCount,
        std::size_t thumbnailRecordCount, const Collect& collectRecords,
        const CanonicalRecords& canonicalizeRecords,
        const CanonicalPayloads& canonicalizePayloads,
        const PointMatches& followingPointMatches) {
    using ACDSRecordMap = std::map<std::string, std::vector<std::uint8_t>>;
    using ACDSChunkMap = std::map<std::string, std::vector<std::size_t>>;
    bool replayValid = false;
    if (result) {
        std::vector<std::uint32_t> sourceIdentities;
        for (const auto* entity : imported.mBlock->ent)
            sourceIdentities.push_back(entity->handle);
        dx_iface replayExporter;
        dx_data replayed;
        dx_iface replayImporter;
        const bool replayExported = replayExporter.fileExport(
            replayOutput.string(), DRW::AC1027, binary, &imported, false);
        std::vector<std::uint32_t> afterExportIdentities;
        for (const auto* entity : imported.mBlock->ent)
            afterExportIdentities.push_back(entity->handle);
        const bool sourceIdentitiesPreserved = sourceIdentities == afterExportIdentities;
        const bool replayImported = replayExported
            && replayImporter.fileImport(replayOutput.string(), &replayed,
                                         false);
        if (replayExported && !replayImported) {
            const auto& outcome = replayed.dxfReadOutcome;
            std::cerr << "ACDS multi-projection replay readback failed: error="
                      << static_cast<int>(outcome.error);
            if (outcome.diagnosticAvailable) {
                std::cerr << " diagnostic=" << outcome.diagnostic.code
                          << " phase=" << static_cast<int>(outcome.diagnostic.phase)
                          << " message=" << outcome.diagnostic.message;
            }
            std::cerr << '\n';
        }
        const bool replaySectionPresent = replayImported
            && replayed.rawDxfSections.size() == 1u
            && replayed.rawDxfSections.front().m_name == "ACDSDATA";
        replayValid = replaySectionPresent && sourceIdentitiesPreserved;
        bool replayRecordsValid = false;
        bool replayPayloadsMatch = false;
        bool replayChunksMatch = false;
        bool replayOwnersMatch = false;
        bool replayCountsMatch = false;
        bool replayFollowingPointMatches = false;
        if (replaySectionPresent) {
            ACDSRecordMap replayRecords;
            ACDSChunkMap replayChunks;
            replayRecordsValid = true;
            std::size_t replayAsmCount = 0;
            std::size_t replayThumbnailCount = 0;
            collectRecords(replayed.rawDxfSections.front(), replayRecords,
                           replayChunks, replayRecordsValid, replayAsmCount,
                           replayThumbnailCount);
            const auto originalCanonical =
                canonicalizeRecords(observedRecords, observedChunks);
            const auto replayCanonical =
                canonicalizeRecords(replayRecords, replayChunks);
            replayPayloadsMatch =
                canonicalizePayloads(replayRecords)
                == canonicalizePayloads(observedRecords);
            replayChunksMatch = replayCanonical == originalCanonical;
            replayCountsMatch = replayAsmCount == asmRecordCount
                && replayThumbnailCount == thumbnailRecordCount;
            std::vector<std::string> replayModelerKeys;
            for (const DRW_Entity* entity : replayed.mBlock->ent) {
                if (entity == nullptr
                    || (entity->eType != DRW::E3DSOLID
                        && entity->eType != DRW::REGION)) {
                    continue;
                }
                char handleText[9] = {};
                std::snprintf(handleText, sizeof(handleText), "%X",
                              entity->handle);
                replayModelerKeys.emplace_back(handleText);
            }
            std::sort(replayModelerKeys.begin(), replayModelerKeys.end());
            std::vector<std::vector<std::uint8_t>> replayModelerPayloads;
            replayOwnersMatch = replayModelerKeys.size() == 3u;
            for (const std::string& handleKey : replayModelerKeys) {
                const auto record = replayRecords.find(handleKey);
                if (record == replayRecords.end()
                    || record->second.size() < 15u
                    || !std::equal(boxPayload.begin(), boxPayload.begin() + 15,
                                   record->second.begin())) {
                    replayOwnersMatch = false;
                    continue;
                }
                replayModelerPayloads.push_back(record->second);
            }
            std::sort(replayModelerPayloads.begin(), replayModelerPayloads.end());
            replayOwnersMatch = replayOwnersMatch
                && replayModelerPayloads == expectedModelerSabPayloads;
            replayFollowingPointMatches = followingPointMatches(replayed);
            replayValid = replayValid && replayRecordsValid
                && replayPayloadsMatch && replayChunksMatch
                && replayOwnersMatch && replayCountsMatch
                && replayFollowingPointMatches;
        }
        if (!replayValid) {
            std::cerr << "ACDS multi-projection replay failed: binary="
                      << binary << " exported=" << replayExported
                      << " imported=" << replayImported
                      << " sourceIdentities=" << sourceIdentitiesPreserved
                      << " section=" << replaySectionPresent
                      << " records=" << replayRecordsValid
                      << " payloads=" << replayPayloadsMatch
                      << " chunks=" << replayChunksMatch
                      << " owners=" << replayOwnersMatch
                      << " counts=" << replayCountsMatch
                      << " following-point=" << replayFollowingPointMatches
                      << '\n';
        }
        result = result && replayValid;
    }

    const auto retryReadbackMatches = [&](const std::filesystem::path& path) {
        dx_data retryReadback;
        dx_iface retryImporter;
        if (!retryImporter.fileImport(path.string(), &retryReadback, false)
            || retryReadback.rawDxfSections.size() != 1u
            || retryReadback.rawDxfSections.front().m_name != "ACDSDATA"
            || retryReadback.mBlock == nullptr) {
            std::cerr << "ACDS retry readback import/section failed: file="
                      << path << " imported="
                      << retryReadback.dxfReadOutcome.operationSucceeded
                      << " rawSections=" << retryReadback.rawDxfSections.size()
                      << " modelSpace=" << (retryReadback.mBlock != nullptr)
                      << '\n';
            return false;
        }

        ACDSRecordMap retryRecords;
        ACDSChunkMap retryChunks;
        bool retryRecordsValid = true;
        std::size_t retryAsmCount = 0;
        std::size_t retryThumbnailCount = 0;
        collectRecords(retryReadback.rawDxfSections.front(), retryRecords,
                       retryChunks, retryRecordsValid, retryAsmCount,
                       retryThumbnailCount);
        if (!retryRecordsValid || retryRecords.size() != observedRecords.size()
            || retryAsmCount != asmRecordCount
            || retryThumbnailCount != thumbnailRecordCount
            || canonicalizeRecords(retryRecords, retryChunks)
                != canonicalizeRecords(observedRecords, observedChunks)) {
            std::cerr << "ACDS retry record comparison failed: valid="
                      << retryRecordsValid << " records=" << retryRecords.size()
                      << '/' << observedRecords.size() << " ASM=" << retryAsmCount
                      << '/' << asmRecordCount << " thumbnails="
                      << retryThumbnailCount << '/' << thumbnailRecordCount
                      << " canonical="
                      << (canonicalizeRecords(retryRecords, retryChunks)
                          == canonicalizeRecords(observedRecords, observedChunks))
                      << '\n';
            return false;
        }

        std::vector<std::vector<std::uint8_t>> retryModelerPayloads;
        for (const DRW_Entity* entity : retryReadback.mBlock->ent) {
            if (entity == nullptr
                || (entity->eType != DRW::E3DSOLID
                    && entity->eType != DRW::REGION)) {
                continue;
            }
            const auto* modeler =
                static_cast<const DRW_ModelerGeometry*>(entity);
            char handleText[9] = {};
            std::snprintf(handleText, sizeof(handleText), "%X",
                          modeler->handle);
            const auto record = retryRecords.find(handleText);
            // In DXF, the SAB carrier is section-level raw data, not a typed
            // field on DRW_ModelerGeometry. Association is the ACDSRECORD's
            // group-320 owner key matching this entity's handle.
            if (record == retryRecords.end()) {
                std::cerr << "ACDS retry raw-record owner association failed: handle="
                          << handleText << " recordPresent="
                          << (record != retryRecords.end()) << '\n';
                return false;
            }
            retryModelerPayloads.push_back(record->second);
        }
        std::sort(retryModelerPayloads.begin(), retryModelerPayloads.end());
        const bool payloadsMatch =
            retryModelerPayloads == expectedModelerSabPayloads;
        if (!payloadsMatch) {
            std::cerr << "ACDS retry modeler payload set mismatch: count="
                      << retryModelerPayloads.size() << '/'
                      << expectedModelerSabPayloads.size() << '\n';
        }
        return retryReadback.mBlock != nullptr && payloadsMatch
            && followingPointMatches(retryReadback);
    };

    const auto findBoxChunkIndexes = [&boxRecord](
        const std::vector<DRW_Variant>& groups) {
        std::vector<std::size_t> indexes;
        for (std::size_t start = 0; start < groups.size();) {
            if (groups[start].code() != 0
                || groups[start].type() != DRW_Variant::STRING
                || groups[start].c_str() == nullptr
                || std::strcmp(groups[start].c_str(), "ACDSRECORD") != 0) {
                ++start;
                continue;
            }
            std::size_t end = start + 1u;
            while (end < groups.size() && groups[end].code() != 0)
                ++end;
            bool inId = false;
            bool isAsmData = false;
            bool ownerMatches = false;
            for (std::size_t index = start + 1u; index < end; ++index) {
                const DRW_Variant& group = groups[index];
                if (group.code() == 2
                    && group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr) {
                    inId = std::strcmp(group.c_str(), "AcDbDs::ID") == 0;
                    isAsmData = std::strcmp(group.c_str(), "ASM_Data") == 0;
                } else if (inId && group.code() == 320
                           && group.type() == DRW_Variant::STRING
                           && group.c_str() != nullptr) {
                    ownerMatches = std::strcmp(
                        group.c_str(), boxRecord->first.c_str()) == 0;
                }
                if (ownerMatches && isAsmData && group.code() == 310)
                    indexes.push_back(index);
            }
            if (ownerMatches && isAsmData)
                return indexes;
            indexes.clear();
            start = end;
        }
        return indexes;
    };

    const auto runMalformedChunkRetry = [&](
        const std::filesystem::path& path, const char* mutation,
        const auto& mutate) {
        if (!result || imported.rawDxfSections.size() != 1u
            || boxRecord == observedRecords.end()) {
            return false;
        }
        DRW_RawDxfSection& section = imported.rawDxfSections.front();
        const std::vector<DRW_Variant> originalGroups = section.m_groups;
        const std::vector<std::size_t> chunkIndexes =
            findBoxChunkIndexes(originalGroups);
        if (chunkIndexes.size() != 3u) {
            return false;
        }
        section.m_groups = originalGroups;
        mutate(section.m_groups, chunkIndexes);

        const std::string sentinel =
            std::string("preserve malformed ACDSDATA ") + mutation + "\n";
        {
            std::ofstream destination(path, std::ios::binary | std::ios::trunc);
            destination << sentinel;
            if (!destination) {
                section.m_groups = originalGroups;
                std::filesystem::remove(path, ec);
                return false;
            }
        }

        dx_iface reusableExporter;
        const bool refused = !reusableExporter.fileExport(
            path.string(), DRW::AC1027, binary, &imported, false);
        std::string retained;
        {
            std::ifstream destination(path, std::ios::binary);
            retained.assign(std::istreambuf_iterator<char>(destination), {});
        }

        section.m_groups = originalGroups;
        // The rejected write may consume or normalize mutable callback/model
        // state beyond the group vector. Re-import the known-good baseline to
        // express the repair completely while retaining the same exporter.
        dx_data repairedSource;
        dx_iface repairedSourceImporter;
        const bool repairedSourceImported = repairedSourceImporter.fileImport(
            output.string(), &repairedSource, false);
        std::ostringstream retryLog;
        bool repairedExported = repairedSourceImported;
        {
            AcdsRetryRestoreCerr restore{std::cerr.rdbuf(retryLog.rdbuf())};
            if (repairedExported) {
                repairedExported = reusableExporter.fileExport(
                    path.string(), DRW::AC1027, binary, &repairedSource, true);
            }
        }
        const bool repairedReadback = repairedExported
            && retryReadbackMatches(path);
        std::filesystem::remove(path, ec);
        if (!refused || retained != sentinel || !repairedReadback) {
            std::cerr << "ACDS malformed chunk refusal/retry failed: encoding="
                      << (binary ? "binary" : "ascii")
                      << " mutation=" << mutation << " refused=" << refused
                      << " retained=" << (retained == sentinel)
                      << " repairedExport=" << repairedExported
                      << " repairedReadback=" << repairedReadback << '\n';
            if (!repairedExported && !retryLog.str().empty())
                std::cerr << "ACDS retry diagnostic: " << retryLog.str();
        }
        return refused && retained == sentinel && repairedReadback;
    };

    if (result) {
        const bool omittedChunkRejected = runMalformedChunkRetry(
            omittedChunkOutput, "omitted-middle-chunk",
            [](std::vector<DRW_Variant>& groups,
               const std::vector<std::size_t>& indexes) {
                groups.erase(groups.begin()
                             + static_cast<std::ptrdiff_t>(indexes[1]));
            });
        const bool reorderedChunksRejected = runMalformedChunkRetry(
            reorderedChunkOutput, "reordered-chunks",
            [](std::vector<DRW_Variant>& groups,
               const std::vector<std::size_t>& indexes) {
                std::swap(groups[indexes[0]], groups[indexes[1]]);
            });
        result = omittedChunkRejected && reorderedChunksRejected;
    }

    if (!keepOutput)
        std::filesystem::remove(output, ec);
    if (!keepOutput)
        std::filesystem::remove(replayOutput, ec);
    if (!keepOutput)
        std::filesystem::remove(omittedChunkOutput, ec);
    if (!keepOutput)
        std::filesystem::remove(reorderedChunkOutput, ec);
    return result;
}

bool runDxfAcdsMultipleDataStorageProjection(
    bool binary, const std::filesystem::path& directory, bool keepOutput) {
    const std::filesystem::path output = directory /
        (std::string("libdxfrw-ac1027-acds-multiple-")
         + (binary ? "binary" : "ascii") + ".dxf");
    const std::filesystem::path replayOutput = directory /
        (std::string("libdxfrw-ac1027-acds-multiple-replay-")
         + (binary ? "binary" : "ascii") + ".dxf");
    const std::filesystem::path omittedChunkOutput = directory /
        (std::string("libdxfrw-ac1027-acds-multiple-omitted-")
         + (binary ? "binary" : "ascii") + ".dxf");
    const std::filesystem::path reorderedChunkOutput = directory /
        (std::string("libdxfrw-ac1027-acds-multiple-reordered-")
         + (binary ? "binary" : "ascii") + ".dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);
    std::filesystem::remove(replayOutput, ec);
    std::filesystem::remove(omittedChunkOutput, ec);
    std::filesystem::remove(reorderedChunkOutput, ec);

    return withAcdsMultiPayloadFixtures([&](
            auto& boxPayload, const auto& extrusionPayload,
            const auto& regionPayload, const auto& pngPayload) {
        dx_data source;
        const auto addModeler = [&source](
            DRW::ETYPE type, std::uint32_t handle,
            const std::vector<std::uint8_t>& payload) {
            auto* modeler = new DRW_ModelerGeometry(type);
            modeler->handle = handle;
            modeler->m_modelerVersion = 2;
            modeler->m_dwgSourceVersion = DRW::AC1027;
            setLocallyAuthoredModelerShell(*modeler);
            modeler->m_hasModelerData = true;
            modeler->setHasDataStorageBinaryData(true);
            modeler->hasDataStorageRecord = true;
            modeler->dataStorageHandle = handle;
            char handleText[9] = {};
            std::snprintf(handleText, sizeof(handleText), "%X", handle);
            modeler->dataStorageHandleKey = handleText;
            // This is a DWG-internal lookup index, not the DXF ACDSRECORD code.
            modeler->dataStorageSchemaIndex = 5u;
            modeler->dataStorageData = payload;
            source.mBlock->ent.push_back(modeler);
            return modeler;
        };
        auto* box = addModeler(DRW::E3DSOLID, 0xFC20u, boxPayload);
        auto* extrusion = addModeler(
            DRW::E3DSOLID, 0xFC21u, extrusionPayload);
        auto* region = addModeler(DRW::REGION, 0xFC22u, regionPayload);
        auto* followingPoint = new DRW_Point();
        followingPoint->handle = 0xFC23u;
        followingPoint->basePoint.x = 123.25;
        followingPoint->basePoint.y = -45.5;
        followingPoint->basePoint.z = 6.75;
        source.mBlock->ent.push_back(followingPoint);
        addLocalAcdsHistoryClosure(source, *box, 0x30Eu, 0x30Du, 0x30Cu,
                                   546u, "ACSH_BOX_CLASS", "AcDbShBox",
                                   "cn:AcDbShBox");
        addLocalAcdsHistoryClosure(source, *extrusion, 0x40Eu, 0x40Du, 0x40Cu,
                                   547u, "ACSH_EXTRUSION_CLASS",
                                   "AcDbShExtrusion", "cn:AcDbShExtrusion");

        DRW_DataStorageSection storage = makeLocalAcadSharpDataStorageSection(
            box->handle, boxPayload);
        DRW_DataStorageRecord extrusionRecord =
            makeLocalAcadSharpDataStorageSection(extrusion->handle, extrusionPayload)
                .records.front();
        storage.records.push_back(std::move(extrusionRecord));
        DRW_DataStorageRecord regionRecord =
            makeLocalAcadSharpDataStorageSection(region->handle, regionPayload)
                .records.front();
        storage.records.push_back(std::move(regionRecord));
        for (const std::uint32_t handle : {0xA602u, 0xA770u}) {
            DRW_DataStorageRecord thumbnail;
            thumbnail.handle = handle;
            char handleText[9] = {};
            std::snprintf(handleText, sizeof(handleText), "%X", handle);
            thumbnail.handleKey = handleText;
            thumbnail.isHandleSafe = true;
            thumbnail.schemaIndex = 0u;
            thumbnail.dataByteLength =
                static_cast<std::uint32_t>(pngPayload.size());
            thumbnail.payload = pngPayload;
            storage.records.push_back(std::move(thumbnail));
        }

        // Match the difficult external ordering: an unowned thumbnail precedes
        // the modeler records, and the remaining owner-keyed records do not
        // follow the entity order. Build a consistent in-memory index as well;
        // the writer must associate records by explicit owner key, not vector
        // position or callback order.
        if (storage.records.size() != 5u)
            return false;
        const std::array<std::size_t, 5u> recordOrder {{3u, 2u, 4u, 0u, 1u}};
        std::vector<DRW_DataStorageRecord> reorderedRecords;
        reorderedRecords.reserve(recordOrder.size());
        for (const std::size_t index : recordOrder)
            reorderedRecords.push_back(std::move(storage.records[index]));
        storage.records = std::move(reorderedRecords);
        storage.recordIndexByHandle.clear();
        storage.recordIndexByHandleKey.clear();
        for (std::size_t index = 0u; index < storage.records.size(); ++index) {
            const DRW_DataStorageRecord& record = storage.records[index];
            storage.recordIndexByHandle.emplace(record.handle, index);
            storage.recordIndexByHandleKey.emplace(record.handleKey, index);
        }
        // A thumbnail may be unlinked from parsed modeler callbacks while its
        // record handle still exists in the source HANDLE map. Preserve both
        // accounting classes through the same strict ACDSDATA projection gate.
        storage.orphanRecordCount = 1u;
        storage.unboundRecordCount = 1u;
        source.dataStorageSections.push_back(std::move(storage));

        dx_iface exporter;
        if (!exporter.fileExport(output.string(), DRW::AC1027, binary,
                                 &source, false)) {
            if (!keepOutput)
                std::filesystem::remove(output, ec);
            return false;
        }
        dx_data imported;
        dx_iface importer;
        if (!importer.fileImport(output.string(), &imported, false)
            || imported.rawDxfSections.size() != 1u
            || imported.rawDxfSections.front().m_name != "ACDSDATA") {
            if (!keepOutput)
                std::filesystem::remove(output, ec);
            return false;
        }
        const auto followingPointMatches = [](const dx_data& data) {
            if (data.mBlock == nullptr || data.mBlock->ent.size() != 4u)
                return false;
            auto entityIt = data.mBlock->ent.begin();
            for (std::size_t index = 0; index < 3u; ++index, ++entityIt) {
                const DRW_Entity* entity = *entityIt;
                if (entity == nullptr
                    || (entity->eType != DRW::E3DSOLID
                        && entity->eType != DRW::REGION))
                    return false;
            }
            const auto* point = dynamic_cast<const DRW_Point*>(
                data.mBlock->ent.back());
            return point != nullptr && point->eType == DRW::POINT
                && point->handle != 0u
                && point->basePoint.x == 123.25
                && point->basePoint.y == -45.5
                && point->basePoint.z == 6.75;
        };

        const auto decodeHex = [](const std::string& text,
                                  std::vector<std::uint8_t>& bytes) {
            if ((text.size() & 1u) != 0u)
                return false;
            const auto nibble = [](unsigned char value) {
                if (value >= '0' && value <= '9')
                    return static_cast<int>(value - '0');
                if (value >= 'A' && value <= 'F')
                    return static_cast<int>(value - 'A' + 10);
                if (value >= 'a' && value <= 'f')
                    return static_cast<int>(value - 'a' + 10);
                return -1;
            };
            for (std::size_t index = 0; index < text.size(); index += 2u) {
                const int high = nibble(static_cast<unsigned char>(text[index]));
                const int low = nibble(static_cast<unsigned char>(text[index + 1u]));
                if (high < 0 || low < 0)
                    return false;
                bytes.push_back(static_cast<std::uint8_t>((high << 4) | low));
            }
            return true;
        };
        const std::map<std::string, std::vector<std::uint8_t>> expectedThumbnails{
            {"A602", pngPayload}, {"A770", pngPayload}};
        using ACDSRecordMap = std::map<std::string, std::vector<std::uint8_t>>;
        using ACDSChunkMap = std::map<std::string, std::vector<std::size_t>>;
        const auto collectRecords = [&decodeHex](
            const DRW_RawDxfSection& section, ACDSRecordMap& observedRecords,
            ACDSChunkMap& observedChunks, bool& recordsValid,
            std::size_t& asmRecordCount, std::size_t& thumbnailRecordCount) {
            const auto& groups = section.m_groups;
            for (std::size_t start = 0; start < groups.size();) {
                if (groups[start].code() != 0
                    || groups[start].type() != DRW_Variant::STRING
                    || groups[start].c_str() == nullptr
                    || std::strcmp(groups[start].c_str(), "ACDSRECORD") != 0) {
                    ++start;
                    continue;
                }
                std::size_t end = start + 1u;
                while (end < groups.size() && groups[end].code() != 0)
                    ++end;
                std::string key;
                std::string propertyName;
                std::vector<std::uint8_t> payload;
                std::vector<std::size_t> chunkLengths;
                std::uint32_t declaredLength = 0;
                std::int32_t schemaCode = -1;
                bool inId = false;
                for (std::size_t index = start + 1u; index < end; ++index) {
                    const DRW_Variant& group = groups[index];
                    if (group.code() == 90
                        && group.type() == DRW_Variant::INTEGER) {
                        schemaCode = static_cast<std::int32_t>(group.i_val());
                    } else if (group.code() == 2
                               && group.type() == DRW_Variant::STRING
                               && group.c_str() != nullptr) {
                        inId = std::strcmp(group.c_str(), "AcDbDs::ID") == 0;
                        if (!inId)
                            propertyName = group.c_str();
                    } else if (inId && group.code() == 320
                               && group.type() == DRW_Variant::STRING
                               && group.c_str() != nullptr) {
                        key = group.c_str();
                    } else if (group.code() == 94
                               && group.type() == DRW_Variant::INTEGER
                               && group.i_val() >= 0) {
                        declaredLength =
                            static_cast<std::uint32_t>(group.i_val());
                    } else if ((propertyName == "ASM_Data"
                                || propertyName == "Thumbnail_Data")
                               && group.code() == 310
                               && group.type() == DRW_Variant::STRING
                               && group.c_str() != nullptr) {
                        const std::size_t oldSize = payload.size();
                        const bool decoded = decodeHex(group.c_str(), payload);
                        recordsValid = recordsValid && decoded;
                        if (decoded)
                            chunkLengths.push_back(payload.size() - oldSize);
                    }
                }
                if (propertyName == "ASM_Data") {
                    ++asmRecordCount;
                    recordsValid = recordsValid && schemaCode == 1;
                } else if (propertyName == "Thumbnail_Data") {
                    ++thumbnailRecordCount;
                    recordsValid = recordsValid && schemaCode == 0;
                } else {
                    recordsValid = false;
                }
                if (key.empty() || payload.size() != declaredLength
                    || !observedRecords.emplace(key, std::move(payload)).second
                    || !observedChunks.emplace(key, std::move(chunkLengths)).second) {
                    recordsValid = false;
                }
                start = end;
            }
        };
        const auto canonicalizeRecords = [](const ACDSRecordMap& records,
                                            const ACDSChunkMap& chunks) {
            std::vector<std::pair<std::vector<std::uint8_t>,
                                  std::vector<std::size_t>>> canonical;
            for (const auto& record : records) {
                const auto chunkLengths = chunks.find(record.first);
                if (chunkLengths != chunks.end())
                    canonical.emplace_back(record.second, chunkLengths->second);
            }
            std::sort(canonical.begin(), canonical.end());
            return canonical;
        };
        const auto canonicalizePayloads = [](const ACDSRecordMap& records) {
            std::vector<std::vector<std::uint8_t>> canonical;
            for (const auto& record : records)
                canonical.push_back(record.second);
            std::sort(canonical.begin(), canonical.end());
            return canonical;
        };
        ACDSRecordMap observedRecords;
        ACDSChunkMap observedChunks;
        bool recordsValid = true;
        std::size_t asmRecordCount = 0;
        std::size_t thumbnailRecordCount = 0;
        collectRecords(imported.rawDxfSections.front(), observedRecords,
                       observedChunks, recordsValid, asmRecordCount,
                       thumbnailRecordCount);

        std::vector<std::string> modelerHandleKeys;
        std::size_t solidCount = 0;
        std::size_t regionCount = 0;
        for (const DRW_Entity* entity : imported.mBlock->ent) {
            if (entity == nullptr)
                continue;
            if (entity->eType == DRW::E3DSOLID)
                ++solidCount;
            else if (entity->eType == DRW::REGION)
                ++regionCount;
            else
                continue;
            const auto* modeler = static_cast<const DRW_ModelerGeometry*>(entity);
            char handleText[9] = {};
            std::snprintf(handleText, sizeof(handleText), "%X", modeler->handle);
            modelerHandleKeys.emplace_back(handleText);
        }
        std::sort(modelerHandleKeys.begin(), modelerHandleKeys.end());
        std::vector<std::vector<std::uint8_t>> modelerSabPayloads;
        bool modelerAssociationsMatch = modelerHandleKeys.size() == 3u;
        for (const std::string& handleKey : modelerHandleKeys) {
            const auto record = observedRecords.find(handleKey);
            if (record == observedRecords.end()
                || record->second.size() < 15u
                || !std::equal(boxPayload.begin(), boxPayload.begin() + 15,
                               record->second.begin())) {
                modelerAssociationsMatch = false;
                continue;
            }
            modelerSabPayloads.push_back(record->second);
        }
        std::sort(modelerSabPayloads.begin(), modelerSabPayloads.end());
        std::vector<std::vector<std::uint8_t>> expectedModelerSabPayloads{
            boxPayload, extrusionPayload, regionPayload};
        std::sort(expectedModelerSabPayloads.begin(),
                  expectedModelerSabPayloads.end());
        const bool thumbnailsMatch =
            observedRecords.size() == modelerHandleKeys.size()
                                      + expectedThumbnails.size()
            && std::all_of(
                expectedThumbnails.begin(), expectedThumbnails.end(),
                [&observedRecords](const auto& expected) {
                    const auto record = observedRecords.find(expected.first);
                    return record != observedRecords.end()
                        && record->second == expected.second;
                });
        const auto boxRecord = std::find_if(
            observedRecords.begin(), observedRecords.end(),
            [&boxPayload](const auto& record) {
                return record.second == boxPayload;
            });
        const auto boxChunkLengths = boxRecord == observedRecords.end()
            ? observedChunks.end() : observedChunks.find(boxRecord->first);
        const bool boxOwnerAndChunksMatch = boxRecord != observedRecords.end()
            && std::find(modelerHandleKeys.begin(), modelerHandleKeys.end(),
                         boxRecord->first) != modelerHandleKeys.end()
            && boxChunkLengths != observedChunks.end()
            && boxChunkLengths->second == std::vector<std::size_t>{127u, 127u, 2u};

        const std::array<std::pair<const char*, int>, 7> expectedClasses{{
            {"ACSH_HISTORY_CLASS", 2}, {"ACAD_EVALUATION_GRAPH", 2},
            {"ACSH_BOX_CLASS", 1}, {"ACSH_EXTRUSION_CLASS", 1},
            {"MATERIAL", 3}, {"ACDBDICTIONARYWDFLT", 1},
            {"ACDBPLACEHOLDER", 1}}};
        bool classesMatch = imported.dxfClasses.size() == expectedClasses.size();
        if (classesMatch) {
            for (std::size_t index = 0; index < expectedClasses.size(); ++index) {
                const DRW_Class& cls = imported.dxfClasses[index];
                if (cls.recName != expectedClasses[index].first
                    || cls.instanceCount != expectedClasses[index].second) {
                    classesMatch = false;
                    break;
                }
            }
        }
        bool result = recordsValid && observedRecords.size() == 5u
            && asmRecordCount == 3u && thumbnailRecordCount == 2u
            && solidCount == 2u && regionCount == 1u
            && followingPointMatches(imported)
            && modelerAssociationsMatch
            && boxOwnerAndChunksMatch
            && modelerSabPayloads == expectedModelerSabPayloads
            && thumbnailsMatch
            && imported.proxyObjects.size() == 6u
            && imported.rawProxyObjects.size() == 6u && classesMatch
            && hasExpectedAcdsSchemaDefinitions(imported.rawDxfSections.front());
        if (!result) {
            std::cerr << "ACDS multi-projection details: recordsValid="
                      << recordsValid << " observedRecords="
                      << observedRecords.size() << " ASM=" << asmRecordCount
                      << " thumbnails=" << thumbnailRecordCount
                      << " solids=" << solidCount << " regions=" << regionCount
                      << " modeler associations=" << modelerAssociationsMatch
                      << " 256-byte owner/chunks=" << boxOwnerAndChunksMatch
                      << " SABs=" << modelerSabPayloads.size() << " proxies="
                      << imported.proxyObjects.size() << "/"
                      << imported.rawProxyObjects.size() << " classes="
                      << classesMatch << " schema="
                      << hasExpectedAcdsSchemaDefinitions(
                             imported.rawDxfSections.front()) << '\n';
            std::cerr << "ACDS multi-projection entity types:";
            for (const DRW_Entity* entity : imported.mBlock->ent) {
                if (entity != nullptr)
                    std::cerr << ' ' << static_cast<int>(entity->eType)
                              << ':' << entity->handle;
            }
            std::cerr << '\n';
            std::cerr << "ACDS multi-projection classes (" << imported.dxfClasses.size()
                      << "):";
            for (const DRW_Class& cls : imported.dxfClasses)
                std::cerr << ' ' << cls.recName << '/' << cls.className
                          << '/' << cls.instanceCount;
            std::cerr << '\n';
        }
        return verifyAcdsMultiReplayAndRetry(result, binary, keepOutput, ec,
            output, replayOutput, omittedChunkOutput, reorderedChunkOutput, imported,
            boxPayload, expectedModelerSabPayloads, observedRecords, observedChunks,
            boxRecord, asmRecordCount, thumbnailRecordCount, collectRecords,
            canonicalizeRecords, canonicalizePayloads,
            followingPointMatches);
    });
}

bool runAcdsHistoryCallbackCapture() {
    dx_data captured;
    dx_iface iface;
    iface.cData = &captured;

    DRW_EvaluationGraph graph;
    graph.handle = 0xD67u;
    graph.parentHandle = 0xD66u;
    graph.m_value96 = 96;
    graph.m_value97 = 97;
    DRW_EvaluationGraphNode node;
    node.m_index = 0;
    node.m_expressionHandle = 0xD68u;
    graph.m_nodes.push_back(node);
    iface.addEvaluationGraph(graph);

    DRW_AcShHistoryObject history("ACSH_HISTORY_CLASS");
    history.handle = 0xD66u;
    history.parentHandle = 0xD65u;
    // The common parent is the modeler object (DXF 330); the DWG class's
    // additional owner handle maps to DXF 360 and links the graph.
    history.m_ownerHandle = graph.handle;
    history.m_historyNodeId = 329u;
    history.m_evalExprPrefix.m_unknown = -1;
    history.m_evalExprPrefix.m_value98 = 33;
    history.m_evalExprPrefix.m_value99 = 329;
    history.m_evalExprPrefix.m_id = 1;
    history.m_evalExprPrefix.m_complete = true;
    history.m_historyNodePrefix.m_major = 33;
    history.m_historyNodePrefix.m_minor = 329;
    history.m_historyNodePrefix.m_transform[0] = 1.0;
    history.m_historyNodePrefix.m_colorIndex = 256;
    history.m_historyNodePrefix.m_nodeValue = 3;
    history.m_historyNodePrefix.m_handle = 0xD64u;
    history.m_historyNodePrefix.m_complete = true;
    iface.addAcShHistoryObject(history);

    DRW_AcShHistoryObject box("ACSH_BOX_CLASS");
    box.handle = 0xD68u;
    box.parentHandle = 0xD67u;
    box.m_shapeParams = {5.0, 5.0, 5.0};
    iface.addAcShHistoryObject(box);

    DRW_AcShHistoryObject extrusion("ACSH_EXTRUSION_CLASS");
    extrusion.handle = 0xD6Du;
    extrusion.parentHandle = 0xD6Cu;
    extrusion.m_shapeParams = {4.38, 0.0, 0.0, 1.0};
    iface.addAcShHistoryObject(extrusion);

    DRW_UnsupportedObject graphFrame;
    graphFrame.m_recordName = "ACAD_EVALUATION_GRAPH";
    graphFrame.m_className = "AcDbEvalGraph";
    graphFrame.m_handle = graph.handle;
    graphFrame.m_objectSize = 3;
    graphFrame.m_bodyBitSize = 20;
    graphFrame.m_rawBytes = {0xA1u, 0xB2u, 0xC3u};
    iface.addUnsupportedObject(graphFrame);

    DRW_UnsupportedObject historyFrame;
    historyFrame.m_recordName = "ACSH_HISTORY_CLASS";
    historyFrame.m_className = "AcDbShHistory";
    historyFrame.m_handle = history.handle;
    historyFrame.m_objectSize = 2;
    historyFrame.m_bodyBitSize = 15;
    historyFrame.m_rawBytes = {0xD4u, 0xE5u};
    iface.addUnsupportedObject(historyFrame);

    DRW_UnsupportedObject unrelatedFrame;
    unrelatedFrame.m_recordName = "ACDBASSOCNETWORK";
    unrelatedFrame.m_className = "AcDbAssocNetwork";
    unrelatedFrame.m_handle = 0xD70u;
    unrelatedFrame.m_objectSize = 128;
    unrelatedFrame.m_rawBytes.resize(unrelatedFrame.m_objectSize, 0xFFu);
    iface.addUnsupportedObject(unrelatedFrame);

    graph.m_nodes.front().m_expressionHandle = 0;
    history.m_ownerHandle = 0;
    history.m_evalExprPrefix.m_value98 = 0;
    history.m_evalExprPrefix.m_complete = false;
    history.m_historyNodePrefix.m_transform[0] = 0.0;
    history.m_historyNodePrefix.m_complete = false;
    box.m_shapeParams.clear();
    graphFrame.m_rawBytes.clear();
    historyFrame.m_rawBytes.clear();

    return captured.evaluationGraphs.size() == 1u
        && captured.evaluationGraphs.front().handle == 0xD67u
        && captured.evaluationGraphs.front().parentHandle == history.handle
        && captured.evaluationGraphs.front().m_nodes.size() == 1u
        && captured.evaluationGraphs.front().m_nodes.front()
               .m_expressionHandle == 0xD68u
        && captured.acshHistoryObjects.size() == 3u
        && captured.acshHistoryObjects[0].parentHandle == 0xD65u
        && captured.acshHistoryObjects[0].m_ownerHandle == graph.handle
        && captured.acshHistoryObjects[0].m_evalExprPrefix.m_complete
        && captured.acshHistoryObjects[0].m_evalExprPrefix.m_value98 == 33
        && captured.acshHistoryObjects[0].m_historyNodePrefix.m_complete
        && captured.acshHistoryObjects[0].m_historyNodePrefix.m_minor == 329
        && captured.acshHistoryObjects[0].m_historyNodePrefix.m_transform[0]
               == 1.0
        && captured.acshHistoryObjects[0].m_historyNodePrefix.m_handle
               == 0xD64u
        && captured.acshHistoryObjects[1].m_shapeParams
               == std::vector<double>({5.0, 5.0, 5.0})
        && captured.acshHistoryObjects[2].m_recordName
               == "ACSH_EXTRUSION_CLASS"
        && captured.acdsHistoryDwgFrames.size() == 2u
        && captured.acdsHistoryDwgFrames[0].m_handle == 0xD67u
        && captured.acdsHistoryDwgFrames[0].m_rawBytes
               == std::vector<std::uint8_t>({0xA1u, 0xB2u, 0xC3u})
        && captured.acdsHistoryDwgFrames[1].m_handle == 0xD66u
        && captured.acdsHistoryDwgFrames[1].m_rawBytes
               == std::vector<std::uint8_t>({0xD4u, 0xE5u});
}

bool runDxfAcShExtrusionProjectionCapture(
        const std::filesystem::path& directory, bool duplicateTransformValue,
        std::int32_t alignOption = 0, std::int32_t miterOption = 2) {
    const std::filesystem::path output = directory /
        (duplicateTransformValue
             ? "libdxfrw-acsh-extrusion-projection-malformed.dxf"
             : miterOption != 2
                 ? "libdxfrw-acsh-extrusion-projection-wide-miter.dxf"
                 : alignOption != 0
                     ? "libdxfrw-acsh-extrusion-projection-invalid-align.dxf"
                     : "libdxfrw-acsh-extrusion-projection.dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);
    std::ofstream stream(output);
    if (!stream)
        return false;

    stream << "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
              "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
              "0\nACSH_EXTRUSION_CLASS\n5\nD6D\n330\nD6C\n"
              "100\nAcDbShSweepBase\n";
    stream << "90\n33\n91\n329\n10\n0.0\n20\n0.0\n30\n4.380487155114503\n"
              "92\n77\n90\n32\n310\nA1B2C3D4\n93\n0\n"
              "42\n0.0\n43\n0.0\n44\n0.0\n45\n0.0\n48\n1.0\n49\n0.0\n";
    const std::array<double, 16> sweepTransform{{
        1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0,
        9.0, 10.0, 11.0, 12.0, 13.0, 14.0, 15.0, 16.0}};
    const std::array<double, 16> pathTransform{{
        -1.0, -2.0, -3.0, -4.0, -5.0, -6.0, -7.0, -8.0,
        -9.0, -10.0, -11.0, -12.0, -13.0, -14.0, -15.0, -16.0}};
    for (double value : sweepTransform)
        stream << "46\n" << value << '\n';
    if (duplicateTransformValue)
        stream << "46\n17.0\n";
    for (double value : pathTransform)
        stream << "47\n" << value << '\n';
    stream << "70\n" << alignOption << "\n71\n" << miterOption << '\n'
           << "290\n1\n292\n1\n293\n0\n294\n0\n295\n1\n296\n0\n"
              "11\n3.5\n21\n-2.0\n31\n9.0\n"
              "100\nAcDbShExtrusion\n0\nENDSEC\n0\nEOF\n";
    stream.close();
    if (!stream) {
        std::filesystem::remove(output, ec);
        return false;
    }

    class CaptureIface final : public dx_iface {
    public:
        std::vector<DRW_RawDxfObject> rawObjects;
        void addRawDxfObject(const DRW_RawDxfObject& object) override {
            rawObjects.push_back(object);
            dx_iface::addRawDxfObject(object);
        }
    };
    dx_data imported;
    CaptureIface importer;
    const bool readOk = importer.fileImport(output.string(), &imported, false);
    std::filesystem::remove(output, ec);
    if (!readOk || imported.acshHistoryObjects.size() != 1u
        || importer.rawObjects.size() != 1u) {
        return false;
    }

    const DRW_AcShHistoryObject& object = imported.acshHistoryObjects.front();
    const auto& projection = object.m_extrusionDxfProjection;
    const DRW_RawDxfObject& raw = importer.rawObjects.front();
    const std::size_t transformCount = static_cast<std::size_t>(
        std::count_if(raw.groups.begin(), raw.groups.end(),
                      [](const DRW_Variant& value) {
                          return value.code() == 46;
                      }));
    const bool rawOptionsPreserved =
        std::any_of(raw.groups.begin(), raw.groups.end(),
                    [alignOption](const DRW_Variant& value) {
                        return value.code() == 70
                            && value.type() == DRW_Variant::INTEGER
                            && value.i_val() == alignOption;
                    })
        && std::any_of(raw.groups.begin(), raw.groups.end(),
                       [miterOption](const DRW_Variant& value) {
                           return value.code() == 71
                               && value.type() == DRW_Variant::INTEGER
                               && value.i_val() == miterOption;
                       });
    const auto hasIntegerGroup = [&raw](int code, std::int64_t expected) {
        return std::any_of(raw.groups.begin(), raw.groups.end(),
                           [code, expected](const DRW_Variant& value) {
                               return value.code() == code
                                   && value.type() == DRW_Variant::INTEGER
                                   && value.i_val() == expected;
                           });
    };
    const auto hasDoubleGroup = [&raw](int code, double expected) {
        return std::any_of(raw.groups.begin(), raw.groups.end(),
                           [code, expected](const DRW_Variant& value) {
                               return value.code() == code
                                   && value.type() == DRW_Variant::DOUBLE
                                   && value.d_val() == expected;
                           });
    };
    const bool rawUnprojectedFieldsPreserved =
        std::count_if(raw.groups.begin(), raw.groups.end(),
                      [](const DRW_Variant& value) {
                          return value.code() == 90;
                      }) == 2
        && hasIntegerGroup(90, 33) && hasIntegerGroup(90, 32)
        && hasIntegerGroup(91, 329) && hasIntegerGroup(92, 77)
        && hasIntegerGroup(93, 0)
        && hasDoubleGroup(10, 0.0) && hasDoubleGroup(20, 0.0)
        && hasDoubleGroup(30, 4.380487155114503)
        && hasDoubleGroup(42, 0.0) && hasDoubleGroup(43, 0.0)
        && hasDoubleGroup(44, 0.0) && hasDoubleGroup(45, 0.0)
        && hasDoubleGroup(48, 1.0) && hasDoubleGroup(49, 0.0)
        && std::any_of(raw.groups.begin(), raw.groups.end(),
                       [](const DRW_Variant& value) {
                           return value.code() == 310
                               && value.type() == DRW_Variant::STRING
                               && value.c_str() != nullptr
                               && std::strcmp(value.c_str(), "A1B2C3D4") == 0;
                       });
    if (object.m_recordName != "ACSH_EXTRUSION_CLASS"
        || transformCount != 16u + (duplicateTransformValue ? 1u : 0u)
        || !rawOptionsPreserved || !rawUnprojectedFieldsPreserved) {
        return false;
    }
    if (duplicateTransformValue || alignOption < 0 || alignOption > 3) {
        return !projection.m_transformAndOptionFieldsComplete
            && std::all_of(projection.m_sweepEntityTransform.begin(),
                           projection.m_sweepEntityTransform.end(),
                           [](double value) { return value == 0.0; });
    }

    return projection.m_transformAndOptionFieldsComplete
        && projection.m_sweepEntityTransform == sweepTransform
        && projection.m_pathEntityTransform == pathTransform
        && projection.m_alignOption == alignOption
        && projection.m_miterOption == miterOption
        && projection.m_isSolid && projection.m_hasAlignStart
        && !projection.m_bank && !projection.m_basePointSet
        && projection.m_sweepEntityTransformComputed
        && !projection.m_pathEntityTransformComputed
        && projection.m_point.x == 3.5 && projection.m_point.y == -2.0
        && projection.m_point.z == 9.0;
}
}
